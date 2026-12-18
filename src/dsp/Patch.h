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
enum class Block
{
    Cuts, Databend, Grains, Spectral, Metal, Vca, Distortion, Delay, Slow,
    Feedback, Roll, Laser, Mouth, Sieve, Dive, Split, Code, Rewind, Spiral, Ring
};
inline constexpr int numBlockTypes = 20;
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
    SlowSpeed, SlowLength, SlowRamp, SlowWet,
    FbAmount, FbTime, FbTone, FbDrive,
    RollChance, RollRepeats, RollCurve, RollPitch, RollFade, RollWet,
    LaserZap, LaserPitch, LaserSweep, LaserTime, LaserFeedback, LaserWet,
    MouthVowel, MouthTalk, MouthSize, MouthResonance, MouthWet,
    SieveKeep, SieveFlicker, SieveNoise, SieveHold, SieveWet,
    DiveDepth, DiveTime, DiveCurve, DiveSense, DiveWet,
    SplitRate, SplitChaos, SplitHaas, SplitHollow, SplitWet,
    CodeSteps, CodeHits, CodeRotate, CodeSize, CodeGate, CodeFilter,
    RewindChance, RewindLength, RewindSpin, RewindBrake, RewindWet,
    SpiralShift, SpiralFeedback, SpiralDelay, SpiralSpread, SpiralWet,
    RingNote, RingJump, RingRate, RingGlide, RingShape, RingWet
};
inline constexpr int numKnobs = 101;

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
    { "feedback",   "Feedback",   43, 4, { "Sync", nullptr, nullptr } },
    { "roll",       "Roll",       47, 6, { "Reverse", nullptr, nullptr } },
    { "laser",      "Laser",      53, 6, {} },
    { "mouth",      "Mouth",      59, 5, { "Glide", nullptr, nullptr } },
    { "sieve",      "Sieve",      64, 5, {} },
    { "dive",       "Dive",       69, 5, { "On beat", nullptr, nullptr } },
    { "split",      "Split",      74, 5, {} },
    { "code",       "Code",       79, 6, { "Invert", nullptr, nullptr } },
    { "rewind",     "Rewind",     85, 5, {} },
    { "spiral",     "Spiral",     90, 5, {} },
    { "ring",       "Ring",       95, 6, {} },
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
    { "fb_amount",      "Amount",    0.5f,  false },
    { "fb_time",        "Time",      0.4f,  false },
    { "fb_tone",        "Tone",      0.5f,  true  },
    { "fb_drive",       "Drive",     0.3f,  false },
    { "roll_chance",    "Chance",    0.4f,  false },
    { "roll_repeats",   "Repeats",   0.4f,  false },
    { "roll_curve",     "Curve",     0.7f,  true  },
    { "roll_pitch",     "Pitch",     0.5f,  true  },
    { "roll_fade",      "Fade",      0.2f,  false },
    { "roll_wet",       "Dry/Wet",   1.0f,  false },
    { "laser_zap",      "Zap",       0.5f,  false },
    { "laser_pitch",    "Pitch",     0.5f,  false },
    { "laser_sweep",    "Sweep",     0.5f,  false },
    { "laser_time",     "Time",      0.3f,  false },
    { "laser_feedback", "Feedback",  0.2f,  false },
    { "laser_wet",      "Dry/Wet",   1.0f,  false },
    { "mouth_vowel",    "Vowel",     0.0f,  false },
    { "mouth_talk",     "Talk",      0.5f,  false },
    { "mouth_size",     "Size",      0.5f,  true  },
    { "mouth_res",      "Resonance", 0.5f,  false },
    { "mouth_wet",      "Dry/Wet",   1.0f,  false },
    { "sieve_keep",     "Keep",      0.3f,  false },
    { "sieve_flicker",  "Flicker",   0.3f,  false },
    { "sieve_noise",    "Noise",     0.0f,  false },
    { "sieve_hold",     "Hold",      0.0f,  false },
    { "sieve_wet",      "Dry/Wet",   1.0f,  false },
    { "dive_depth",     "Depth",     0.2f,  true  },
    { "dive_time",      "Time",      0.4f,  false },
    { "dive_curve",     "Curve",     0.5f,  false },
    { "dive_sense",     "Sense",     0.5f,  false },
    { "dive_wet",       "Dry/Wet",   1.0f,  false },
    { "split_rate",     "Rate",      0.5f,  false },
    { "split_chaos",    "Chaos",     0.5f,  false },
    { "split_haas",     "Haas",      0.3f,  false },
    { "split_hollow",   "Hollow",    0.3f,  false },
    { "split_wet",      "Dry/Wet",   1.0f,  false },
    { "code_steps",     "Steps",     0.5f,  false },
    { "code_hits",      "Hits",      0.4f,  false },
    { "code_rotate",    "Rotate",    0.0f,  false },
    { "code_size",      "Step",      0.5f,  false },
    { "code_gate",      "Gate",      0.6f,  false },
    { "code_filter",    "Filter",    0.0f,  false },
    { "rewind_chance",  "Chance",    0.3f,  false },
    { "rewind_length",  "Length",    0.4f,  false },
    { "rewind_spin",    "Spin",      0.4f,  false },
    { "rewind_brake",   "Brake",     0.3f,  false },
    { "rewind_wet",     "Dry/Wet",   1.0f,  false },
    { "spiral_shift",   "Shift",     0.65f, true  },
    { "spiral_feedback","Feedback",  0.6f,  false },
    { "spiral_delay",   "Delay",     0.3f,  false },
    { "spiral_spread",  "Spread",    0.0f,  false },
    { "spiral_wet",     "Dry/Wet",   0.6f,  false },
    { "ring_note",      "Note",      0.5f,  false },
    { "ring_jump",      "Jump",      0.4f,  false },
    { "ring_rate",      "Rate",      0.5f,  false },
    { "ring_glide",     "Glide",     0.1f,  false },
    { "ring_shape",     "Shape",     0.0f,  false },
    { "ring_wet",       "Dry/Wet",   0.8f,  false },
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

