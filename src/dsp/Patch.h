#pragma once

// What a sound is made of: a chain of modules in order, where every knob sits and what
// moves it, and the LFOs and envelopes doing the moving. Random makes these, the knobs
// edit them and the engine plays them.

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

// The kinds of module. A chain can hold any of them, the same one more than once.
enum class Block { Cuts, Databend, Grains, Spectral, Metal, Vca, Distortion, Delay, Slow };
inline constexpr int numBlockTypes = 9;
inline constexpr int maxModules = 8;
inline constexpr int maxSwitches = 3;

// Every knob of every kind of module. A module only uses its own.
enum class Knob
{
    CutLength, CutStutter, CutSilence, CutJump, CutPitch,
    BendDamage, BendBlock, BendType, BendCrush,
    GrainSize, GrainDensity, GrainSpray, GrainPitch, GrainStretch,
    SpecFreeze, SpecSmear, SpecShift,
    MetalNote, MetalRing, MetalMaterial, MetalFm, MetalWet,
    VcaVolume,
    DistMode, DistDrive, DistCharacter, DistFeedback, DistBias, DistTone, DistPunch, DistWet,
    DelayTime, DelayFeedback, DelayTaps, DelaySpread, DelayDiffusion, DelayWobble, DelayTone, DelayWet,
    SlowSpeed, SlowLength, SlowRamp, SlowWet
};
inline constexpr int numKnobs = 43;

struct BlockInfo
{
    const char* id; // saved in projects, so never change one
    const char* name;
    int firstKnob, knobCount;
    std::array<const char*, maxSwitches> switches; // nullptr where there isn't one
};

inline constexpr std::array<BlockInfo, numBlockTypes> blockInfo {{
    { "cuts",       "Cuts",       0,  5, { "Sync", nullptr, nullptr } },
    { "databend",   "Databend",   5,  4, {} },
    { "grains",     "Grains",     9,  5, {} },
    { "spectral",   "Spectral",   14, 3, {} },
    { "metal",      "Metal",      17, 5, {} },
    { "vca",        "VCA",        22, 1, { "Mute", nullptr, nullptr } },
    { "distortion", "Distortion", 23, 8, {} },
    { "delay",      "Delay",      31, 8, { "Sync", "Ping-pong", "Repitch" } },
    { "slow",       "Slow",       39, 4, { "Stretch", nullptr, nullptr } },
}};

inline const BlockInfo& infoOf (Block b) { return blockInfo[(size_t) b]; }

inline int switchCount (Block b)
{
    const auto& s = infoOf (b).switches;
    return (int) std::count_if (s.begin(), s.end(), [] (const char* name) { return name != nullptr; });
}

struct KnobInfo
{
    const char* id; // saved in projects, so never change one
    const char* name;
    float initial;
    bool bipolar; // rests at the centre
};

