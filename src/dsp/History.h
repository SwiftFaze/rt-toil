#pragma once

#include "Patch.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace toil
{

// A rolling stereo recording. Positions are absolute sample counts, shared by every
// history in the engine. One that has only just started can borrow the past from
// another, so a freshly rolled sound has something to chew on at once.
// Stereo memory that several histories can take turns with, so a slot that could hold
// any kind of module needs only one big buffer.
struct Memory
{
    std::vector<float> left, right;

    static size_t sizeFor (double sampleRate, double seconds)
    {
        size_t size = 1;
        while ((double) size < sampleRate * seconds)
            size <<= 1;
        return size;
    }
    void allocate (size_t size)
    {
        left.assign (size, 0.0f);
        right.assign (size, 0.0f);
    }
};

class History
{
public:
    History() = default;
    History (const History&) = delete; // it may point into its own memory
    History& operator= (const History&) = delete;

    void prepare (double sampleRate, double seconds)
    {
        own.allocate (Memory::sizeFor (sampleRate, seconds));
        use (own, own.left.size());
    }

    // Shares memory with others. Only one of them may be recording at a time.
    void prepare (Memory& shared, double sampleRate, double seconds)
    {
        own = {};
        use (shared, std::min (Memory::sizeFor (sampleRate, seconds), shared.left.size()));
    }

    // Starts recording at position. Anything older is read from past, if given.
    void begin (int64_t position, const History* pastToBorrow)
    {
        start = written = position;
        past = pastToBorrow;
    }

    void write (Frame f)
    {
        const auto i = (size_t) (written & mask);
        left[i] = f.l;
        right[i] = f.r;
        ++written;
    }

    int64_t end() const { return written; } // position of the next sample to be written
    int64_t size() const { return mask + 1; }

    // How far back there is anything to read, in samples.
    double reach() const
    {
        const auto mine = (double) std::min (written - start, size());
        return past != nullptr ? std::max (mine, (double) std::min (written - past->start, past->size())) : mine;
    }

    Frame at (int64_t position) const
    {
        if (position >= written)
            position = written - 1;
        if (position < start)
            return past != nullptr ? past->at (position) : Frame {};
        if (position < written - size() || position < 0)
            return {};
        const auto i = (size_t) (position & mask);
        return { left[i], right[i] };
    }

    // 4-point Hermite. A whole-number position returns the stored sample exactly.
    Frame read (double position) const
    {
        const auto base = (int64_t) std::floor (position);
        const auto f = (float) (position - (double) base);
        const auto b = at (base);
        if (f == 0.0f)
            return b;
        const auto a = at (base - 1), c = at (base + 1), d = at (base + 2);
        return { hermite (a.l, b.l, c.l, d.l, f), hermite (a.r, b.r, c.r, d.r, f) };
    }

    static float hermite (float a, float b, float c, float d, float f)
    {
        const auto c1 = 0.5f * (c - a);
        const auto c2 = a - 2.5f * b + 2.0f * c - 0.5f * d;
        const auto c3 = 0.5f * (d - a) + 1.5f * (b - c);
        return ((c3 * f + c2) * f + c1) * f + b;
    }

private:
    void use (Memory& memory, size_t size)
    {
        left = memory.left.data();
        right = memory.right.data();
        mask = (int64_t) size - 1;
        begin (0, nullptr);
    }

    Memory own;
    float* left = nullptr;
    float* right = nullptr;
    int64_t mask = 0, start = 0, written = 0;
    const History* past = nullptr;
};

} // namespace toil