// The settings of an LFO (Rate, Smooth, Phase) or envelope (Attack, Release, Gate) that
// another source can move.
inline constexpr int numSourceParams = 3;

struct Source
{
    SourceKind kind = SourceKind::Lfo;
    Lfo lfo;
    Envelope envelope;
    std::array<Mover, numSourceParams> mover {};
    std::array<float, numSourceParams> amount {};

    bool isOn() const { return kind == SourceKind::Lfo ? lfo.on : envelope.on; }
    bool operator== (const Source& o) const
    {
        return kind == o.kind && (kind == SourceKind::Lfo ? lfo == o.lfo : envelope == o.envelope)
            && mover == o.mover && amount == o.amount;
    }
    bool operator!= (const Source& o) const { return ! (*this == o); }
};

//==============================================================================
// Patch cables. Each block takes its sound from the block before it, from the dry
// input, or from any earlier block, so chains can split into branches. Blocks whose
// output nothing takes are mixed together at the end. A Feedback block also has a
// return: the end of the chain, or any block, even a later one.

using Route = uint8_t;
inline constexpr Route previousBlock = 0; // the block before, or the dry input for the first
inline constexpr Route dryInput = 1;
inline constexpr Route chainEnd = 0;      // for a return: what comes out of the chain
inline constexpr Route fromBlock (int slot) { return (Route) (slot + 2); }
inline constexpr int blockOf (Route r) { return (int) r - 2; } // negative for the others

//==============================================================================

struct Module
{
    Block type = Block::Cuts;
    bool on = true;
    Route input = previousBlock; // where its sound comes from
    Route from = chainEnd;       // Feedback only: what it sends back
    bool folded = false;         // shown minimised. Only the screen cares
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
    if (a.type != b.type || a.on != b.on || a.switches != b.switches || a.input != b.input
        || (a.type == Block::Feedback && a.from != b.from))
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
    const auto fix = [gone] (Mover& mover, float& amount)
    {
        if (mover == gone)
        {
            mover = Mover::None;
            amount = 0.0f;
        }
        else if (mover > gone)
        {
            mover = (Mover) ((int) mover - 1);
        }
    };
    for (auto& m : patch.modules)
        for (size_t k = 0; k < m.mover.size(); ++k)
            fix (m.mover[k], m.amount[k]);
    for (auto& s : patch.sources)
        for (size_t p = 0; p < s.mover.size(); ++p)
            fix (s.mover[p], s.amount[p]);
}

// A route after the block at slot was taken out: to it becomes the usual one, and to
// later blocks moves down one.
inline Route routeAfterRemoving (Route r, int slot)
{
    const auto b = blockOf (r);
    return b < 0 ? r : b == slot ? previousBlock : b > slot ? fromBlock (b - 1) : r;
}

// Keeps every cable on the same blocks after one moves from one place to another. An
// input that would now come from a later block goes back to the usual one.
inline void fixRoutesAfterMoving (Patch& patch, int from, int to)
{
    const auto moved = [from, to] (int b)
    {
        if (b == from)
            return to;
        if (from < to && b > from && b <= to)
            return b - 1;
        if (to < from && b >= to && b < from)
            return b + 1;
        return b;
    };
    for (int i = 0; i < patch.count; ++i)
    {
        auto& m = patch.module (i);
        if (blockOf (m.input) >= 0)
        {
            const auto b = moved (blockOf (m.input));
            m.input = b < i ? fromBlock (b) : previousBlock;
        }
        if (blockOf (m.from) >= 0)
            m.from = fromBlock (moved (blockOf (m.from)));
    }
}

// Moves the block at from to to, the others shuffling along, with every cable kept on the
// same blocks. The chain page also uses it to show the cables a drag will leave.
inline void moveModule (Patch& patch, int from, int to)
{
    if (from == to || from < 0 || to < 0 || from >= patch.count || to >= patch.count)
        return;
    const auto moving = patch.module (from);
    if (from < to)
        for (int i = from; i < to; ++i)
            patch.module (i) = patch.module (i + 1);
    else
        for (int i = from; i > to; --i)
            patch.module (i) = patch.module (i - 1);
    patch.module (to) = moving;
    fixRoutesAfterMoving (patch, from, to);
}

inline void fixRoutesAfterRemoving (Patch& patch, int slot)
{
    for (int i = 0; i < patch.count; ++i)
    {
        auto& m = patch.module (i);
        m.input = routeAfterRemoving (m.input, slot);
        if (blockOf (m.input) >= i)
            m.input = previousBlock;
        m.from = routeAfterRemoving (m.from, slot);
    }
}

// A mover after a source was taken out, for things outside the patch that name one.
inline Mover afterRemoving (Mover m, int index)
{
    const auto gone = moverOf (index);
    return m == gone ? Mover::None : m > gone ? (Mover) ((int) m - 1) : m;
}

} // namespace toil
