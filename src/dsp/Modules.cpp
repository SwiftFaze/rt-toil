#include "Modules.h"

#include <algorithm>
#include <cmath>

namespace toil
{

namespace
{
constexpr float pi = 3.14159265358979f;
constexpr double memorySeconds = 10.0;

float onePole (double sampleRate, double seconds) { return 1.0f - std::exp (-1.0f / (float) (sampleRate * seconds)); }
float fromDb (float db) { return std::pow (10.0f, db / 20.0f); }
float smoothstep01 (float t) { return t * t * (3.0f - 2.0f * t); }

// Lets everything under 0.8 through untouched and rounds off the rest below 1.
float softClip (float y)
{
    const auto a = std::abs (y);
    if (a <= 0.8f)
        return y;
    return std::copysign (0.8f + 0.2f * std::tanh ((a - 0.8f) / 0.2f), y);
}
}

//==============================================================================
// VCA

void Vca::prepare (double sampleRate, Memory&)
{
    coeff = onePole (sampleRate, 0.003);
}

void Vca::update (const KnobValues& v, const Switches& s)
{
    target = s[0] ? 0.0f : mapping::vcaGain (get (v, Knob::VcaVolume));
}

Frame Vca::process (Frame in, Context&)
{
    gain += (target - gain) * coeff;
    if (std::abs (target - gain) < 1.0e-6f)
        gain = target;
    return in * gain;
}

//==============================================================================
// Boost

void Boost::prepare (double sampleRate, Memory&)
{
    coeff = onePole (sampleRate, 0.003);
}

void Boost::update (const KnobValues& v, const Switches&)
{
    target = mapping::boostGain (get (v, Knob::BoostGain));
}

Frame Boost::process (Frame in, Context&)
{
    gain += (target - gain) * coeff;
    if (std::abs (target - gain) < 1.0e-6f)
        gain = target;
    return in * gain;
}

//==============================================================================
// Distortion

void Distortion::prepare (double newSampleRate, Memory&)
{
    sampleRate = newSampleRate;
    dcCoeff = std::exp (-2.0f * pi * 10.0f / (float) sampleRate);
    toneCoeff = onePole (sampleRate, 1.0 / (2.0 * pi * 900.0));
    brightCoeff = onePole (sampleRate, 1.0 / (2.0 * pi * 1500.0));
    fastAttack = onePole (sampleRate, 0.001);
    fastRelease = onePole (sampleRate, 0.02);
    slowAttack = onePole (sampleRate, 0.03);
    slowRelease = onePole (sampleRate, 0.2);
}

void Distortion::start (uint64_t, int64_t, const History*)
{
    channels = {};
    fast = slow = 0.0f;
}

void Distortion::update (const KnobValues& v, const Switches&)
{
    mode = mapping::distMode (get (v, Knob::DistMode));
    drive = fromDb (mapping::distDriveDb (get (v, Knob::DistDrive)));
    character = get (v, Knob::DistCharacter);
    feedback = mapping::bipolar (get (v, Knob::DistFeedback)) * 0.95f;
    bias = mapping::bipolar (get (v, Knob::DistBias)) * 0.6f;
    const auto tilt = mapping::bipolar (get (v, Knob::DistTone));
    lowGain = fromDb (-9.0f * tilt);
    highGain = fromDb (9.0f * tilt);
    punch = mapping::bipolar (get (v, Knob::DistPunch));
    wet = get (v, Knob::DistWet);
}

// Everything comes out between about -1 and 1, whatever goes in.
float Distortion::shape (float x, Channel& c) const
{
    using M = mapping::DistMode;
    const auto ch = character;
    switch (mode)
    {
        case M::HardClip: return std::clamp (x * (1.0f + 3.0f * ch), -1.0f, 1.0f);
        case M::Soft:     return std::tanh (x * (1.0f + 3.0f * ch));
        case M::Fold:
        {
            // A triangle fold: past the edge it turns back instead of flattening.
            const auto t = (x * (1.0f + 3.0f * ch) + 1.0f) * 0.25f;
            return 4.0f * std::abs (t - std::floor (t + 0.5f)) - 1.0f;
        }
        case M::Jfet:
        {
            // Asymmetric: one side bends early, the other late.
            const auto k = 1.0f + 3.0f * ch;
            return x >= 0.0f ? 1.0f - std::exp (-x) : -(1.0f - std::exp (x * k)) / std::sqrt (k);
        }
        case M::Bright:
        {
            // The highs pushed harder than the lows, so it brightens as it breaks up.
            c.bright += (x - c.bright) * brightCoeff;
            return std::tanh (x + (1.0f + 5.0f * ch) * (x - c.bright));
        }
        case M::Ease:
        {
            const auto e = std::tanh (x);
            return std::copysign (std::pow (std::abs (e), mapping::expLerp (0.2f, 3.0f, ch)), e);
        }
        case M::Crush:
        {
            const auto levels = std::pow (2.0f, mapping::lerp (12.0f, 1.0f, ch));
            return std::round (std::clamp (x, -1.0f, 1.0f) * levels) / levels;
        }
        case M::Acid:
        {
            const auto t = std::tanh (x * 1.5f);
            return std::clamp (t * (1.0f - 0.45f * ch) + 0.45f * ch * std::sin (5.0f * std::atan (x)), -1.0f, 1.0f);
        }
        case M::Sines: return std::sin (x * (1.0f + 7.0f * ch));
        case M::Stairs:
        {
            const auto steps = mapping::lerp (12.0f, 2.0f, ch);
            return std::round (std::tanh (x) * steps) / steps;
        }
        case M::Ripple:
        {
            // A soft curve with ripples across the middle, more of them as Character rises.
            const auto t = std::tanh (x);
            return std::clamp (t + 0.35f * (1.0f - std::abs (t)) * std::sin (x * mapping::expLerp (2.0f, 40.0f, ch)), -1.0f, 1.0f);
        }
    }
    return x;
}

float Distortion::run (float in, Channel& c, float punchGain)
{
    const auto shaped = shape (in * drive + bias + feedback * c.previous, c);
    c.previous = shaped;

    // DC filter, mostly for Bias and the asymmetric shapes.
    const auto dc = shaped - c.dcIn + dcCoeff * c.dcOut;
    c.dcIn = shaped;
    c.dcOut = dc;

    c.low += (dc - c.low) * toneCoeff;
    const auto toned = c.low * lowGain + (dc - c.low) * highGain;
    return softClip (toned * punchGain * 0.8f);
}

Frame Distortion::process (Frame in, Context&)
{
    // Punch compares a fast and a slow follower: above zero it lifts what's rising.
    const auto level = std::max (std::abs (in.l), std::abs (in.r));
    fast += (level - fast) * (level > fast ? fastAttack : fastRelease);
    slow += (level - slow) * (level > slow ? slowAttack : slowRelease);
    const auto ratio = (fast + 1.0e-5f) / (slow + 1.0e-5f);
    const auto punchGain = std::clamp (std::pow (ratio, punch * 1.5f), 0.25f, 4.0f);

    const Frame out { run (in.l, channels[0], punchGain), run (in.r, channels[1], punchGain) };
    return mixFrames (in, out, wet);
}

//==============================================================================
// Delay

void Delay::prepare (double newSampleRate, Memory& memory)
{
    sampleRate = newSampleRate;
    line.prepare (memory, sampleRate, memorySeconds);
    constexpr std::array<double, numDiffusers> lengths { 0.0047, 0.0073, 0.0111, 0.0173 };
    for (size_t side = 0; side < 2; ++side)
        for (size_t i = 0; i < (size_t) numDiffusers; ++i)
            diffusers[side][i].line.assign ((size_t) (lengths[i] * (side == 0 ? 1.0 : 1.13) * sampleRate) + 1, 0.0f);
    crossfadeStep = 1.0f / (float) (0.03 * sampleRate);
    glide = onePole (sampleRate, 0.06);
}

void Delay::start (uint64_t seed, int64_t position, const History* past)
{
    line.begin (position, past);
    rng = Rng (seed);
    for (auto& tap : heads)
        for (auto& h : tap)
        {
            h = {};
            h.now = -1.0; // not placed yet
            h.jitter = rng.bipolar();
            h.wobbleRate = (0.4 + 2.5 * rng.uniform()) / sampleRate;
            h.wobbleTo = rng.bipolar();
        }
    for (auto& side : diffusers)
        for (auto& d : side)
            std::fill (d.line.begin(), d.line.end(), 0.0f);
    toneState = {};
    lastWet = {};
}

void Delay::resync (uint64_t seed)
{
    rng = Rng (seed);
    for (auto& tap : heads)
        for (auto& h : tap)
        {
            h.wobblePhase = 0.0;
            h.wobbleFrom = 0.0f;
            h.wobbleTo = rng.bipolar();
        }
}

void Delay::update (const KnobValues& v, const Switches& s)
{
    knobs = v;
    switches = s;
}

float Delay::readHead (Head& h, int side, double target)
{
    const auto now = (double) (line.end() - 1);
    const auto at = [&] (double delay)
    {
        const auto f = line.read (now - delay);
        return side == 0 ? f.l : f.r;
    };

    if (h.now < 0.0) // the first read goes straight to the time it's set to
        h.now = target;

    if (switches[2]) // Repitch: the time glides, and the pitch bends with it
    {
        h.now += (target - h.now) * glide;
        h.fade = 1.0f;
        return at (h.now);
    }

    // Otherwise jump to the new time behind a short crossfade.
    if (h.fade >= 1.0f && std::abs (target - h.now) > 1.0)
    {
        h.from = h.now;
        h.now = target;
        h.fade = 0.0f;
    }
    if (h.fade >= 1.0f)
        return at (h.now);
    h.fade = std::min (1.0f, h.fade + crossfadeStep);
    return mapping::lerp (at (h.from), at (h.now), h.fade);
}

float Delay::filter (float x, int side)
{
    // Tone below the middle darkens, above it thins out the lows.
    const auto tilt = mapping::bipolar (get (knobs, Knob::DelayTone));
    if (tilt == 0.0f)
        return x;
    const auto hz = tilt < 0.0f ? mapping::expLerp (18000.0f, 300.0f, -tilt) : mapping::expLerp (20.0f, 3000.0f, tilt);
    const auto coeff = 1.0f - std::exp (-2.0f * pi * hz / (float) sampleRate);
    auto& s = toneState[(size_t) side];
    s[0] += (x - s[0]) * coeff;
    s[1] += (s[0] - s[1]) * coeff;
    return tilt < 0.0f ? s[1] : x - s[1];
}

Frame Delay::process (Frame in, Context& context)
{
    const auto sync = switches[0], pingPong = switches[1];
    const auto seconds = sync && context.beatsPerSample > 0.0
        ? mapping::divisionBeats[(size_t) mapping::delayDivision (get (knobs, Knob::DelayTime))] / (context.beatsPerSample * sampleRate)
        : (double) mapping::delaySeconds (get (knobs, Knob::DelayTime));
    const auto base = seconds * sampleRate;
    const auto taps = mapping::delayTaps (get (knobs, Knob::DelayTaps));
    const auto spread = get (knobs, Knob::DelaySpread);
    const auto wobble = get (knobs, Knob::DelayWobble);
    const auto longest = (double) line.size() - 8.0;

    Frame wet;
    for (int t = 0; t < taps; ++t)
        for (int side = 0; side < 2; ++side)
        {
            auto& h = heads[(size_t) t][(size_t) side];

            // Wobble: each tap and side drifts on its own between random points.
            h.wobblePhase += h.wobbleRate * (0.5 + 2.0 * wobble);
            if (h.wobblePhase >= 1.0)
            {
                h.wobblePhase -= 1.0;
                h.wobbleFrom = h.wobbleTo;
                h.wobbleTo = rng.bipolar();
            }
            const auto drift = mapping::lerp (h.wobbleFrom, h.wobbleTo, smoothstep01 ((float) h.wobblePhase));

            auto target = base * (1.0 + t * spread * 1.5) * (1.0 + 0.04 * spread * h.jitter);
            target += (double) (wobble * drift) * (0.03 * target + 0.002 * sampleRate);
            target = std::clamp (target, 2.0, longest);
            const auto gain = (1.0f - 0.12f * (float) t) / std::sqrt ((float) taps);
            const auto v = readHead (h, side, target) * gain;
            if (pingPong && taps > 1)
                (t % 2 == 0 ? wet.l : wet.r) += v * 1.41f; // the taps take turns
            else
                (side == 0 ? wet.l : wet.r) += v;
        }

    // Diffusion smears each echo into a short wash.
    const auto diffusion = get (knobs, Knob::DelayDiffusion);
    if (diffusion > 0.001f)
    {
        const auto g = 0.65f * diffusion;
        auto l = wet.l, r = wet.r;
        for (size_t i = 0; i < (size_t) numDiffusers; ++i)
        {
            l = diffusers[0][i].process (l, g);
            r = diffusers[1][i].process (r, g);
        }
        const auto amount = std::min (1.0f, diffusion * 1.5f);
        wet = mixFrames (wet, { l, r }, amount);
    }
    wet = { filter (wet.l, 0), filter (wet.r, 1) };

    // What goes back in is held under 1, so any feedback setting stays in bounds.
    const auto feedback = mapping::delayFeedback (get (knobs, Knob::DelayFeedback));
    const Frame back { std::tanh (wet.l * feedback), std::tanh (wet.r * feedback) };
    if (pingPong)
        line.write ({ 0.5f * (in.l + in.r) + back.r, back.l });
    else
        line.write (in + back);
    lastWet = wet;
    return mixFrames (in, wet, get (knobs, Knob::DelayWet));
}

//==============================================================================
// Slow

void Slow::prepare (double newSampleRate, Memory& memory)
{
    sampleRate = newSampleRate;
    history.prepare (memory, sampleRate, memorySeconds);
    declick.prepare (sampleRate, 0.01);
    grainLength = (int) (0.08 * sampleRate);
    window.resize ((size_t) grainLength);
    for (size_t i = 0; i < window.size(); ++i)
        window[i] = 0.5f - 0.5f * std::cos (2.0f * pi * (float) i / (float) grainLength);
}

void Slow::start (uint64_t, int64_t position, const History* past)
{
    history.begin (position, past);
    declick.reset();
    segment = -1;
    grains = {};
    untilGrain = 0;
}

Frame Slow::process (Frame in, Context& context)
{
    history.write (in);
    const auto now = (double) (history.end() - 1);
    const auto beats = mapping::slowLengthBeats[(size_t) mapping::slowLength (get (knobs, Knob::SlowLength))];
    const auto lengthSamples = context.beatsPerSample > 0.0 ? beats / context.beatsPerSample : beats * 0.5 * sampleRate;
    const auto longest = (double) history.size() - grainLength - 16.0;

    // A new stretch begins on each Length of the song, back in step with it.
    const auto here = (int64_t) std::floor (context.beat / beats + 1.0e-9);
    if (here != segment || now - head > longest)
    {
        if (segment >= 0 && now - head > 1.5)
            declick.arm(); // only where it jumps
        segment = here;
        head = now;
        elapsed = 0.0;
        grains = {};
        untilGrain = 0;
    }

    // Ramp eases into the slow speed from full speed, like a tape stopping.
    const auto slowest = mapping::slowSpeed (get (knobs, Knob::SlowSpeed));
    const auto ramp = get (knobs, Knob::SlowRamp);
    const auto progress = elapsed / std::max (1.0, lengthSamples);
    const auto eased = ramp < 0.01f ? 1.0f : (float) std::min (1.0, progress / ramp);
    const auto speed = mapping::lerp (1.0f, slowest, eased);
    head = std::min (now, head + speed);
    elapsed += 1.0;

    Frame out;
    if (! switches[0]) // Tape
    {
        out = history.read (head);
    }
    else
    {
        // Stretch: overlapping grains at normal speed, each starting from the slow head.
        if (--untilGrain <= 0)
        {
            grains[nextGrain] = { head - grainLength, 0, true };
            nextGrain = (nextGrain + 1) % grains.size();
            untilGrain = grainLength / 2;
        }
        for (auto& g : grains)
        {
            if (! g.active)
                continue;
            out = out + history.read (g.start + g.elapsed) * window[(size_t) g.elapsed];
            if (++g.elapsed >= grainLength)
                g.active = false;
        }
    }
    return mixFrames (in, declick.process (out), get (knobs, Knob::SlowWet));
}

} // namespace toil
