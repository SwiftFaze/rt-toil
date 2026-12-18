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
        case Block::Feedback:   action (u.feedback); break;
        case Block::Roll:       action (u.roll); break;
        case Block::Sieve:      action (u.sieve); break;
        case Block::Dive:       action (u.dive); break;
        case Block::Split:      action (u.split); break;
        case Block::Code:       action (u.code); break;
        case Block::Rewind:     action (u.rewind); break;
        case Block::Spiral:     action (u.spiral); break;
        case Block::Ott:        action (u.ott); break;
        case Block::Boost:      action (u.boost); break;
        case Block::Switch:     action (u.switcher); break;
        case Block::Mix:        action (u.mix); break;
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
    outputs.fill ({});
    end = {};
    route (patch);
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

void Chain::route (const Patch& patch)
{
    for (int s = 0; s < count; ++s)
    {
        auto& slot = slots[(size_t) s];
        const auto& m = patch.module (s);
        slot.input = blockOf (m.input) >= s ? previousBlock : m.input;
        slot.second = ! hasSecondInput (m.type) ? dryInput : blockOf (m.second) >= s ? previousBlock : m.second;
        slot.from = blockOf (m.from) >= count ? chainEnd : m.from;
        slot.heard = true;
    }
    for (int s = 0; s < count; ++s)
    {
        const auto& slot = slots[(size_t) s];
        for (const auto in : { slot.input, slot.second })
        {
            const auto taken = in == previousBlock ? s - 1 : blockOf (in);
            if (taken >= 0)
                slots[(size_t) taken].heard = false;
        }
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
    route (shape); // cables can change while it plays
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
    context.outputs = outputs.data();
    context.end = end;
    for (size_t s = 0; s < (size_t) count; ++s)
    {
        auto& slot = slots[s];
        const auto feed = [&] (Route r)
        {
            return r == dryInput ? in : r == previousBlock ? (s == 0 ? in : outputs[s - 1]) : outputs[(size_t) blockOf (r)];
        };
        auto x = feed (slot.input);
        context.second = feed (slot.second);
        outputs[s] = x;
        auto& amount = slot.level;
        amount += (slot.wanted - amount) * levelCoeff;
        if (std::abs (slot.wanted - amount) < 1.0e-4f)
            amount = slot.wanted;

        if (amount == 0.0f)
        {
            slot.awake = false; // costs nothing while switched off
            continue;
        }
        context.from = blockOf (slot.from);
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
        outputs[s] = x;
    }

    // Every block nothing else takes from goes to the end, mixed at an even loudness.
    Frame sum;
    int heard = 0;
    for (size_t s = 0; s < (size_t) count; ++s)
        if (slots[s].heard)
        {
            sum = sum + outputs[s];
            ++heard;
        }
    end = heard == 0 ? in : heard == 1 ? sum : sum * (1.0f / std::sqrt ((float) heard));
    return leveller.process (end, in);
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
