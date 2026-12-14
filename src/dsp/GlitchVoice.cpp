#include "GlitchVoice.h"

#include "FxMapping.h"

#include <algorithm>
#include <cmath>

namespace skitter
{

namespace
{
constexpr float pi = 3.14159265358979323846f;
constexpr double twoPi = 6.28318530717958647692;
constexpr double lowestCombHz = 30.0;

constexpr std::array<int, 6> grainIntervals { -12, -5, 7, 12, 19, 24 };

double semitones (double s) { return std::pow (2.0, s / 12.0); }
}

void GlitchVoice::prepare (double newSampleRate)
{
    sampleRate = newSampleRate;
    spectral.prepare (sampleRate);

    const auto combSize = (size_t) (sampleRate / lowestCombHz) + 8;
    combL.assign (combSize, 0.0f);
    combR.assign (combSize, 0.0f);
    stop();
}

void GlitchVoice::start (Fx newFx, float newX, float newY, double stepSamples, double declickSamples,
                         const CaptureBuffer& buffer, int64_t newStart, uint64_t seed)
{
    fx = newFx;
    x = std::clamp (newX, 0.0f, 1.0f);
    y = std::clamp (newY, 0.0f, 1.0f);
    stepLen = std::max (32.0, stepSamples);
    declick = declickSamples;
    startPos = newStart;
    t = 0;
    sliceIndex = -1;
    rng = Rng (seed);

    switch (fx)
    {
        case Fx::Stutter:  startStutter(); break;
        case Fx::Tape:     startTape(); break;
        case Fx::Grains:   startGrains (buffer); break;
        case Fx::Freeze:   spectral.start (buffer, startPos, stepLen, x, y, rng.next()); break;
        case Fx::Crush:    startCrush(); break;
        case Fx::BufferFm: startBufferFm(); break;
        case Fx::Resonate: startResonate(); break;
        case Fx::Databend: startDatabend(); break;
        case Fx::Gate:     gateLevel = 1.0f; break;
        case Fx::None:
        case Fx::Hold:
        case Fx::Reverse:
        case Fx::Shuffle:  break;
    }
}

Frame GlitchVoice::process (Frame in, const CaptureBuffer& buffer)
{
    Frame out = in;
    switch (fx)
    {
        case Fx::None:
        case Fx::Hold:     break;
        case Fx::Stutter:  out = stutter (in, buffer); break;
        case Fx::Reverse:  out = reverse (buffer); break;
        case Fx::Tape:     out = tape (buffer); break;
        case Fx::Shuffle:  out = shuffle (buffer); break;
        case Fx::Grains:   out = grains (buffer); break;
        case Fx::Freeze:   out = freeze(); break;
        case Fx::Crush:    out = crush (in); break;
        case Fx::BufferFm: out = bufferFm (buffer); break;
        case Fx::Resonate: out = resonate (in); break;
        case Fx::Databend: out = databend (in, buffer); break;
        case Fx::Gate:     out = gate (in); break;
    }
    ++t;
    return out;
}

// Fades the ends of a slice so joins don't click. With Smooth at zero this is always
// 1 and the clicks come through untouched.
float GlitchVoice::edgeFade (double pos, double length) const
{
    const auto fade = std::min (declick, length * 0.25);
    if (fade < 1.0)
        return 1.0f;
    return (float) std::clamp (std::min (pos, length - pos) / fade, 0.0, 1.0);
}

//== Stutter: loop the start of the step. Pitch ramps are varispeed, so rising pitch
//== also packs the repeats closer together.

void GlitchVoice::startStutter()
{
    sliceLen = std::max (24.0, stepLen / mapping::stutterSlices (x));
    headPos = 0.0;
    headRate = 1.0;
    sliceIndex = 0;
}

Frame GlitchVoice::stutter (Frame in, const CaptureBuffer& buffer)
{
    Frame out = in; // the first pass is the live audio being recorded
    if (sliceIndex > 0)
        buffer.read ((double) startPos + headPos, out.l, out.r);

    const auto fadeIn = sliceIndex > 0 ? headPos : sliceLen;
    const auto g = edgeFade (std::min (fadeIn, sliceLen - headPos), sliceLen);
    out.l *= g;
    out.r *= g;

    headPos += headRate;
    if (headPos >= sliceLen)
    {
        headPos = std::fmod (headPos, sliceLen);
        ++sliceIndex;
        const auto progress = std::min (1.0, (double) t / stepLen);
        headRate = semitones (mapping::stutterRamp (y) * progress);
    }
    return out;
}

Frame GlitchVoice::reverse (const CaptureBuffer& buffer)
{
    const auto chunkLen = stepLen / mapping::reverseChunks (y);
    const auto chunk = std::floor ((double) t / chunkLen);
    const auto phase = (double) t - chunk * chunkLen;
    const auto origin = (double) startPos + std::floor (chunk * chunkLen) - 1.0;

    Frame out;
    buffer.read (origin - std::floor (phase) * mapping::reverseSpeed (x), out.l, out.r);
    const auto g = edgeFade (phase, chunkLen);
    return { out.l * g, out.r * g };
}

//== Tape: the lower half of Y slows to a stop, the upper half spins up from standstill.

void GlitchVoice::startTape()
{
    sliceLen = stepLen * mapping::tapeTime (x);
    headPos = (double) startPos;
    curve = mapping::tapeCurve (y);
}

Frame GlitchVoice::tape (const CaptureBuffer& buffer)
{
    const auto u = std::min (1.0, (double) t / sliceLen);
    const auto rate = std::pow (mapping::tapeStops (y) ? 1.0 - u : u, (double) curve);

    Frame out;
    buffer.read (headPos, out.l, out.r);
    headPos += rate;

    // A stopped head would sit on a constant value, which is DC, so fade it out.
    const auto g = (float) std::min (1.0, rate * 12.0);
    return { out.l * g, out.r * g };
}

Frame GlitchVoice::shuffle (const CaptureBuffer& buffer)
{
    const auto slices = mapping::shuffleSlices (y);
    const auto len = stepLen / slices;
    const auto index = (int64_t) ((double) t / len);
    const auto phase = (double) t - (double) index * len;

    if (index != sliceIndex)
    {
        sliceIndex = index;
        const auto stepsBack = mapping::shuffleReach (x);
        const auto maxBack = (double) buffer.size() / len - 2.0;
        const auto jump = std::min ((double) rng.range (1, stepsBack * slices), std::max (1.0, maxBack));
        sliceStart = (double) startPos + std::round ((double) index * len) - std::round (jump * len);

        // Chopping finer also makes the slices stranger.
        headRate = 1.0;
        if (rng.uniform() < y * 0.5f)
        {
            constexpr std::array<double, 4> rates { 0.5, 2.0, -1.0, 1.5 };
            headRate = rates[(size_t) rng.range (0, 3)];
        }
    }

    const auto offset = std::floor (phase) * headRate;
    Frame out;
    buffer.read (sliceStart + (headRate < 0.0 ? len + offset : offset), out.l, out.r);
    const auto g = edgeFade (phase, len);
    return { out.l * g, out.r * g };
}

//== Grains

void GlitchVoice::startGrains (const CaptureBuffer& buffer)
{
    grainLen = sampleRate * mapping::grainSeconds (x);
    grainClock = grainLen / 4.0;
    spread = std::min ((double) y * stepLen * 4.0, (double) buffer.size() * 0.5);
    for (auto& grain : grainPool)
        grain.active = false;
    for (int i = 0; i < 4; ++i)
        launchGrain ((float) i * 0.25f);
}

void GlitchVoice::launchGrain (float initialPhase)
{
    const auto slot = std::find_if (grainPool.begin(), grainPool.end(),
                                    [] (const Grain& g) { return ! g.active; });
    if (slot == grainPool.end())
        return;

    auto& g = *slot;
    g.active = true;
    g.rate = rng.uniform() < y * 0.8f ? semitones (grainIntervals[(size_t) rng.range (0, 5)]) : 1.0;
    g.phase = initialPhase;
    g.phaseInc = (float) (1.0 / grainLen);

    // Start far enough back that a sped-up grain can't overtake the write head.
    const auto headroom = std::max (0.0, g.rate - 1.0) * grainLen + 2.0;
    g.pos = (double) (startPos + t) - headroom - rng.uniform() * spread;

    const auto pan = rng.bipolar() * y;
    g.gainL = 0.7f * std::sqrt (1.0f - pan);
    g.gainR = 0.7f * std::sqrt (1.0f + pan);
}

Frame GlitchVoice::grains (const CaptureBuffer& buffer)
{
    if (--grainClock <= 0.0)
    {
        launchGrain (0.0f);
        grainClock += grainLen * (0.25 + 0.15 * y * rng.bipolar());
    }

    Frame out;
    for (auto& g : grainPool)
    {
        if (! g.active)
            continue;

        float l, r;
        buffer.read (g.pos, l, r);
        const auto w = 0.5f - 0.5f * std::cos (2.0f * pi * g.phase);
        out.l += l * w * g.gainL;
        out.r += r * w * g.gainR;
        g.pos += g.rate;
        g.phase += g.phaseInc;
        g.active = g.phase < 1.0f;
    }
    return out;
}

Frame GlitchVoice::freeze()
{
    Frame out;
    spectral.process (out.l, out.r);
    return out;
}

//== Crush

void GlitchVoice::startCrush()
{
    holdLen = mapping::crushHold (x);
    holdClock = 0.0;
    levels = std::pow (2.0f, mapping::crushBits (y) - 1.0f);
}

Frame GlitchVoice::crush (Frame in)
{
    holdClock -= 1.0;
    if (holdClock <= 0.0)
    {
        holdClock += holdLen;
        held.l = std::round (in.l * levels) / levels;
        held.r = std::round (in.r * levels) / levels;
    }
    return held;
}

//== Buffer FM: wobble the read head at audio rate. Depth is set as a speed deviation
//== so it feels the same across the frequency range.

void GlitchVoice::startBufferFm()
{
    fmInc = twoPi * mapping::fmHz (x) / sampleRate;
    fmDepth = std::min (mapping::fmDeviation (y) / fmInc, sampleRate * 0.1);
    fmPhase = 0.0;
}

Frame GlitchVoice::bufferFm (const CaptureBuffer& buffer)
{
    // 1 - cos starts at zero delay, so the effect leaves the dry signal smoothly.
    const auto delay = fmDepth * (1.0 - std::cos (fmPhase));
    fmPhase += fmInc;
    if (fmPhase > twoPi)
        fmPhase -= twoPi;

    Frame out;
    buffer.read ((double) (startPos + t) - delay, out.l, out.r);
    return out;
}

//== Resonate: tuned comb filter

void GlitchVoice::startResonate()
{
    std::fill (combL.begin(), combL.end(), 0.0f);
    std::fill (combR.begin(), combR.end(), 0.0f);
    combWrite = 0;
    combDamp = {};

    const auto freq = 440.0 * semitones (mapping::resonateNote (x) - 69);
    combDelayL = sampleRate / freq;
    combDelayR = sampleRate / (freq * 1.003);
    combFeedback = mapping::resonateFeedback (y);
    combInput = std::sqrt (1.0f - combFeedback * combFeedback) * 1.5f;
}

Frame GlitchVoice::resonate (Frame in)
{
    const auto tap = [this] (const std::vector<float>& line, double delay)
    {
        auto pos = (double) combWrite - delay;
        if (pos < 0.0)
            pos += (double) line.size();
        const auto i = (size_t) pos;
        const auto f = (float) (pos - (double) i);
        return mapping::lerp (line[i % line.size()], line[(i + 1) % line.size()], f);
    };

    combDamp.l += 0.75f * (tap (combL, combDelayL) - combDamp.l);
    combDamp.r += 0.75f * (tap (combR, combDelayR) - combDamp.r);
    const auto l = in.l * combInput + combDamp.l * combFeedback;
    const auto r = in.r * combInput + combDamp.r * combFeedback;
    combL[combWrite] = l;
    combR[combWrite] = r;
    combWrite = (combWrite + 1) % combL.size();
    return { std::tanh (l), std::tanh (r) };
}

//== Databend: treat the audio as 16-bit data and damage it, one block at a time

void GlitchVoice::startDatabend()
{
    blockLen = std::max (32, (int) (sampleRate * mapping::databendSeconds (y)));
    bendOp = BendOp::None;
    envelope = 0.0f;
    dcIn = dcOut = {};
}

float GlitchVoice::bend (float sample) const
{
    // Damage the waveform relative to its own level, then scale back. Otherwise a
    // flipped top bit would turn near-silence into full-scale noise.
    if (envelope < 1.0e-5f)
        return 0.0f;

    const auto value = (int16_t) std::lround (std::clamp (sample / envelope, -1.0f, 1.0f) * 32767.0f);
    auto bits = (uint16_t) value;
    switch (bendOp)
    {
        case BendOp::Xor:       bits = (uint16_t) (bits ^ (1u << (8 + bendAmount % 7))); break;
        case BendOp::ShiftLeft: bits = (uint16_t) (bits << (1 + bendAmount % 3)); break;
        case BendOp::ByteSwap:  bits = (uint16_t) ((bits << 8) | (bits >> 8)); break;
        case BendOp::Rotate:    bits = (uint16_t) ((bits << (2 + bendAmount % 5)) | (bits >> (14 - bendAmount % 5))); break;
        case BendOp::None:
        case BendOp::Skip:
        case BendOp::Drop:      return sample;
    }
    return (float) (int16_t) bits / 32767.0f * envelope * 0.7f;
}

Frame GlitchVoice::databend (Frame in, const CaptureBuffer& buffer)
{
    const auto inBlock = (int) (t % blockLen);
    if (inBlock == 0)
    {
        bendOp = rng.uniform() < mapping::databendOdds (x) ? (BendOp) rng.range (1, 6) : BendOp::None;
        bendAmount = rng.range (0, 1 << 10);
    }

    envelope = std::max ({ std::abs (in.l), std::abs (in.r), envelope * 0.9995f });

    Frame out = in;
    if (bendOp == BendOp::Skip)
    {
        // Like a scratched CD: replay a sliver from just before the block.
        const auto sliver = std::max (16, blockLen / (2 + bendAmount % 7));
        buffer.read ((double) (startPos + t - inBlock - sliver + inBlock % sliver), out.l, out.r);
    }
    else if (bendOp == BendOp::Drop)
    {
        out = {};
    }
    else if (bendOp != BendOp::None)
    {
        out = { bend (in.l), bend (in.r) };
    }

    dcOut.l = out.l - dcIn.l + 0.998f * dcOut.l;
    dcOut.r = out.r - dcIn.r + 0.998f * dcOut.r;
    dcIn = out;
    return dcOut;
}

Frame GlitchVoice::gate (Frame in)
{
    const auto len = stepLen / mapping::gatePulses (y);
    const auto phase = std::fmod ((double) t, len) / len;
    const auto target = phase < (double) x ? 1.0f : 0.0f;
    gateLevel += (target - gateLevel) / (float) std::max (1.0, declick * 0.5);
    return { in.l * gateLevel, in.r * gateLevel };
}

} // namespace skitter
