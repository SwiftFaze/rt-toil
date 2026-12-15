#pragma once

// What a sound is made of: which blocks run, in what order, where every knob sits and
// what moves it. Random makes these, the knobs edit them and the engine plays them.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace toil
{

struct Frame
{
    float l = 0.0f, r = 0.0f;
};

inline Frame operator+ (Frame a, Frame b) { return { a.l + b.l, a.r + b.r }; }
inline Frame operator- (Frame a, Frame b) { return { a.l - b.l, a.r - b.r }; }
inline Frame operator* (Frame a, float g) { return { a.l * g, a.r * g }; }
inline Frame mixFrames (Frame a, Frame b, float t) { return a + (b - a) * t; }

enum class Block { Cuts, Databend, Grains, Spectral, Metal };
inline constexpr int numBlocks = 5;

enum class Knob
{
    CutLength, CutStutter, CutSilence, CutJump, CutPitch,
    BendDamage, BendBlock, BendType, BendCrush,
    GrainSize, GrainDensity, GrainSpray, GrainPitch, GrainStretch,
    SpecFreeze, SpecSmear, SpecShift,
    MetalNote, MetalRing, MetalMaterial, MetalFm, MetalWet
};
inline constexpr int numKnobs = 22;

struct BlockInfo
{
    const char* id;
    const char* name;
    int firstKnob, knobCount;
};

inline constexpr std::array<BlockInfo, numBlocks> blockInfo {{
    { "cuts",     "Cuts",     0,  5 },
    { "databend", "Databend", 5,  4 },
    { "grains",   "Grains",   9,  5 },
    { "spectral", "Spectral", 14, 3 },
    { "metal",    "Metal",    17, 5 },
}};

struct KnobInfo
{
    const char* id; // saved in projects, so never change one
    const char* name;
    float initial;
    bool bipolar; // rests at the centre
};

inline constexpr std::array<KnobInfo, numKnobs> knobInfo {{
    { "cut_length",     "Length",   0.5f,  false },
    { "cut_stutter",    "Stutter",  0.5f,  false },
    { "cut_silence",    "Silence",  0.2f,  false },
    { "cut_jump",       "Jump",     0.3f,  false },
    { "cut_pitch",      "Pitch",    0.1f,  false },
    { "bend_damage",    "Damage",   0.4f,  false },
    { "bend_block_len", "Block",    0.5f,  false },
    { "bend_type",      "Type",     0.1f,  false },
    { "bend_crush",     "Crush",    0.0f,  false },
    { "grain_size",     "Size",     0.5f,  false },
    { "grain_density",  "Density",  0.5f,  false },
    { "grain_spray",    "Spray",    0.3f,  false },
    { "grain_pitch",    "Pitch",    0.5f,  true  },
    { "grain_stretch",  "Stretch",  0.2f,  false },
    { "spec_freeze",    "Freeze",   0.3f,  false },
    { "spec_smear",     "Smear",    0.2f,  false },
    { "spec_shift",     "Shift",    0.5f,  true  },
    { "metal_note",     "Note",     0.4f,  false },
    { "metal_ring",     "Ring",     0.5f,  false },
    { "metal_material", "Material", 0.5f,  false },
    { "metal_fm",       "FM",       0.1f,  false },
    { "metal_wet",      "Dry/Wet",  1.0f,  false },
}};

// What moves a knob: one of four LFOs, or the envelope of the source.
enum class Mover { None, Lfo1, Lfo2, Lfo3, Lfo4, Envelope };
inline constexpr int numMovers = 6; // None included, so a Mover indexes the sources
inline constexpr int numLfos = 4;

inline constexpr Mover lfoMover (int lfo) { return (Mover) (lfo + 1); }

enum class LfoShape { Sine, Triangle, SawUp, SawDown, Square, SampleHold, SmoothRandom };
inline constexpr int numShapes = 7;

struct Lfo
{
    LfoShape shape = LfoShape::Sine;
    float rate = 0.5f;   // 0..1: Hz when free, a note length when synced
    bool sync = false;
    float smooth = 0.0f; // softens the edges of saws, squares and steps
    float phase = 0.0f;  // where in its cycle it starts
    bool on = true;      // off holds its knobs where they are set

    bool operator== (const Lfo& o) const
    {
        return shape == o.shape && rate == o.rate && sync == o.sync && smooth == o.smooth && phase == o.phase && on == o.on;
    }
    bool operator!= (const Lfo& o) const { return ! (*this == o); }
};

// Follows the loudness of the source. Below the threshold the gate shuts and it falls to zero.
struct Envelope
{
    float attack = 0.0f, release = 0.39f;
    float threshold = 0.0f; // a share of the recent peak. 0 leaves the gate open
    bool on = true;

    bool operator== (const Envelope& o) const
    {
        return attack == o.attack && release == o.release && threshold == o.threshold && on == o.on;
    }
    bool operator!= (const Envelope& o) const { return ! (*this == o); }
};

// The LFOs a fresh patch starts with. The first two match the old Wander and Jump.
inline std::array<Lfo, numLfos> defaultLfos()
{
    return {{ { LfoShape::SmoothRandom, 0.39f, false, 0.0f, 0.0f },
              { LfoShape::SampleHold, 0.72f, false, 0.0f, 0.0f },
              { LfoShape::Sine, 2.0f / 12.0f + 0.01f, true, 0.0f, 0.0f },
              { LfoShape::Square, 6.0f / 12.0f + 0.01f, true, 0.2f, 0.0f } }};
}

using KnobValues = std::array<float, numKnobs>;

inline constexpr float get (const KnobValues& values, Knob knob) { return values[(size_t) knob]; }

struct Patch
{
    int number = 0; // catalogue number of the roll it came from
    std::array<Block, numBlocks> order { Block::Cuts, Block::Databend, Block::Grains, Block::Spectral, Block::Metal };
    std::array<bool, numBlocks> on { true, false, false, false, false };
    KnobValues value {};
    std::array<Mover, numKnobs> mover {};
    KnobValues amount {};
    bool sync = false;
    std::array<Lfo, numLfos> lfo = defaultLfos();
    Envelope envelope;

    Patch()
    {
        for (size_t i = 0; i < (size_t) numKnobs; ++i)
            value[i] = knobInfo[i].initial;
    }

    bool isOn (Block b) const { return on[(size_t) b]; }
};

inline bool sameSound (const Patch& a, const Patch& b)
{
    return a.order == b.order && a.on == b.on && a.value == b.value && a.mover == b.mover
        && a.amount == b.amount && a.sync == b.sync && a.lfo == b.lfo && a.envelope == b.envelope;
}

// The five blocks can be ordered 120 ways. Saving the order as one number keeps it a
// single parameter.
inline constexpr int numOrders = 120;

inline std::array<Block, numBlocks> orderFromIndex (int index)
{
    std::array<Block, numBlocks> order { Block::Cuts, Block::Databend, Block::Grains, Block::Spectral, Block::Metal };
    int radix = 24;
    for (int i = 0; i < numBlocks - 1; ++i)
    {
        const int pick = index / radix;
        index %= radix;
        std::rotate (order.begin() + i, order.begin() + i + pick, order.begin() + i + pick + 1);
        radix /= numBlocks - 1 - i;
    }
    return order;
}

inline int indexFromOrder (const std::array<Block, numBlocks>& order)
{
    int index = 0, radix = 24;
    for (int i = 0; i < numBlocks - 1; ++i)
    {
        int smaller = 0;
        for (int j = i + 1; j < numBlocks; ++j)
            smaller += order[(size_t) j] < order[(size_t) i] ? 1 : 0;
        index += smaller * radix;
        radix /= numBlocks - 1 - i;
    }
    return index;
}

} // namespace toil
