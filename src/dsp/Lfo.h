#pragma once

// The LFO shapes. Each value depends only on where the LFO is in its cycles, never on
// what came before, so a bounce always moves the same way, and the screen can draw the
// exact shape the engine plays.

#include "Mapping.h"
#include "Patch.h"
#include "Rng.h"

#include <cmath>

namespace toil
{

// -1..1, the same for a given seed and step.
inline float stepValue (uint64_t seed, int64_t step)
{
    return (float) ((double) (hashOf (seed, (uint64_t) step, 41) >> 11) * (2.0 / 9007199254740992.0) - 1.0);
}

inline float smoothstep (float t) { return t * t * (3.0f - 2.0f * t); }

// cycles: how many cycles have gone by, phase included. Returns -1..1.
inline float lfoShape (LfoShape shape, double cycles, float smooth, uint64_t seed)
{
    const auto whole = std::floor (cycles);
    const auto t = (float) (cycles - whole);
    const auto step = (int64_t) whole;
    const auto edge = std::clamp (smooth, 0.0f, 1.0f) * 0.5f; // how long a soft edge takes, in cycles

    switch (shape)
    {
        case LfoShape::Sine:     return std::sin (6.28318530718f * t);
        case LfoShape::Triangle: return 1.0f - 4.0f * std::abs (t - 0.5f);
        case LfoShape::SawUp:
        case LfoShape::SawDown:
        {
            const auto rise = 1.0f - edge;
            // t can round up to a whole 1, and a hard edge has no length to divide by.
            auto v = t < rise || edge <= 0.0f ? -1.0f + 2.0f * t / rise : 1.0f - 2.0f * smoothstep ((t - rise) / edge);
            return shape == LfoShape::SawUp ? v : -v;
        }
        case LfoShape::Square:
            if (t < 0.5f)
                return t < edge ? -1.0f + 2.0f * smoothstep (t / edge) : 1.0f;
            return t - 0.5f < edge ? 1.0f - 2.0f * smoothstep ((t - 0.5f) / edge) : -1.0f;
        case LfoShape::SampleHold:
        {
            const auto now = stepValue (seed, step);
            if (t >= edge)
                return now;
            return mapping::lerp (stepValue (seed, step - 1), now, smoothstep (t / edge));
        }
        case LfoShape::SmoothRandom:
            return mapping::lerp (stepValue (seed, step - 1), stepValue (seed, step), smoothstep (t));
    }
    return 0.0f;
}

// Synced LFOs count beats of the song, free ones count seconds.
inline double lfoCycles (const Lfo& lfo, double beat, double seconds)
{
    const auto run = lfo.sync ? beat / mapping::divisionBeats[(size_t) mapping::lfoDivision (lfo.rate)]
                              : seconds * (double) mapping::lfoHz (lfo.rate);
    return run + (double) lfo.phase;
}

// Random shapes take their steps from the sound's number, so each sound has its own.
// index is the source's place in the patch.
inline uint64_t lfoSeed (int number, int index) { return hashOf ((uint64_t) number, 0x1f0, (uint64_t) index); }

inline float lfoValue (const Lfo& lfo, int index, int number, double beat, double seconds)
{
    if (! lfo.on)
        return 0.0f;
    return lfoShape (lfo.shape, lfoCycles (lfo, beat, seconds), lfo.smooth, lfoSeed (number, index));
}

} // namespace toil
