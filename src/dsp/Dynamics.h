#pragma once

#include "Patch.h"

#include <array>

namespace toil
{

// Keeps a mangled sound about as loud as what went in, so one roll doesn't whisper and
// the next one shout. Slow enough to leave cuts and silences alone.
class Leveller
{
public:
    void prepare (double sampleRate);
    void reset();
    Frame process (Frame wet, Frame reference);

private:
    float coeff = 0.001f, gainCoeff = 0.001f, loudestFall = 0.999f;
    float wetPower = 0.0f, referencePower = 0.0f, referenceLoudest = 0.0f, gain = 1.0f;
};

// Three-band upward and downward compression in the style of OTT.
class Ott
{
public:
    void prepare (double sampleRate);
    void reset();
    Frame process (Frame in, float amount);

private:
    // Fourth-order Linkwitz-Riley split. The two halves add back up flat.
    struct Crossover
    {
        float g = 0.0f, h = 0.0f;
        std::array<std::array<float, 4>, 2> state {};

        void prepare (double sampleRate, float hz);
        void split (int channel, float in, float& low, float& high);
    };

    struct Band
    {
        float above, below, makeup, lift; // dB
        float attackMs, releaseMs;
        float attack = 0.0f, release = 0.0f, level = -100.0f;

        float gainFor (Frame in, float amount);
    };

    std::array<Band, 3> bands {{
        { -33.8f, -40.8f, 3.0f,  8.0f,  47.8f, 282.0f }, // lows: lifted far less than the rest
        { -30.2f, -41.8f, 5.7f,  24.0f, 22.4f, 282.0f },
        { -35.5f, -40.8f, 10.3f, 24.0f, 13.5f, 132.0f },
    }};
    Crossover lowSplit, highSplit, highPhase;
    float blend = 0.0f, blendCoeff = 0.001f;
};

// Catches whatever is still too loud. Instant attack, so nothing gets past it.
class Limiter
{
public:
    static constexpr float ceiling = 0.94f;

    void prepare (double sampleRate);
    void reset() { envelope = 0.0f; }
    Frame process (Frame in);

private:
    float release = 0.0f, envelope = 0.0f;
};

// Spots attacks in a signal. Returns 1 on a hit, falling to 0 as it passes.
class HitDetector
{
public:
    void prepare (double sampleRate);
    void reset() { fast = slow = level = 0.0f; }
    float process (Frame in);

private:
    float fastFall = 0.0f, slowRise = 0.0f, slowFall = 0.0f, levelFall = 0.0f;
    float fast = 0.0f, slow = 0.0f, level = 0.0f;
};

} // namespace toil
