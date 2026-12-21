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

// A recipe: how likely each kind of module is, the order they go in, how much moves by
// itself, and where some knobs sit.
struct Recipe
{
    std::array<float, numBlockTypes> chance; // by Block
    std::array<B, numBlockTypes> order;
    float movement; // chance of each knob moving by itself
    std::array<KnobRange, 12> ranges;    // knobs not listed use usualRanges
};

constexpr std::array<Span, numKnobs> usualRanges {{
    { 0.1f, 0.65f }, { 0.2f, 0.9f }, { 0.0f, 0.5f }, { 0.1f, 0.8f }, { 0.0f, 0.5f },              // Cuts
    { 0.3f, 0.9f }, { 0.15f, 0.8f }, { 0.0f, 1.0f }, { 0.0f, 0.5f },                              // Databend
    { 0.1f, 0.8f }, { 0.35f, 0.9f }, { 0.1f, 0.8f }, { 0.3f, 0.7f }, { 0.0f, 0.8f },              // Grains
    { 0.2f, 0.8f }, { 0.0f, 0.7f }, { 0.35f, 0.65f },                                             // Spectral
    { 0.1f, 0.8f }, { 0.15f, 0.7f }, { 0.0f, 1.0f }, { 0.0f, 0.5f }, { 0.85f, 1.0f },             // Metal
    { 0.7f, 1.0f },                                                                               // VCA
    { 0.0f, 1.0f }, { 0.25f, 0.8f }, { 0.0f, 1.0f }, { 0.3f, 0.7f }, { 0.35f, 0.65f },            // Distortion
    { 0.3f, 0.7f }, { 0.35f, 0.75f }, { 0.6f, 1.0f },
    { 0.1f, 0.7f }, { 0.2f, 0.8f }, { 0.0f, 1.0f }, { 0.0f, 0.6f }, { 0.0f, 0.6f },               // Delay
    { 0.0f, 0.4f }, { 0.3f, 0.7f }, { 0.25f, 0.6f },
    { 0.3f, 1.0f }, { 0.0f, 1.0f }, { 0.0f, 0.6f }, { 0.85f, 1.0f },                              // Slow
    { 0.45f, 0.85f }, { 0.05f, 0.6f }, { 0.25f, 0.75f }, { 0.0f, 0.6f },                          // Feedback
    { 0.4f, 0.8f }, { 0.15f, 0.7f }, { 0.55f, 1.0f }, { 0.3f, 0.8f }, { 0.0f, 0.5f }, { 0.85f, 1.0f },  // Roll
    { 0.0f, 0.5f }, { 0.0f, 0.6f }, { 0.0f, 0.5f }, { 0.0f, 0.6f }, { 0.7f, 1.0f },                 // Sieve
    { 0.0f, 0.45f }, { 0.15f, 0.7f }, { 0.3f, 0.8f }, { 0.3f, 0.8f }, { 0.8f, 1.0f },               // Dive
    { 0.2f, 0.9f }, { 0.5f, 1.0f }, { 0.1f, 0.8f }, { 0.0f, 0.6f }, { 0.8f, 1.0f },                 // Split
    { 0.2f, 0.8f }, { 0.4f, 0.85f }, { 0.0f, 1.0f }, { 0.2f, 0.8f }, { 0.45f, 0.95f }, { 0.0f, 0.7f }, // Code
    { 0.2f, 0.55f }, { 0.1f, 0.7f }, { 0.1f, 0.8f }, { 0.0f, 0.6f }, { 0.85f, 1.0f },               // Rewind
    { 0.15f, 0.85f }, { 0.3f, 0.85f }, { 0.0f, 0.6f }, { 0.0f, 0.7f }, { 0.35f, 0.8f },             // Spiral
    { 0.25f, 0.7f },                                                                              // OTT
    { 0.1f, 0.5f },                                                                               // Boost
    { 0.3f, 0.85f }, { 0.25f, 0.75f }, { 0.0f, 0.4f },                                            // Switch
    { 0.3f, 0.7f },                                                                               // Mix
}};

// The orders modules go in. Slow tends to come first, Delay last, Distortion after the edits.
constexpr std::array<B, numBlockTypes> cutsFirst { B::Cuts, B::Databend, B::Distortion, B::Grains, B::Spectral, B::Metal, B::Vca, B::Delay, B::Slow };
constexpr std::array<B, numBlockTypes> cutsLast { B::Slow, B::Grains, B::Spectral, B::Metal, B::Databend, B::Distortion, B::Cuts, B::Vca, B::Delay };
constexpr std::array<B, numBlockTypes> bendFirst { B::Databend, B::Cuts, B::Spectral, B::Grains, B::Distortion, B::Metal, B::Vca, B::Delay, B::Slow };
constexpr std::array<B, numBlockTypes> grainsFirst { B::Grains, B::Cuts, B::Databend, B::Metal, B::Spectral, B::Distortion, B::Vca, B::Delay, B::Slow };
constexpr std::array<B, numBlockTypes> metalFirst { B::Metal, B::Databend, B::Distortion, B::Cuts, B::Grains, B::Spectral, B::Vca, B::Delay, B::Slow };
constexpr std::array<B, numBlockTypes> slowFirst { B::Slow, B::Cuts, B::Distortion, B::Spectral, B::Grains, B::Databend, B::Metal, B::Vca, B::Delay };

