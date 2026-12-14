#pragma once

#include "CaptureBuffer.h"
#include "Fft.h"
#include "Rng.h"

#include <vector>

namespace skitter
{

// Grabs one spectral frame and sustains it indefinitely by resynthesising it with
// new random phases every hop. It analyses audio that is already recorded, so it
// adds no latency.
class SpectralFreeze
{
public:
    void prepare (double sampleRate);

    // shift: 0..1, centre = original pitch, ends = -/+ 2 octaves.
    // thin: 0 keeps every partial, 1 keeps only a handful of the loudest.
    void start (const CaptureBuffer& buffer, int64_t startPos, double lookback,
                float shift, float thin, uint64_t seed);

    void process (float& l, float& r);

private:
    using Complex = Fft::Complex;

    int64_t loudestFrame (const CaptureBuffer&, int64_t startPos, double lookback) const;
    void analyse (const CaptureBuffer&, int64_t framePos);
    void transpose (float ratio);
    void thinOut (float amount);
    void addFrame();

    Fft fft;
    int size = 0, hop = 0;
    std::vector<float> window, outL, outR, magnitudes;
    std::vector<Complex> work, specL, specR, tempL, tempR;
    int readIndex = 0;
    float gain = 1.0f;
    Rng rng;
};

} // namespace skitter
