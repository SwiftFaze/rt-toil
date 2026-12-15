#include "Roll.h"

#include <algorithm>
#include <cmath>

namespace toil
{

namespace
{

struct Span { float low, high; };

using B = Block;
using K = Knob;

struct KnobRange
{
    K knob;
    Span span;
};

struct Recipe
{
    std::array<float, numBlocks> chance; // of Cuts, Databend, Grains, Spectral, Metal being on
    std::array<B, numBlocks> order;
    float movement; // chance of each knob moving by itself
    std::array<KnobRange, 12> ranges;    // knobs not listed use usualRanges
};

constexpr std::array<Span, numKnobs> usualRanges {{
    { 0.1f, 0.65f }, { 0.2f, 0.9f }, { 0.0f, 0.5f }, { 0.1f, 0.8f }, { 0.0f, 0.5f },
    { 0.3f, 0.9f }, { 0.15f, 0.8f }, { 0.0f, 1.0f }, { 0.0f, 0.5f },
    { 0.1f, 0.8f }, { 0.35f, 0.9f }, { 0.1f, 0.8f }, { 0.3f, 0.7f }, { 0.0f, 0.8f },
    { 0.2f, 0.8f }, { 0.0f, 0.7f }, { 0.35f, 0.65f },
    { 0.1f, 0.8f }, { 0.15f, 0.7f }, { 0.0f, 1.0f }, { 0.0f, 0.5f }, { 0.55f, 1.0f },
}};

constexpr std::array<B, 5> cutsFirst { B::Cuts, B::Databend, B::Grains, B::Spectral, B::Metal };
constexpr std::array<B, 5> cutsLast { B::Grains, B::Spectral, B::Metal, B::Databend, B::Cuts };
constexpr std::array<B, 5> bendFirst { B::Databend, B::Cuts, B::Spectral, B::Grains, B::Metal };
constexpr std::array<B, 5> grainsFirst { B::Grains, B::Cuts, B::Databend, B::Metal, B::Spectral };
constexpr std::array<B, 5> metalFirst { B::Metal, B::Databend, B::Cuts, B::Grains, B::Spectral };

constexpr Recipe recipes[] {
    // Shrapnel: frantic edits, some of them bent
    { { 1.0f, 0.5f, 0.2f, 0.15f, 0.15f }, cutsFirst, 0.35f, {{
        { K::CutLength, { 0.0f, 0.35f } }, { K::CutStutter, { 0.5f, 1.0f } }, { K::CutSilence, { 0.15f, 0.6f } },
        { K::CutJump, { 0.2f, 0.8f } }, { K::CutPitch, { 0.0f, 0.55f } } }} },
    // Hard edit: long cuts, big gaps
    { { 1.0f, 0.3f, 0.15f, 0.3f, 0.3f }, cutsFirst, 0.2f, {{
        { K::CutLength, { 0.3f, 0.6f } }, { K::CutStutter, { 0.4f, 0.8f } }, { K::CutSilence, { 0.4f, 0.75f } },
        { K::CutPitch, { 0.1f, 0.6f } }, { K::MetalRing, { 0.4f, 0.8f } } }} },
    // Dial-up: the codec falling over
    { { 0.6f, 1.0f, 0.2f, 0.3f, 0.1f }, bendFirst, 0.4f, {{
        { K::BendType, { 0.27f, 0.48f } }, { K::BendDamage, { 0.45f, 1.0f } }, { K::BendCrush, { 0.0f, 0.4f } } }} },
    // Scratched disc
    { { 0.6f, 1.0f, 0.25f, 0.15f, 0.2f }, bendFirst, 0.35f, {{
        { K::BendType, { 0.52f, 0.73f } }, { K::BendDamage, { 0.5f, 1.0f } }, { K::BendBlock, { 0.25f, 0.9f } } }} },
    // Torn file: samples in the wrong order
    { { 0.5f, 1.0f, 0.3f, 0.25f, 0.2f }, bendFirst, 0.4f, {{
        { K::BendType, { 0.77f, 1.0f } }, { K::BendDamage, { 0.4f, 0.95f } }, { K::BendBlock, { 0.3f, 0.9f } },
        { K::BendCrush, { 0.0f, 0.3f } } }} },
    // Bit rot
    { { 0.7f, 1.0f, 0.15f, 0.2f, 0.15f }, cutsFirst, 0.4f, {{
        { K::BendType, { 0.0f, 0.23f } }, { K::BendDamage, { 0.5f, 1.0f } }, { K::BendBlock, { 0.0f, 0.7f } },
        { K::BendCrush, { 0.1f, 0.85f } } }} },
    // Swarm: tiny scattered grains
    { { 0.4f, 0.35f, 1.0f, 0.2f, 0.2f }, grainsFirst, 0.45f, {{
        { K::GrainSize, { 0.0f, 0.45f } }, { K::GrainDensity, { 0.45f, 1.0f } }, { K::GrainSpray, { 0.3f, 1.0f } },
        { K::GrainPitch, { 0.1f, 0.9f } } }} },
    // Geiger: sparse grains, mostly gaps
    { { 0.35f, 0.5f, 1.0f, 0.2f, 0.55f }, grainsFirst, 0.45f, {{
        { K::GrainSize, { 0.0f, 0.4f } }, { K::GrainDensity, { 0.1f, 0.35f } }, { K::GrainSpray, { 0.3f, 1.0f } },
        { K::GrainPitch, { 0.2f, 0.8f } }, { K::MetalRing, { 0.1f, 0.5f } } }} },
    // Taffy: stretched flat, then cut up
    { { 0.8f, 0.3f, 1.0f, 0.4f, 0.15f }, cutsLast, 0.35f, {{
        { K::GrainSize, { 0.4f, 0.85f } }, { K::GrainDensity, { 0.5f, 0.85f } }, { K::GrainStretch, { 0.5f, 1.0f } },
        { K::GrainSpray, { 0.0f, 0.35f } }, { K::CutLength, { 0.05f, 0.5f } } }} },
    // Shards: frozen slivers of spectrum
    { { 0.75f, 0.25f, 0.2f, 1.0f, 0.1f }, cutsLast, 0.45f, {{
        { K::SpecFreeze, { 0.5f, 1.0f } }, { K::SpecSmear, { 0.0f, 0.4f } },
        { K::SpecShift, { 0.2f, 0.8f } }, { K::CutLength, { 0.0f, 0.45f } } }} },
    // Ghost: everything washed out
    { { 0.35f, 0.25f, 0.5f, 1.0f, 0.2f }, cutsLast, 0.4f, {{
        { K::SpecSmear, { 0.5f, 1.0f } }, { K::SpecFreeze, { 0.0f, 0.6f } }, { K::SpecShift, { 0.1f, 0.9f } },
        { K::GrainStretch, { 0.3f, 0.9f } } }} },
    // Machine shop
    { { 0.85f, 0.4f, 0.2f, 0.15f, 1.0f }, cutsFirst, 0.45f, {{
        { K::MetalNote, { 0.05f, 0.7f } }, { K::MetalRing, { 0.15f, 0.55f } }, { K::MetalMaterial, { 0.5f, 1.0f } },
        { K::MetalFm, { 0.1f, 0.7f } }, { K::CutLength, { 0.0f, 0.4f } } }} },
    // Robot throat: low, short and heavily modulated
    { { 0.5f, 0.35f, 0.3f, 0.4f, 1.0f }, metalFirst, 0.6f, {{
        { K::MetalNote, { 0.0f, 0.35f } }, { K::MetalRing, { 0.0f, 0.4f } }, { K::MetalFm, { 0.35f, 0.9f } },
        { K::SpecShift, { 0.15f, 0.85f } } }} },
    // Modem: grains so short they turn into tones
    { { 0.6f, 0.7f, 1.0f, 0.1f, 0.15f }, grainsFirst, 0.6f, {{
        { K::GrainSize, { 0.0f, 0.15f } }, { K::GrainDensity, { 0.3f, 0.7f } }, { K::GrainPitch, { 0.0f, 1.0f } },
        { K::GrainSpray, { 0.0f, 0.4f } }, { K::BendType, { 0.0f, 0.25f } } }} },
    // Collapse: everything at once
    { { 1.0f, 0.9f, 0.8f, 0.7f, 0.6f }, bendFirst, 0.5f, {{
        { K::CutLength, { 0.0f, 0.5f } }, { K::BendDamage, { 0.5f, 1.0f } } }} },
};

constexpr int numRecipes = (int) (sizeof (recipes) / sizeof (recipes[0]));

Span rangeFor (const Recipe& recipe, size_t knob)
{
    for (const auto& r : recipe.ranges)
        if ((size_t) r.knob == knob && r.span.high > 0.0f)
            return r.span;
    return usualRanges[knob];
}

void rollKnob (Patch& patch, size_t knob, const Recipe& recipe, Rng& rng)
{
    const auto span = rangeFor (recipe, knob);
    auto value = mapping::lerp (span.low, span.high, rng.uniform());
    if (rng.uniform() < 0.1f)
        value = rng.uniform(); // the odd knob ignores the recipe
    if (knob == (size_t) K::CutSilence)
        value = std::min (value, 0.8f);
    patch.value[knob] = value;

    patch.mover[knob] = Mover::None;
    patch.amount[knob] = 0.0f;
    if (rng.uniform() < recipe.movement)
    {
        const auto pick = rng.uniform();
        patch.mover[knob] = pick < 0.225f ? Mover::Lfo2 : pick < 0.45f ? Mover::Lfo4
                           : pick < 0.635f ? Mover::Lfo1 : pick < 0.82f ? Mover::Lfo3 : Mover::Envelope;
        patch.amount[knob] = 0.1f + 0.75f * rng.uniform() * rng.uniform();
    }
}

// Glitch leans on random and hard-edged shapes, and on the beat.
void rollLfos (Patch& patch, Rng& rng)
{
    using S = LfoShape;
    for (auto& lfo : patch.lfo)
    {
        const auto pick = rng.uniform();
        lfo.shape = pick < 0.25f ? S::SampleHold : pick < 0.42f ? S::SmoothRandom : pick < 0.57f ? S::Square
                  : pick < 0.69f ? S::SawDown : pick < 0.79f ? S::SawUp : pick < 0.9f ? S::Sine : S::Triangle;
        lfo.sync = rng.uniform() < 0.6f;
        const auto where = rng.uniform();
        lfo.rate = lfo.sync ? ((float) std::min (10, 3 + (int) (where * 8.0f)) + 0.5f) / (float) mapping::numDivisions
                            : mapping::lerp (0.3f, 0.85f, where);
        lfo.smooth = rng.uniform() < 0.5f ? 0.0f : 0.6f * rng.uniform();
        lfo.phase = rng.uniform() < 0.5f ? 0.0f : rng.uniform();
    }
    patch.envelope.attack = rng.uniform() < 0.6f ? 0.0f : 0.5f * rng.uniform();
    patch.envelope.release = mapping::lerp (0.2f, 0.7f, rng.uniform());
    patch.envelope.threshold = rng.uniform() < 0.5f ? 0.0f : mapping::lerp (0.2f, 0.6f, rng.uniform());
}

// Takes the LFOs of patch part of the way to target's. Whether each is switched on is
// yours, so that stays.
void blendLfos (Patch& patch, const Patch& target, float range, const std::array<bool, numLfoPanes>& locked, Rng& rng)
{
    const auto full = range >= 0.999f;
    for (size_t i = 0; i < patch.lfo.size(); ++i)
    {
        const auto swap = rng.uniform() < range * range;
        if (locked[i])
            continue;
        auto& lfo = patch.lfo[i];
        const auto& to = target.lfo[i];
        if (full || swap)
        {
            const auto on = lfo.on;
            lfo = to;
            lfo.on = on;
            continue;
        }
        lfo.smooth += (to.smooth - lfo.smooth) * range;
        lfo.phase += (to.phase - lfo.phase) * range;
        if (lfo.sync == to.sync)
            lfo.rate += (to.rate - lfo.rate) * range;
    }
    if (! locked[(size_t) numLfos])
    {
        auto& envelope = patch.envelope;
        if (full)
        {
            const auto on = envelope.on;
            envelope = target.envelope;
            envelope.on = on;
        }
        else
        {
            envelope.attack += (target.envelope.attack - envelope.attack) * range;
            envelope.release += (target.envelope.release - envelope.release) * range;
            envelope.threshold += (target.envelope.threshold - envelope.threshold) * range;
        }
    }
}

Patch fullRoll (int number)
{
    Rng rng (hashOf ((uint64_t) number, 101, 0));
    const auto& recipe = recipes[rng.range (0, numRecipes - 1)];

    Patch patch;
    patch.number = number;
    patch.order = recipe.order;
    for (int swaps = rng.range (0, 2); swaps > 0; --swaps)
        std::swap (patch.order[(size_t) rng.range (0, numBlocks - 1)], patch.order[(size_t) rng.range (0, numBlocks - 1)]);
    for (size_t b = 0; b < patch.on.size(); ++b)
        patch.on[b] = rng.uniform() < recipe.chance[b];
    for (size_t k = 0; k < patch.value.size(); ++k)
        rollKnob (patch, k, recipe, rng);
    Rng lfoRng (hashOf ((uint64_t) number, 104, 0));
    rollLfos (patch, lfoRng);
    return patch;
}

// Takes one block of patch from base, part of the way to target.
void blendBlock (Patch& patch, const Patch& target, float range, Block block, Rng& rng)
{
    const auto b = (size_t) block;
    if (range >= 0.999f || rng.uniform() < range * range)
        patch.on[b] = target.on[b];

    const auto& info = blockInfo[b];
    for (int i = 0; i < info.knobCount; ++i)
    {
        const auto k = (size_t) (info.firstKnob + i);
        if (range >= 0.999f)
        {
            patch.value[k] = target.value[k];
            patch.mover[k] = target.mover[k];
            patch.amount[k] = target.amount[k];
            continue;
        }
        if (rng.uniform() < 0.4f + 0.6f * range)
            patch.value[k] += (target.value[k] - patch.value[k]) * range * (0.5f + 0.5f * rng.uniform());
        if (rng.uniform() < range * range)
        {
            patch.mover[k] = target.mover[k];
            patch.amount[k] = target.amount[k];
        }
    }
}

} // namespace

Patch makeRoll (int number, const Patch& base, float range, const Locks& locks)
{
    const auto target = fullRoll (number);
    Rng rng (hashOf ((uint64_t) number, 102, 0));

    auto patch = base;
    patch.number = number;
    for (int b = 0; b < numBlocks; ++b)
        if (! locks.block[(size_t) b])
            blendBlock (patch, target, range, (Block) b, rng);
    if (range >= 0.999f || rng.uniform() < range * range)
        patch.order = target.order;

    // Something has to be switched on, or the roll would do nothing.
    if (std::none_of (patch.on.begin(), patch.on.end(), [] (bool on) { return on; }))
        for (size_t b = 0; b < patch.on.size(); ++b)
            if (! locks.block[b] && target.on[b])
                patch.on[b] = true;

    Rng lfoRng (hashOf ((uint64_t) number, 105, 0));
    blendLfos (patch, target, range, locks.lfo, lfoRng);
    return patch;
}

Patch rollBlock (int number, const Patch& base, float range, Block block)
{
    auto patch = base;
    auto target = fullRoll (number);
    target.on[(size_t) block] = true; // rolling a block means wanting to hear it
    Rng rng (hashOf ((uint64_t) number, 103, (uint64_t) block));
    blendBlock (patch, target, range, block, rng);
    patch.on[(size_t) block] = true;
    return patch;
}

Patch rollLfo (int number, const Patch& base, float range, int pane)
{
    auto patch = base;
    std::array<bool, numLfoPanes> locked;
    locked.fill (true);
    locked[(size_t) std::clamp (pane, 0, numLfos)] = false;
    Rng rng (hashOf ((uint64_t) number, 106, (uint64_t) pane));
    blendLfos (patch, fullRoll (number), range, locked, rng);
    return patch;
}

//==============================================================================

void RollTester::prepare (double sampleRate)
{
    engine.prepare (sampleRate);

    // Two beats of kick, snare and bass: enough to show what a roll does.
    const auto length = (size_t) (sampleRate * 0.8);
    probe.left.resize (length);
    Rng rng (4);
    for (size_t i = 0; i < length; ++i)
    {
        const auto t = (float) ((double) i / sampleRate);
        const auto hit = std::fmod (t, 0.2f);
        const auto kick = std::exp (-hit * 18.0f) * std::sin (6.2831853f * (50.0f * hit + 4.0f * (1.0f - std::exp (-hit * 50.0f))));
        const auto snare = t > 0.2f && std::fmod (t, 0.4f) > 0.2f ? std::exp (-hit * 25.0f) * rng.bipolar() : 0.0f;
        const auto bass = std::tanh (3.0f * std::sin (6.2831853f * 82.0f * t));
        probe.left[i] = 0.4f * kick + 0.3f * snare + 0.2f * bass;
    }
    probe.right = probe.left;
}

RollTester::Verdict RollTester::test (const Patch& patch, const SampleData* excerpt)
{
    // A silent excerpt can't show anything, so fall back on the probe.
    const auto audible = [this] (const SampleData& s)
    {
        const auto end = s.left.begin() + (std::ptrdiff_t) std::min (s.size(), probe.size());
        return std::any_of (s.left.begin(), end, [] (float v) { return std::abs (v) > 0.01f; });
    };
    const auto& source = excerpt != nullptr && audible (*excerpt) ? *excerpt : probe;
    const auto length = std::min (source.size(), probe.size());
    const auto repeats = 2; // the first pass fills the histories
    Settings settings;
    settings.patch = patch;
    settings.ott = 0.0f;

    engine.reset();
    double sourcePower = 1.0e-12, wetPower = 0.0, shared = 0.0;
    for (int pass = 0; pass < repeats; ++pass)
    {
        left.assign (source.left.begin(), source.left.begin() + (std::ptrdiff_t) length);
        right.assign (source.right.begin(), source.right.begin() + (std::ptrdiff_t) length);
        engine.process (left.data(), right.data(), (int) length, settings, {});
        if (pass < repeats - 1)
            continue;
        for (size_t i = 0; i < length; ++i)
        {
            sourcePower += (double) source.left[i] * source.left[i];
            wetPower += (double) left[i] * left[i];
            shared += (double) source.left[i] * left[i];
        }
    }

    Verdict verdict;
    verdict.level = (float) (10.0 * std::log10 ((wetPower + 1.0e-12) / sourcePower));
    verdict.change = (float) (1.0 - std::abs (shared) / std::sqrt (sourcePower * (wetPower + 1.0e-12)));
    return verdict;
}

} // namespace toil
