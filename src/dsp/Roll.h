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

// How Random builds a sound, from the settings page. The same number with the same
// settings always gives the same sound.
struct RollSettings
{
    int minBlocks = 2, maxBlocks = 5;         // 1 to 8
    int minModulators = 1, maxModulators = 4; // LFOs and envelopes, 0 to 8
    float movement = 1.0f;                     // how many knobs get moved, against the recipes: 0.5 to 2
    std::array<bool, numBlockTypes> allowed;   // the kinds Random may use
    bool cables = true; // Random wires cables: branches, returns, second inputs, what envelopes follow

    RollSettings() { allowed.fill (true); }
    bool operator== (const RollSettings& o) const
    {
        return minBlocks == o.minBlocks && maxBlocks == o.maxBlocks && minModulators == o.minModulators
            && maxModulators == o.maxModulators && movement == o.movement && allowed == o.allowed
            && cables == o.cables;
    }
    bool operator!= (const RollSettings& o) const { return ! (*this == o); }
};

// Makes the sound with the given catalogue number. Each number starts from one of a
// set of hand-tuned recipes, builds a chain of blocks from it and varies it, so rolls
// sound designed and not just random. It rolls how many LFOs and envelopes there are,
// and which, too.
//
// A locked chain, or any locked module, keeps base's chain: then only the settings of
// the modules that aren't locked are rolled, and every cable stays. Locked sources come
// through untouched, and so do those a locked module is moved by. Never allocates, so
// the audio thread can roll too.
Patch makeRoll (int number, const Patch& base, const Locks&, const RollSettings& = {});

// New settings for a single module, which keeps its kind, place and cables.
Patch rollModule (int number, const Patch& base, int slot, const RollSettings& = {});

// New settings for one source.
Patch rollSource (int number, const Patch& base, int index);

// A new order for the first count blocks, never the one they're in: entry i is the slot
// of the block that goes to place i. For reorderModules.
std::array<int, maxModules> shuffledOrder (int count, uint64_t seed);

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
