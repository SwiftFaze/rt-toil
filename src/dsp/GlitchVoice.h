#pragma once

#include "CaptureBuffer.h"
#include "Fx.h"
#include "Rng.h"
#include "SpectralFreeze.h"

#include <array>
#include <vector>

namespace skitter
{

struct Frame
{
    float l = 0.0f, r = 0.0f;
};

// Plays one effect from the moment it is triggered until it is replaced. The engine
// owns two of these and crossfades between them at each step.
class GlitchVoice
{
public:
    void prepare (double sampleRate);

    // startPos is the capture-buffer position of the first sample process() will see.
    void start (Fx, float x, float y, double stepSamples, double declickSamples,
                const CaptureBuffer&, int64_t startPos, uint64_t seed);
    void stop() { fx = Fx::None; }

    // The current input must already be in the buffer.
    Frame process (Frame in, const CaptureBuffer&);

    Fx currentFx() const { return fx; }

private:
    struct Grain
    {
        bool active = false;
        double pos = 0.0, rate = 1.0;
        float phase = 0.0f, phaseInc = 0.0f;
        float gainL = 0.0f, gainR = 0.0f;
    };

    enum class BendOp { None, Xor, ShiftLeft, ByteSwap, Skip, Drop, Rotate };

    void startStutter();
    void startTape();
    void startGrains (const CaptureBuffer&);
    void startCrush();
    void startBufferFm();
    void startResonate();
    void startDatabend();

    Frame stutter (Frame in, const CaptureBuffer&);
    Frame reverse (const CaptureBuffer&);
    Frame tape (const CaptureBuffer&);
    Frame shuffle (const CaptureBuffer&);
    Frame grains (const CaptureBuffer&);
    Frame freeze();
    Frame crush (Frame in);
    Frame bufferFm (const CaptureBuffer&);
    Frame resonate (Frame in);
    Frame databend (Frame in, const CaptureBuffer&);
    Frame gate (Frame in);

    void launchGrain (float initialPhase);
    float bend (float sample) const;
    float edgeFade (double pos, double length) const;

    double sampleRate = 44100.0;

    Fx fx = Fx::None;
    float x = 0.5f, y = 0.5f;
    double stepLen = 1.0, declick = 0.0;
    int64_t startPos = 0;
    int64_t t = 0; // samples since start
    Rng rng;

    // Stutter, Shuffle and Tape share a moving read head over a slice.
    double sliceLen = 1.0, headPos = 0.0, headRate = 1.0, sliceStart = 0.0;
    int64_t sliceIndex = -1;
    float curve = 1.0f;

    std::array<Grain, 16> grainPool;
    double grainLen = 1.0, grainClock = 0.0, spread = 0.0;

    SpectralFreeze spectral;

    Frame held;
    double holdLen = 1.0, holdClock = 0.0;
    float levels = 1.0f;

    double fmPhase = 0.0, fmInc = 0.0, fmDepth = 0.0;

    std::vector<float> combL, combR;
    size_t combWrite = 0;
    double combDelayL = 1.0, combDelayR = 1.0;
    float combFeedback = 0.0f, combInput = 0.0f;
    Frame combDamp;

    BendOp bendOp = BendOp::None;
    int bendAmount = 0, blockLen = 1;
    float envelope = 0.0f;
    Frame dcIn, dcOut;

    float gateLevel = 1.0f;
};

} // namespace skitter
