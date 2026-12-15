#include "Blocks.h"

#include <algorithm>
#include <cmath>

namespace toil
{

namespace
{
constexpr float twoPi = 6.28318530717958647692f;
constexpr double historySeconds = 10.0;

Fft::Complex unit (Fft::Complex c)
{
    const auto m = std::abs (c);
    return m > 1.0e-12f ? c / m : Fft::Complex { 1.0f, 0.0f };
}
}

//==============================================================================
// Cuts

void Cuts::prepare (double newSampleRate, Memory& memory)
{
    sampleRate = newSampleRate;
    history.prepare (memory, sampleRate, historySeconds);
    declick.prepare (sampleRate, 0.002);
}

void Cuts::start (uint64_t seed, int64_t position, const History* past)
{
    history.begin (position, past);
    declick.reset();
    action = Action::Pass;
    silentFrom = 0;
    resync (seed);
}

void Cuts::resync (uint64_t seed)
{
    rng = Rng (seed);
    burst = 0;
    length = elapsed = 0;
}

double Cuts::eventLength (const Context& context)
{
    const auto cutLength = get (knobs, Knob::CutLength);
    const auto speed = 1.0f - cutLength;
    auto samples = sampleRate * mapping::cutSeconds (cutLength) * std::pow (2.0, (double) rng.bipolar() * 1.3);

    // Now and then, a run of edits that keeps accelerating.
    if (burst > 0)
    {
        --burst;
        burstLength *= 0.82;
        samples = burstLength;
    }
    else if (rng.uniform() < 0.06f + 0.14f * speed)
    {
        burst = rng.range (4, 12);
        burstLength = samples;
    }

    if (switches[0]) // Sync
    {
        // Nearest note length, ending on the grid. One in five is a triplet.
        auto beats = std::pow (2.0, std::round (std::log2 (samples * context.beatsPerSample)));
        beats = std::clamp (beats, 1.0 / 64.0, 2.0);
        if (rng.uniform() < 0.2f)
            beats *= 2.0 / 3.0;
        const auto now = context.beat;
        // Events end on whole samples, so now can fall just short of a grid line.
        const auto next = (std::floor ((now + context.beatsPerSample) / beats) + 1.0) * beats;
        samples = (next - now) / context.beatsPerSample;
    }
    return std::clamp (samples, sampleRate * 0.0015, sampleRate * 4.0);
}

void Cuts::nextEvent (Context& context)
{
    const auto stutter = get (knobs, Knob::CutStutter), jump = get (knobs, Knob::CutJump);
    const auto silence = get (knobs, Knob::CutSilence), pitch = get (knobs, Knob::CutPitch);

    const auto wasTouched = action != Action::Pass || silentFrom < length;
    length = std::max<int64_t> (1, std::llround (eventLength (context)));
    elapsed = 0;

    const auto stutterWeight = stutter * 1.3f, jumpWeight = jump;
    const auto reverseWeight = 0.25f * std::max (stutter, jump);
    const auto passWeight = 0.2f + 1.2f * (1.0f - std::max (stutter, jump));
    auto roll = rng.uniform() * (stutterWeight + jumpWeight + reverseWeight + passWeight);
    if ((roll -= stutterWeight) < 0.0f)
        action = Action::Stutter;
    else if ((roll -= jumpWeight) < 0.0f)
        action = Action::Jump;
    else if ((roll -= reverseWeight) < 0.0f)
        action = Action::Reverse;
    else
        action = Action::Pass;

    const auto range = mapping::cutPitchRange (pitch);
    const auto pitched = range > 0.0f && rng.uniform() < 0.3f + 0.6f * pitch;
    const auto from = pitched ? mapping::snapSemitones (rng.bipolar() * range) : 0.0f;
    const auto to = pitched && rng.uniform() < 0.4f ? mapping::snapSemitones (rng.bipolar() * range) : from;
    rate = mapping::semitonesToRatio (from);
    rateStep = std::pow ((double) mapping::semitonesToRatio (to - from), 1.0 / (double) length);

    // Everything plays from audio already recorded, so no speed can outrun the input.
    const auto now = (double) history.end();
    const auto travel = (double) length * mapping::semitonesToRatio (std::max (from, to));
    head = 0.0;
    switch (action)
    {
        case Action::Stutter:
        {
            constexpr std::array<int, 10> repeats { 2, 2, 3, 4, 4, 6, 8, 12, 16, 32 };
            slice = std::max ((double) length / repeats[(size_t) rng.range (0, 9)], sampleRate * 0.0012);
            origin = now - slice;
            break;
        }
        case Action::Jump:
        {
            const auto furthest = std::max (0.0, history.reach() - travel);
            origin = std::floor (now - travel - rng.uniform() * std::min (furthest, sampleRate * (double) mapping::cutJumpSeconds (jump)));
            if (rng.uniform() < 0.7f)
                context.sampleJump = true;
            break;
        }
        case Action::Reverse:
            origin = now - 1.0;
            rate = -rate;
            break;
        case Action::Pass:
            break;
    }

    silentFrom = length;
    if (rng.uniform() < silence * 0.85f)
        silentFrom = rng.uniform() < silence * 0.4f ? 0 : (int64_t) ((double) length * (0.15 + 0.7 * rng.uniform()));

    // One untouched event running into another has no edge to hide.
    if (wasTouched || action != Action::Pass || silentFrom == 0)
        declick.arm();
}

Frame Cuts::process (Frame in, Context& context)
{
    if (elapsed >= length)
        nextEvent (context);
    history.write (in);

    if (elapsed == silentFrom && silentFrom > 0)
        declick.arm();

    Frame out;
    if (elapsed < silentFrom)
    {
        if (action == Action::Pass)
        {
            out = in;
        }
        else
        {
            if (action == Action::Stutter && head >= slice)
            {
                head = std::fmod (head, slice);
                declick.arm();
            }
            out = history.read (origin + head);
            head += rate;
            rate *= rateStep;
        }
    }
    ++elapsed;
    return declick.process (out);
}

//==============================================================================
// Databend

void Databend::prepare (double newSampleRate, Memory& memory)
{
    sampleRate = newSampleRate;
    history.prepare (memory, sampleRate, 1.5);
    declick.prepare (sampleRate, 0.001);
    codec.prepare (orderForSeconds (sampleRate, 0.0107));
    lastLeft.assign ((size_t) codec.bins(), {});
    lastRight.assign ((size_t) codec.bins(), {});
}

void Databend::start (uint64_t seed, int64_t position, const History* past)
{
    history.begin (position, past);
    declick.reset();
    codec.reset();
    std::fill (lastLeft.begin(), lastLeft.end(), Fft::Complex {});
    std::fill (lastRight.begin(), lastRight.end(), Fft::Complex {});
    envelope = 0.0f;
    damaged = false;
    holdClock = 0.0;
    held = dcIn = dcOut = {};
    resync (seed);
}

void Databend::resync (uint64_t seed)
{
    rng = Rng (seed);
    length = elapsed = 0;
    holdClock = 0.0;
}

void Databend::update (const KnobValues& v, const Switches&)
{
    knobs = v;
    const auto wanted = mapping::bendType (get (knobs, Knob::BendType));
    if (wanted != type)
    {
        type = wanted;
        declick.arm();
    }
}

void Databend::nextBlock()
{
    const auto damage = get (knobs, Knob::BendDamage);
    const auto seconds = mapping::bendBlockSeconds (get (knobs, Knob::BendBlock)) * std::pow (2.0f, rng.bipolar());

    length = std::max<int64_t> (32, (int64_t) (sampleRate * seconds));
    elapsed = 0;
    blockStart = history.end();
    const auto wasDamaged = damaged;
    damaged = rng.uniform() < damage * 1.1f;
    if (type != mapping::BendType::Codec && (damaged || wasDamaged))
        declick.arm();

    bitOp = (BitOp) rng.range (0, 3);
    bitAmount = rng.range (0, 1023);
    sliver = std::max<int64_t> (24, length / rng.range (2, 12));

    // Tearing reads the block through a scrambled address, as if its data had been
    // written back in the wrong order.
    const auto bits = rng.range (3, 4 + (int) (7.0f * damage));
    scramble = rng.range (1, (1 << bits) - 1);
    stride = rng.uniform() < 0.35f ? rng.range (2, 7) : 1;
}

float Databend::bendBits (float sample) const
{
    // Work relative to the signal's own level. Otherwise one flipped top bit turns
    // near-silence into full-scale noise.
    if (envelope < 1.0e-5f)
        return 0.0f;

    const auto value = (int16_t) std::lround (std::clamp (sample / envelope, -1.0f, 1.0f) * 32767.0f);
    auto bits = (unsigned) (uint16_t) value;
    switch (bitOp)
    {
        case BitOp::Xor:       bits ^= 1u << (9 + bitAmount % 6); break;
        case BitOp::ShiftLeft: bits <<= 1 + bitAmount % 3; break;
        case BitOp::ByteSwap:  bits = (bits << 8) | (bits >> 8); break;
        case BitOp::Rotate:    bits = (bits << (2 + bitAmount % 5)) | (bits >> (14 - bitAmount % 5)); break;
    }
    return (float) (int16_t) (uint16_t) bits / 32767.0f * envelope * 0.7f;
}

// A starved codec: quantise coarsely, drop bands, and repeat the last frame when a
// packet goes missing.
void Databend::damageSpectrum (Fft::Complex* left, Fft::Complex* right)
{
    const auto damage = get (knobs, Knob::BendDamage);
    const auto bins = codec.bins();

    if (rng.uniform() < damage * damage * 0.6f)
    {
        std::copy (lastLeft.begin(), lastLeft.end(), left);
        std::copy (lastRight.begin(), lastRight.end(), right);
        return;
    }

    float peak = 1.0e-9f;
    for (int k = 0; k < bins; ++k)
        peak = std::max ({ peak, std::abs (left[k]), std::abs (right[k]) });
    const auto step = peak * 0.35f * damage * damage + 1.0e-12f;
    const auto quantise = [step] (Fft::Complex c)
    {
        const auto m = std::abs (c);
        return c * (std::round (m / step) * step / (m + 1.0e-12f));
    };

    for (int low = 1; low < bins;)
    {
        const auto high = std::min (bins, low + 1 + low / 3); // wider bands higher up
        const auto dropped = rng.uniform() < damage * 0.45f;
        for (int k = low; k < high; ++k)
        {
            left[k] = dropped ? Fft::Complex {} : quantise (left[k]);
            right[k] = dropped ? Fft::Complex {} : quantise (right[k]);
        }
        low = high;
    }
    std::copy (left, left + bins, lastLeft.begin());
    std::copy (right, right + bins, lastRight.begin());
}

Frame Databend::crush (Frame in)
{
    const auto amount = get (knobs, Knob::BendCrush);
    if (amount < 0.02f || envelope < 1.0e-5f)
        return in;

    holdClock -= 1.0;
    if (holdClock <= 0.0)
    {
        holdClock += mapping::crushHold (amount) * sampleRate / 48000.0;
        const auto levels = std::pow (2.0f, mapping::crushBits (amount) - 1.0f) / envelope;
        held = { std::round (in.l * levels) / levels, std::round (in.r * levels) / levels };
    }
    return held;
}

Frame Databend::process (Frame in, Context&)
{
    if (elapsed >= length)
        nextBlock();
    history.write (in);
    envelope = std::max ({ std::abs (in.l), std::abs (in.r), envelope * 0.9996f });

    // The codec always runs, so switching to it never brings back stale audio from
    // the last time it was used.
    const auto coded = codec.process (in, [this] (auto* l, auto* r)
    {
        if (type == mapping::BendType::Codec)
            damageSpectrum (l, r);
    });
    auto out = in;
    if (type == mapping::BendType::Codec)
    {
        out = coded;
    }
    else if (damaged)
    {
        switch (type)
        {
            case mapping::BendType::Bits:
                out = { bendBits (in.l), bendBits (in.r) };
                break;
            case mapping::BendType::Skips:
                out = history.at (blockStart - sliver + elapsed % sliver);
                break;
            case mapping::BendType::Tearing:
                out = history.at (blockStart - length + ((elapsed * stride) ^ scramble) % length);
                break;
            case mapping::BendType::Codec:
                break;
        }
    }
    ++elapsed;
    out = crush (declick.process (out));

    // Damaged data is often off-centre, so remove DC.
    dcOut = { out.l - dcIn.l + 0.998f * dcOut.l, out.r - dcIn.r + 0.998f * dcOut.r };
    dcIn = out;
    return dcOut;
}

//==============================================================================
// Grains

void Grains::prepare (double newSampleRate, Memory& memory)
{
    sampleRate = newSampleRate;
    history.prepare (memory, sampleRate, historySeconds);
    window.resize (1025);
    for (size_t i = 0; i < window.size(); ++i)
        window[i] = 0.5f - 0.5f * std::cos (twoPi * (float) i / 1024.0f);
}

void Grains::start (uint64_t seed, int64_t position, const History* past)
{
    history.begin (position, past);
    for (auto& g : pool)
        g.active = false;
    lag = 0.0;
    resync (seed);
    for (int i = 0; i < 4 && overlap > 1.0f; ++i)
        launch ((float) i * 0.25f); // start at full level, not fading in
}

void Grains::resync (uint64_t seed)
{
    rng = Rng (seed);
    clock = lag = 0.0;
}

void Grains::update (const KnobValues& v, const Switches&)
{
    knobs = v;
    grainLength = sampleRate * mapping::grainSeconds (get (v, Knob::GrainSize));
    overlap = mapping::grainOverlap (get (v, Knob::GrainDensity));
    spray = get (v, Knob::GrainSpray);
    headSpeed = mapping::grainHeadSpeed (get (v, Knob::GrainStretch));
    semitones = mapping::grainSemitones (get (v, Knob::GrainPitch));

    // Grains from one spot add up in step; scattered ones add up like noise.
    const auto together = 1.0f / std::max (1.0f, 0.5f * overlap);
    const auto scattered = 1.0f / std::max (1.0f, std::sqrt (0.375f * overlap));
    gain = mapping::lerp (together, scattered, std::min (1.0f, spray * 3.0f));
}

void Grains::launch (float phase)
{
    const auto slot = std::find_if (pool.begin(), pool.end(), [] (const Grain& g) { return ! g.active; });
    if (slot == pool.end())
        return;

    auto st = semitones;
    if (rng.uniform() < spray * 0.6f)
    {
        constexpr std::array<float, 7> intervals { -24.0f, -12.0f, -5.0f, 7.0f, 12.0f, 19.0f, 24.0f };
        st += intervals[(size_t) rng.range (0, 6)];
    }

    auto& g = *slot;
    g.active = true;
    g.rate = mapping::semitonesToRatio (mapping::snapSemitones (st));
    if (rng.uniform() < spray * 0.25f)
        g.rate = -g.rate;
    g.phase = phase;
    g.step = (float) (1.0 / grainLength);

    // Start far enough back that a fast grain can't overtake the recording.
    const auto headroom = std::max (0.0, g.rate - 1.0) * grainLength + 2.0;
    const auto back = lag + rng.uniform() * sampleRate * mapping::grainSpraySeconds (spray);
    const auto furthest = std::max (1.0, history.reach() - headroom);
    g.position = (double) history.end() - headroom - std::fmod (back, furthest); // never before the start

    const auto pan = rng.bipolar() * std::min (1.0f, spray * 1.5f);
    g.left = std::sqrt (1.0f - pan);
    g.right = std::sqrt (1.0f + pan);
}

Frame Grains::process (Frame in, Context& context)
{
    history.write (in);

    lag += 1.0 - headSpeed;
    if (headSpeed >= 1.0f || lag > sampleRate * 4.0)
        lag = 0.0; // stretched as far as it goes, so catch up

    if (--clock <= 0.0)
    {
        launch (0.0f);
        // Evenly spaced transposed grains interfere and pull the pitch off the note, so
        // those are always spaced a little unevenly.
        const auto uneven = std::max (0.8f * spray, semitones != 0.0f ? 0.5f : 0.0f);
        clock = std::max (8.0, grainLength / overlap * (1.0 + uneven * rng.bipolar()));
        if (rng.uniform() < spray * 0.06f)
            context.sampleJump = true;
    }

    Frame out;
    for (auto& g : pool)
    {
        if (! g.active)
            continue;
        const auto w = window[(size_t) (g.phase * 1024.0f)];
        const auto f = history.read (g.position);
        out.l += f.l * w * g.left;
        out.r += f.r * w * g.right;
        g.position += g.rate;
        g.phase += g.step;
        g.active = g.phase < 1.0f;
    }
    return out * gain;
}

//==============================================================================
// Spectral

void Spectral::prepare (double newSampleRate, Memory&)
{
    sampleRate = newSampleRate;
    stft.prepare (orderForSeconds (sampleRate, 0.0427));
    const auto bins = (size_t) stft.bins();
    for (auto& c : channels)
    {
        for (auto* v : { &c.input, &c.shifted, &c.held, &c.rotor, &c.scratch, &c.raw })
            v->assign (bins, {});
        c.trail.assign (bins, 0.0f);
        c.phase.assign (bins, 0.0f);
    }
    energy.assign (bins, 0.0f);
}

void Spectral::start (uint64_t seed, int64_t position, const History* past)
{
    stft.reset();
    for (auto& c : channels)
    {
        for (auto* v : { &c.input, &c.shifted, &c.held, &c.rotor })
            std::fill (v->begin(), v->end(), Complex {});
        std::fill (c.trail.begin(), c.trail.end(), 0.0f);
        std::fill (c.phase.begin(), c.phase.end(), 0.0f);
    }
    frozen = false;
    usualEnergy = 0.0f;
    framesHeard = 0;
    resync (seed);

    // Run the recent past through first, so the block doesn't open with a gap.
    if (past != nullptr)
    {
        Context none;
        for (int i = stft.size() + stft.hopSize(); i > 0; --i)
            process (past->at (position - i), none);
    }
}

void Spectral::resync (uint64_t seed)
{
    rng = Rng (seed);
    phaseRng = Rng (hashOf (seed, 1, 0));
    framesLeft = 0;
    for (auto& c : channels)
        std::fill (c.phase.begin(), c.phase.end(), 0.0f);
    frozen = false; // catch a new frame rather than carry the old one over
}

// Holds one frame and keeps every bin turning at the speed it had when caught, so a
// frozen tone stays a tone.
void Spectral::freeze (Channel& c, Complex* bins, bool capture) const
{
    for (size_t k = 0; k < c.held.size(); ++k)
    {
        if (capture)
        {
            c.held[k] = bins[k];
            c.rotor[k] = unit (bins[k] * std::conj (c.shifted[k]));
        }
        else
        {
            c.held[k] *= c.rotor[k];
        }
        bins[k] = c.held[k];
    }
}

void Spectral::smear (Channel& c, Complex* bins, float decay)
{
    for (size_t k = 0; k < c.trail.size(); ++k)
    {
        const auto level = std::abs (bins[k]);
        const auto a = twoPi * phaseRng.uniform(); // always drawn, so bounces stay in step
        c.trail[k] = std::max (level, c.trail[k] * decay);
        if (c.trail[k] > level * 1.001f)
            bins[k] = Complex { std::cos (a), std::sin (a) } * c.trail[k];
    }
}

// Phase vocoder: measure each bin's true frequency, scale it, and rebuild the phase at
// its new home.
void Spectral::shift (Channel& c, Complex* bins, float ratio) const
{
    const auto count = (int) c.phase.size();
    const auto expected = twoPi / (float) Stft::overlap;
    std::fill (c.scratch.begin(), c.scratch.end(), Complex {});

    for (int k = 1; k < count - 1; ++k)
    {
        const auto target = (int) std::lround ((float) k * ratio);
        if (target < 1 || target >= count - 1)
            continue;
        const auto level = std::abs (bins[k]);
        if (level < 1.0e-9f)
            continue;

        auto drift = std::arg (bins[k] * std::conj (c.input[(size_t) k])) - expected * (float) k;
        drift -= twoPi * std::round (drift / twoPi);
        auto& phase = c.phase[(size_t) target];
        if (c.scratch[(size_t) target] == Complex {})
            phase = std::fmod (phase + (expected * (float) k + drift) * ratio, twoPi);
        c.scratch[(size_t) target] += std::polar (level, phase);
    }
    std::copy (c.scratch.begin(), c.scratch.end(), bins);
}

void Spectral::edit (Complex* left, Complex* right)
{
    const std::array<Complex*, 2> bins { left, right };
    const auto decay = mapping::spectralSmear (get (knobs, Knob::SpecSmear));
    const auto semitones = mapping::spectralSemitones (get (knobs, Knob::SpecShift));
    const auto amount = get (knobs, Knob::SpecFreeze);

    float now = 0.0f;
    for (int k = 0; k < stft.bins(); ++k)
        now += std::norm (left[k]) + std::norm (right[k]);
    usualEnergy += (now - usualEnergy) * 0.05f;
    framesHeard = now > 1.0e-3f ? framesHeard + 1 : 0;

    auto capture = false;
    if (--framesLeft <= 0)
    {
        // Near the top, sit on the same frame for longer.
        const auto stay = rng.uniform() < amount && frozen && amount > 0.9f;
        frozen = rng.uniform() < amount * 1.05f;
        capture = frozen && ! stay;
        const auto seconds = (frozen ? 0.06f + 1.2f * amount : 0.25f) * std::pow (2.0f, rng.bipolar() * 1.5f);
        framesLeft = std::max (1, (int) (seconds * (float) sampleRate / (float) stft.hopSize()));
        if (capture && (framesHeard <= Stft::overlap || now < usualEnergy * 0.3f))
        {
            // Silence, or a sound that's only just entering the window. Try the next frame.
            frozen = capture = false;
            framesLeft = 1;
        }
    }

    for (size_t ch = 0; ch < 2; ++ch)
    {
        auto& c = channels[ch];
        auto* x = bins[ch];
        std::copy (x, x + stft.bins(), c.raw.begin());
        if (semitones != 0.0f)
            shift (c, x, mapping::semitonesToRatio (semitones));
        std::swap (c.input, c.raw);

        std::copy (x, x + stft.bins(), c.scratch.begin());
        if (frozen)
            freeze (c, x, capture);
        std::swap (c.shifted, c.scratch);

        if (decay > 0.0f)
            smear (c, x, decay);
    }
}

Frame Spectral::process (Frame in, Context&)
{
    return stft.process (in, [this] (auto* l, auto* r) { edit (l, r); });
}

//==============================================================================
// Metal

void Metal::prepare (double newSampleRate, Memory& memory)
{
    sampleRate = newSampleRate;
    history.prepare (memory, sampleRate, 0.3);

    // Mode frequencies, relative to the lowest, of three real objects.
    std::vector<float> plate;
    for (int m = 1; m <= 9; ++m)
        for (int n = 1; n <= 9; ++n)
            plate.push_back (((float) (m * m) + 1.37f * (float) (n * n)) / 2.37f);
    std::sort (plate.begin(), plate.end());

    constexpr std::array<float, numModes> drum { 1.0f, 1.594f, 2.136f, 2.296f, 2.653f, 2.918f, 3.156f, 3.501f,
                                                 3.6f, 3.652f, 4.06f, 4.154f, 4.601f, 4.61f, 4.832f, 5.084f,
                                                 5.131f, 5.412f, 5.54f, 5.553f, 5.977f, 6.02f, 6.153f, 6.209f };
    for (size_t i = 0; i < numModes; ++i)
    {
        stringRatios[i] = (float) (i + 1);
        drumRatios[i] = drum[i];
        plateRatios[i] = plate[i];
    }
}

void Metal::start (uint64_t, int64_t position, const History* past)
{
    history.begin (position, past);
    for (auto& bank : banks)
    {
        bank.re.fill (0.0f);
        bank.im.fill (0.0f);
    }
    fmPhase = 0.0f;
    ticks = 0;
    tuned.fill (-1.0f);
}

void Metal::update (const KnobValues& v, const Switches&)
{
    knobs = v;
    const auto hz = 440.0f * mapping::semitonesToRatio (mapping::metalNote (get (v, Knob::MetalNote)) - 69.0f);
    const auto depth = mapping::metalFmDepth (get (v, Knob::MetalFm));
    fmStep = twoPi * std::min (hz * 1.414f, (float) sampleRate * 0.2f) / (float) sampleRate;
    fmDelay = std::min (4.0f * depth / fmStep, (float) sampleRate * 0.1f);

    // Retuning costs a few hundred trig calls, so do it less often than the rest.
    if (ticks++ % 4 == 0)
        retune();
}

void Metal::retune()
{
    const std::array<float, 3> wanted { mapping::metalNote (get (knobs, Knob::MetalNote)),
                                        get (knobs, Knob::MetalRing), get (knobs, Knob::MetalMaterial) };
    if (wanted == tuned)
        return;
    tuned = wanted;

    const auto hz = 440.0f * mapping::semitonesToRatio (wanted[0] - 69.0f);
    const auto ring = mapping::metalRingSeconds (wanted[1]);
    const auto material = wanted[2];
    const auto damping = mapping::lerp (0.5f, 0.02f, material); // wood loses its highs, metal keeps them

    for (size_t i = 0; i < numModes; ++i)
    {
        const auto ratio = material < 0.5f
            ? mapping::expLerp (stringRatios[i], drumRatios[i], material * 2.0f)
            : mapping::expLerp (drumRatios[i], plateRatios[i], material * 2.0f - 1.0f);
        const auto seconds = ring / (1.0f + damping * (ratio - 1.0f));
        const auto radius = std::exp (-6.9f / (seconds * (float) sampleRate));
        for (size_t ch = 0; ch < 2; ++ch)
        {
            auto& bank = banks[ch];
            const auto f = hz * ratio * (ch == 0 ? 1.0f : 1.0025f);
            const auto audible = f < (float) sampleRate * 0.45f;
            const auto w = twoPi * f / (float) sampleRate;
            bank.rotRe[i] = radius * std::cos (w);
            bank.rotIm[i] = radius * std::sin (w);
            bank.input[i] = audible ? 1.6f * std::sqrt ((1.0f - radius * radius) / (float) (i + 1)) : 0.0f;
        }
    }
}

float Metal::Bank::process (float in)
{
    float sum = 0.0f;
    for (size_t i = 0; i < numModes; ++i)
    {
        const auto r = re[i] * rotRe[i] - im[i] * rotIm[i] + in * input[i];
        const auto j = re[i] * rotIm[i] + im[i] * rotRe[i];
        re[i] = r;
        im[i] = j;
        sum += r;
    }
    return sum;
}

Frame Metal::process (Frame in, Context&)
{
    history.write (in);
    auto x = in;
    if (fmDelay > 0.0f)
    {
        x = history.read ((double) (history.end() - 1) - fmDelay * (1.0 - std::cos (fmPhase)));
        fmPhase += fmStep;
        if (fmPhase > twoPi)
            fmPhase -= twoPi;
    }
    const Frame rung { std::tanh (banks[0].process (x.l)), std::tanh (banks[1].process (x.r)) };
    return mixFrames (in, rung * 0.85f + x * 0.15f, get (knobs, Knob::MetalWet));
}

} // namespace toil
