#include "Engine.h"

#include <algorithm>
#include <cmath>

namespace toil
{

//==============================================================================

void SamplePlayer::setSample (const SampleData* newSample)
{
    sample = newSample != nullptr && newSample->size() > 0 ? newSample : nullptr;
    position = 0;
    declick.arm();
}

void SamplePlayer::setPlaying (bool shouldPlay)
{
    if (playing == shouldPlay)
        return;
    playing = shouldPlay;
    if (playing)
        position = 0;
    declick.arm();
}

void SamplePlayer::jump (float where)
{
    if (sample == nullptr)
        return;
    position = std::min ((size_t) (where * (float) sample->size()), sample->size() - 1);
    declick.arm();
}

Frame SamplePlayer::next()
{
    if (! playing || sample == nullptr)
        return declick.process ({});

    const Frame f { sample->left[position], sample->right[position] };
    if (++position >= sample->size())
    {
        position = 0;
        const auto out = declick.process (f);
        declick.arm();
        return out;
    }
    return declick.process (f);
}

float SamplePlayer::progress() const
{
    return sample != nullptr ? (float) position / (float) sample->size() : 0.0f;
}

//==============================================================================

void Movers::prepare (double newSampleRate)
{
    sampleRate = newSampleRate;
    loudestFall = std::exp (-1.0f / (float) (sampleRate * 8.0));
    reset();
}

void Movers::reset()
{
    follower = gated = loudest = 0.0f;
    open = false;
    beat = seconds = 0.0;
}

void Movers::listen (Frame source, const Envelope& follow)
{
    if (follow.attack != follows.attack || follow.release != follows.release)
    {
        follows = follow;
        const auto attack = mapping::envelopeAttackSeconds (follow.attack);
        attackCoeff = attack <= 0.0f ? 1.0f : 1.0f - std::exp (-1.0f / (float) (sampleRate * attack));
        releaseFall = std::exp (-1.0f / (float) (sampleRate * mapping::envelopeReleaseSeconds (follow.release)));
    }
    const auto level = std::max (std::abs (source.l), std::abs (source.r));
    if (level > follower)
        follower += (level - follower) * attackCoeff;
    else
        follower = std::max (level, follower * releaseFall);
    loudest = std::max ({ follower, loudest * loudestFall, 0.02f });

    // The gate opens at the threshold and shuts a little below it, so it doesn't chatter.
    const auto now = loudness();
    open = now >= follow.threshold * (open ? 0.85f : 1.0f);
    gated = std::max (open ? now : 0.0f, gated * releaseFall);
}

Movers::Sources Movers::values (const Patch& patch) const
{
    Sources out {};
    for (int i = 0; i < numLfos; ++i)
        out[(size_t) lfoMover (i)] = lfoValue (patch.lfo[(size_t) i], i, patch.number, beat, seconds);
    out[(size_t) Mover::Envelope] = patch.envelope.on ? gated : 0.0f;
    return out;
}

KnobSpan knobSpan (float value, Mover mover, float amount)
{
    const auto reach = amount * 0.5f;
    const auto low = mover == Mover::Envelope ? value : value - reach;
    const auto high = mover == Mover::Envelope ? value + amount : value + reach;
    if (mover == Mover::None)
        return { value, value };
    return { std::clamp (low, 0.0f, 1.0f), std::clamp (high, 0.0f, 1.0f) };
}

float movedValue (float value, Mover mover, float amount, const Movers::Sources& movers)
{
    if (mover == Mover::None)
        return value;
    const auto depth = mover == Mover::Envelope ? amount : amount * 0.5f;
    return std::clamp (value + movers[(size_t) mover] * depth, 0.0f, 1.0f);
}

//==============================================================================

void SpectralMelt::prepare (double sampleRate)
{
    const auto order = orderForSeconds (sampleRate, 0.0427);
    first.prepare (order);
    second.prepare (order);
    left.assign ((size_t) first.bins(), {});
    right.assign ((size_t) first.bins(), {});
}

void SpectralMelt::start()
{
    first.reset();
    second.reset();
    elapsed = 0;
}

Frame SpectralMelt::process (Frame from, Frame to, float progress)
{
    first.process (from, [this] (auto* l, auto* r)
    {
        std::copy (l, l + first.bins(), left.begin());
        std::copy (r, r + first.bins(), right.begin());
    });
    const auto melted = second.process (to, [this, progress] (auto* l, auto* r)
    {
        // Geometric blend: partials both sounds share stay, the rest trade places.
        const auto blend = [progress] (Fft::Complex a, Fft::Complex b)
        {
            const auto ma = std::abs (a) + 1.0e-5f, mb = std::abs (b) + 1.0e-5f;
            const auto level = std::pow (ma, 1.0f - progress) * std::pow (mb, progress);
            return progress < 0.5f ? a * (level / ma) : b * (level / mb);
        };
        for (int k = 0; k < second.bins(); ++k)
        {
            l[k] = blend (left[(size_t) k], l[k]);
            r[k] = blend (right[(size_t) k], r[k]);
        }
    });

    // Nothing comes out of the transforms at first, so cover that with the old sound,
    // and arrive exactly on the new one.
    ++elapsed;
    const auto ready = std::clamp ((float) (elapsed - first.size()) / (float) first.hopSize(), 0.0f, 1.0f);
    const auto done = std::clamp ((progress - 0.9f) * 10.0f, 0.0f, 1.0f);
    return mixFrames (mixFrames (from, melted, ready), to, done);
}

//==============================================================================

void Engine::prepare (double newSampleRate)
{
    sampleRate = newSampleRate;
    sourceHistory.prepare (sampleRate, 10.0);
    samplePlayer.prepare (sampleRate);
    for (auto& c : chains)
        c.prepare (sampleRate);
    movers.prepare (sampleRate);
    scopeData.prepare (sampleRate);
    switcher.prepare (sampleRate, 0.004);
    melt.prepare (sampleRate);
    ott.prepare (sampleRate);
    limiter.prepare (sampleRate);
    hits.prepare (sampleRate);
    globalCoeff = 1.0f - std::exp (-1.0f / (float) (sampleRate * 0.004));
    reset();
}

void Engine::reset()
{
    sourceHistory.begin (0, nullptr);
    movers.reset();
    switcher.reset();
    ott.reset();
    limiter.reset();
    hits.reset();
    morphing = false;
    snapKnobs = snapGlobals = true;
    freeBeat = freeSeconds = 0.0;
    pendingMark = -1;
    lastBar = -1;
    wasRunning = false;
    tickCounter = 0;
    jumpRng = Rng (3);
    active = 0;
}

void Engine::roll (const Patch& next, Morph type, float seconds)
{
    const auto position = sourceHistory.end();
    const auto seed = hashOf ((uint64_t) next.number, 5, 0);
    const auto samples = (int64_t) ((double) seconds * sampleRate);
    if (samples < (int64_t) (0.01 * sampleRate))
        type = Morph::Cut;
    if (type == Morph::Melt && samples < melt.latency() * 2)
        type = Morph::Fade; // too short for the transforms to say anything

    morphFrom = current;
    morphFrom.value = base;
    morph = type;
    morphElapsed = 0;
    morphLength = std::max<int64_t> (1, samples);
    morphing = type != Morph::Cut;
    morphRng = Rng (seed);
    switcher.arm();

    if (type != Morph::Slide)
    {
        active = 1 - active;
        chains[active].start (next, seed, position, &sourceHistory);
        snapKnobs = true;
    }
    if (type == Morph::Melt)
        melt.start();
    shredNew = false;
    shredLeft = (int) (0.12 * sampleRate); // always open on the old sound
    current = next;
    tickCounter = 0;
    pendingMark = next.number;
}

// A fresh start when playback starts, so what comes out doesn't depend on what was
// played before, and nothing reaches back into the silence in between.
void Engine::restart()
{
    const auto position = sourceHistory.end();
    sourceHistory.begin (position, nullptr);
    chains[active].start (current, hashOf ((uint64_t) current.number, 5, 0), position, &sourceHistory);
    if (position > 0)
        switcher.arm();
    morphing = false;
    snapKnobs = true;
    lastBar = -1;
    tickCounter = 0;
    jumpRng = Rng (3);
}

void Engine::tick (const Settings& settings, double beat, double seconds)
{
    movers.setClock (beat, seconds);
    const auto& live = settings.patch;
    const auto t = morphing ? (float) morphElapsed / (float) morphLength : 1.0f;
    const auto sliding = morphing && morph == Morph::Slide;

    const auto move = [this] (const Patch& patch, const KnobValues& from)
    {
        const auto sources = movers.values (patch);
        KnobValues out;
        for (size_t i = 0; i < out.size(); ++i)
            out[i] = movedValue (from[i], patch.mover[i], patch.amount[i], sources);
        return out;
    };

    BlockLevels levels;
    for (size_t b = 0; b < levels.size(); ++b)
    {
        levels[b] = live.on[b] ? 1.0f : 0.0f;
        if (sliding)
            levels[b] = mapping::lerp (morphFrom.on[b] ? 1.0f : 0.0f, levels[b], t);
    }
    for (size_t i = 0; i < base.size(); ++i)
    {
        if (sliding)
            base[i] = mapping::lerp (morphFrom.value[i], live.value[i], t);
        else if (snapKnobs)
            base[i] = live.value[i];
        else
            base[i] += (live.value[i] - base[i]) * 0.08f;
    }
    snapKnobs = false;

    const auto& movement = sliding && t < 0.5f ? morphFrom : live;
    chains[active].update (movement.order, levels, move (movement, base));
    mixTarget = movedValue (settings.mix, settings.mixMover, settings.mixAmount, movers.values (live));

    if (morphing && ! sliding)
    {
        BlockLevels old;
        for (size_t b = 0; b < old.size(); ++b)
            old[b] = morphFrom.on[b] ? 1.0f : 0.0f;
        chains[1 - active].update (morphFrom.order, old, move (morphFrom, morphFrom.value));
    }
}

Frame Engine::runMorph (Frame source, int64_t position, Frame wet, Context& context)
{
    if (! morphing)
        return wet;

    const auto t = (float) morphElapsed / (float) morphLength;
    if (morph != Morph::Slide)
    {
        const auto old = chains[1 - active].process (source, position, context);
        if (morph == Morph::Fade)
        {
            const auto a = t * 1.5707963f;
            wet = old * std::cos (a) + wet * std::sin (a);
        }
        else if (morph == Morph::Melt)
        {
            wet = melt.process (old, wet, t);
        }
        else
        {
            // Flip between the two in shorter and shorter pieces, with the odds
            // swinging towards the new one.
            if (--shredLeft <= 0)
            {
                const auto pick = morphRng.uniform() < t;
                if (pick != shredNew)
                    switcher.arm();
                shredNew = pick;
                const auto seconds = mapping::expLerp (0.14f, 0.006f, t) * (0.5f + morphRng.uniform());
                shredLeft = std::max (32, (int) (seconds * (float) sampleRate));
            }
            if (! shredNew)
                wet = old;
        }
    }

    if (++morphElapsed >= morphLength)
    {
        endMorph();
        switcher.arm();
    }
    return wet;
}

void Engine::process (float* left, float* right, int numSamples, const Settings& settings, const Transport& transport)
{
    const auto beatsPerSample = transport.bpm / (60.0 * sampleRate);
    const auto followSong = transport.playing && ! sampleMode;
    current = settings.patch;

    Context context;
    context.beatsPerSample = beatsPerSample;
    context.sync = settings.patch.sync;

    if (snapGlobals)
    {
        snapGlobals = false;
        switcher.reset();
        restart();
        mix = mixTarget = settings.mix;
        output = settings.outputGain;
        ottAmount = settings.ott;
        keepHits = settings.keepHits;
    }

    const auto running = sampleMode ? samplePlayer.isPlaying() : transport.playing;
    if (running != wasRunning)
    {
        wasRunning = running;
        if (running)
            restart();
    }

    for (int i = 0; i < numSamples; ++i)
    {
        context.beat = transport.playing ? transport.ppq + i * beatsPerSample : freeBeat;
        freeBeat += beatsPerSample;
        freeSeconds += 1.0 / sampleRate;

        // Reseed on every bar line, so a bar glitches the same way on every bounce.
        if (followSong)
        {
            const auto bar = (int64_t) std::floor (context.beat / 4.0 + 1.0e-6);
            if (bar != lastBar)
            {
                lastBar = bar;
                const auto seed = hashOf ((uint64_t) settings.patch.number, 6, (uint64_t) bar);
                chains[active].resync (seed);
            }
        }

        const Frame input { left[i], right[i] };
        const auto source = sampleMode ? samplePlayer.next() : input;
        const auto position = sourceHistory.end();
        sourceHistory.write (source);
        movers.listen (source, settings.patch.envelope);

        if (tickCounter-- <= 0)
        {
            tickCounter = samplesPerTick - 1;
            // Following the song, free LFOs count its seconds too, so every bounce moves the same.
            tick (settings, context.beat, followSong ? context.beat * 60.0 / transport.bpm : freeSeconds);
        }

        context.sampleJump = false;
        auto wet = chains[active].process (source, position, context);
        wet = switcher.process (runMorph (source, position, wet, context));
        if (context.sampleJump && sampleMode)
            samplePlayer.jump (jumpRng.uniform());

        keepHits += (settings.keepHits - keepHits) * globalCoeff;
        ottAmount += (settings.ott - ottAmount) * globalCoeff;
        wet = mixFrames (wet, source, hits.process (source) * keepHits);
        wet = limiter.process (ott.process (wet, ottAmount));

        // Both land exactly on their targets, so Mix at zero is the untouched input.
        mix += (mixTarget - mix) * globalCoeff;
        output += (settings.outputGain - output) * globalCoeff;
        if (std::abs (mixTarget - mix) < 1.0e-5f)
            mix = mixTarget;
        if (std::abs (settings.outputGain - output) < 1.0e-5f)
            output = settings.outputGain;

        const auto out = mixFrames (source, wet, mix) * output;
        left[i] = out.l;
        right[i] = out.r;

        if (scopeData.add (source, out))
        {
            auto acting = chains[active].takeActivity();
            const auto other = chains[1 - active].takeActivity();
            for (size_t b = 0; b < acting.size(); ++b)
                acting[b] = (morphing ? std::max (acting[b], other[b]) : acting[b]) * mix;
            scopeData.finish (acting, pendingMark);
            pendingMark = -1;
        }
    }

    if (transport.playing)
        freeBeat = transport.ppq + numSamples * beatsPerSample;

    const auto sources = movers.values (current);
    for (size_t m = 0; m < moversShown.size(); ++m)
        moversShown[m].store (sources[m], std::memory_order_relaxed);
    for (size_t i = 0; i < cyclesShown.size(); ++i)
        cyclesShown[i].store (movers.cycles (current.lfo[i]), std::memory_order_relaxed);
    progressShown.store (samplePlayer.progress(), std::memory_order_relaxed);
    loudnessShown.store (movers.loudness(), std::memory_order_relaxed);
    morphingShown.store (morphing, std::memory_order_relaxed);
}

Movers::Sources Engine::shownMovers() const
{
    Movers::Sources out {};
    for (size_t m = 0; m < out.size(); ++m)
        out[m] = moversShown[m].load (std::memory_order_relaxed);
    return out;
}

} // namespace toil