constexpr std::array<B, numBlockTypes> rollFirst { B::Roll, B::Cuts, B::Code, B::Switch, B::Dive, B::Distortion, B::Split, B::Delay };
constexpr std::array<B, numBlockTypes> sieveFirst { B::Sieve, B::Spiral, B::Grains, B::Code, B::Split, B::Feedback, B::Delay, B::Slow };
constexpr std::array<B, numBlockTypes> rewindFirst { B::Rewind, B::Dive, B::Cuts, B::Slow, B::Distortion, B::Split, B::Feedback, B::Delay };

// Chances in Block order: Cuts, Databend, Grains, Spectral, Metal, VCA, Distortion, Delay, Slow,
// then Feedback, Roll, Sieve, Dive, Split, Code, Rewind, Spiral, OTT, Boost, Switch, Mix.
constexpr Recipe recipes[] {
    // Drum roll: beats that run away with themselves
    { { 0.6f, 0.2f, 0.1f, 0.05f, 0.1f, 0.05f, 0.35f, 0.15f, 0.05f, 0.1f, 1.0f, 0.05f, 0.3f, 0.4f, 0.3f, 0.2f, 0.05f, 0.0f, 0.0f, 0.2f },
      rollFirst, 0.35f, {{ { K::RollChance, { 0.35f, 0.75f } }, { K::RollRepeats, { 0.3f, 0.9f } }, { K::RollPitch, { 0.55f, 1.0f } } }} },
    // Glass: a few partials, flickering
    { { 0.4f, 0.2f, 0.3f, 0.2f, 0.2f, 0.05f, 0.1f, 0.35f, 0.1f, 0.3f, 0.1f, 1.0f, 0.1f, 0.3f, 0.3f, 0.05f, 0.4f },
      sieveFirst, 0.45f, {{ { K::SieveKeep, { 0.0f, 0.35f } }, { K::SieveFlicker, { 0.2f, 0.7f } }, { K::SpiralShift, { 0.55f, 0.9f } } }} },
    // Turntablist: grabbed, spun back, dropped in
    { { 0.6f, 0.15f, 0.1f, 0.05f, 0.05f, 0.05f, 0.3f, 0.15f, 0.3f, 0.1f, 0.3f, 0.05f, 0.7f, 0.3f, 0.2f, 1.0f, 0.05f },
      rewindFirst, 0.3f, {{ { K::RewindChance, { 0.3f, 0.6f } }, { K::DiveDepth, { 0.0f, 0.35f } } }} },
    // Data stream: euclidean gates, flipping against the dry sound
    { { 0.5f, 0.4f, 0.1f, 0.1f, 0.2f, 0.05f, 0.3f, 0.2f, 0.05f, 0.15f, 0.2f, 0.2f, 0.1f, 0.5f, 1.0f, 0.05f, 0.15f, 0.0f, 0.0f, 0.8f },
      rollFirst, 0.45f, {{ { K::CodeFilter, { 0.3f, 0.9f } }, { K::SwitchChance, { 0.4f, 0.9f } }, { K::CodeHits, { 0.3f, 0.7f } },
                            { K::SwitchRate, { 0.5f, 0.85f } } }} },
    // Barber pole: everything climbing forever
    { { 0.5f, 0.2f, 0.3f, 0.2f, 0.1f, 0.05f, 0.2f, 0.3f, 0.1f, 0.4f, 0.1f, 0.3f, 0.2f, 0.3f, 0.2f, 0.05f, 1.0f },
      sieveFirst, 0.35f, {{ { K::SpiralFeedback, { 0.6f, 0.95f } }, { K::SpiralWet, { 0.5f, 0.9f } } }} },
    // Howl: the chain eats its own tail
    { { 0.8f, 0.4f, 0.2f, 0.2f, 0.3f, 0.05f, 0.5f, 0.2f, 0.1f, 1.0f, 0.2f, 0.1f, 0.2f, 0.2f, 0.2f, 0.1f, 0.3f },
      cutsFirst, 0.45f, {{ { K::FbAmount, { 0.5f, 0.9f } }, { K::FbDrive, { 0.2f, 0.8f } } }} },
    // Shrapnel: frantic edits, some of them bent, some flipping back to the dry sound
    { { 1.0f, 0.5f, 0.2f, 0.15f, 0.15f, 0.05f, 0.25f, 0.1f, 0.05f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.3f }, cutsFirst, 0.35f, {{
        { K::CutLength, { 0.0f, 0.35f } }, { K::CutStutter, { 0.5f, 1.0f } }, { K::CutSilence, { 0.15f, 0.6f } },
        { K::CutJump, { 0.2f, 0.8f } }, { K::CutPitch, { 0.0f, 0.55f } } }} },
    // Hard edit: long cuts, big gaps
    { { 1.0f, 0.3f, 0.15f, 0.3f, 0.3f, 0.1f, 0.2f, 0.2f, 0.1f }, cutsFirst, 0.2f, {{
        { K::CutLength, { 0.3f, 0.6f } }, { K::CutStutter, { 0.4f, 0.8f } }, { K::CutSilence, { 0.4f, 0.75f } },
        { K::CutPitch, { 0.1f, 0.6f } }, { K::MetalRing, { 0.4f, 0.8f } } }} },
    // Dial-up: the codec falling over
    { { 0.6f, 1.0f, 0.2f, 0.3f, 0.1f, 0.05f, 0.2f, 0.1f, 0.05f }, bendFirst, 0.4f, {{
        { K::BendType, { 0.27f, 0.48f } }, { K::BendDamage, { 0.45f, 1.0f } }, { K::BendCrush, { 0.0f, 0.4f } } }} },
    // Scratched disc
    { { 0.6f, 1.0f, 0.25f, 0.15f, 0.2f, 0.05f, 0.15f, 0.1f, 0.15f }, bendFirst, 0.35f, {{
        { K::BendType, { 0.52f, 0.73f } }, { K::BendDamage, { 0.5f, 1.0f } }, { K::BendBlock, { 0.25f, 0.9f } } }} },
    // Torn file: samples in the wrong order
    { { 0.5f, 1.0f, 0.3f, 0.25f, 0.2f, 0.05f, 0.2f, 0.15f, 0.05f }, bendFirst, 0.4f, {{
        { K::BendType, { 0.77f, 1.0f } }, { K::BendDamage, { 0.4f, 0.95f } }, { K::BendBlock, { 0.3f, 0.9f } },
        { K::BendCrush, { 0.0f, 0.3f } } }} },
    // Bit rot
    { { 0.7f, 1.0f, 0.15f, 0.2f, 0.15f, 0.05f, 0.35f, 0.1f, 0.05f }, cutsFirst, 0.4f, {{
        { K::BendType, { 0.0f, 0.23f } }, { K::BendDamage, { 0.5f, 1.0f } }, { K::BendBlock, { 0.0f, 0.7f } },
        { K::BendCrush, { 0.1f, 0.85f } } }} },
    // Swarm: tiny scattered grains
    { { 0.4f, 0.35f, 1.0f, 0.2f, 0.2f, 0.05f, 0.1f, 0.25f, 0.05f }, grainsFirst, 0.45f, {{
        { K::GrainSize, { 0.0f, 0.45f } }, { K::GrainDensity, { 0.45f, 1.0f } }, { K::GrainSpray, { 0.3f, 1.0f } },
        { K::GrainPitch, { 0.1f, 0.9f } } }} },
    // Geiger: sparse grains, mostly gaps
    { { 0.35f, 0.5f, 1.0f, 0.2f, 0.55f, 0.1f, 0.15f, 0.2f, 0.05f }, grainsFirst, 0.45f, {{
        { K::GrainSize, { 0.0f, 0.4f } }, { K::GrainDensity, { 0.1f, 0.35f } }, { K::GrainSpray, { 0.3f, 1.0f } },
        { K::GrainPitch, { 0.2f, 0.8f } }, { K::MetalRing, { 0.1f, 0.5f } } }} },
    // Taffy: stretched flat, then cut up
    { { 0.8f, 0.3f, 1.0f, 0.4f, 0.15f, 0.05f, 0.1f, 0.15f, 0.25f }, cutsLast, 0.35f, {{
        { K::GrainSize, { 0.4f, 0.85f } }, { K::GrainDensity, { 0.5f, 0.85f } }, { K::GrainStretch, { 0.5f, 1.0f } },
        { K::GrainSpray, { 0.0f, 0.35f } }, { K::CutLength, { 0.05f, 0.5f } } }} },
    // Shards: frozen slivers of spectrum
    { { 0.75f, 0.25f, 0.2f, 1.0f, 0.1f, 0.05f, 0.15f, 0.2f, 0.05f }, cutsLast, 0.45f, {{
        { K::SpecFreeze, { 0.5f, 1.0f } }, { K::SpecSmear, { 0.0f, 0.4f } },
        { K::SpecShift, { 0.2f, 0.8f } }, { K::CutLength, { 0.0f, 0.45f } } }} },
    // Ghost: everything washed out
    { { 0.35f, 0.25f, 0.5f, 1.0f, 0.2f, 0.05f, 0.05f, 0.45f, 0.2f }, cutsLast, 0.4f, {{
        { K::SpecSmear, { 0.5f, 1.0f } }, { K::SpecFreeze, { 0.0f, 0.6f } }, { K::SpecShift, { 0.1f, 0.9f } },
        { K::GrainStretch, { 0.3f, 0.9f } }, { K::DelayDiffusion, { 0.4f, 1.0f } } }} },
    // Machine shop
    { { 0.85f, 0.4f, 0.2f, 0.15f, 1.0f, 0.05f, 0.3f, 0.1f, 0.05f }, cutsFirst, 0.45f, {{
        { K::MetalNote, { 0.05f, 0.7f } }, { K::MetalRing, { 0.15f, 0.55f } }, { K::MetalMaterial, { 0.5f, 1.0f } },
        { K::MetalFm, { 0.1f, 0.7f } }, { K::CutLength, { 0.0f, 0.4f } } }} },
    // Robot throat: low, short and heavily modulated
    { { 0.5f, 0.35f, 0.3f, 0.4f, 1.0f, 0.05f, 0.3f, 0.1f, 0.05f }, metalFirst, 0.6f, {{
        { K::MetalNote, { 0.0f, 0.35f } }, { K::MetalRing, { 0.0f, 0.4f } }, { K::MetalFm, { 0.35f, 0.9f } },
        { K::SpecShift, { 0.15f, 0.85f } } }} },
    // Modem: grains so short they turn into tones
    { { 0.6f, 0.7f, 1.0f, 0.1f, 0.15f, 0.05f, 0.1f, 0.1f, 0.05f }, grainsFirst, 0.6f, {{
        { K::GrainSize, { 0.0f, 0.15f } }, { K::GrainDensity, { 0.3f, 0.7f } }, { K::GrainPitch, { 0.0f, 1.0f } },
        { K::GrainSpray, { 0.0f, 0.4f } }, { K::BendType, { 0.0f, 0.25f } } }} },
    // Collapse: everything at once
    { { 1.0f, 0.9f, 0.8f, 0.7f, 0.6f, 0.1f, 0.5f, 0.3f, 0.1f }, bendFirst, 0.5f, {{
        { K::CutLength, { 0.0f, 0.5f } }, { K::BendDamage, { 0.5f, 1.0f } } }} },
    // Blown: edits into a hard clipper
    { { 1.0f, 0.3f, 0.1f, 0.1f, 0.1f, 0.1f, 1.0f, 0.15f, 0.05f }, cutsFirst, 0.4f, {{
        { K::DistDrive, { 0.5f, 1.0f } }, { K::DistMode, { 0.0f, 0.35f } }, { K::DistPunch, { 0.5f, 0.9f } },
        { K::CutStutter, { 0.4f, 0.9f } } }} },
    // Tar: slowed right down, dark and dirty
    { { 0.4f, 0.2f, 0.25f, 0.35f, 0.1f, 0.05f, 0.6f, 0.2f, 1.0f }, slowFirst, 0.35f, {{
        { K::SlowSpeed, { 0.5f, 1.0f } }, { K::SlowRamp, { 0.0f, 0.4f } }, { K::DistTone, { 0.0f, 0.35f } },
        { K::DistDrive, { 0.2f, 0.6f } }, { K::SpecSmear, { 0.3f, 0.8f } } }} },
    // Tape stop: the floor drops out every bar
    { { 0.7f, 0.2f, 0.1f, 0.1f, 0.1f, 0.1f, 0.25f, 0.15f, 1.0f }, slowFirst, 0.25f, {{
        { K::SlowRamp, { 0.5f, 1.0f } }, { K::SlowSpeed, { 0.6f, 1.0f } }, { K::SlowLength, { 0.2f, 0.7f } } }} },
    // Echo chamber: edits thrown into a washy delay
    { { 1.0f, 0.3f, 0.2f, 0.2f, 0.1f, 0.05f, 0.2f, 1.0f, 0.05f }, cutsFirst, 0.4f, {{
        { K::DelayDiffusion, { 0.3f, 0.9f } }, { K::DelayFeedback, { 0.3f, 0.75f } }, { K::DelayWet, { 0.35f, 0.7f } },
        { K::DelayTaps, { 0.2f, 1.0f } } }} },
    // Resonator: very short echoes that ring at a pitch
    { { 0.7f, 0.25f, 0.4f, 0.15f, 0.05f, 0.05f, 0.3f, 1.0f, 0.05f }, grainsFirst, 0.5f, {{
        { K::DelayTime, { 0.05f, 0.35f } }, { K::DelayFeedback, { 0.75f, 0.98f } }, { K::DelayWet, { 0.4f, 0.8f } },
        { K::DelayWobble, { 0.0f, 0.2f } }, { K::DelayTaps, { 0.0f, 0.4f } } }} },
    // Gated: chopped up by a VCA on a hard LFO
    { { 0.8f, 0.3f, 0.3f, 0.2f, 0.2f, 1.0f, 0.3f, 0.2f, 0.05f }, cutsFirst, 0.4f, {{
        { K::VcaVolume, { 0.5f, 0.875f } } }} },
};

