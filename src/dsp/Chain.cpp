#include "Chain.h"

#include <cmath>

namespace toil
{

template <typename Action>
void Chain::withModule (size_t slot, Action&& action)
{
    auto& u = *slots[slot].units;
    switch (type[slot])
    {
        case Block::Cuts:       action (u.cuts); break;
        case Block::Databend:   action (u.databend); break;
        case Block::Grains:     action (u.grains); break;
        case Block::Spectral:   action (u.spectral); break;
        case Block::Metal:      action (u.metal); break;
        case Block::Vca:        action (u.vca); break;
        case Block::Distortion: action (u.distortion); break;
        case Block::Delay:      action (u.delay); break;
        case Block::Slow:       action (u.slow); break;
    }
}

void Chain::prepare (double sampleRate, double memorySeconds)
{
    const auto size = Memory::sizeFor (sampleRate, memorySeconds);
    for (size_t s = 0; s < slots.size(); ++s)
    {
        auto& slot = slots[s];
        if (slot.memory.left.size() != size)
            slot.memory.allocate (size);
        if (slot.units == nullptr)
            slot.units = std::make_unique<Units>();
        for (int t = 0; t < numBlockTypes; ++t)
        {
            type[s] = (Block) t;
            withModule (s, [&] (auto& m) { m.prepare (sampleRate, slot.memory); });
        }
    }
    type.fill (Block::Cuts);
    count = 0;
    leveller.prepare (sampleRate);
    levelCoeff = 1.0f - std::exp (-1.0f / (float) (sampleRate * 0.004));
}

void Chain::start (const Patch& patch, uint64_t newSeed, int64_t position, const History* newSource)
{
    seed = newSeed;
    source = newSource;
    count = patch.count;
    leveller.reset();
    for (size_t s = 0; s < (size_t) count; ++s)
    {
        const auto& m = patch.module ((int) s);
        auto& slot = slots[s];
        type[s] = m.type;
        slot.knobs = m.value;
        slot.switches = m.switches;
        slot.wanted = slot.level = m.on ? 1.0f : 0.0f;
        slot.awake = m.on;
        slot.changed = slot.present = 0.0f;
        if (slot.awake)
            withModule (s, [&] (auto& module)
            {
                module.update (slot.knobs, slot.switches);
                module.start (hashOf (seed, s, 1), position, source);
            });
    }
}

void Chain::resync (uint64_t newSeed)
{
    seed = newSeed;
    for (size_t s = 0; s < (size_t) count; ++s)
        withModule (s, [&] (auto& module) { module.resync (hashOf (seed, s, 2)); });
}

bool Chain::fits (const Patch& patch) const
{
    if (patch.count != count)
        return false;
    for (int s = 0; s < count; ++s)
        if (patch.module (s).type != type[(size_t) s])
            return false;
    return true;
}

void Chain::update (const Patch& shape, const ModuleLevels& levels, const ModuleKnobs& values)
{
    for (size_t s = 0; s < (size_t) count; ++s)
    {
        auto& slot = slots[s];
        slot.wanted = levels[s];
        slot.knobs = values[s];
        slot.switches = shape.module ((int) s).switches;
        if (slot.awake)
            withModule (s, [&] (auto& module) { module.update (slot.knobs, slot.switches); });
    }
}

Frame Chain::process (Frame in, int64_t position, Context& context)
{
    auto x = in;
    for (size_t s = 0; s < (size_t) count; ++s)
    {
        auto& slot = slots[s];
        auto& amount = slot.level;
        amount += (slot.wanted - amount) * levelCoeff;
        if (std::abs (slot.wanted - amount) < 1.0e-4f)
            amount = slot.wanted;

        if (amount == 0.0f)
        {
            slot.awake = false; // costs nothing while switched off
            continue;
        }
        withModule (s, [&] (auto& module)
        {
            if (! slot.awake)
            {
                slot.awake = true;
                module.update (slot.knobs, slot.switches);
                module.start (hashOf (seed, s, 3), position, source);
            }
            const auto before = x;
            x = mixFrames (x, module.process (x, context), amount);
            const auto d = x - before;
            slot.changed += d.l * d.l + d.r * d.r;
            slot.present += before.l * before.l + before.r * before.r + x.l * x.l + x.r * x.r;
        });
    }
    return leveller.process (x, in);
}

ModuleActivity Chain::takeActivity()
{
    ModuleActivity out {};
    for (size_t s = 0; s < (size_t) count; ++s)
    {
        // Against the average of what went in and what came out, so silencing the
        // sound and replacing it both count fully. Near silence counts as nothing.
        auto& slot = slots[s];
        const auto reference = slot.present * 0.5f;
        out[s] = reference > 1.0e-6f ? std::min (1.0f, std::sqrt (slot.changed / reference)) : 0.0f;
        slot.changed = slot.present = 0.0f;
    }
    return out;
}

} // namespace toil
