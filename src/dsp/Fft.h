#pragma once

#include <cmath>
#include <complex>
#include <utility>
#include <vector>

namespace skitter
{

// In-place radix-2 complex FFT. Unscaled in both directions.
class Fft
{
public:
    using Complex = std::complex<float>;

    void prepare (int order)
    {
        size = 1 << order;
        twiddles.resize ((size_t) size / 2);
        for (int i = 0; i < size / 2; ++i)
        {
            const auto a = -2.0 * 3.14159265358979323846 * i / size;
            twiddles[(size_t) i] = { (float) std::cos (a), (float) std::sin (a) };
        }
    }

    int getSize() const { return size; }

    void transform (Complex* data, bool inverse) const
    {
        for (int i = 1, j = 0; i < size; ++i)
        {
            int bit = size >> 1;
            for (; j & bit; bit >>= 1)
                j ^= bit;
            j ^= bit;
            if (i < j)
                std::swap (data[i], data[j]);
        }

        for (int len = 2; len <= size; len <<= 1)
        {
            const int half = len / 2, stride = size / len;
            for (int start = 0; start < size; start += len)
            {
                for (int k = 0; k < half; ++k)
                {
                    const auto& t = twiddles[(size_t) (k * stride)];
                    const float wr = t.real(), wi = inverse ? -t.imag() : t.imag();
                    const auto a = data[start + k];
                    const auto b = data[start + k + half];
                    const Complex m { b.real() * wr - b.imag() * wi, b.real() * wi + b.imag() * wr };
                    data[start + k] = a + m;
                    data[start + k + half] = a - m;
                }
            }
        }
    }

private:
    int size = 0;
    std::vector<Complex> twiddles;
};

} // namespace skitter
