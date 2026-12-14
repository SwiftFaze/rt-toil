#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace skitter
{

// Rolling stereo recording of the input. Positions are absolute sample counts
// since reset, so a voice can hold on to one while the buffer moves underneath it.
class CaptureBuffer
{
public:
    void prepare (double sampleRate, double seconds)
    {
        size_t size = 1;
        while ((double) size < sampleRate * seconds)
            size <<= 1;

        left.assign (size, 0.0f);
        right.assign (size, 0.0f);
        mask = (int64_t) size - 1;
        written = 0;
    }

    void reset()
    {
        std::fill (left.begin(), left.end(), 0.0f);
        std::fill (right.begin(), right.end(), 0.0f);
        written = 0;
    }

    void write (float l, float r)
    {
        const auto i = (size_t) (written & mask);
        left[i] = l;
        right[i] = r;
        ++written;
    }

    int64_t size() const   { return mask + 1; }
    int64_t newest() const { return written - 1; }

    // 4-point Hermite. Taps are clamped to recorded audio, and a whole-number
    // position returns the stored sample exactly.
    void read (double pos, float& l, float& r) const
    {
        const auto base = (int64_t) std::floor (pos);
        const auto f = (float) (pos - (double) base);
        const auto i0 = slot (base - 1), i1 = slot (base), i2 = slot (base + 1), i3 = slot (base + 2);
        l = hermite (left[i0], left[i1], left[i2], left[i3], f);
        r = hermite (right[i0], right[i1], right[i2], right[i3], f);
    }

private:
    size_t slot (int64_t pos) const
    {
        const auto oldest = std::max<int64_t> (0, written - size());
        return (size_t) (std::clamp (pos, oldest, std::max (oldest, newest())) & mask);
    }

    static float hermite (float a, float b, float c, float d, float f)
    {
        const auto c1 = 0.5f * (c - a);
        const auto c2 = a - 2.5f * b + 2.0f * c - 0.5f * d;
        const auto c3 = 0.5f * (d - a) + 1.5f * (b - c);
        return ((c3 * f + c2) * f + c1) * f + b;
    }

    std::vector<float> left, right;
    int64_t mask = 0;
    int64_t written = 0;
};

} // namespace skitter
