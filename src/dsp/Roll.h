#pragma once

#include "Engine.h"

namespace toil
{

inline constexpr int numRolls = 10000;

// What Random has to leave alone.
struct Locks
{
    std::array<bool, maxModules> module {}; // by slot
    bool chain = false; // keeps the modules as they are, and only rolls their settings
    std::array<bool, maxSources> source {};
};

// Makes the sound with the given catalogue number. Each number starts from one of a
// set of hand-tuned recipes, builds a chain of two to five modules from it and varies
// it, so rolls sound designed and not just random. The sources (LFOs and envelopes)
// stay the ones base has; only their settings are rolled. A base with none gets an LFO
// and an envelope.
//
// range 1 gives the numbered sound itself. Lower values move base only part of the way
// towards it, which makes variations on base. Locked modules and sources come through
// untouched, and a locked module keeps the chain as it is. Never allocates, so the
// audio thread can roll too.
Patch makeRoll (int number, const Patch& base, float range, const Locks&);

// The same for a single module, which keeps its kind.
Patch rollModule (int number, const Patch& base, float range, int slot);

// The same for one source.
Patch rollSource (int number, const Patch& base, float range, int index);

// Plays a roll through a private engine to find out whether it's worth hearing.
class RollTester
{
public:
    void prepare (double sampleRate);

    struct Verdict
    {
        float level = 0.0f;  // loudness against the source, dB
        float change = 0.0f; // 0 = identical to the source, 1 = nothing in common
        bool good() const { return level > -20.0f && change > 0.25f; }
    };

    // excerpt is what to test on. Without one, a short built-in break is used.
    Verdict test (const Patch&, const SampleData* excerpt = nullptr);

private:
    Engine engine;
    SampleData probe;
    std::vector<float> left, right;
};

} // namespace toil