constexpr int numRecipes = (int) (sizeof (recipes) / sizeof (recipes[0]));

// Kinds a recipe doesn't mention still turn up now and then. OTT, which used to be on
// in nearly every sound, turns up often. Boost and Mix only do something worth hearing
// where you patch them, so Random leaves them to you.
float chanceOf (const Recipe& recipe, B type)
{
    const auto c = recipe.chance[(size_t) type];
    if (c > 0.0f)
        return c;
    return type == B::Ott ? 0.4f : type == B::Boost || type == B::Mix ? 0.0f : 0.04f;
}

Span rangeFor (const Recipe& recipe, size_t knob)
{
    for (const auto& r : recipe.ranges)
        if ((size_t) r.knob == knob && r.span.high > 0.0f)
            return r.span;
    return usualRanges[knob];
}

void rollKnob (Module& m, size_t knob, const Recipe& recipe, Rng& rng, int sourceCount, float movement)
{
    const auto span = rangeFor (recipe, knob);
    auto value = mapping::lerp (span.low, span.high, rng.uniform());
    if (rng.uniform() < 0.1f)
        value = rng.uniform(); // the odd knob ignores the recipe
    if (knob == (size_t) K::CutSilence)
        value = std::min (value, 0.8f);
    if (knob == (size_t) K::VcaVolume || knob == (size_t) K::SlowWet)
        value = std::max (value, knob == (size_t) K::VcaVolume ? 0.4f : 0.3f); // never silent from the start
    if (knob == (size_t) K::CodeHits || knob == (size_t) K::CodeGate)
        value = std::max (value, 0.35f); // a gate that hardly opens is silence
    m.value[knob] = value;

    m.mover[knob] = Mover::None;
    m.amount[knob] = 0.0f;
    if (sourceCount > 0 && rng.uniform() < std::min (1.0f, recipe.movement * movement))
    {
        m.mover[knob] = moverOf (rng.range (0, sourceCount - 1));
        m.amount[knob] = 0.1f + 0.75f * rng.uniform() * rng.uniform();
    }
}

