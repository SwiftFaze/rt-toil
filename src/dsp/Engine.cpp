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
    for (auto& f : followers)
    {
        f.level = f.gated = f.loudest = 0.0f;
        f.open = false;
    }
    beat = seconds = 0.0;
    restartDrift();
}

void Movers::setClock (double newBeat, double newSeconds, const Patch& patch)
{
    const auto beats = std::clamp (newBeat - beat, 0.0, 1.0);
    const auto secs = std::clamp (newSeconds - seconds, 0.0, 1.0);
    beat = newBeat;
    seconds = newSeconds;
    for (int i = 0; i < patch.sourceCount; ++i)
    {
        const auto& s = patch.source (i);
        if (s.kind != SourceKind::Lfo || s.mover[0] == Mover::None)
            continue;
        // How much further the moved rate goes than the set one, added up.
        const auto moved = movedLfo (patch, i);
        const auto perStep = [&] (const Lfo& l)
        {
            return l.sync ? beats / mapping::divisionBeats[(size_t) mapping::lfoDivision (l.rate)]
                          : secs * (double) mapping::lfoHz (l.rate);
        };
        drift[(size_t) i] += perStep (moved) - perStep (s.lfo);
    }
    last = values (patch);
}

Lfo Movers::movedLfo (const Patch& patch, int i) const
{
    const auto& s = patch.source (i);
    auto l = s.lfo;
    l.rate = movedValue (l.rate, s.mover[0], s.amount[0], last);
    l.smooth = movedValue (l.smooth, s.mover[1], s.amount[1], last);
    l.phase = movedValue (l.phase, s.mover[2], s.amount[2], last);
    return l;
}

Envelope Movers::movedEnvelope (const Patch& patch, int i) const
{
    const auto& s = patch.source (i);
    auto e = s.envelope;
    e.attack = movedValue (e.attack, s.mover[0], s.amount[0], last);
    e.release = movedValue (e.release, s.mover[1], s.amount[1], last);
    e.threshold = movedValue (e.threshold, s.mover[2], s.amount[2], last);
    return e;
}

double Movers::cycles (const Patch& patch, int i) const
{
    if (i >= patch.sourceCount)
        return 0.0;
    return lfoCycles (movedLfo (patch, i), beat, seconds) + drift[(size_t) i];
}

void Movers::listen (Frame source, const std::array<Frame, maxModules>& blocks, int blockCount, const Patch& patch)
{
    const auto levelOf = [] (Frame f) { return std::max (std::abs (f.l), std::abs (f.r)); };
    const auto dryLevel = levelOf (source);
    for (int i = 0; i < patch.sourceCount; ++i)
    {
        const auto& s = patch.source (i);
        if (s.kind != SourceKind::Envelope)
            continue;
        const auto b = blockOf (s.envelope.input);
        const auto level = b >= 0 && b < blockCount ? levelOf (blocks[(size_t) b]) : dryLevel;
        auto& f = followers[(size_t) i];
        const auto env = movedEnvelope (patch, i);
        if (env.attack != f.attack || env.release != f.release)
        {
            f.attack = env.attack;
            f.release = env.release;
            const auto attack = mapping::envelopeAttackSeconds (env.attack);
            f.attackCoeff = attack <= 0.0f ? 1.0f : 1.0f - std::exp (-1.0f / (float) (sampleRate * attack));
            f.releaseFall = std::exp (-1.0f / (float) (sampleRate * mapping::envelopeReleaseSeconds (env.release)));
        }
        if (level > f.level)
            f.level += (level - f.level) * f.attackCoeff;
        else
            f.level = std::max (level, f.level * f.releaseFall);
        f.loudest = std::max ({ f.level, f.loudest * loudestFall, 0.02f });

        // The gate opens at the threshold and shuts a little below it, so it doesn't chatter.
        const auto now = std::min (1.0f, f.level / f.loudest);
        f.open = now >= env.threshold * (f.open ? 0.85f : 1.0f);
        f.gated = std::max (f.open ? now : 0.0f, f.gated * f.releaseFall);
    }
}

