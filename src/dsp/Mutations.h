#pragma once

// The blocks that aren't the usual studio effects: rolls that speed up, laser chirps, a
// talking mouth, a spectrum sieve, pitch dives on every hit, stereo wrecking, euclidean
// gates, DJ rewinds, a frequency-shifting spiral and a ring modulator that jumps between
// notes. Plus Feedback, which sends the end of the chain, or any block, back in.
// Same shape as the blocks in Blocks.h.

#include "Blocks.h"

namespace toil
{

// Spots the start of a hit: a fast follower jumping well above a slow one.
class Onset
{
public:
    void prepare (double sampleRate);
    void reset() { fast = slow = 0.0f; hold = 0; }
    bool process (Frame, float sensitivity); // sensitivity 0..1

private:
    float fast = 0.0f, slow = 0.0f, fastCoeff = 0.1f, slowCoeff = 0.01f;
    int hold = 0, refractory = 1;
};

// Topology-preserving state variable filter, one channel.
struct Svf
{
    float ic1 = 0.0f, ic2 = 0.0f;
    float a1 = 0.0f, a2 = 0.0f, a3 = 0.0f, k = 1.0f;

    void set (double sampleRate, float hz, float q);
    void reset() { ic1 = ic2 = 0.0f; }
    // Returns the band, and writes the low and high outputs.
    float process (float x, float& low, float& high);
};

class Feedback
{
public:
    void prepare (double sampleRate, Memory&);
    void start (uint64_t, int64_t, const History*);
    void resync (uint64_t) {}
    void update (const KnobValues& v, const Switches& s) { knobs = v; switches = s; }
    Frame process (Frame in, Context&);

private:
    double sampleRate = 48000.0;
    KnobValues knobs {};
    Switches switches {};
    History line;
    double delay = -1.0;
    std::array<float, 2> low {}, dcIn {}, dcOut {};
    float glide = 0.001f;
};

// Now and then a beat turns into a roll: its first slice repeats, faster and faster or
// slower and slower, climbing or falling in pitch.
class Roll
{
public:
    void prepare (double sampleRate, Memory&);
    void start (uint64_t seed, int64_t position, const History* past);
    void resync (uint64_t seed);
    void update (const KnobValues& v, const Switches& s) { knobs = v; switches = s; }
    Frame process (Frame in, Context&);

private:
    double sampleRate = 48000.0;
    KnobValues knobs {};
    Switches switches {};
    Rng rng;
    History history;
    Declick declick;
    int64_t lastCell = INT64_MIN;
    bool rolling = false;
    double lengthBeats = 1.0, elapsedBeats = 0.0;
    int64_t origin = 0;
    int repeat = -1, repeats = 4;
    double head = 0.0, firstSlice = 1.0;
};

// A long chain of allpass filters, so every hit comes out as a chirp. Each hit sweeps
// the chain down from higher up, for laser zaps.
class Laser
{
public:
    void prepare (double sampleRate, Memory&);
    void start (uint64_t, int64_t, const History*);
    void resync (uint64_t) {}
    void update (const KnobValues& v, const Switches&) { knobs = v; }
    Frame process (Frame in, Context&);

private:
    static constexpr int maxStages = 64;
    double sampleRate = 48000.0;
    KnobValues knobs {};
    Onset onset;
    std::array<std::array<float, maxStages>, 2> state {};
    float sweep = 0.0f, sweepFall = 0.999f, stagesNow = 0.0f;
    Frame last;
};

// Three formant filters that say vowels, and change vowel on the beat.
class Mouth
{
public:
    void prepare (double sampleRate, Memory&);
    void start (uint64_t seed, int64_t, const History*);
    void resync (uint64_t seed) { rng = Rng (seed); }
    void update (const KnobValues& v, const Switches& s) { knobs = v; switches = s; }
    Frame process (Frame in, Context&);

private:
    double sampleRate = 48000.0;
    KnobValues knobs {};
    Switches switches {};
    Rng rng;
    std::array<std::array<Svf, 3>, 2> formants {};
    int64_t lastCell = INT64_MIN;
    float offset = 0.0f, offsetTarget = 0.0f, vowel = 0.0f;
    int coefficientsIn = 0;
};

// Keeps only the loudest few partials and makes them flicker.
class Sieve
{
public:
    void prepare (double sampleRate, Memory&);
    void start (uint64_t seed, int64_t, const History*);
    void resync (uint64_t seed) { rng = Rng (seed); holdLeft = 0; }
    void update (const KnobValues& v, const Switches&) { knobs = v; }
    Frame process (Frame in, Context&);

private:
    void edit (Fft::Complex* left, Fft::Complex* right);

