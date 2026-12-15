#pragma once

// The last few seconds of sound for the display: what went in, what came out, which
// modules were changing it and what kind they were, and where a new sound began.
// Written by the audio thread, read by the screen.

#include "Patch.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>

namespace toil
{

using ModuleActivity = std::array<float, maxModules>; // by slot. 0 = untouched, 1 = nothing like what went in
using ModuleKinds = std::array<int8_t, maxModules>;    // the Block in each slot, or -1

class Scope
{
public:
    static constexpr int length = 480;

    struct Column
    {
        float in = 0.0f, out = 0.0f; // peaks
        ModuleActivity acting {};
        ModuleKinds kind {};
        int mark = -1; // the number of a sound that began here
    };

    void prepare (double sampleRate)
    {
        samplesPerColumn = std::max (1, (int) (sampleRate * 0.0125));
        counted = 0;
        peakIn = peakOut = 0.0f;
    }

    // True once a column is full. Then call finish.
    bool add (Frame in, Frame out)
    {
        peakIn = std::max ({ peakIn, std::abs (in.l), std::abs (in.r) });
        peakOut = std::max ({ peakOut, std::abs (out.l), std::abs (out.r) });
        return ++counted >= samplesPerColumn;
    }

    void finish (const ModuleActivity& acting, const ModuleKinds& kinds, int mark)
    {
        const auto i = (size_t) write.load (std::memory_order_relaxed);
        auto& c = columns[i];
        c.in.store (peakIn, std::memory_order_relaxed);
        c.out.store (peakOut, std::memory_order_relaxed);
        for (size_t b = 0; b < acting.size(); ++b)
        {
            c.acting[b].store (acting[b], std::memory_order_relaxed);
            c.kind[b].store (kinds[b], std::memory_order_relaxed);
        }
        c.mark.store (mark, std::memory_order_relaxed);
        write.store ((int) (i + 1) % length, std::memory_order_release);
        counted = 0;
        peakIn = peakOut = 0.0f;
    }

    // age 0 is the newest.
    Column at (int age) const
    {
        const auto& c = columns[(size_t) ((write.load (std::memory_order_acquire) - 1 - age + 2 * length) % length)];
        Column out;
        out.in = c.in.load (std::memory_order_relaxed);
        out.out = c.out.load (std::memory_order_relaxed);
        for (size_t b = 0; b < out.acting.size(); ++b)
        {
            out.acting[b] = c.acting[b].load (std::memory_order_relaxed);
            out.kind[b] = c.kind[b].load (std::memory_order_relaxed);
        }
        out.mark = c.mark.load (std::memory_order_relaxed);
        return out;
    }

private:
    struct Stored
    {
        std::atomic<float> in { 0.0f }, out { 0.0f };
        std::array<std::atomic<float>, maxModules> acting {};
        std::array<std::atomic<int8_t>, maxModules> kind {};
        std::atomic<int> mark { -1 };
    };
    std::array<Stored, length> columns;
    std::atomic<int> write { 0 };
    int samplesPerColumn = 600, counted = 0;
    float peakIn = 0.0f, peakOut = 0.0f;
};

} // namespace toil
