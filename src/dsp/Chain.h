#pragma once

#include "Blocks.h"
#include "Dynamics.h"
#include "Scope.h"

#include <array>

namespace toil
{

using BlockLevels = std::array<float, numBlocks>; // how much of each block is in the path

// The five blocks in some order, followed by level matching. The engine keeps two, so
// one sound can turn into another.
class Chain
{
public:
    void prepare (double sampleRate);
    void start (const Patch&, uint64_t seed, int64_t position, const History* source);
    void resync (uint64_t seed);

    void update (const std::array<Block, numBlocks>& order, const BlockLevels&, const KnobValues&);
    Frame process (Frame in, int64_t position, Context&);

    // How much each block has changed the sound since the last call.
    BlockActivity takeActivity();

private:
    template <typename Action>
    void withBlock (Block, Action&&);

    Cuts cuts;
    Databend databend;
    Grains grains;
    Spectral spectral;
    Metal metal;
    Leveller leveller;
    Declick reorder;

    std::array<Block, numBlocks> order {};
    BlockLevels wanted {}, level {};
    std::array<bool, numBlocks> awake {};
    KnobValues knobs {};
    uint64_t seed = 1;
    const History* source = nullptr;
    float levelCoeff = 0.01f;
    std::array<float, numBlocks> changed {}, present {};
};

} // namespace toil
