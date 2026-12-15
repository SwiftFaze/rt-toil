#pragma once

// What each knob's 0..1 means. The engine and the display both use these, so the
// number on screen is always the one you hear.

#include <algorithm>
#include <array>
#include <cmath>

namespace toil::mapping
{

inline float lerp (float a, float b, float t) { return a + (b - a) * t; }
inline float expLerp (float a, float b, float t) { return a * std::pow (b / a, t); }
inline float semitonesToRatio (float st) { return std::pow (2.0f, st / 12.0f); }

// Pitches only land on 0, 3, 5, 7 and 12 semitones, and the same above the octave,
// up to two octaves either way.
inline float snapSemitones (float st)
{
    constexpr std::array<float, 9> steps { 0.0f, 3.0f, 5.0f, 7.0f, 12.0f, 15.0f, 17.0f, 19.0f, 24.0f };
    const auto size = std::min (24.0f, std::abs (st));
    auto best = 0.0f;
    for (const auto step : steps)
        if (std::abs (step - size) < std::abs (best - size))
            best = step;
    return st < 0.0f ? -best : best;
}

// Distance from the centre of a bipolar knob, -1..1, with a small dead zone.
inline float bipolar (float v)
{
    const auto b = v * 2.0f - 1.0f;
    return std::abs (b) < 0.03f ? 0.0f : b;
}

//== Cuts
inline float cutSeconds (float length) { return expLerp (0.012f, 0.7f, length); } // typical time between edits
inline float cutJumpSeconds (float jump) { return 0.05f + 9.0f * jump * jump; } // furthest reach into the past
inline float cutPitchRange (float pitch) { return pitch < 0.03f ? 0.0f : snapSemitones (pitch * 24.0f); }

//== Databend
enum class BendType { Bits, Codec, Skips, Tearing };
inline float bendBlockSeconds (float block) { return expLerp (0.002f, 0.3f, block); }
inline BendType bendType (float type) { return (BendType) std::min (3, (int) (type * 4.0f)); }
inline float crushHold (float crush) { return expLerp (1.0f, 48.0f, crush); } // samples at 48 kHz
inline float crushBits (float crush) { return lerp (16.0f, 3.0f, crush); }

//== Grains
inline float grainSeconds (float size) { return expLerp (0.004f, 0.28f, size); }
inline float grainOverlap (float density) { return expLerp (0.4f, 14.0f, density); }
inline float grainSpraySeconds (float spray) { return 5.0f * spray * spray; }
inline float grainSemitones (float pitch) { return snapSemitones (bipolar (pitch) * 24.0f); }
inline float grainHeadSpeed (float stretch) { return stretch < 0.02f ? 1.0f : lerp (0.9f, 0.02f, std::sqrt (stretch)); }

//== Spectral
inline float spectralSmear (float smear) { return smear < 0.02f ? 0.0f : 0.55f + 0.44f * std::sqrt (smear); }
inline float spectralSemitones (float shift) { return snapSemitones (bipolar (shift) * 24.0f); }

//== Metal
inline float metalNote (float note) { return 24.0f + std::round (note * 60.0f); } // MIDI
inline float metalRingSeconds (float ring) { return expLerp (0.03f, 5.0f, ring); }
inline float metalFmDepth (float fm) { return fm < 0.02f ? 0.0f : fm * fm; }

//== VCA
inline float vcaGain (float volume) { return volume < 0.005f ? 0.0f : (volume / 0.8f) * (volume / 0.8f); } // 0.8 is unity

//== Distortion
enum class DistMode { HardClip, Soft, Fold, Jfet, Bright, Ease, Crush, Acid, Sines, Stairs, Ripple };
inline constexpr int numDistModes = 11;
inline constexpr std::array<const char*, numDistModes> distModeNames {
    "Hard clip", "Soft", "Fold", "JFET", "Bright", "Ease", "Crush", "Acid", "Sines", "Stairs", "Ripple" };
inline DistMode distMode (float mode) { return (DistMode) std::clamp ((int) (mode * (float) numDistModes), 0, numDistModes - 1); }
inline float distDriveDb (float drive) { return lerp (0.0f, 36.0f, drive); }

//== Delay
inline float delaySeconds (float time) { return expLerp (0.001f, 2.0f, time); }
inline constexpr int numDelayDivisions = 10;
inline int delayTaps (float taps) { return 1 + std::clamp ((int) (taps * 5.0f), 0, 4); }
inline float delayFeedback (float feedback) { return feedback; }

//== Slow
inline float slowSpeed (float speed) { return expLerp (1.0f, 0.25f, speed); }
inline constexpr std::array<double, 5> slowLengthBeats { 1.0, 2.0, 4.0, 8.0, 16.0 };
inline constexpr std::array<const char*, 5> slowLengthNames { "1 beat", "2 beats", "1 bar", "2 bars", "4 bars" };
inline int slowLength (float length) { return std::clamp ((int) (length * 5.0f), 0, 4); }

//== Feedback
inline float feedbackSeconds (float time) { return expLerp (0.002f, 2.0f, time); }
inline float feedbackGain (float amount) { return 0.97f * amount; } // always dies away in the end, so bounces agree
inline float feedbackDriveDb (float drive) { return lerp (0.0f, 24.0f, drive); }

//== Roll
inline int rollRepeats (float repeats) { return 2 + (int) std::round (repeats * 14.0f); }
inline float rollCurve (float curve) { return std::pow (2.0f, -bipolar (curve) * 1.6f); } // exponent on time: below 1 speeds up
inline float rollSemitones (float pitch) { return std::round (bipolar (pitch) * 12.0f); } // per repeat, up to an octave
inline constexpr std::array<double, 4> rollBeats { 0.5, 1.0, 2.0, 4.0 };

//== Laser
inline int laserStages (float zap) { return (int) std::round (zap * 64.0f); }
inline float laserHz (float pitch) { return expLerp (60.0f, 9000.0f, pitch); }
inline float laserSweepOctaves (float sweep) { return sweep * 6.0f; }
inline float laserSeconds (float time) { return expLerp (0.01f, 1.5f, time); }

//== Mouth
inline constexpr std::array<const char*, 5> vowelNames { "A", "E", "I", "O", "U" };
inline constexpr std::array<double, 5> talkBeats { 0.0, 1.0, 0.5, 0.25, 0.125 }; // 0 holds the vowel
inline int mouthTalk (float talk) { return std::clamp ((int) (talk * 5.0f), 0, 4); }
inline constexpr std::array<const char*, 5> talkNames { "Still", "1/4", "1/8", "1/16", "1/32" };
inline float mouthShift (float size) { return std::pow (2.0f, bipolar (size) * 0.8f); }
inline float mouthQ (float resonance) { return expLerp (2.0f, 30.0f, resonance); }

//== Sieve
inline int sievePartials (float keep) { return 1 + (int) std::round (keep * keep * 79.0f); }
inline float sieveHoldSeconds (float hold) { return hold < 0.02f ? 0.0f : expLerp (0.02f, 2.0f, hold); }

//== Dive
inline float diveSemitones (float depth) { return bipolar (depth) * 36.0f; }
inline float diveSeconds (float time) { return expLerp (0.02f, 2.0f, time); }
inline float diveCurve (float curve) { return expLerp (0.25f, 4.0f, curve); }

//== Split
inline constexpr std::array<double, 6> splitBeats { 1.0, 0.5, 0.25, 0.125, 1.0 / 12.0, 0.0625 };
inline constexpr std::array<const char*, 6> splitNames { "1/4", "1/8", "1/16", "1/32", "1/16T", "1/64" };
inline int splitRate (float rate) { return std::clamp ((int) (rate * 6.0f), 0, 5); }
inline float splitHaasSeconds (float haas) { return 0.02f * haas; }

//== Code
inline int codeSteps (float steps) { return 2 + (int) std::round (steps * 30.0f); }
inline int codeHits (float hits, int steps) { return std::clamp ((int) std::round (hits * (float) steps), 1, steps); }
inline int codeRotate (float rotate, int steps) { return std::clamp ((int) (rotate * (float) steps), 0, steps - 1); }
inline constexpr std::array<double, 5> codeBeats { 0.5, 0.25, 1.0 / 6.0, 0.125, 0.0625 };
inline constexpr std::array<const char*, 5> codeNames { "1/8", "1/16", "1/16T", "1/32", "1/64" };
inline int codeSize (float size) { return std::clamp ((int) (size * 5.0f), 0, 4); }

//== Rewind
inline float rewindBeats (float length) { return expLerp (0.25f, 4.0f, length); }
inline float rewindSpin (float spin) { return expLerp (1.0f, 6.0f, spin); }

//== Spiral
inline float spiralHz (float shift)
{
    const auto b = bipolar (shift);
    return std::copysign (expLerp (0.5f, 2000.0f, std::abs (b)) - 0.5f, b);
}
inline float spiralSeconds (float delay) { return expLerp (0.001f, 0.6f, delay); }

//== Ring
inline float ringNote (float note) { return 24.0f + std::round (note * 72.0f); } // MIDI
inline float ringJump (float jump) { return jump < 0.03f ? 0.0f : snapSemitones (jump * 24.0f); }
inline constexpr std::array<double, 6> ringBeats { 0.0, 2.0, 1.0, 0.5, 0.25, 0.125 }; // 0 never jumps
inline constexpr std::array<const char*, 6> ringNames { "Still", "1/2", "1/4", "1/8", "1/16", "1/32" };
inline int ringRate (float rate) { return std::clamp ((int) (rate * 6.0f), 0, 5); }
inline float ringGlideSeconds (float glide) { return glide < 0.02f ? 0.0f : expLerp (0.002f, 0.5f, glide); }

//== LFOs
inline float lfoHz (float rate) { return expLerp (0.05f, 30.0f, rate); }
inline constexpr int numDivisions = 12;
inline constexpr std::array<double, numDivisions> divisionBeats {
    16.0, 8.0, 4.0, 2.0, 1.0, 2.0 / 3.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125, 0.0625 };
inline constexpr std::array<const char*, numDivisions> divisionNames {
    "4 bars", "2 bars", "1 bar", "1/2", "1/4", "1/4T", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/64" };
inline int lfoDivision (float rate) { return std::clamp ((int) (rate * (float) numDivisions), 0, numDivisions - 1); }
// Synced delays run from a bar down to a 1/64, the shorter end of the LFO list.
inline int delayDivision (float time) { return numDivisions - 1 - std::clamp ((int) (time * (float) numDelayDivisions), 0, numDelayDivisions - 1); }
inline float envelopeAttackSeconds (float attack) { return attack < 0.02f ? 0.0f : expLerp (0.001f, 0.25f, attack); }
inline float envelopeReleaseSeconds (float release) { return expLerp (0.02f, 2.0f, release); }
inline float gateDecibels (float threshold) { return 20.0f * std::log10 (std::max (threshold, 1.0e-4f)); }

} // namespace toil::mapping
