#pragma once

#include "Parameters.h"
#include "Scope.h"

namespace skitter
{

// MIDI notes that play effects directly: this note is the first audible effect, and
// the rest follow in order. It is C1 in Ableton's note naming.
inline constexpr int firstFxNote = 36;

class SkitterProcessor : public juce::AudioProcessor
{
public:
    SkitterProcessor();

    void prepareToPlay (double sampleRate, int maximumBlockSize) override;
    void releaseResources() override {}
    void reset() override { engine.reset(); }
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Skitter"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState state;
    const GlitchEngine& getEngine() const { return engine; }
    const Scope& getScope() const { return scope; }

private:
    Transport readTransport() const;
    void handleMidi (const juce::MidiMessage&);

    ParameterReader parameters { state };
    GlitchEngine engine;
    Scope scope;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SkitterProcessor)
};

} // namespace skitter
