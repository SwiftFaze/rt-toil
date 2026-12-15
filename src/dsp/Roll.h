#pragma once

#include "Engine.h"

namespace toil
{

inline constexpr int numRolls = 10000;

inline constexpr int numLfoPanes = numLfos + 1; // the four LFOs, then the envelope

// What Random has to leave alone.
struct Locks
{
    std::array<bool, numBlocks> block {};
    std::array<bool, numLfoPanes> lfo {};
};

// Makes the sound with the given catalogue number. Each number starts from one of a
// set of hand-tuned recipes and varies it, so rolls sound designed and not just random.
//
// range 1 gives the numbered sound itself. Lower values move base only part of the way
// towards it, which makes variations on base. Locked blocks and LFOs come through
// untouched. Never allocates, so the audio thread can roll too.
Patch makeRoll (int number, const Patch& base, float range, const Locks&);

// The same for a single block.
Patch rollBlock (int number, const Patch& base, float range, Block);

// The same for one LFO, or the envelope when pane is numLfos.
Patch rollLfo (int number, const Patch& base, float range, int pane);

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