inline constexpr std::array<KnobInfo, numKnobs> knobInfo {{
    { "cut_length",     "Length",    0.5f,  false },
    { "cut_stutter",    "Stutter",   0.5f,  false },
    { "cut_silence",    "Silence",   0.2f,  false },
    { "cut_jump",       "Jump",      0.3f,  false },
    { "cut_pitch",      "Pitch",     0.1f,  false },
    { "bend_damage",    "Damage",    0.4f,  false },
    { "bend_block_len", "Block",     0.5f,  false },
    { "bend_type",      "Type",      0.1f,  false },
    { "bend_crush",     "Crush",     0.0f,  false },
    { "grain_size",     "Size",      0.5f,  false },
    { "grain_density",  "Density",   0.5f,  false },
    { "grain_spray",    "Spray",     0.3f,  false },
    { "grain_pitch",    "Pitch",     0.5f,  true  },
    { "grain_stretch",  "Stretch",   0.2f,  false },
    { "spec_freeze",    "Freeze",    0.3f,  false },
    { "spec_smear",     "Smear",     0.2f,  false },
    { "spec_shift",     "Shift",     0.5f,  true  },
    { "metal_note",     "Note",      0.4f,  false },
    { "metal_ring",     "Ring",      0.5f,  false },
    { "metal_material", "Material",  0.5f,  false },
    { "metal_fm",       "FM",        0.1f,  false },
    { "metal_wet",      "Dry/Wet",   1.0f,  false },
    { "vca_volume",     "Volume",    0.8f,  false },
    { "dist_mode",      "Mode",      0.0f,  false },
    { "dist_drive",     "Drive",     0.4f,  false },
    { "dist_character", "Character", 0.5f,  false },
    { "dist_feedback",  "Feedback",  0.5f,  true  },
    { "dist_bias",      "Bias",      0.5f,  true  },
    { "dist_tone",      "Tone",      0.5f,  true  },
    { "dist_punch",     "Punch",     0.5f,  true  },
    { "dist_wet",       "Dry/Wet",   1.0f,  false },
    { "delay_time",     "Time",      0.4f,  false },
    { "delay_feedback", "Feedback",  0.4f,  false },
    { "delay_taps",     "Taps",      0.0f,  false },
    { "delay_spread",   "Spread",    0.3f,  false },
    { "delay_diffusion","Diffusion", 0.0f,  false },
    { "delay_wobble",   "Wobble",    0.0f,  false },
    { "delay_tone",     "Tone",      0.5f,  true  },
    { "delay_wet",      "Dry/Wet",   0.5f,  false },
    { "slow_speed",     "Speed",     0.5f,  false },
    { "slow_length",    "Length",    0.5f,  false },
    { "slow_ramp",      "Ramp",      0.0f,  false },
    { "slow_wet",       "Dry/Wet",   1.0f,  false },
}};

using KnobValues = std::array<float, numKnobs>;
using Switches = std::array<bool, maxSwitches>;

inline constexpr float get (const KnobValues& values, Knob knob) { return values[(size_t) knob]; }

inline bool ownsKnob (Block b, int knob)
{
    const auto& info = infoOf (b);
    return knob >= info.firstKnob && knob < info.firstKnob + info.knobCount;
}

//==============================================================================
// What moves knobs: a list of up to eight sources, each an LFO or an envelope. A Mover
// names one of them, counting from 1, or none.

inline constexpr int maxSources = 8;
inline constexpr int numMovers = maxSources + 1; // None included, so a Mover indexes the sources

enum class Mover : uint8_t { None };
inline constexpr Mover moverOf (int source) { return (Mover) (source + 1); }
inline constexpr int sourceOf (Mover m) { return (int) m - 1; }

enum class LfoShape { Sine, Triangle, SawUp, SawDown, Square, SampleHold, SmoothRandom };
inline constexpr int numShapes = 7;

struct Lfo
{
    LfoShape shape = LfoShape::Sine;
    float rate = 0.5f;   // 0..1: Hz when free, a note length when synced
    bool sync = false;
    float smooth = 0.0f; // softens the edges of saws, squares and sample & hold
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

enum class SourceKind { Lfo, Envelope };

struct Source
{
    SourceKind kind = SourceKind::Lfo;
    Lfo lfo;
    Envelope envelope;

    bool isOn() const { return kind == SourceKind::Lfo ? lfo.on : envelope.on; }
    bool operator== (const Source& o) const
    {
        return kind == o.kind && (kind == SourceKind::Lfo ? lfo == o.lfo : envelope == o.envelope);
    }
    bool operator!= (const Source& o) const { return ! (*this == o); }
};

//==============================================================================

struct Module
{
    Block type = Block::Cuts;
    bool on = true;
    KnobValues value {};
    std::array<Mover, numKnobs> mover {};
    KnobValues amount {};
    Switches switches {};

    Module() : Module (Block::Cuts) {}
    explicit Module (Block kind) : type (kind)
    {
        for (size_t i = 0; i < (size_t) numKnobs; ++i)
            value[i] = knobInfo[i].initial;
    }