void rollSwitches (Module& m, Rng& rng)
{
    m.switches = {};
    switch (m.type)
    {
        case B::Cuts:  m.switches[0] = rng.uniform() < 0.25f; break;
        case B::Delay:
            m.switches[0] = rng.uniform() < 0.6f;
            m.switches[1] = rng.uniform() < 0.4f;
            m.switches[2] = rng.uniform() < 0.5f;
            break;
        case B::Slow:     m.switches[0] = rng.uniform() < 0.4f; break;
        case B::Feedback: m.switches[0] = rng.uniform() < 0.5f; break;
        case B::Roll:     m.switches[0] = rng.uniform() < 0.25f; break;
        case B::Dive:     m.switches[0] = rng.uniform() < 0.35f; break;
        case B::Code:     m.switches[0] = rng.uniform() < 0.08f; break;
        case B::Switch:   m.switches[0] = rng.uniform() < 0.3f; break;
        case B::Databend: case B::Grains: case B::Spectral: case B::Metal: case B::Vca: case B::Distortion:
        case B::Sieve: case B::Split: case B::Rewind: case B::Spiral: case B::Ott: case B::Boost: case B::Mix:
            break;
    }
}

void rollModuleSettings (Module& m, const Recipe& recipe, Rng& rng, int sourceCount, float movement)
{
    for (int k = m.firstKnob(); k < m.firstKnob() + m.knobCount(); ++k)
        rollKnob (m, (size_t) k, recipe, rng, sourceCount, movement);
    rollSwitches (m, rng);
}

