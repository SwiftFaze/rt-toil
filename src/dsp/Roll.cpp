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
    { 0.1f, 0.8f }, { 0.15f, 0.7f }, { 0.0f, 1.0f }, { 0.0f, 0.5f }, { 0.55f, 1.0f },             // Metal
    { 0.55f, 0.9f },                                                                              // VCA
    { 0.0f, 1.0f }, { 0.25f, 0.8f }, { 0.0f, 1.0f }, { 0.3f, 0.7f }, { 0.35f, 0.65f },            // Distortion
    { 0.3f, 0.7f }, { 0.35f, 0.75f }, { 0.6f, 1.0f },
    { 0.1f, 0.7f }, { 0.2f, 0.8f }, { 0.0f, 1.0f }, { 0.0f, 0.6f }, { 0.0f, 0.6f },               // Delay
    { 0.0f, 0.4f }, { 0.3f, 0.7f }, { 0.25f, 0.6f },
    { 0.3f, 1.0f }, { 0.0f, 1.0f }, { 0.0f, 0.6f }, { 0.85f, 1.0f },                              // Slow
    { 0.45f, 0.85f }, { 0.05f, 0.6f }, { 0.25f, 0.75f }, { 0.0f, 0.6f },                          // Feedback
    { 0.4f, 0.8f }, { 0.15f, 0.7f }, { 0.55f, 1.0f }, { 0.3f, 0.8f }, { 0.0f, 0.5f }, { 0.85f, 1.0f },  // Roll
    { 0.3f, 0.9f }, { 0.2f, 0.7f }, { 0.3f, 1.0f }, { 0.1f, 0.6f }, { 0.0f, 0.6f }, { 0.6f, 1.0f },  // Laser
    { 0.0f, 1.0f }, { 0.2f, 0.9f }, { 0.25f, 0.75f }, { 0.3f, 0.8f }, { 0.6f, 1.0f },               // Mouth
    { 0.0f, 0.5f }, { 0.0f, 0.6f }, { 0.0f, 0.5f }, { 0.0f, 0.6f }, { 0.7f, 1.0f },                 // Sieve
    { 0.0f, 0.45f }, { 0.15f, 0.7f }, { 0.3f, 0.8f }, { 0.3f, 0.8f }, { 0.8f, 1.0f },               // Dive
    { 0.2f, 0.9f }, { 0.5f, 1.0f }, { 0.1f, 0.8f }, { 0.0f, 0.6f }, { 0.8f, 1.0f },                 // Split
    { 0.2f, 0.8f }, { 0.4f, 0.85f }, { 0.0f, 1.0f }, { 0.2f, 0.8f }, { 0.45f, 0.95f }, { 0.0f, 0.7f }, // Code
    { 0.2f, 0.55f }, { 0.1f, 0.7f }, { 0.1f, 0.8f }, { 0.0f, 0.6f }, { 0.85f, 1.0f },               // Rewind
    { 0.15f, 0.85f }, { 0.3f, 0.85f }, { 0.0f, 0.6f }, { 0.0f, 0.7f }, { 0.35f, 0.8f },             // Spiral
    { 0.2f, 0.8f }, { 0.2f, 0.9f }, { 0.2f, 0.9f }, { 0.0f, 0.5f }, { 0.0f, 0.7f }, { 0.4f, 0.9f },  // Ring
}};

// The orders modules go in. Slow tends to come first, Delay last, Distortion after the edits.
constexpr std::array<B, numBlockTypes> cutsFirst { B::Cuts, B::Databend, B::Distortion, B::Grains, B::Spectral, B::Metal, B::Vca, B::Delay, B::Slow };
constexpr std::array<B, numBlockTypes> cutsLast { B::Slow, B::Grains, B::Spectral, B::Metal, B::Databend, B::Distortion, B::Cuts, B::Vca, B::Delay };
constexpr std::array<B, numBlockTypes> bendFirst { B::Databend, B::Cuts, B::Spectral, B::Grains, B::Distortion, B::Metal, B::Vca, B::Delay, B::Slow };
constexpr std::array<B, numBlockTypes> grainsFirst { B::Grains, B::Cuts, B::Databend, B::Metal, B::Spectral, B::Distortion, B::Vca, B::Delay, B::Slow };
constexpr std::array<B, numBlockTypes> metalFirst { B::Metal, B::Databend, B::Distortion, B::Cuts, B::Grains, B::Spectral, B::Vca, B::Delay, B::Slow };
constexpr std::array<B, numBlockTypes> slowFirst { B::Slow, B::Cuts, B::Distortion, B::Spectral, B::Grains, B::Databend, B::Metal, B::Vca, B::Delay };

