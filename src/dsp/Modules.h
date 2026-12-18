#pragma once

// The modules added once the chain could hold anything: a volume control and a boost,
// OTT, a distortion, a multi-tap delay and a tape slow-down. Same shape as the blocks in
// Blocks.h.

#include "Blocks.h"
#include "Dynamics.h"

namespace toil
{

// Turns the sound down, or off. With an LFO or the envelope on Volume it gates and
// tremolos.
class Vca
{
public:
    void prepare (double sampleRate, Memory&);
    void start (uint64_t, int64_t, const History*) { gain = target; }
    void resync (uint64_t) {}
    void update (const KnobValues&, const Switches&);
    Frame process (Frame in, Context&);

private:
    float gain = 1.0f, target = 1.0f, coeff = 0.01f;
};

// Turns the sound up, by as much as 24 dB, for driving the blocks after it.
class Boost
{
public:
    void prepare (double sampleRate, Memory&);
    void start (uint64_t, int64_t, const History*) { gain = target; }
    void resync (uint64_t) {}
    void update (const KnobValues&, const Switches&);
    Frame process (Frame in, Context&);

private:
    float gain = 1.0f, target = 1.0f, coeff = 0.01f;
};

// Three-band upward and downward compression, which brings quiet and loud together.
class OttBlock
{
public:
    void prepare (double sampleRate, Memory&) { ott.prepare (sampleRate); }
    void start (uint64_t, int64_t, const History*) { ott.reset(); }
    void resync (uint64_t) {}
    void update (const KnobValues& v, const Switches&) { amount = get (v, Knob::OttAmount); }
    Frame process (Frame in, Context&) { return ott.process (in, amount); }

private:
    Ott ott;
    float amount = 0.4f;
};

// Drive into one of several shapers, with feedback and bias inside the loop, then tone,
// transient shaping and a soft clipper.
class Distortion
{
public:
    void prepare (double sampleRate, Memory&);
    void start (uint64_t, int64_t, const History*);
    void resync (uint64_t) {}
    void update (const KnobValues&, const Switches&);
    Frame process (Frame in, Context&);

private:
    struct Channel
    {
        float previous = 0.0f;      // last shaped sample, fed back
        float bright = 0.0f;        // low end, for Bright
        float dcIn = 0.0f, dcOut = 0.0f;
        float low = 0.0f;           // for Tone
    };

    float shape (float x, Channel&) const;
    float run (float in, Channel&, float punchGain);

    double sampleRate = 48000.0;
    mapping::DistMode mode = mapping::DistMode::HardClip;
    float drive = 1.0f, character = 0.5f, feedback = 0.0f, bias = 0.0f;
    float lowGain = 1.0f, highGain = 1.0f, punch = 0.0f, wet = 1.0f;
    float dcCoeff = 0.999f, toneCoeff = 0.1f, brightCoeff = 0.1f;
    float fastAttack = 0.0f, fastRelease = 0.0f, slowAttack = 0.0f, slowRelease = 0.0f;
    float fast = 0.0f, slow = 0.0f;
    std::array<Channel, 2> channels;
};

// Up to five taps on one line, with feedback, diffusion, wobble and tone. Short times
// with lots of feedback ring at a pitch.
class Delay
{
public:
    void prepare (double sampleRate, Memory&);
    void start (uint64_t seed, int64_t position, const History* past);
    // Wobble starts each bar from the same place, so a bar echoes the same on every
    // bounce. A tap that jumps gets there behind its crossfade or glide.
    void resync (uint64_t seed);
    void update (const KnobValues&, const Switches&);
    Frame process (Frame in, Context&);

private:
    static constexpr int maxTaps = 5, numDiffusers = 4;

    struct Head
    {
        double now = 0.0, from = 0.0; // delay in samples, and where a crossfade started
        float fade = 1.0f;           // 1 once a crossfade has finished
        float jitter = 0.0f;         // fixed offset for this tap and side
        double wobblePhase = 0.0, wobbleRate = 0.0;
        float wobbleFrom = 0.0f, wobbleTo = 0.0f;
    };

    struct Allpass
    {
        std::vector<float> line;
        size_t at = 0;
        float process (float x, float g)
        {
            const auto delayed = line[at];
            const auto y = delayed - g * x;
            line[at] = x + g * y;
            at = (at + 1) % line.size();
            return y;
        }
    };

    float readHead (Head&, int side, double target);
    float filter (float x, int side);

    double sampleRate = 48000.0;
    History line; // what goes in, plus what's fed back. Ping-pong crosses the sides
    std::array<std::array<Head, 2>, maxTaps> heads {};
    std::array<std::array<Allpass, numDiffusers>, 2> diffusers;
    std::array<std::array<float, 2>, 2> toneState {};
    Frame lastWet;
    Rng rng;

    KnobValues knobs {};
    Switches switches {};
    float crossfadeStep = 0.001f, glide = 0.001f;
};

// Plays the sound slower, then catches up every Length so it stays roughly in time.
// Tape drops the pitch with the speed; Stretch keeps it and goes grainy.
class Slow
{
public:
    void prepare (double sampleRate, Memory&);
    void start (uint64_t seed, int64_t position, const History* past);
    void resync (uint64_t) {}
    void update (const KnobValues& v, const Switches& s) { knobs = v; switches = s; }
    Frame process (Frame in, Context&);

private:
    struct Grain
    {
        double start = 0.0;
        int elapsed = 0;
        bool active = false;
    };

    double sampleRate = 48000.0;
    KnobValues knobs {};
    Switches switches {};
    History history;
    Declick declick;
    std::vector<float> window;
    std::array<Grain, 2> grains {};
    int64_t segment = -1;
    double head = 0.0, elapsed = 0.0;
    int grainLength = 1, untilGrain = 0;
    size_t nextGrain = 0;
};

} // namespace toil
