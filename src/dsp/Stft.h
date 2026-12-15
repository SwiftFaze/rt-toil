#pragma once

#include "Fft.h"
#include "Patch.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace toil
{

// Streaming stereo short-time Fourier transform with 4x overlap. The callback edits
// the left and right spectra of each frame in place. Output is late by size() samples.
class Stft
{
public:
    using Complex = Fft::Complex;
    static constexpr int overlap = 4;

    void prepare (int order)
    {
        fft.prepare (order);
        n = fft.getSize();
        hop = n / overlap;
        window.resize ((size_t) n);
        for (int i = 0; i < n; ++i)
            window[(size_t) i] = 0.5f - 0.5f * std::cos (6.2831853f * (float) i / (float) n);
        input.assign ((size_t) n, {});
        output.assign ((size_t) n, {});
        work.assign ((size_t) n, {});
        left.assign ((size_t) bins(), {});
        right.assign ((size_t) bins(), {});
        index = 0;
    }

    void reset()
    {
        std::fill (input.begin(), input.end(), Frame {});
        std::fill (output.begin(), output.end(), Frame {});
        index = 0;
    }

    int size() const { return n; }
    int hopSize() const { return hop; }
    int bins() const { return n / 2 + 1; }

    template <typename Callback>
    Frame process (Frame in, Callback&& edit)
    {
        input[(size_t) index] = in;
        const auto out = output[(size_t) index];
        output[(size_t) index] = {};
        index = (index + 1) & (n - 1);

        if (index % hop == 0)
        {
            analyse();
            edit (left.data(), right.data());
            synthesise();
        }
        return out;
    }

private:
    void analyse()
    {
        // Both channels share one complex FFT: left is real, right is imaginary.
        for (int i = 0; i < n; ++i)
        {
            const auto& f = input[(size_t) ((index + i) & (n - 1))];
            const auto w = window[(size_t) i];
            work[(size_t) i] = { f.l * w, f.r * w };
        }
        fft.transform (work.data(), false);
        for (int k = 0; k < bins(); ++k)
        {
            const auto a = work[(size_t) k];
            const auto b = std::conj (work[(size_t) ((n - k) & (n - 1))]);
            const auto d = a - b;
            left[(size_t) k] = (a + b) * 0.5f;
            right[(size_t) k] = Complex { d.imag(), -d.real() } * 0.5f;
        }
    }

    void synthesise()
    {
        work[0] = { left[0].real(), right[0].real() };
        work[(size_t) n / 2] = { left[(size_t) n / 2].real(), right[(size_t) n / 2].real() };
        for (int k = 1; k < n / 2; ++k)
        {
            const auto l = left[(size_t) k], r = right[(size_t) k];
            work[(size_t) k] = { l.real() - r.imag(), l.imag() + r.real() };
            work[(size_t) (n - k)] = { l.real() + r.imag(), r.real() - l.imag() };
        }
        fft.transform (work.data(), true);

        // Windowed twice with 4x overlap, the windows sum to 3/2.
        const auto scale = 2.0f / (3.0f * (float) n);
        for (int i = 0; i < n; ++i)
        {
            auto& o = output[(size_t) ((index + i) & (n - 1))];
            const auto w = window[(size_t) i] * scale;
            o.l += work[(size_t) i].real() * w;
            o.r += work[(size_t) i].imag() * w;
        }
    }

    Fft fft;
    int n = 0, hop = 1, index = 0;
    std::vector<float> window;
    std::vector<Frame> input, output;
    std::vector<Complex> work, left, right;
};

// Smallest power of two, as an exponent, covering the given time.
inline int orderForSeconds (double sampleRate, double seconds)
{
    return (int) std::lround (std::log2 (sampleRate * seconds));
}

} // namespace toil