float Movers::loudness (int source) const
{
    const auto& f = followers[(size_t) source];
    return f.loudest > 0.0f ? std::min (1.0f, f.level / f.loudest) : 0.0f;
}

Movers::Sources Movers::values (const Patch& patch) const
{
    Sources out {};
    for (int i = 0; i < patch.sourceCount; ++i)
    {
        const auto& s = patch.source (i);
        const auto m = (size_t) moverOf (i);
        if (s.kind == SourceKind::Lfo)
        {
            const auto l = movedLfo (patch, i);
            out.value[m] = l.on ? lfoShape (l.shape, lfoCycles (l, beat, seconds) + drift[(size_t) i], l.smooth, lfoSeed (patch.number, i)) : 0.0f;
        }
        else
        {
            out.value[m] = s.envelope.on ? followers[(size_t) i].gated : 0.0f;
            out.unipolar[m] = true;
        }
    }
    return out;
}

KnobSpan knobSpan (float value, Mover mover, float amount, bool unipolar)
{
    if (mover == Mover::None)
        return { value, value };
    const auto reach = amount * 0.5f;
    const auto low = unipolar ? value : value - reach;
    const auto high = unipolar ? value + amount : value + reach;
    return { std::clamp (low, 0.0f, 1.0f), std::clamp (high, 0.0f, 1.0f) };
}

