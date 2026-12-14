#pragma once

#include "../dsp/Fx.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>

namespace skitter
{

// Recent output peaks tagged with the effect that made them. The audio thread writes
// and the editor reads. A stale column costs one wrong pixel, so relaxed atomics do.
class Scope
{
public:
    static constexpr int columns = 512;

    struct Column
    {
        float peak;
        Fx fx;
        bool stepStart;
    };

    void prepare (double sampleRate) { samplesPerColumn = (int) (sampleRate * 4.0 / columns); }

    void push (const float* left, const float* right, int numSamples, Fx fx, int step)
    {
        for (int i = 0; i < numSamples; ++i)
        {
            peak = std::max ({ peak, std::abs (left[i]), std::abs (right[i]) });
            if (++filled < samplesPerColumn)
                continue;

            const auto slot = (size_t) (writeIndex.load (std::memory_order_relaxed) % columns);
            peaks[slot].store (peak, std::memory_order_relaxed);
            tags[slot].store ((int) fx * 2 + (step != lastStep ? 1 : 0), std::memory_order_relaxed);
            writeIndex.fetch_add (1, std::memory_order_release);
            lastStep = step;
            peak = 0.0f;
            filled = 0;
        }
    }

    // age 0 is the newest column
    Column read (int age) const
    {
        const auto newest = writeIndex.load (std::memory_order_acquire) + columns - 1;
        const auto slot = (size_t) ((newest - (unsigned) age) % columns);
        const auto tag = tags[slot].load (std::memory_order_relaxed);
        return { peaks[slot].load (std::memory_order_relaxed), (Fx) (tag / 2), tag % 2 != 0 };
    }

private:
    std::array<std::atomic<float>, columns> peaks {};
    std::array<std::atomic<int>, columns> tags {};
    std::atomic<unsigned> writeIndex { 0 };

    int samplesPerColumn = 375, filled = 0, lastStep = -1;
    float peak = 0.0f;
};

} // namespace skitter
