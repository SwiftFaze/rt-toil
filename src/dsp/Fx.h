#pragma once

#include <array>

namespace skitter
{

enum class Fx : int
{
    None = 0,
    Hold,      // keep the previous step's effect running without retriggering it
    Stutter,
    Reverse,
    Tape,
    Shuffle,
    Grains,
    Freeze,
    Crush,
    BufferFm,
    Resonate,
    Databend,
    Gate
};

inline constexpr int numFx = 13;
inline constexpr int firstAudibleFx = (int) Fx::Stutter;
inline constexpr int numAudibleFx = numFx - firstAudibleFx;

struct FxInfo
{
    const char* name;
    const char* code;
    const char* xName;
    const char* yName;
};

// Order matches Fx. It is also the saved value of each step's effect parameter,
// so new effects go at the end.
inline constexpr std::array<FxInfo, numFx> fxInfo {{
    { "None",      "",    "-",        "-" },
    { "Hold",      "HLD", "-",        "-" },
    { "Stutter",   "STU", "Division", "Pitch ramp" },
    { "Reverse",   "REV", "Speed",    "Chunks" },
    { "Tape",      "TPE", "Time",     "Stop / Spin up" },
    { "Shuffle",   "SHF", "Reach",    "Slices" },
    { "Grains",    "GRN", "Density",  "Spray" },
    { "Freeze",    "FRZ", "Shift",    "Thin out" },
    { "Crush",     "CRU", "Rate",     "Bits" },
    { "Buffer FM", "FM",  "Freq",     "Depth" },
    { "Resonate",  "RES", "Note",     "Ring" },
    { "Databend",  "DAT", "Damage",   "Block rate" },
    { "Gate",      "GAT", "Open",     "Pulses" },
}};

inline const FxInfo& info (Fx fx) { return fxInfo[(size_t) fx]; }

struct StepSpec
{
    Fx fx = Fx::None;
    float x = 0.5f;
    float y = 0.5f;
    float chance = 1.0f;
};

} // namespace skitter
