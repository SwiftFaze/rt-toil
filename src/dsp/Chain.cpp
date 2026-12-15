#include "Chain.h"

#include <cmath>

namespace toil
{

template <typename Action>
void Chain::withBlock (Block b, Action&& action)
{
    switch (b)
    {
        case Block::Cuts:     action (cuts); break;
        case Block::Databend: action (databend); break;
        case Block::Grains:   action (grains); break;
        case Block::Spectral: action (spectral); break;
        case Block::Metal:    action (metal); break;
    }
}

void Chain::prepare (double sampleRate)
{
    for (int b = 0; b < numBlocks; ++b)
        withBlock ((Block) b, [&] (auto& block) { block.prepare (sampleRate); });
    leveller.prepare (sampleRate);
    reorder.prepare (sampleRate, 0.006);
    levelCoeff = 1.0f - std::exp (-1.0f / (float) (sampleRate * 0.004));
}

void Chain::start (const Patch& patch, uint64_t newSeed, int64_t position, const History* newSource)
{
    seed = newSeed;
    source = newSource;
    order = patch.order;
    knobs = patch.value;
    leveller.reset();
    reorder.reset();
    for (size_t b = 0; b < (size_t) numBlocks; ++b)
    {
        wanted[b] = level[b] = patch.on[b] ? 1.0f : 0.0f;
        awake[b] = patch.on[b];
        if (awake[b])
            withBlock ((Block) b, [&] (auto& block)
            {
                block.update (knobs);
                block.start (hashOf (seed, b, 1), position, source);
            });
    }
}

void Chain::resync (uint64_t newSeed)
{
    seed = newSeed;
    for (size_t b = 0; b < (size_t) numBlocks; ++b)
        withBlock ((Block) b, [&] (auto& block) { block.resync (hashOf (seed, b, 2)); });
}

void Chain::update (const std::array<Block, numBlocks>& newOrder, const BlockLevels& levels, const KnobValues& values)
{
    if (newOrder != order)
    {
        order = newOrder;
        reorder.arm();
    }
    wanted = levels;
    knobs = values;
    for (size_t b = 0; b < (size_t) numBlocks; ++b)
        if (awake[b])
            withBlock ((Block) b, [&] (auto& block) { block.update (knobs); });
}

Frame Chain::process (Frame in, int64_t position, Context& context)
{
    auto x = in;
    for (const auto id : order)
    {
        const auto b = (size_t) id;
        auto& amount = level[b];
        amount += (wanted[b] - amount) * levelCoeff;
        if (std::abs (wanted[b] - amount) < 1.0e-4f)
            amount = wanted[b];

        if (amount == 0.0f)
        {
            awake[b] = false; // costs nothing while switched off
            continue;
        }
        withBlock (id, [&] (auto& block)
        {
            if (! awake[b])
            {
                awake[b] = true;
                block.update (knobs);
                block.start (hashOf (seed, b, 3), position, source);
            }
            const auto before = x;
            x = mixFrames (x, block.process (x, context), amount);
            const auto d = x - before;
            changed[b] += d.l * d.l + d.r * d.r;
            present[b] += before.l * before.l + before.r * before.r + x.l * x.l + x.r * x.r;
        });
    }
    return leveller.process (reorder.process (x), in);
}

BlockActivity Chain::takeActivity()
{
    BlockActivity out {};
    for (size_t b = 0; b < out.size(); ++b)
    {
        // Against the average of what went in and what came out, so silencing the
        // sound and replacing it both count fully. Near silence counts as nothing.
        const auto reference = present[b] * 0.5f;
        out[b] = reference > 1.0e-6f ? std::min (1.0f, std::sqrt (changed[b] / reference)) : 0.0f;
        changed[b] = present[b] = 0.0f;
    }
    return out;
}

} // namespace toil
