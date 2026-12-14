#pragma once

#include "CaptureBuffer.h"
#include "Fx.h"
#include "GlitchVoice.h"

#include <array>
#include <atomic>

namespace skitter
{

inline constexpr int maxSteps = 16;

struct EngineParams
{
    std::array<StepSpec, maxSteps> steps;
    int length = maxSteps;
    double stepBeats = 0.25;  // quarter notes per step
    float swing = 0.0f;       // 0..1, 1 = the first of each pair lasts 3/4 of it
    float chaos = 0.0f;       // chance of a step being replaced by a random effect
    float evolve = 0.0f;      // chance of a step rolling new dice on each loop
    float smoothMs = 2.0f;
    float feedback = 0.0f;    // glitched output re-recorded into the capture buffer
    float drive = 0.0f;
    float mix = 1.0f;
    float outputGain = 1.0f;
    float midiY = 0.5f;
    uint32_t seed = 1;
};

struct Transport
{
    double ppq = 0.0;
    double bpm = 120.0;
    bool playing = false; // when false the engine free-runs at bpm
};

class GlitchEngine
{
public:
    void prepare (double sampleRate);
    void reset();

    void process (float* left, float* right, int numSamples, const EngineParams&, const Transport&);

    // A held note overrides the pattern. X comes from velocity, Y from params.midiY.
    void noteOn (int note, Fx, float velocity);
    void noteOff (int note);
    void allNotesOff();

    // What is sounding now. Safe to read from any thread.
    int displayStep() const { return shownStep.load (std::memory_order_relaxed); }
    Fx displayFx() const { return (Fx) shownFx.load (std::memory_order_relaxed); }

private:
    struct StepPosition
    {
        int64_t index;
        double beats; // this step's length
    };

    struct Resolved
    {
        Fx fx;
        float x, y;
        uint64_t seed;
    };

    struct Smoothed
    {
        float value = 0.0f;
        bool primed = false;

        float next (float target, float coeff)
        {
            if (! primed)
            {
                value = target;
                primed = true;
            }
            value += (target - value) * coeff;
            if (std::abs (target - value) < 1.0e-5f)
                value = target;
            return value;
        }
    };

    static StepPosition locate (double ppq, const EngineParams&);
    static Resolved resolve (int64_t step, const EngineParams&);

    void enterStep (StepPosition, const EngineParams&, double samplesPerBeat);
    void trigger (Fx, float x, float y, double stepSamples, float smoothMs, uint64_t seed);
    Frame runVoice (GlitchVoice&, Frame in, float drive);

    CaptureBuffer capture;
    std::array<GlitchVoice, 2> voices;
    int active = 0;
    int fadeLength = 1, fadeRemaining = 0;

    double sampleRate = 44100.0;
    double expectedPpq = 0.0;
    int64_t lastStep = 0;
    bool needsStep = true;

    int heldNote = -1;
    bool notePending = false;
    bool noteReleased = false;
    Fx noteFx = Fx::None;
    float noteX = 0.5f;
    uint64_t noteCount = 0;

    Frame feedbackFrame;
    float smoothing = 0.01f;
    Smoothed mix, output, feedback, drive;

    std::atomic<int> shownStep { 0 };
    std::atomic<int> shownFx { 0 };
};

} // namespace skitter
