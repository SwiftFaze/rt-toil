#include "SpectralFreeze.h"

#include "FxMapping.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace skitter
{

namespace
{
constexpr float twoPi = 6.28318530717958647692f;
constexpr int overlap = 4;
}

void SpectralFreeze::prepare (double sampleRate)
{
    const int order = sampleRate < 50000.0 ? 11 : sampleRate < 100000.0 ? 12 : 13;
    fft.prepare (order);
    size = fft.getSize();
    hop = size / overlap;

    window.resize ((size_t) size);
    for (int i = 0; i < size; ++i)
        window[(size_t) i] = 0.5f - 0.5f * std::cos (twoPi * (float) i / (float) size);

    const auto bins = (size_t) size / 2 + 1;
    outL.assign ((size_t) size, 0.0f);
    outR.assign ((size_t) size, 0.0f);
    magnitudes.assign (bins, 0.0f);
    work.assign ((size_t) size, {});
    specL.assign (bins, {});
    specR.assign (bins, {});
    tempL.assign (bins, {});
    tempR.assign (bins, {});
}

// A step usually starts right before a hit, where the audio is quietest, so freezing
// the last frame would often sustain silence. Use the loudest recent frame instead.
int64_t SpectralFreeze::loudestFrame (const CaptureBuffer& buffer, int64_t startPos, double lookback) const
{
    constexpr int candidates = 16;
    const auto latest = startPos - size;
    auto best = latest;
    float bestEnergy = -1.0f;

    for (int c = 0; c < candidates; ++c)
    {
        const auto pos = latest - (int64_t) (lookback * c / candidates);
        float energy = 0.0f;
        for (int i = 0; i < size; i += 8)
        {
            float l, r;
            buffer.read ((double) (pos + i), l, r);
            energy += (l * l + r * r) * window[(size_t) i];
        }
        if (energy > bestEnergy)
        {
            bestEnergy = energy;
            best = pos;
        }
    }
    return best;
}

void SpectralFreeze::analyse (const CaptureBuffer& buffer, int64_t framePos)
{
    // Both channels go through one complex FFT (left = real, right = imaginary).
    for (int i = 0; i < size; ++i)
    {
        float l, r;
        buffer.read ((double) (framePos + i), l, r);
        const auto w = window[(size_t) i];
        work[(size_t) i] = { l * w, r * w };
    }
    fft.transform (work.data(), false);

    for (int k = 0; k <= size / 2; ++k)
    {
        const auto a = work[(size_t) k];
        const auto b = std::conj (work[(size_t) ((size - k) & (size - 1))]);
        const auto diff = a - b;
        specL[(size_t) k] = (a + b) * 0.5f;
        specR[(size_t) k] = Complex { diff.imag(), -diff.real() } * 0.5f;
    }
    specL[0] = specR[0] = {};
}

void SpectralFreeze::transpose (float ratio)
{
    if (std::abs (ratio - 1.0f) < 0.01f)
        return;

    const int bins = size / 2 + 1;
    std::fill (tempL.begin(), tempL.end(), Complex {});
    std::fill (tempR.begin(), tempR.end(), Complex {});
    for (int k = 1; k < bins; ++k)
    {
        const int target = (int) std::lround ((float) k * ratio);
        if (target > 0 && target < bins - 1)
        {
            tempL[(size_t) target] += specL[(size_t) k];
            tempR[(size_t) target] += specR[(size_t) k];
        }
    }
    std::swap (specL, tempL);
    std::swap (specR, tempR);
}

void SpectralFreeze::thinOut (float amount)
{
    const auto bins = specL.size();
    const auto keep = (size_t) std::max (3.0f, (float) bins * mapping::freezeKeep (amount));
    if (amount < 0.01f || keep >= bins)
        return;

    float total = 0.0f;
    for (size_t k = 0; k < bins; ++k)
    {
        magnitudes[k] = std::norm (specL[k]) + std::norm (specR[k]);
        total += magnitudes[k];
    }
    std::nth_element (magnitudes.begin(), magnitudes.begin() + (std::ptrdiff_t) keep, magnitudes.end(),
                      [] (float a, float b) { return a > b; });
    const auto threshold = magnitudes[keep];

    float kept = 0.0f;
    for (size_t k = 0; k < bins; ++k)
    {
        const auto energy = std::norm (specL[k]) + std::norm (specR[k]);
        if (energy <= threshold)
            specL[k] = specR[k] = {};
        else
            kept += energy;
    }
    if (kept > 0.0f)
        gain *= std::min (3.0f, std::sqrt (total / kept));
}

void SpectralFreeze::addFrame()
{
    std::fill (work.begin(), work.end(), Complex {});
    for (int k = 1; k < size / 2; ++k)
    {
        // The same rotation on both channels keeps the stereo image intact.
        const auto a = twoPi * rng.uniform();
        const Complex rotation { std::cos (a), std::sin (a) };
        const auto l = specL[(size_t) k] * rotation;
        const auto r = specR[(size_t) k] * rotation;
        work[(size_t) k] = { l.real() - r.imag(), l.imag() + r.real() };
        work[(size_t) (size - k)] = { l.real() + r.imag(), r.real() - l.imag() };
    }
    fft.transform (work.data(), true);

    const auto scale = gain / (float) size;
    for (int i = 0; i < size; ++i)
    {
        const auto o = (size_t) ((readIndex + i) & (size - 1));
        const auto w = window[(size_t) i] * scale;
        outL[o] += work[(size_t) i].real() * w;
        outR[o] += work[(size_t) i].imag() * w;
    }
}

void SpectralFreeze::start (const CaptureBuffer& buffer, int64_t startPos, double lookback,
                            float shift, float thin, uint64_t seed)
{
    rng = Rng (seed);
    std::fill (outL.begin(), outL.end(), 0.0f);
    std::fill (outR.begin(), outR.end(), 0.0f);
    readIndex = 0;

    // Windowing on the way in and out leaves 3/8 * 3/2 of the power; undo that.
    gain = 4.0f / 3.0f;

    analyse (buffer, loudestFrame (buffer, startPos, lookback));
    transpose (mapping::freezeRatio (shift));
    thinOut (thin);

    // Run the first hops now and discard them, so the output starts at full level
    // instead of fading in over one window.
    for (int i = 0; i < overlap - 1; ++i)
    {
        addFrame();
        for (int n = 0; n < hop; ++n)
        {
            const auto o = (size_t) readIndex;
            outL[o] = outR[o] = 0.0f;
            readIndex = (readIndex + 1) & (size - 1);
        }
    }
}

void SpectralFreeze::process (float& l, float& r)
{
    if (readIndex % hop == 0)
        addFrame();

    const auto o = (size_t) readIndex;
    l = outL[o];
    r = outR[o];
    outL[o] = outR[o] = 0.0f;
    readIndex = (readIndex + 1) & (size - 1);
}

} // namespace skitter