// Glitch leans on random and hard-edged shapes, and on the beat.
void rollSource (Source& source, Rng& rng)
{
    using S = LfoShape;
    auto& lfo = source.lfo;
    const auto pick = rng.uniform();
    lfo.shape = pick < 0.25f ? S::SampleHold : pick < 0.42f ? S::SmoothRandom : pick < 0.57f ? S::Square
              : pick < 0.69f ? S::SawDown : pick < 0.79f ? S::SawUp : pick < 0.9f ? S::Sine : S::Triangle;
    lfo.sync = rng.uniform() < 0.6f;
    const auto where = rng.uniform();
    lfo.rate = lfo.sync ? ((float) std::min (10, 3 + (int) (where * 8.0f)) + 0.5f) / (float) mapping::numDivisions
                        : mapping::lerp (0.3f, 0.85f, where);
    lfo.smooth = rng.uniform() < 0.5f ? 0.0f : 0.6f * rng.uniform();
    lfo.phase = rng.uniform() < 0.5f ? 0.0f : rng.uniform();

    auto& env = source.envelope;
    env.attack = rng.uniform() < 0.6f ? 0.0f : 0.5f * rng.uniform();
    env.release = mapping::lerp (0.2f, 0.7f, rng.uniform());
    env.threshold = rng.uniform() < 0.5f ? 0.0f : mapping::lerp (0.2f, 0.6f, rng.uniform());
}

// Gives the sources of patch target's settings. Whether each is switched on is yours,
// so that stays, and locked ones are left alone.
void takeSources (Patch& patch, const Patch& target, const std::array<bool, maxSources>& locked)
{
    for (size_t i = 0; i < (size_t) patch.sourceCount; ++i)
    {
        if (locked[i])
            continue;
        auto& s = patch.sources[i];
        const auto& to = target.sources[i];
        const auto lfoOn = s.lfo.on, envOn = s.envelope.on;
        const auto follows = s.envelope.input; // a cable, so Random leaves it
        s.lfo = to.lfo;
        s.envelope = to.envelope;
        s.lfo.on = lfoOn;
        s.envelope.on = envOn;
        s.envelope.input = follows;
    }
}

const Recipe& recipeFor (int number)
{
    Rng rng (hashOf ((uint64_t) number, 101, 0));
    return recipes[rng.range (0, numRecipes - 1)];
}

// A module of the given kind, rolled from number's recipe.
Module freshModule (int number, Block type, uint64_t salt, int sourceCount, float movement)
{
    Rng rng (hashOf ((uint64_t) number, 107, salt * 16 + (uint64_t) type));
    Module m (type);
    rollModuleSettings (m, recipeFor (number), rng, sourceCount, movement);
    return m;
}

