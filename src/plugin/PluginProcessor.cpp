#include "PluginProcessor.h"

#include "PluginEditor.h"

namespace skitter
{

SkitterProcessor::SkitterProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo())
                                       .withOutput ("Output", juce::AudioChannelSet::stereo())),
      state (*this, nullptr, "Skitter", createParameterLayout())
{
}

void SkitterProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate);
    scope.prepare (sampleRate);
}

bool SkitterProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainInputChannelSet() == juce::AudioChannelSet::stereo()
        && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

Transport SkitterProcessor::readTransport() const
{
    Transport transport;
    if (auto* host = getPlayHead())
    {
        if (const auto position = host->getPosition())
        {
            transport.bpm = juce::jlimit (20.0, 999.0, position->getBpm().orFallback (120.0));
            if (const auto ppq = position->getPpqPosition())
            {
                transport.ppq = *ppq;
                transport.playing = position->getIsPlaying();
            }
        }
    }
    return transport;
}

void SkitterProcessor::handleMidi (const juce::MidiMessage& message)
{
    if (message.isAllNotesOff() || message.isAllSoundOff())
    {
        engine.allNotesOff();
        return;
    }

    const auto index = message.getNoteNumber() - firstFxNote;
    if (message.isNoteOn() && index >= 0 && index < numAudibleFx)
        engine.noteOn (message.getNoteNumber(), (Fx) (firstAudibleFx + index), message.getFloatVelocity());
    else if (message.isNoteOff())
        engine.noteOff (message.getNoteNumber());
}

void SkitterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    const juce::ScopedNoDenormals noDenormals;
    if (buffer.getNumChannels() < 2)
        return;

    const auto params = parameters.read();
    const auto transport = readTransport();
    const auto beatsPerSample = transport.bpm / (60.0 * getSampleRate());
    auto* left = buffer.getWritePointer (0);
    auto* right = buffer.getWritePointer (1);

    int done = 0;
    const auto renderUpTo = [&] (int end)
    {
        if (end <= done)
            return;
        auto segment = transport;
        segment.ppq += done * beatsPerSample;
        engine.process (left + done, right + done, end - done, params, segment);
        scope.push (left + done, right + done, end - done, engine.displayFx(), engine.displayStep());
        done = end;
    };

    // Split the block at each note so it lands on the exact sample.
    for (const auto event : midi)
    {
        renderUpTo (juce::jmin (event.samplePosition, buffer.getNumSamples()));
        handleMidi (event.getMessage());
    }
    renderUpTo (buffer.getNumSamples());
}

juce::AudioProcessorEditor* SkitterProcessor::createEditor() { return new SkitterEditor (*this); }

void SkitterProcessor::getStateInformation (juce::MemoryBlock& destination)
{
    if (const auto xml = state.copyState().createXml())
        copyXmlToBinary (*xml, destination);
}

void SkitterProcessor::setStateInformation (const void* data, int size)
{
    if (const auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (juce::ValueTree::fromXml (*xml));
}

} // namespace skitter

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new skitter::SkitterProcessor(); }