constexpr std::array<B, numBlockTypes> rollFirst { B::Roll, B::Cuts, B::Code, B::Dive, B::Distortion, B::Ring, B::Split, B::Laser, B::Delay };
constexpr std::array<B, numBlockTypes> mouthFirst { B::Mouth, B::Cuts, B::Ring, B::Distortion, B::Code, B::Split, B::Feedback, B::Delay, B::Slow };
constexpr std::array<B, numBlockTypes> sieveFirst { B::Sieve, B::Spiral, B::Grains, B::Laser, B::Code, B::Split, B::Feedback, B::Delay, B::Slow };
constexpr std::array<B, numBlockTypes> rewindFirst { B::Rewind, B::Dive, B::Cuts, B::Slow, B::Distortion, B::Split, B::Laser, B::Feedback, B::Delay };

// Chances in Block order: Cuts, Databend, Grains, Spectral, Metal, VCA, Distortion, Delay, Slow,
// then Feedback, Roll, Laser, Mouth, Sieve, Dive, Split, Code, Rewind, Spiral, Ring.
constexpr Recipe recipes[] {
    // Drum roll: beats that run away with themselves
    { { 0.6f, 0.2f, 0.1f, 0.05f, 0.1f, 0.05f, 0.35f, 0.15f, 0.05f, 0.1f, 1.0f, 0.2f, 0.05f, 0.05f, 0.3f, 0.4f, 0.3f, 0.2f, 0.05f, 0.2f },
      rollFirst, 0.35f, {{ { K::RollChance, { 0.35f, 0.75f } }, { K::RollRepeats, { 0.3f, 0.9f } }, { K::RollPitch, { 0.55f, 1.0f } } }} },
    // Ray gun: hits turned into zaps
    { { 0.7f, 0.2f, 0.1f, 0.1f, 0.1f, 0.05f, 0.3f, 0.2f, 0.05f, 0.25f, 0.2f, 1.0f, 0.05f, 0.1f, 0.3f, 0.3f, 0.2f, 0.05f, 0.25f, 0.15f },
      cutsFirst, 0.4f, {{ { K::LaserZap, { 0.5f, 1.0f } }, { K::LaserSweep, { 0.5f, 1.0f } }, { K::LaserWet, { 0.8f, 1.0f } } }} },
    // Talkbox: the beat says things
    { { 0.6f, 0.15f, 0.1f, 0.1f, 0.1f, 0.05f, 0.4f, 0.2f, 0.05f, 0.2f, 0.25f, 0.1f, 1.0f, 0.05f, 0.1f, 0.3f, 0.4f, 0.05f, 0.1f, 0.35f },
      mouthFirst, 0.4f, {{ { K::MouthTalk, { 0.4f, 1.0f } }, { K::MouthResonance, { 0.4f, 0.9f } }, { K::MouthWet, { 0.8f, 1.0f } } }} },
    // Glass: a few partials, flickering
    { { 0.4f, 0.2f, 0.3f, 0.2f, 0.2f, 0.05f, 0.1f, 0.35f, 0.1f, 0.3f, 0.1f, 0.3f, 0.05f, 1.0f, 0.1f, 0.3f, 0.3f, 0.05f, 0.4f, 0.1f },
      sieveFirst, 0.45f, {{ { K::SieveKeep, { 0.0f, 0.35f } }, { K::SieveFlicker, { 0.2f, 0.7f } }, { K::SpiralShift, { 0.55f, 0.9f } } }} },
    // Turntablist: grabbed, spun back, dropped in
    { { 0.6f, 0.15f, 0.1f, 0.05f, 0.05f, 0.05f, 0.3f, 0.15f, 0.3f, 0.1f, 0.3f, 0.15f, 0.05f, 0.05f, 0.7f, 0.3f, 0.2f, 1.0f, 0.05f, 0.1f },
      rewindFirst, 0.3f, {{ { K::RewindChance, { 0.3f, 0.6f } }, { K::DiveDepth, { 0.0f, 0.35f } } }} },
    // Data stream: euclidean gates through a ring modulator
    { { 0.5f, 0.4f, 0.1f, 0.1f, 0.2f, 0.05f, 0.3f, 0.2f, 0.05f, 0.15f, 0.2f, 0.2f, 0.2f, 0.2f, 0.1f, 0.5f, 1.0f, 0.05f, 0.15f, 0.8f },
      rollFirst, 0.45f, {{ { K::CodeFilter, { 0.3f, 0.9f } }, { K::RingWet, { 0.5f, 0.9f } }, { K::CodeHits, { 0.3f, 0.7f } } }} },
    // Barber pole: everything climbing forever
    { { 0.5f, 0.2f, 0.3f, 0.2f, 0.1f, 0.05f, 0.2f, 0.3f, 0.1f, 0.4f, 0.1f, 0.2f, 0.1f, 0.3f, 0.2f, 0.3f, 0.2f, 0.05f, 1.0f, 0.1f },
      sieveFirst, 0.35f, {{ { K::SpiralFeedback, { 0.6f, 0.95f } }, { K::SpiralWet, { 0.5f, 0.9f } } }} },
    // Howl: the chain eats its own tail
    { { 0.8f, 0.4f, 0.2f, 0.2f, 0.3f, 0.05f, 0.5f, 0.2f, 0.1f, 1.0f, 0.2f, 0.2f, 0.1f, 0.1f, 0.2f, 0.2f, 0.2f, 0.1f, 0.3f, 0.2f },
      cutsFirst, 0.45f, {{ { K::FbAmount, { 0.5f, 0.9f } }, { K::FbDrive, { 0.2f, 0.8f } } }} },
    // Shrapnel: frantic edits, some of them bent
    { { 1.0f, 0.5f, 0.2f, 0.15f, 0.15f, 0.05f, 0.25f, 0.1f, 0.05f }, cutsFirst, 0.35f, {{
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
        { K::VcaVolume, { 0.4f, 0.7f } } }} },
};