// The numbered sound, with base's sources.
Patch fullRoll (int number, const Patch& base, const RollSettings& settings)
{
    // Kinds the settings rule out never come up. With all of them ruled out, any may.
    auto anyAllowed = false;
    for (const auto a : settings.allowed)
        anyAllowed = anyAllowed || a;
    const auto allowed = [&] (B type) { return ! anyAllowed || settings.allowed[(size_t) type]; };
    const auto minBlocks = std::clamp (settings.minBlocks, 1, maxModules);
    const auto maxBlocks = std::clamp (settings.maxBlocks, minBlocks, maxModules);

    Rng rng (hashOf ((uint64_t) number, 101, 0));
    const auto& recipe = recipes[rng.range (0, numRecipes - 1)];

    Patch patch;
    patch.number = number;
    patch.sources = base.sources;
    patch.sourceCount = base.sourceCount;

    // Pick the kinds, in the recipe's order, sometimes with a pair swapped. A recipe lists
    // only the kinds it cares about first; every other kind follows.
    std::array<B, numBlockTypes> order {};
    {
        std::array<bool, numBlockTypes> listed {};
        int n = 0;
        for (const auto type : recipe.order)
            if (! listed[(size_t) type])
            {
                listed[(size_t) type] = true;
                order[(size_t) n++] = type;
            }
        for (int t = 0; t < numBlockTypes; ++t)
            if (! listed[(size_t) t])
                order[(size_t) n++] = (B) t;
    }
    for (int swaps = rng.range (0, 2); swaps > 0; --swaps)
        std::swap (order[(size_t) rng.range (0, 5)], order[(size_t) rng.range (0, 5)]);
    std::array<B, maxModules> picked {};
    int count = 0;
    for (const auto type : order)
        if (rng.uniform() < chanceOf (recipe, type) && count < maxModules && allowed (type))
            picked[(size_t) count++] = type;

    // Now and then the same kind twice in a row, set differently.
    if (count > 0 && count < maxModules && rng.uniform() < 0.15f)
    {
        const auto at = rng.range (0, count - 1);
        if (picked[(size_t) at] != B::Ott)
        {
            for (int i = count; i > at + 1; --i)
                picked[(size_t) i] = picked[(size_t) i - 1];
            picked[(size_t) at + 1] = picked[(size_t) at];
            ++count;
        }
    }

    // Within the settings' range: add the likeliest missing kinds, or drop the least likely.
    // With every allowed kind in already, one comes again.
    const auto has = [&] (B type) { return std::find (picked.begin(), picked.begin() + count, type) != picked.begin() + count; };
    while (count < minBlocks)
    {
        auto best = order[0];
        auto bestChance = -1.0f;
        for (const auto type : order)
            if (! has (type) && allowed (type) && chanceOf (recipe, type) > 0.0f && recipe.chance[(size_t) type] > bestChance)
            {
                best = type;
                bestChance = recipe.chance[(size_t) type];
            }
        if (bestChance < 0.0f)
            for (const auto type : order)
                if (allowed (type) && ! has (type))
                {
                    best = type;
                    bestChance = 0.0f;
                    break;
                }
        if (bestChance < 0.0f) // every allowed kind is in: repeat the likeliest
            for (const auto type : order)
                if (allowed (type))
                {
                    best = type;
                    break;
                }
        // Keep the recipe's order: insert where it belongs.
        const auto rank = [&] (B type) { return std::find (order.begin(), order.end(), type) - order.begin(); };
        int at = count;
        while (at > 0 && rank (picked[(size_t) at - 1]) > rank (best))
            --at;
        for (int i = count; i > at; --i)
            picked[(size_t) i] = picked[(size_t) i - 1];
        picked[(size_t) at] = best;
        ++count;
    }
    while (count > maxBlocks)
    {
        int weakest = 0;
        for (int i = 1; i < count; ++i)
            if (recipe.chance[(size_t) picked[(size_t) i]] < recipe.chance[(size_t) picked[(size_t) weakest]])
                weakest = i;
        for (int i = weakest; i + 1 < count; ++i)
            picked[(size_t) i] = picked[(size_t) i + 1];
        --count;
    }

    // OTT goes last, where it used to sit, squashing everything before it.
    // By hand: stable_partition may allocate, and the audio thread rolls too.
    for (int i = count - 1, end = count - 1; i >= 0; --i)
        if (picked[(size_t) i] == B::Ott)
        {
            for (int j = i; j < end; ++j)
                std::swap (picked[(size_t) j], picked[(size_t) j + 1]);
            --end;
        }

    patch.count = count;
    for (int i = 0; i < count; ++i)
    {
        auto& m = patch.module (i);
        m = Module (picked[(size_t) i]);
        rollModuleSettings (m, recipe, rng, patch.sourceCount, settings.movement);
    }

    // With cables on, now and then a branch: a later block takes the dry sound, or an
    // earlier block's, so two paths play side by side. Switch and Mix often take an earlier
    // block as their second sound, and Feedback sometimes sends back a single block.
    Rng cables (hashOf ((uint64_t) number, 108, 0));
    if (settings.cables)
    {
        if (count >= 3 && cables.uniform() < 0.35f)
        {
            const auto at = cables.range (2, count - 1);
            const auto take = cables.range (0, at - 2);
            patch.module (at).input = cables.uniform() < 0.5f ? dryInput : fromBlock (take);
        }
        for (int i = 0; i < count; ++i)
        {
            const auto type = patch.module (i).type;
            if (type == B::Feedback && cables.uniform() < 0.4f)
                patch.module (i).from = fromBlock (cables.range (0, count - 1));
            if ((type == B::Switch || type == B::Mix) && i >= 2 && cables.uniform() < 0.5f)
                patch.module (i).second = fromBlock (cables.range (0, i - 2));
        }
    }

    // Every slot, not just the ones in use, so a roll that brings more has their settings.
    Rng sourceRng (hashOf ((uint64_t) number, 104, 0));
    for (auto& source : patch.sources)
        rollSource (source, sourceRng);
    return patch;
}

