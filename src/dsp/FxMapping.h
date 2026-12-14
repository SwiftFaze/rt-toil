#pragma once

// What each effect's 0..1 X and Y mean. The DSP and the editor's readout both use
// these, so the number on screen is always the one you hear.

#include <algorithm>
#include <array>
#include <cmath>

namespace skitter::mapping
{

template <size_t N>
int pick (const std::array<int, N>& table, float amount)
{
    return table[(size_t) std::lround (std::clamp (amount, 0.0f, 1.0f) * (float) (N - 1))];
}

inline float lerp (float a, float b, float f) { return a + (b - a) * f; }

inline int stutterSlices (float x)
{
    return pick (std::array<int, 12> { 2, 3, 4, 6, 8, 12, 16, 24, 32, 48, 64, 96 }, x);
}

// Semitones reached by the end of the step, with a dead zone around the centre.
inline double stutterRamp (float y)
{
    const auto bipolar = (double) (y - 0.5f) * 2.0;
    return std::abs (bipolar) < 0.04 ? 0.0 : bipolar * 24.0;
}

inline double reverseSpeed (float x)
{
    return std::abs (x - 0.5f) < 0.02f ? 1.0 : std::pow (2.0, (double) x * 2.0 - 1.0);
}

inline int reverseChunks (float y) { return pick (std::array<int, 6> { 1, 2, 3, 4, 6, 8 }, y); }

inline float tapeTime (float x)      { return lerp (0.15f, 1.0f, x); } // fraction of the step
inline bool tapeStops (float y)      { return y < 0.5f; }
inline float tapeCurve (float y)     { return lerp (0.5f, 3.0f, std::abs (y - 0.5f) * 2.0f); }

inline int shuffleReach (float x)    { return 1 + (int) std::lround (x * 15.0f); } // steps
inline int shuffleSlices (float y)   { return pick (std::array<int, 8> { 1, 2, 3, 4, 6, 8, 12, 16 }, y); }

inline double grainSeconds (float x) { return 0.15 * std::pow (0.04, (double) x); }

inline float freezeRatio (float x)   { return std::pow (2.0f, (x - 0.5f) * 4.0f); }
inline float freezeKeep (float y)    { return std::pow (0.004f, y); } // fraction of partials

inline double crushHold (float x)    { return std::pow (64.0, (double) x); } // samples
inline float crushBits (float y)     { return lerp (16.0f, 1.6f, y); }

inline double fmHz (float x)         { return 10.0 * std::pow (400.0, (double) x); }
inline double fmDeviation (float y)  { return 4.0 * (double) (y * y); } // playback speed, +/-

inline int resonateNote (float x)    { return 26 + (int) std::lround (x * 60.0f); } // MIDI
inline float resonateFeedback (float y) { return lerp (0.75f, 0.995f, std::sqrt (y)); }

inline float databendOdds (float x)      { return 0.25f + 0.75f * x; }
inline double databendSeconds (float y)  { return 0.09 * std::pow (0.012, (double) y); }

inline int gatePulses (float y) { return pick (std::array<int, 8> { 1, 2, 3, 4, 6, 8, 12, 16 }, y); }

} // namespace skitter::mapping
