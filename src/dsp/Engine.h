#pragma once

#include "Chain.h"
#include "Lfo.h"
#include "Scope.h"

#include <array>
#include <atomic>
#include <vector>

namespace toil
{

enum class Morph { Cut, Fade, Slide, Shred, Melt };

struct Settings
{
    Patch patch;
    Morph morph = Morph::Cut;
    float morphSeconds = 1.0f;
    float keepHits = 0.0f;
    float mix = 1.0f;
    Mover mixMover = Mover::None; // the LFO or envelope moving Mix, and how far
    float mixAmount = 0.0f;
    Mover keepHitsMover = Mover::None;
    float keepHitsAmount = 0.0f;
    float outputGain = 1.0f;
};

struct Transport
{
    double ppq = 0.0; // quarter notes since the start of the song
    double bpm = 120.0;
    bool playing = false;
};

struct SampleData
{
    std::vector<float> left, right; // already at the engine's sample rate
    size_t size() const { return left.size(); }
};

// Loops a loaded sample. Blocks can throw the playhead somewhere else in it.
class SamplePlayer
{
public:
    void prepare (double sampleRate) { declick.prepare (sampleRate, 0.003); }
    void setSample (const SampleData*);
    void setPlaying (bool shouldPlay);
    bool isPlaying() const { return playing && sample != nullptr; }
    void jump (float where); // 0..1 through the sample
    Frame next();
    float progress() const;

private:
    const SampleData* sample = nullptr;
    size_t position = 0;
    bool playing = false;
    Declick declick;
};

// What moves the knobs: the patch's LFOs and envelopes.
class Movers
{
public:
    // By Mover. LFOs run -1..1, envelopes 0..1.
    struct Sources
    {
        std::array<float, numMovers> value {};
        std::array<bool, numMovers> unipolar {};
    };

    void prepare (double sampleRate);
    void reset();
    void restartDrift() { drift.fill (0.0); last = {}; }
    // source is the dry input; blocks what each block put out last, for envelopes that
    // follow one.
    void listen (Frame source, const std::array<Frame, maxModules>& blocks, int blockCount, const Patch&);
    // Moves the clock on, and with it any LFO whose rate is being moved.
    void setClock (double newBeat, double newSeconds, const Patch&);
    Sources values (const Patch&) const;
    double cycles (const Patch&, int source) const;
    float loudness (int source) const; // before the gate, 0..1

private:
    struct Follower
    {
        float level = 0.0f, gated = 0.0f, loudest = 0.0f;
        bool open = false;
        float attackCoeff = 1.0f, releaseFall = 0.0f;
        float attack = -1.0f, release = -1.0f; // what the coefficients are for
    };

    Lfo movedLfo (const Patch&, int source) const;
    Envelope movedEnvelope (const Patch&, int source) const;

    double sampleRate = 48000.0;
    double beat = 0.0, seconds = 0.0;
    std::array<double, maxSources> drift {}; // cycles gained or lost while the rate was moved
    Sources last {};                          // as of the last tick, for sources moving sources
    float loudestFall = 0.0f;
    std::array<Follower, maxSources> followers {};
};

// The span a knob covers while its mover runs, for both the engine and the display.
struct KnobSpan { float low, high; };
KnobSpan knobSpan (float value, Mover, float amount, bool unipolar);
float movedValue (float value, Mover, float amount, const Movers::Sources&);

// Blends two sounds by spectrum, so one turns into the other.
class SpectralMelt
{
public:
    void prepare (double sampleRate);
    void start();
    Frame process (Frame from, Frame to, float progress);
    int latency() const { return first.size(); }

private:
    Stft first, second;
    std::vector<Fft::Complex> left, right;
    int elapsed = 0;
};

class Engine
{
public:
    static constexpr int samplesPerTick = 16;

    // memorySeconds is how far back modules can reach. Shorter saves memory.
    void prepare (double sampleRate, double memorySeconds = 10.0);
    void reset();

    void setSampleMode (bool useSample) { sampleMode = useSample; }
    SamplePlayer& player() { return samplePlayer; }

    // Moves from the current sound to next. Process with next as settings.patch after this.
    void roll (const Patch& next, Morph, float seconds);

    // In place. On entry the buffers hold the live input.
    void process (float* left, float* right, int numSamples, const Settings&, const Transport&);

    // Where the LFOs and envelopes are now. Audio thread.
    Movers::Sources sources() const { return movers.values (current); }

    // For the display. Safe from any thread.
    Movers::Sources shownMovers() const;
    float shownLoudness (int source) const { return loudnessShown[(size_t) source].load (std::memory_order_relaxed); }
    double shownLfoCycles (int source) const { return cyclesShown[(size_t) source].load (std::memory_order_relaxed); }
    const Scope& scope() const { return scopeData; }
    float shownProgress() const { return progressShown.load (std::memory_order_relaxed); }
    bool isMorphing() const { return morphingShown.load (std::memory_order_relaxed); }

private:
    void restart();
    void move (const Patch&, const ModuleKnobs& from, ModuleKnobs& to);
    void tick (const Settings&, double beat, double seconds);
    Frame runMorph (Frame source, int64_t position, Frame current, Context&);
    void endMorph() { morphing = false; }

    double sampleRate = 48000.0;
    bool sampleMode = false;
    SamplePlayer samplePlayer;
    History sourceHistory;
    std::array<Chain, 2> chains;
    size_t active = 0;
    Movers movers;

    Patch current;           // what played last, which is where a roll starts from
    ModuleKnobs base {};     // current knob positions, smoothed
    bool snapKnobs = true;
    ModuleKnobs moved {};
    double memorySeconds = 10.0;

    bool morphing = false;
    Morph morph = Morph::Cut;
    Patch morphFrom;
    int64_t morphElapsed = 0, morphLength = 1;
    bool shredNew = false;
    int shredLeft = 0;
    Rng morphRng;
    Declick switcher;
    SpectralMelt melt;

    Limiter limiter;
    HitDetector hits;
    float keepHits = 0.0f, mix = 1.0f, mixTarget = 1.0f, output = 1.0f;
    float keepHitsTarget = 0.0f;

    Rng jumpRng;
    double freeBeat = 0.0, freeSeconds = 0.0;
    int64_t lastBar = -1;
    bool wasRunning = false;
    int tickCounter = 0;
    float globalCoeff = 0.01f;
    bool snapGlobals = true;

    Scope scopeData;
    int pendingMark = -1;

    std::array<std::atomic<float>, numMovers> moversShown {};
    std::array<std::atomic<bool>, numMovers> unipolarShown {};
    std::array<std::atomic<double>, maxSources> cyclesShown {};
    std::array<std::atomic<float>, maxSources> loudnessShown {};
    std::atomic<float> progressShown { 0.0f };
    std::atomic<bool> morphingShown { false };
};

} // namespace toil
