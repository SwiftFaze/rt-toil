#pragma once

#include "Blocks.h"
#include "Dynamics.h"
#include "Modules.h"
#include "Mutations.h"
#include "Scope.h"

#include <array>
#include <memory>

namespace toil
{

using ModuleLevels = std::array<float, maxModules>;     // how much of each module is in the path
using ModuleKnobs = std::array<KnobValues, maxModules>; // each module's knobs, after their movers

// The modules of a patch in order, followed by level matching. Each of its eight slots
// can play any kind of module, so a new chain never allocates. The engine keeps two, so
// one sound can turn into another.
class Chain
{
public:
    // memorySeconds is how far back the longest module may reach.
    void prepare (double sampleRate, double memorySeconds);
    void start (const Patch&, uint64_t seed, int64_t position, const History* source);
    void resync (uint64_t seed);

    // shape must have the same modules, in the same order, as the patch it started with.
    void update (const Patch& shape, const ModuleLevels&, const ModuleKnobs&);
    Frame process (Frame in, int64_t position, Context&);

    // Whether it's playing the same kinds of module in the same order as patch.
    bool fits (const Patch&) const;

    // How much each module has changed the sound since the last call, and what kind it is.
    ModuleActivity takeActivity();
    const std::array<Block, maxModules>& types() const { return type; }
    int size() const { return count; }
    const std::array<Frame, maxModules>& blockOutputs() const { return outputs; } // as of the last sample

private:
    struct Units
    {
        Cuts cuts;
        Databend databend;
        Grains grains;
        Spectral spectral;
        Metal metal;
        Vca vca;
        Distortion distortion;
        Delay delay;
        Slow slow;
        Feedback feedback;
        Roll roll;
        Sieve sieve;
        Dive dive;
        Split split;
        Code code;
        Rewind rewind;
        Spiral spiral;
        OttBlock ott;
        Boost boost;
        Switch switcher;
        Mix mix;
    };

    struct Slot
    {
        Memory memory; // shared by whichever module the slot is playing
        std::unique_ptr<Units> units;
        float wanted = 0.0f, level = 0.0f;
        bool awake = false;
        KnobValues knobs {};
        Switches switches {};
        Route input = previousBlock, second = dryInput, from = chainEnd;
        bool heard = true; // nothing later takes its sound, so it goes to the end
        float changed = 0.0f, present = 0.0f;
    };

    void route (const Patch&);

    template <typename Action>
    void withModule (size_t slot, Action&&);

    std::array<Slot, maxModules> slots;
    std::array<Block, maxModules> type {};
    std::array<Frame, maxModules> outputs {};
    Frame end;
    int count = 0;
    Leveller leveller;
    uint64_t seed = 1;
    const History* source = nullptr;
    float levelCoeff = 0.01f;
};

} // namespace toil