constexpr int numRecipes = (int) (sizeof (recipes) / sizeof (recipes[0]));

// Kinds a recipe doesn't mention still turn up now and then.
float chanceOf (const Recipe& recipe, B type)
{
    const auto c = recipe.chance[(size_t) type];
    return c > 0.0f ? c : 0.04f;
}

Span rangeFor (const Recipe& recipe, size_t knob)
{
    for (const auto& r : recipe.ranges)
        if ((size_t) r.knob == knob && r.span.high > 0.0f)
            return r.span;
    return usualRanges[knob];
}

void rollKnob (Module& m, size_t knob, const Recipe& recipe, Rng& rng, int sourceCount)
{
    const auto span = rangeFor (recipe, knob);
    auto value = mapping::lerp (span.low, span.high, rng.uniform());
    if (rng.uniform() < 0.1f)
        value = rng.uniform(); // the odd knob ignores the recipe
    if (knob == (size_t) K::CutSilence)
        value = std::min (value, 0.8f);
    if (knob == (size_t) K::VcaVolume || knob == (size_t) K::SlowWet)
        value = std::max (value, 0.3f); // never silent from the start
    if (knob == (size_t) K::CodeHits || knob == (size_t) K::CodeGate)
        value = std::max (value, 0.35f); // a gate that hardly opens is silence
    m.value[knob] = value;

    m.mover[knob] = Mover::None;
    m.amount[knob] = 0.0f;
    if (sourceCount > 0 && rng.uniform() < recipe.movement)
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
        case B::Mouth:    m.switches[0] = rng.uniform() < 0.5f; break;
        case B::Dive:     m.switches[0] = rng.uniform() < 0.35f; break;
        case B::Code:     m.switches[0] = rng.uniform() < 0.08f; break;
        case B::Databend: case B::Grains: case B::Spectral: case B::Metal: case B::Vca: case B::Distortion:
        case B::Laser: case B::Sieve: case B::Split: case B::Rewind: case B::Spiral: case B::Ring:
            break;
    }
}