// Gives module target's settings: whether it's on, its knobs, switches and movers. Its
// cables and whether it's folded stay, as they belong to where it sits.
void takeSettings (Module& module, const Module& target)
{
    const auto input = module.input, second = module.second, from = module.from;
    const auto folded = module.folded;
    module = target;
    module.input = input;
    module.second = second;
    module.from = from;
    module.folded = folded;
}

// The module of target to take settings from for a module of base: the same kind, the
// same number of times along, or a fresh one.
Module counterpart (int number, const Patch& base, const Patch& target, int slot, float movement)
{
    const auto type = base.module (slot).type;
    int seen = 0;
    for (int i = 0; i < slot; ++i)
        seen += base.module (i).type == type ? 1 : 0;
    for (int i = 0; i < target.count; ++i)
        if (target.module (i).type == type && seen-- == 0)
            return target.module (i);
    auto fresh = freshModule (number, type, (uint64_t) slot, base.sourceCount, movement);
    fresh.on = base.module (slot).on;
    return fresh;
}

} // namespace

namespace
{
// Takes away every movement by a source past the last one.
void dropMissingMovers (Patch& patch)
{
    const auto gone = [&] (Mover m) { return m != Mover::None && sourceOf (m) >= patch.sourceCount; };
    for (int i = 0; i < patch.count; ++i)
    {
        auto& m = patch.module (i);
        for (size_t k = 0; k < m.mover.size(); ++k)
            if (gone (m.mover[k]))
            {
                m.mover[k] = Mover::None;
                m.amount[k] = 0.0f;
            }
    }
    for (auto& s : patch.sources)
        for (size_t k = 0; k < s.mover.size(); ++k)
            if (gone (s.mover[k]))
            {
                s.mover[k] = Mover::None;
                s.amount[k] = 0.0f;
            }
}
} // namespace