    double sampleRate = 48000.0;
    KnobValues knobs {};
    Rng rng;
    Stft stft;
    std::vector<float> level, sorted;
    std::vector<uint8_t> kept;
    std::vector<Frame> dry;
    size_t dryAt = 0;
    int holdLeft = 0;
};

// Every hit, or every beat, bends the pitch down or up like a tape speeding or slowing,
// then snaps back.
class Dive
{
public:
    void prepare (double sampleRate, Memory&);
    void start (uint64_t, int64_t, const History*);
    void resync (uint64_t) {}
    void update (const KnobValues& v, const Switches& s) { knobs = v; switches = s; }
    Frame process (Frame in, Context&);

private:
    double ratioAt (double t) const;

    double sampleRate = 48000.0;
    KnobValues knobs {};
    Switches switches {};
    History history;
    Declick declick;
    Onset onset;
    bool diving = false;
    double head = 0.0, elapsed = 0.0, length = 1.0;
    float semitones = 0.0f, curve = 1.0f;
    int64_t lastBeat = INT64_MIN;
};

// Throws the stereo around on the beat: swaps sides, hard pans, mono, one side flipped,
// or one side late.
class Split
{
public:
    void prepare (double sampleRate, Memory&);
    void start (uint64_t seed, int64_t, const History*);
    void resync (uint64_t seed) { rng = Rng (seed); }
    void update (const KnobValues& v, const Switches&) { knobs = v; }
    Frame process (Frame in, Context&);

private:
    enum class Move { Stay, Swap, Left, Right, Mono, Hollow, LateLeft, LateRight };

    double sampleRate = 48000.0;
    KnobValues knobs {};
    Rng rng;
    Declick declick;
    std::vector<Frame> line;
    size_t at = 0;
    int64_t lastCell = INT64_MIN;
    Move move = Move::Stay;
};

// A euclidean rhythm that gates the sound, with a filter that jumps on every step.
class Code
{
public:
    void prepare (double sampleRate, Memory&);
    void start (uint64_t seed, int64_t, const History*);
    void resync (uint64_t seed) { seed_ = seed; }
    void update (const KnobValues& v, const Switches& s) { knobs = v; switches = s; }
    Frame process (Frame in, Context&);

private:
    double sampleRate = 48000.0;
    KnobValues knobs {};
    Switches switches {};
    uint64_t seed_ = 1;
    std::array<Svf, 2> filter {};
    int64_t lastStep = INT64_MIN;
    float gain = 0.0f, gainCoeff = 0.01f, cutoff = 20000.0f, cutoffTarget = 20000.0f, cutoffCoeff = 0.01f;
    bool highPass = false;
    int coefficientsIn = 0;
};

// Now and then the record gets grabbed and spun back, then drops in again.
class Rewind
{
public:
    void prepare (double sampleRate, Memory&);
    void start (uint64_t seed, int64_t, const History*);
    void resync (uint64_t seed);
    void update (const KnobValues& v, const Switches&) { knobs = v; }
    Frame process (Frame in, Context&);

private:
    double sampleRate = 48000.0;
    KnobValues knobs {};
    Rng rng;
    History history;
    Declick declick;
    bool spinning = false;
    double head = 0.0, speed = 1.0, back = 0.0, ramp = 1.0, spin = 2.0, target = 0.0;
    int64_t lastBeat = INT64_MIN;
};

// A frequency shifter in a feedback loop: each trip round shifts again, so sounds climb
// or fall forever, like a barber's pole.
class Spiral
{
public:
    void prepare (double sampleRate, Memory&);
    void start (uint64_t, int64_t, const History*);
    // The shift starts each bar from the same place, so bounces agree, behind a declick.
    void resync (uint64_t) { phase = {}; declick.arm(); }
    void update (const KnobValues& v, const Switches&) { knobs = v; }
    Frame process (Frame in, Context&);

private:
    struct Hilbert
    {
        std::array<float, 4> x1 {}, x2 {}, y1 {}, y2 {}; // first path, two samples back
        std::array<float, 4> u1 {}, u2 {}, w1 {}, w2 {}; // second path
        float delayed = 0.0f;
        void reset() { *this = {}; }
        void process (float x, float& real, float& imaginary);
    };

    double sampleRate = 48000.0;
    KnobValues knobs {};
    History line;
    std::array<Hilbert, 2> hilbert {};
    std::array<double, 2> phase {};
    Declick declick;
    double delay = -1.0;
};

// Ring modulation by a carrier that jumps between notes of the same scale as the
// pitched blocks.
class Ring
{
public:
    void prepare (double sampleRate, Memory&);
    void start (uint64_t seed, int64_t, const History*);
    void resync (uint64_t seed) { rng = Rng (seed); phase = 0.0; declick.arm(); lastCell = INT64_MIN; }
    void update (const KnobValues& v, const Switches&) { knobs = v; }
    Frame process (Frame in, Context&);

private:
    double sampleRate = 48000.0;
    KnobValues knobs {};
    Rng rng;
    Declick declick;
    double phase = 0.0;
    float note = 60.0f, offset = 0.0f;
    int64_t lastCell = INT64_MIN;
};

} // namespace toil
