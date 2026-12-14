#pragma once

#include "../dsp/GlitchEngine.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <atomic>

namespace skitter
{

namespace ids
{
inline constexpr auto mix = "mix", output = "output", rate = "rate", length = "length",
                      swing = "swing", chaos = "chaos", evolve = "evolve", seed = "seed",
                      feedback = "feedback", drive = "drive", smooth = "smooth", midiY = "midiY";

enum class StepField { fx, x, y, chance };
juce::String step (int index, StepField);
}

inline constexpr int maxSeed = 9999;

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

// Cached pointers to the live values, so the audio thread never looks anything up.
class ParameterReader
{
public:
    explicit ParameterReader (juce::AudioProcessorValueTreeState&);
    EngineParams read() const;

private:
    using Value = std::atomic<float>*;
    struct Step { Value fx, x, y, chance; };

    std::array<Step, maxSteps> steps;
    Value mix, output, rate, length, swing, chaos, evolve, seed, feedback, drive, smooth, midiY;
};

// Human-readable values of a step's X and Y for the given effect.
juce::String describeX (Fx, float x);
juce::String describeY (Fx, float y);

} // namespace skitter