Patch makeRoll (int number, const Patch& given, const Locks& locks, const RollSettings& settings)
{
    auto base = given;
    auto anyLocked = false;
    int lockedEnd = 0; // one past the last locked block
    for (int i = 0; i < base.count; ++i)
        if (locks.module[(size_t) i])
        {
            anyLocked = true;
            lockedEnd = i + 1;
        }
    const auto keepsChain = locks.chain && base.count > 0;

    // How many LFOs and envelopes, and which: the first is an LFO, the rest now and then
    // an envelope. Locked ones stay as they are, and so do those a locked block is moved
    // by, so there are always at least enough for them.
    Rng sourceRng (hashOf ((uint64_t) number, 109, 0));
    const auto fewest = std::clamp (settings.minModulators, 0, maxSources);
    const auto most = std::clamp (settings.maxModulators, fewest, maxSources);
    auto count = sourceRng.range (fewest, most);
    std::array<SourceKind, maxSources> kinds {};
    for (size_t i = 1; i < kinds.size(); ++i)
        kinds[i] = sourceRng.uniform() < 0.3f ? SourceKind::Envelope : SourceKind::Lfo;
    std::array<bool, maxSources> kept {};
    for (int i = 0; i < base.sourceCount; ++i)
        kept[(size_t) i] = locks.source[(size_t) i];
    if (anyLocked)
        for (int i = 0; i < base.count; ++i)
            if (locks.module[(size_t) i])
                for (const auto m : base.module (i).mover)
                    if (m != Mover::None && sourceOf (m) < base.sourceCount)
                        kept[(size_t) sourceOf (m)] = true;
    for (int i = 0; i < maxSources; ++i)
        if (kept[(size_t) i])
            count = std::max (count, i + 1);
    for (int i = 0; i < count; ++i)
    {
        auto& s = base.sources[(size_t) i];
        if (i >= base.sourceCount)
            s = {};
        if (! kept[(size_t) i])
            s.kind = kinds[(size_t) i];
    }
    base.sourceCount = count;

    const auto target = fullRoll (number, base, settings);

    auto patch = base;
    patch.number = number;

    if (keepsChain)
    {
        // The chain stays: each block that isn't locked takes new settings of its kind.
        for (int i = 0; i < base.count; ++i)
            if (! locks.module[(size_t) i])
                takeSettings (patch.module (i), counterpart (number, base, target, i, settings.movement));
    }
    else if (anyLocked)
    {
        // A new chain around the locked blocks, each staying where it is: the rolled
        // blocks fill the other places in order, keeping their cables to one another.
        auto locked = 0;
        for (int i = 0; i < lockedEnd; ++i)
            locked += locks.module[(size_t) i] ? 1 : 0;
        auto rolled = target;
        const auto length = std::max (lockedEnd, std::min (maxModules, target.count + locked));
        if (length - locked > rolled.count) // more places before the last locked block than Random built
        {
            auto more = settings;
            more.minBlocks = more.maxBlocks = length - locked;
            rolled = fullRoll (number, base, more);
        }
        std::array<int, maxModules> placeOf {};
        for (int i = 0, j = 0; i < length && j < rolled.count; ++i)
            if (i >= lockedEnd || ! locks.module[(size_t) i])
                placeOf[(size_t) j++] = i;
        const auto moved = [&] (Route r, Route otherwise)
        {
            const auto b = blockOf (r);
            return b < 0 ? r : b < rolled.count ? fromBlock (placeOf[(size_t) b]) : otherwise;
        };
        patch.count = length;
        for (int i = 0, j = 0; i < length; ++i)
        {
            if (i < lockedEnd && locks.module[(size_t) i])
            {
                patch.module (i) = base.module (i);
                continue;
            }
            auto m = rolled.module (j++);
            m.input = moved (m.input, previousBlock);
            m.second = moved (m.second, dryInput);
            m.from = moved (m.from, chainEnd);
            patch.module (i) = m;
        }
        // A locked block's cables stay, if what they reach is still there.
        for (int i = 0; i < length; ++i)
        {
            auto& m = patch.module (i);
            if (blockOf (m.from) >= length)
                m.from = chainEnd;
        }
    }
    else
    {
        patch.count = target.count;
        for (int i = 0; i < target.count; ++i)
            patch.module (i) = target.module (i);
    }

    if (keepsChain || anyLocked)
    {
        // Something has to be switched on, or the roll would do nothing.
        auto anyOn = false;
        for (int i = 0; i < patch.count; ++i)
            anyOn = anyOn || patch.module (i).on;
        if (! anyOn)
            for (int i = 0; i < patch.count; ++i)
                if (i >= base.count || ! locks.module[(size_t) i])
                    patch.module (i).on = true;
    }

    takeSources (patch, target, locks.source);
    // With cables on, a new chain brings new cables for the envelopes too: about half
    // follow a block, the rest the input. Only a block before every block the envelope
    // moves, so nothing feeds back on itself and a bar plays the same however you got
    // there. Kept sources keep theirs.
    if (settings.cables && ! keepsChain)
    {
        // The first block each source moves, itself or through a source it moves.
        std::array<int, maxSources> first {};
        first.fill (patch.count);
        for (int b = 0; b < patch.count; ++b)
            for (const auto m : patch.module (b).mover)
                if (m != Mover::None && sourceOf (m) < patch.sourceCount)
                    first[(size_t) sourceOf (m)] = std::min (first[(size_t) sourceOf (m)], b);
        for (int pass = 0; pass < maxSources; ++pass)
            for (int j = 0; j < patch.sourceCount; ++j)
                for (const auto m : patch.sources[(size_t) j].mover)
                    if (m != Mover::None && sourceOf (m) < patch.sourceCount)
                        first[(size_t) sourceOf (m)] = std::min (first[(size_t) sourceOf (m)], first[(size_t) j]);

        Rng wires (hashOf ((uint64_t) number, 110, 0));
        for (int i = 0; i < patch.sourceCount; ++i)
        {
            const auto follows = wires.uniform() < 0.5f;
            const auto pick = wires.uniform();
            auto& s = patch.sources[(size_t) i];
            if (kept[(size_t) i] || s.kind != SourceKind::Envelope)
                continue;
            const auto before = first[(size_t) i]; // blocks it may follow: 0 to before - 1
            s.envelope.input = follows && before > 0 ? fromBlock (std::min (before - 1, (int) (pick * (float) before))) : dryInput;
        }
    }
    fixEnvelopeInputs (patch);
    dropMissingMovers (patch);
    return patch;
}

Patch rollModule (int number, const Patch& base, int slot, const RollSettings& settings)
{
    auto patch = base;
    if (slot < 0 || slot >= base.count)
        return patch;
    takeSettings (patch.module (slot), freshModule (number, base.module (slot).type, (uint64_t) slot + 100, base.sourceCount, settings.movement));
    patch.module (slot).on = true; // rolling a module means wanting to hear it
    return patch;
}

Patch rollSource (int number, const Patch& base, int index)
{
    auto patch = base;
    std::array<bool, maxSources> locked;
    locked.fill (true);
    if (index >= 0 && index < maxSources)
        locked[(size_t) index] = false;
    takeSources (patch, fullRoll (number, base, {}), locked);
    return patch;
}

std::array<int, maxModules> shuffledOrder (int count, uint64_t seed)
{
    std::array<int, maxModules> order {};
    for (int i = 0; i < maxModules; ++i)
        order[(size_t) i] = i;
    if (count < 2)
        return order;
    // Fisher-Yates, again until it differs from the order it started in.
    for (uint64_t attempt = 0;; ++attempt)
    {
        Rng rng (hashOf (seed, 109, attempt));
        for (int i = count - 1; i > 0; --i)
            std::swap (order[(size_t) i], order[(size_t) rng.range (0, i)]);
        for (int i = 0; i < count; ++i)
            if (order[(size_t) i] != i)
                return order;
    }
}

//==============================================================================

void RollTester::prepare (double sampleRate)
{
    engine.prepare (sampleRate, 2.0); // it only ever hears a second or two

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