    int firstKnob() const { return infoOf (type).firstKnob; }
    int knobCount() const { return infoOf (type).knobCount; }
    bool isOn (int switchIndex) const { return switches[(size_t) switchIndex]; }
};

// Only the knobs a module uses count.
inline bool sameModule (const Module& a, const Module& b)
{
    if (a.type != b.type || a.on != b.on || a.switches != b.switches)
        return false;
    for (int k = a.firstKnob(); k < a.firstKnob() + a.knobCount(); ++k)
        if (a.value[(size_t) k] != b.value[(size_t) k] || a.mover[(size_t) k] != b.mover[(size_t) k]
            || a.amount[(size_t) k] != b.amount[(size_t) k])
            return false;
    return true;
}

// The sources every patch had before they could be added: four LFOs and an envelope.
inline std::array<Source, maxSources> defaultSources()
{
    std::array<Source, maxSources> s {};
    s[0].lfo = { LfoShape::SmoothRandom, 0.39f, false, 0.0f, 0.0f };
    s[1].lfo = { LfoShape::SampleHold, 0.72f, false, 0.0f, 0.0f };
    s[2].lfo = { LfoShape::Sine, 2.0f / 12.0f + 0.01f, true, 0.0f, 0.0f };
    s[3].lfo = { LfoShape::Square, 6.0f / 12.0f + 0.01f, true, 0.2f, 0.0f };
    s[4].kind = SourceKind::Envelope;
    return s;
}

struct Patch
{
    int number = 0; // catalogue number of the roll it came from
    std::array<Module, maxModules> modules {};
    int count = 0; // modules in use, from the front. A new patch is empty
    std::array<Source, maxSources> sources {};
    int sourceCount = 0;

    Patch() = default;

    Module& module (int i) { return modules[(size_t) i]; }
    const Module& module (int i) const { return modules[(size_t) i]; }
    const Source& source (int i) const { return sources[(size_t) i]; }
    bool isUnipolar (Mover m) const
    {
        return m != Mover::None && sourceOf (m) < sourceCount && sources[(size_t) sourceOf (m)].kind == SourceKind::Envelope;
    }
};

inline bool sameSound (const Patch& a, const Patch& b)
{
    if (a.count != b.count || a.sourceCount != b.sourceCount)
        return false;
    for (int i = 0; i < a.count; ++i)
        if (! sameModule (a.module (i), b.module (i)))
            return false;
    for (int i = 0; i < a.sourceCount; ++i)
        if (a.source (i) != b.source (i))
            return false;
    return true;
}

// The same kinds of module in the same order, so knobs can glide from one to the other.
inline bool sameShape (const Patch& a, const Patch& b)
{
    if (a.count != b.count)
        return false;
    for (int i = 0; i < a.count; ++i)
        if (a.module (i).type != b.module (i).type)
            return false;
    return true;
}

// Takes a source out, and anything it moved stops moving. Later sources move up one.
inline void removeSource (Patch& patch, int index)
{
    if (index < 0 || index >= patch.sourceCount)
        return;
    for (int i = index; i + 1 < patch.sourceCount; ++i)
        patch.sources[(size_t) i] = patch.sources[(size_t) i + 1];
    --patch.sourceCount;
    const auto gone = moverOf (index);
    for (auto& m : patch.modules)
        for (size_t k = 0; k < m.mover.size(); ++k)
        {
            if (m.mover[k] == gone)
            {
                m.mover[k] = Mover::None;
                m.amount[k] = 0.0f;
            }
            else if (m.mover[k] > gone)
            {
                m.mover[k] = (Mover) ((int) m.mover[k] - 1);
            }
        }
}

// A mover after a source was taken out, for things outside the patch that name one.
inline Mover afterRemoving (Mover m, int index)
{
    const auto gone = moverOf (index);
    return m == gone ? Mover::None : m > gone ? (Mover) ((int) m - 1) : m;
}

} // namespace toil
