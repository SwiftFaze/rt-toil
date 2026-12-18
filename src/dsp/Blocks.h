#pragma once

// The modules. They share one shape:
//   prepare  allocates, once. Long recordings go in the slot's shared memory
//   start    clears everything for a new sound
//   resync   reseeds the dice, so a bar sounds the same on every bounce
//   update   reads the knobs and switches, a few thousand times a second
//   process  one sample in, one sample out, never allocating

#include "History.h"
#include "Mapping.h"
#include "Patch.h"
#include "Rng.h"
#include "Stft.h"

#include <array>
#include <vector>

namespace toil
{

struct Context
{
    double beat = 0.0;
    double beatsPerSample = 0.0;
    bool sampleJump = false; // a block sets this to move a loaded sample's playhead elsewhere

    // Patching, set by the chain: what each block put out (later ones from the sample
    // before), what came out of the whole chain last sample, what a Feedback block sends
    // back (a block, or -1 for the end of the chain), and a two-input block's second sound.
    const Frame* outputs = nullptr;
    Frame end;
    int from = -1;
    Frame second; // a Switch or Mix block's other sound
};

// Hides a jump in a signal by fading out the difference it left.
class Declick
{
public:
    void prepare (double sampleRate, double seconds) { decay = std::exp (-5.0f / (float) (sampleRate * seconds)); }
    void reset() { residual = last = {}; armed = false; }
    void arm() { armed = true; }

    Frame process (Frame x)
    {
        if (armed)
        {
            residual = last - x;
            armed = false;
        }
        residual = residual * decay;
        last = x + residual;
        return last;
    }

private:
    Frame residual, last;
    float decay = 0.0f;
    bool armed = false;
};

// Chops time into short events and repeats, reverses, relocates or mutes each one.
class Cuts
{
public:
    void prepare (double sampleRate, Memory&);
    void start (uint64_t seed, int64_t position, const History* past);
    void resync (uint64_t seed);
    void update (const KnobValues& v, const Switches& s) { knobs = v; switches = s; }
    Frame process (Frame in, Context&);

private:
    enum class Action { Pass, Stutter, Jump, Reverse };

    void nextEvent (Context&);
    double eventLength (const Context&);

    double sampleRate = 48000.0;
    KnobValues knobs {};
    Switches switches {};
    Rng rng;
    History history;
    Declick declick;

    Action action = Action::Pass;
    int64_t length = 0, elapsed = 0, silentFrom = 0;
    double origin = 0.0, head = 0.0, slice = 1.0, rate = 1.0, rateStep = 1.0;
    int burst = 0;
    double burstLength = 0.0;
};

// Treats audio as raw data and damages it a block at a time.
class Databend
{
public:
    void prepare (double sampleRate, Memory&);
    void start (uint64_t seed, int64_t position, const History* past);
    void resync (uint64_t seed);
    void update (const KnobValues&, const Switches&);
    Frame process (Frame in, Context&);

private:
    enum class BitOp { Xor, ShiftLeft, ByteSwap, Rotate };

    void nextBlock();
    float bendBits (float sample) const;
    void damageSpectrum (Fft::Complex* left, Fft::Complex* right);
    Frame crush (Frame);

    double sampleRate = 48000.0;
    KnobValues knobs {};
    mapping::BendType type = mapping::BendType::Bits;
    Rng rng;
    History history;
    Declick declick;
    Stft codec;
    std::vector<Fft::Complex> lastLeft, lastRight;

    bool damaged = false;
    BitOp bitOp = BitOp::Xor;
    int64_t length = 1, elapsed = 0, blockStart = 0, sliver = 1;
    int64_t scramble = 0, stride = 1;
    int bitAmount = 0;
    float envelope = 0.0f;
    double holdClock = 0.0;
    Frame held, dcIn, dcOut;
};

// A cloud of short overlapping snippets taken from the recent past.
class Grains
{
public:
    void prepare (double sampleRate, Memory&);
    void start (uint64_t seed, int64_t position, const History* past);
    void resync (uint64_t seed);
    void update (const KnobValues&, const Switches&);
    Frame process (Frame in, Context&);

private:
    struct Grain
    {
        bool active = false;
        double position = 0.0, rate = 1.0;
        float phase = 0.0f, step = 0.0f, left = 0.0f, right = 0.0f;
    };

    void launch (float phase);

    double sampleRate = 48000.0;
    KnobValues knobs {};
    Rng rng;
    History history;
    std::array<Grain, 48> pool;
    std::vector<float> window;
    double clock = 0.0, lag = 0.0, grainLength = 1.0;
    float overlap = 1.0f, spray = 0.0f, headSpeed = 1.0f, semitones = 0.0f, gain = 1.0f;
};

// Freezes, smears and shifts the spectrum.
class Spectral
{
public:
    void prepare (double sampleRate, Memory&);
    void start (uint64_t seed, int64_t position, const History* past);
    void resync (uint64_t seed);
    void update (const KnobValues& v, const Switches& s) { knobs = v; switches = s; }
    Frame process (Frame in, Context&);

private:
    using Complex = Fft::Complex;

    struct Channel
    {
        std::vector<Complex> input, shifted; // last frame, before and after shifting
        std::vector<Complex> held, rotor, scratch, raw;
        std::vector<float> trail, phase;
    };

    void edit (Complex* left, Complex* right);
    void freeze (Channel&, Complex*, bool capture) const;
    void smear (Channel&, Complex*, float decay);
    void shift (Channel&, Complex*, float ratio) const;

    double sampleRate = 48000.0;
    KnobValues knobs {};
    Switches switches {};
    Rng rng;
    Stft stft;
    std::array<Channel, 2> channels;
    std::vector<float> energy;
    Rng phaseRng;
    bool frozen = false;
    float usualEnergy = 0.0f;
    int framesHeard = 0;
    int framesLeft = 0;
};

// Plays the sound through a vibrating object, modelled as a set of ringing modes.
class Metal
{
public:
    void prepare (double sampleRate, Memory&);
    void start (uint64_t seed, int64_t position, const History* past);
    void resync (uint64_t) { fmPhase = 0.0f; }
    void update (const KnobValues&, const Switches&);
    Frame process (Frame in, Context&);

private:
    static constexpr size_t numModes = 24;

    // Plain arrays, so the compiler can run several modes at once.
    struct Bank
    {
        std::array<float, numModes> re {}, im {}, rotRe {}, rotIm {}, input {};
        float process (float in);
    };

    void retune();

    double sampleRate = 48000.0;
    KnobValues knobs {};
    std::array<float, numModes> stringRatios {}, drumRatios {}, plateRatios {};
    std::array<Bank, 2> banks;
    std::array<float, 3> tuned {};
    History history;
    float fmPhase = 0.0f, fmStep = 0.0f, fmDelay = 0.0f;
    int ticks = 0;
};

} // namespace toil
