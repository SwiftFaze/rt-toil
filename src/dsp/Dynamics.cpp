#include "Dynamics.h"

#include <algorithm>
#include <cmath>

namespace toil
{

namespace
{
float coefficient (double sampleRate, double seconds) { return 1.0f - std::exp (-1.0f / (float) (sampleRate * seconds)); }
float fall (double sampleRate, double seconds) { return std::exp (-1.0f / (float) (sampleRate * seconds)); }
float fromDb (float db) { return std::exp (db * 0.11512925f); }
float power (Frame f) { return 0.5f * (f.l * f.l + f.r * f.r); }
}

//==============================================================================

void Leveller::prepare (double sampleRate)
{
    coeff = coefficient (sampleRate, 0.35);
    gainCoeff = coefficient (sampleRate, 0.05);
    loudestFall = std::exp (-1.0f / (float) (sampleRate * 2.0));
    reset();
}

void Leveller::reset()
{
    wetPower = referencePower = referenceLoudest = 0.0f;
    gain = 1.0f;
}

Frame Leveller::process (Frame wet, Frame reference)
{
    wetPower += (power (wet) - wetPower) * coeff;
    referencePower += (power (reference) - referencePower) * coeff;

    referenceLoudest = std::max (referencePower, referenceLoudest * loudestFall);

    // With next to nothing to measure, hold still rather than boost noise. In a gap or
    // after a hit, hold too, so echoes and slowed-down tails ring on past the input.
    if (wetPower > 1.0e-7f && referencePower > 1.0e-7f && referencePower > 0.1f * referenceLoudest)
    {
        const auto wanted = std::clamp (std::sqrt (referencePower / wetPower), 0.1f, 4.0f);
        gain += (wanted - gain) * gainCoeff;
    }
    return wet * gain;
}

//==============================================================================

void Ott::Crossover::prepare (double sampleRate, float hz)
{
    g = std::tan (3.14159265f * hz / (float) sampleRate);
    h = 1.0f / (1.0f + 1.41421356f * g + g * g);
}

void Ott::Crossover::split (int channel, float in, float& low, float& high)
{
    // Two Butterworth state-variable stages. The second only needs the low half: the
    // high half is what's left of the first stage's all-pass.
    constexpr auto r2 = 1.41421356f;
    auto& s = state[(size_t) channel];

    const auto high1 = (in - (r2 + g) * s[0] - s[1]) * h;
    const auto band1 = g * high1 + s[0];
    s[0] = g * high1 + band1;
    const auto low1 = g * band1 + s[1];
    s[1] = g * band1 + low1;

    const auto high2 = (low1 - (r2 + g) * s[2] - s[3]) * h;
    const auto band2 = g * high2 + s[2];
    s[2] = g * high2 + band2;
    const auto low2 = g * band2 + s[3];
    s[3] = g * band2 + low2;

    low = low2;
    high = low1 - r2 * band1 + high1 - low2;
}

float Ott::Band::gainFor (Frame in, float amount)
{
    const auto db = 4.3429448f * std::log (std::max (in.l * in.l, in.r * in.r) + 1.0e-10f);
    level += (db - level) * (db > level ? attack : release);

    auto change = makeup;
    if (level > above)
        change += (above - level) * 0.985f; // close to a hard ceiling
    else if (level < below)
        change += std::min (lift, (below - level) * 0.76f);

    // Let real silence be silent.
    change *= std::clamp ((level + 84.0f) / 16.0f, 0.0f, 1.0f);
    return fromDb (change * amount);
}

void Ott::prepare (double sampleRate)
{
    lowSplit.prepare (sampleRate, 88.3f);
    highSplit.prepare (sampleRate, 2500.0f);
    highPhase.prepare (sampleRate, 88.3f);
    blendCoeff = coefficient (sampleRate, 0.01);
    for (auto& b : bands)
    {
        b.attack = coefficient (sampleRate, b.attackMs * 0.001);
        b.release = coefficient (sampleRate, b.releaseMs * 0.001);
    }
    reset();
}

void Ott::reset()
{
    for (auto* c : { &lowSplit, &highSplit, &highPhase })
        c->state = {};
    for (auto& b : bands)
        b.level = -100.0f;
    blend = 0.0f;
}

Frame Ott::process (Frame in, float amount)
{
    // At zero the filters drop out entirely. Even a flat crossover turns the phase.
    blend += ((amount > 0.001f ? 1.0f : 0.0f) - blend) * blendCoeff;
    if (blend < 1.0e-4f)
        return in;

    const std::array<float, 2> x { in.l, in.r };
    std::array<std::array<float, 2>, 3> split {};
    for (int ch = 0; ch < 2; ++ch)
    {
        const auto c = (size_t) ch;
        float rest, high, a, b;
        highSplit.split (ch, x[c], rest, high);
        lowSplit.split (ch, rest, split[0][c], split[1][c]);
        highPhase.split (ch, high, a, b); // keeps the top in phase with the split below it
        split[2][c] = a + b;
    }

    Frame out;
    for (size_t b = 0; b < 3; ++b)
    {
        const Frame band { split[b][0], split[b][1] };
        out = out + band * bands[b].gainFor (band, amount);
    }
    return mixFrames (in, out * fromDb (11.5f * amount), blend); // makes up for what the downward half takes off
}

//==============================================================================

void Limiter::prepare (double sampleRate)
{
    release = fall (sampleRate, 0.08);
    reset();
}

Frame Limiter::process (Frame in)
{
    envelope = std::max ({ std::abs (in.l), std::abs (in.r), envelope * release });
    return envelope > ceiling ? in * (ceiling / envelope) : in;
}

//==============================================================================

void HitDetector::prepare (double sampleRate)
{
    fastFall = fall (sampleRate, 0.012);
    slowRise = coefficient (sampleRate, 0.03);
    slowFall = coefficient (sampleRate, 0.15);
    levelFall = fall (sampleRate, 0.022);
    reset();
}

float HitDetector::process (Frame in)
{
    const auto now = std::max (std::abs (in.l), std::abs (in.r));
    fast = std::max (now, fast * fastFall);
    if (fast > slow * 2.0f && fast > 0.01f)
        level = 1.0f;
    else
        level *= levelFall;
    slow += (fast - slow) * (fast > slow ? slowRise : slowFall);
    return level;
}

} // namespace toil