void rollModuleSettings (Module& m, const Recipe& recipe, Rng& rng, int sourceCount)
{
    for (int k = m.firstKnob(); k < m.firstKnob() + m.knobCount(); ++k)
        rollKnob (m, (size_t) k, recipe, rng, sourceCount);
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

// Takes the sources of patch part of the way to target's. Whether each is switched on
// is yours, so that stays.
void blendSources (Patch& patch, const Patch& target, float range, const std::array<bool, maxSources>& locked, Rng& rng)
{
    const auto full = range >= 0.999f;
    for (size_t i = 0; i < (size_t) patch.sourceCount; ++i)
    {
        const auto swap = rng.uniform() < range * range;
        if (locked[i])
            continue;
        auto& s = patch.sources[i];
        const auto& to = target.sources[i];
        const auto lfoOn = s.lfo.on, envOn = s.envelope.on;
        if (full || swap)
        {
            s.lfo = to.lfo;
            s.envelope = to.envelope;
        }
        else
        {
            s.lfo.smooth += (to.lfo.smooth - s.lfo.smooth) * range;
            s.lfo.phase += (to.lfo.phase - s.lfo.phase) * range;
            if (s.lfo.sync == to.lfo.sync)
                s.lfo.rate += (to.lfo.rate - s.lfo.rate) * range;
            s.envelope.attack += (to.envelope.attack - s.envelope.attack) * range;
            s.envelope.release += (to.envelope.release - s.envelope.release) * range;
            s.envelope.threshold += (to.envelope.threshold - s.envelope.threshold) * range;
        }
        s.lfo.on = lfoOn;
        s.envelope.on = envOn;
    }
}

const Recipe& recipeFor (int number)
{
    Rng rng (hashOf ((uint64_t) number, 101, 0));
    return recipes[rng.range (0, numRecipes - 1)];
}

// A module of the given kind, rolled from number's recipe.
Module freshModule (int number, Block type, uint64_t salt, int sourceCount)
{
    Rng rng (hashOf ((uint64_t) number, 107, salt * 16 + (uint64_t) type));
    Module m (type);
    rollModuleSettings (m, recipeFor (number), rng, sourceCount);
    return m;
}

// The numbered sound, with base's sources.
Patch fullRoll (int number, const Patch& base)
{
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
        if (rng.uniform() < chanceOf (recipe, type) && count < maxModules)
            picked[(size_t) count++] = type;

    // Now and then the same kind twice in a row, set differently.
    if (count > 0 && count < maxModules && rng.uniform() < 0.15f)
    {
        const auto at = rng.range (0, count - 1);
        for (int i = count; i > at + 1; --i)
            picked[(size_t) i] = picked[(size_t) i - 1];
        picked[(size_t) at + 1] = picked[(size_t) at];
        ++count;
    }

    // Two to five: add the likeliest missing kinds, or drop the least likely.
    const auto has = [&] (B type) { return std::find (picked.begin(), picked.begin() + count, type) != picked.begin() + count; };
    while (count < 2)
    {
        auto best = order[0];
        auto bestChance = -1.0f;
        for (const auto type : order)
            if (! has (type) && recipe.chance[(size_t) type] > bestChance)
            {
                best = type;
                bestChance = recipe.chance[(size_t) type];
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
    while (count > 5)
    {
        int weakest = 0;
        for (int i = 1; i < count; ++i)
            if (recipe.chance[(size_t) picked[(size_t) i]] < recipe.chance[(size_t) picked[(size_t) weakest]])
                weakest = i;
        for (int i = weakest; i + 1 < count; ++i)
            picked[(size_t) i] = picked[(size_t) i + 1];
        --count;
    }

    patch.count = count;
    for (int i = 0; i < count; ++i)
    {
        auto& m = patch.module (i);
        m = Module (picked[(size_t) i]);
        rollModuleSettings (m, recipe, rng, patch.sourceCount);
    }

    // Now and then a branch: a later block takes the dry sound, or an earlier block's,
    // so two paths play side by side. Feedback sometimes sends back a single block.
    Rng cables (hashOf ((uint64_t) number, 108, 0));
    if (count >= 3 && cables.uniform() < 0.2f)
    {
        const auto at = cables.range (2, count - 1);
        const auto take = cables.range (0, at - 2);
        patch.module (at).input = cables.uniform() < 0.5f ? dryInput : fromBlock (take);
    }
    for (int i = 0; i < count; ++i)
        if (patch.module (i).type == B::Feedback && cables.uniform() < 0.3f)
            patch.module (i).from = fromBlock (cables.range (0, count - 1));

    Rng sourceRng (hashOf ((uint64_t) number, 104, 0));
    for (int i = 0; i < patch.sourceCount; ++i)
        rollSource (patch.sources[(size_t) i], sourceRng);
    return patch;
}

// Takes module part of the way to target, which is the same kind.
void blendModule (Module& module, const Module& target, float range, Rng& rng)
{
    if (range >= 0.999f)
    {
        module = target;
        return;
    }
    if (rng.uniform() < range * range)
        module.on = target.on;
    if (rng.uniform() < range * range)
        module.switches = target.switches;
    for (int k = module.firstKnob(); k < module.firstKnob() + module.knobCount(); ++k)
    {
        const auto i = (size_t) k;
        if (rng.uniform() < 0.4f + 0.6f * range)
            module.value[i] += (target.value[i] - module.value[i]) * range * (0.5f + 0.5f * rng.uniform());
        if (rng.uniform() < range * range)
        {
            module.mover[i] = target.mover[i];
            module.amount[i] = target.amount[i];
        }
    }
}

// The module of target to aim a module of base at: the same kind, the same number of
// times along, or a fresh one.
Module counterpart (int number, const Patch& base, const Patch& target, int slot)
{
    const auto type = base.module (slot).type;
    int seen = 0;
    for (int i = 0; i < slot; ++i)
        seen += base.module (i).type == type ? 1 : 0;
    for (int i = 0; i < target.count; ++i)
        if (target.module (i).type == type && seen-- == 0)
            return target.module (i);
    auto fresh = freshModule (number, type, (uint64_t) slot, base.sourceCount);
    fresh.on = base.module (slot).on;
    return fresh;
}

} // namespace

Patch makeRoll (int number, const Patch& given, float range, const Locks& locks)
{
    // With nothing to move the knobs, a roll would sit still, so it brings an LFO and an
    // envelope of its own. Once there are any, the ones you have are kept.
    auto base = given;
    const auto bringsSources = base.sourceCount == 0;
    if (bringsSources)
    {
        base.sourceCount = 2;
        base.sources[0] = {};
        base.sources[1] = {};
        base.sources[1].kind = SourceKind::Envelope;
    }
    const auto target = fullRoll (number, base);
    Rng rng (hashOf ((uint64_t) number, 102, 0));

    auto patch = base;
    patch.number = number;
    auto anyLocked = locks.chain;
    for (int i = 0; i < base.count; ++i)
        anyLocked = anyLocked || locks.module[(size_t) i];
    const auto newChain = ! anyLocked && (range >= 0.999f || base.count == 0 || rng.uniform() < range * range);

    if (newChain)
    {
        // The target's modules, each started from base's of the same kind where there is one.
        patch.count = target.count;
        std::array<bool, maxModules> used {};
        for (int i = 0; i < target.count; ++i)
        {
            auto& m = patch.module (i);
            m = target.module (i);
            if (range >= 0.999f)
                continue;
            for (int j = 0; j < base.count; ++j)
                if (! used[(size_t) j] && base.module (j).type == m.type)
                {
                    used[(size_t) j] = true;
                    m = base.module (j);
                    blendModule (m, target.module (i), range, rng);
                    m.input = target.module (i).input; // the cables belong to the new chain
                    m.from = target.module (i).from;
                    break;
                }
        }
    }
    else
    {
        for (int i = 0; i < base.count; ++i)
            if (! locks.module[(size_t) i])
                blendModule (patch.module (i), counterpart (number, base, target, i), range, rng);
    }

    // Something has to be switched on, or the roll would do nothing.
    auto anyOn = false;
    for (int i = 0; i < patch.count; ++i)
        anyOn = anyOn || patch.module (i).on;
    if (! anyOn)
        for (int i = 0; i < patch.count; ++i)
            if (newChain || ! locks.module[(size_t) i])
                patch.module (i).on = true;

    Rng sourceRng (hashOf ((uint64_t) number, 105, 0));
    blendSources (patch, target, bringsSources ? 1.0f : range, locks.source, sourceRng);
    return patch;
}

Patch rollModule (int number, const Patch& base, float range, int slot)
{
    auto patch = base;
    if (slot < 0 || slot >= base.count)
        return patch;
    auto target = freshModule (number, base.module (slot).type, (uint64_t) slot + 100, base.sourceCount);
    target.on = true; // rolling a module means wanting to hear it
    Rng rng (hashOf ((uint64_t) number, 103, (uint64_t) slot));
    blendModule (patch.module (slot), target, range, rng);
    patch.module (slot).on = true;
    return patch;
}

Patch rollSource (int number, const Patch& base, float range, int index)
{
    auto patch = base;
    std::array<bool, maxSources> locked;
    locked.fill (true);
    if (index >= 0 && index < maxSources)
        locked[(size_t) index] = false;
    Rng rng (hashOf ((uint64_t) number, 106, (uint64_t) index));
    blendSources (patch, fullRoll (number, base), range, locked, rng);
    return patch;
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