float movedValue (float value, Mover mover, float amount, const Movers::Sources& movers)
{
    if (mover == Mover::None)
        return value;
    const auto m = (size_t) mover;
    const auto depth = movers.unipolar[m] ? amount : amount * 0.5f;
    return std::clamp (value + movers.value[m] * depth, 0.0f, 1.0f);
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

void Engine::prepare (double newSampleRate, double newMemorySeconds)
{
    sampleRate = newSampleRate;
    memorySeconds = newMemorySeconds;
    sourceHistory.prepare (sampleRate, memorySeconds);
    samplePlayer.prepare (sampleRate);
    for (auto& c : chains)
        c.prepare (sampleRate, memorySeconds);
    movers.prepare (sampleRate);
    scopeData.prepare (sampleRate);
    switcher.prepare (sampleRate, 0.004);
    melt.prepare (sampleRate);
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
    if (type == Morph::Slide && ! (sameShape (current, next) && chains[active].fits (current)))
        type = Morph::Fade; // knobs can only glide between the same modules

    morphFrom = current;
    for (int i = 0; i < morphFrom.count; ++i)
        morphFrom.module (i).value = base[(size_t) i];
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
    movers.restartDrift();
    chains[active].start (current, hashOf ((uint64_t) current.number, 5, 0), position, &sourceHistory);
    if (position > 0)
        switcher.arm();
    morphing = false;
    snapKnobs = true;
    lastBar = -1;
    tickCounter = 0;
    jumpRng = Rng (3);
}

void Engine::move (const Patch& patch, const ModuleKnobs& from, ModuleKnobs& to)
{
    const auto sources = movers.values (patch);
    for (int i = 0; i < patch.count; ++i)
    {
        const auto& m = patch.module (i);
        auto& out = to[(size_t) i];
        for (int k = m.firstKnob(); k < m.firstKnob() + m.knobCount(); ++k)
            out[(size_t) k] = movedValue (from[(size_t) i][(size_t) k], m.mover[(size_t) k], m.amount[(size_t) k], sources);
    }
}

void Engine::tick (const Settings& settings, double beat, double seconds)
{
    const auto& live = settings.patch;
    movers.setClock (beat, seconds, live);

    // Modules added, taken out or moved: start the chain again, behind a quick crossfade.
    if (! chains[active].fits (live))
    {
        morphing = false;
        switcher.arm();
        chains[active].start (live, hashOf ((uint64_t) live.number, 5, 0), sourceHistory.end(), &sourceHistory);
        snapKnobs = true;
    }

    const auto t = morphing ? (float) morphElapsed / (float) morphLength : 1.0f;
    const auto sliding = morphing && morph == Morph::Slide;

    ModuleLevels levels {};
    for (int i = 0; i < live.count; ++i)
    {
        const auto& m = live.module (i);
        auto& l = levels[(size_t) i];
        l = m.on ? 1.0f : 0.0f;
        if (sliding)
            l = mapping::lerp (morphFrom.module (i).on ? 1.0f : 0.0f, l, t);
        auto& b = base[(size_t) i];
        for (int k = m.firstKnob(); k < m.firstKnob() + m.knobCount(); ++k)
        {
            const auto target = m.value[(size_t) k];
            if (sliding)
                b[(size_t) k] = mapping::lerp (morphFrom.module (i).value[(size_t) k], target, t);
            else if (snapKnobs)
                b[(size_t) k] = target;
            else
                b[(size_t) k] += (target - b[(size_t) k]) * 0.08f;
        }
    }
    snapKnobs = false;

    const auto& movement = sliding && t < 0.5f ? morphFrom : live;
    move (movement, base, moved);
    chains[active].update (live, levels, moved);
    const auto now = movers.values (live);
    mixTarget = movedValue (settings.mix, settings.mixMover, settings.mixAmount, now);
    keepHitsTarget = movedValue (settings.keepHits, settings.keepHitsMover, settings.keepHitsAmount, now);

    if (morphing && ! sliding)
    {
        ModuleLevels old {};
        ModuleKnobs from {};
        for (int i = 0; i < morphFrom.count; ++i)
        {
            old[(size_t) i] = morphFrom.module (i).on ? 1.0f : 0.0f;
            from[(size_t) i] = morphFrom.module (i).value;
        }
        move (morphFrom, from, moved);
        chains[1 - active].update (morphFrom, old, moved);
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

    if (snapGlobals)
    {
        snapGlobals = false;
        switcher.reset();
        restart();
        mix = mixTarget = settings.mix;
        output = settings.outputGain;
        keepHits = keepHitsTarget = settings.keepHits;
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
        movers.listen (source, chains[active].blockOutputs(), chains[active].size(), settings.patch);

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

        keepHits += (keepHitsTarget - keepHits) * globalCoeff;
        wet = mixFrames (wet, source, hits.process (source) * keepHits);
        wet = limiter.process (wet);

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
            const auto& chain = chains[active];
            auto acting = chains[active].takeActivity();
            chains[1 - active].takeActivity();
            ModuleKinds kinds;
            kinds.fill (-1);
            for (size_t b = 0; b < acting.size(); ++b)
            {
                acting[b] *= mix;
                if ((int) b < chain.size())
                    kinds[b] = (int8_t) chain.types()[b];
            }
            scopeData.finish (acting, kinds, pendingMark);
            pendingMark = -1;
        }
    }

    if (transport.playing)
        freeBeat = transport.ppq + numSamples * beatsPerSample;

    const auto sources = movers.values (current);
    for (size_t m = 0; m < moversShown.size(); ++m)
    {
        moversShown[m].store (sources.value[m], std::memory_order_relaxed);
        unipolarShown[m].store (sources.unipolar[m], std::memory_order_relaxed);
    }
    for (size_t i = 0; i < cyclesShown.size(); ++i)
    {
        cyclesShown[i].store (movers.cycles (current, (int) i), std::memory_order_relaxed);
        loudnessShown[i].store (movers.loudness ((int) i), std::memory_order_relaxed);
    }
    progressShown.store (samplePlayer.progress(), std::memory_order_relaxed);
    morphingShown.store (morphing, std::memory_order_relaxed);
}

Movers::Sources Engine::shownMovers() const
{
    Movers::Sources out {};
    for (size_t m = 0; m < out.value.size(); ++m)
    {
        out.value[m] = moversShown[m].load (std::memory_order_relaxed);
        out.unipolar[m] = unipolarShown[m].load (std::memory_order_relaxed);
    }
    return out;
}

} // namespace toil
