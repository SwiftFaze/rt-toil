// Loads the built Skitter.vst3 the way a DAW does and checks that it behaves:
//   skitter_hostcheck <Skitter.vst3> <output folder>
// Writes a WAV per factory preset and screenshots of the editor to the output folder.

#include "plugin/PluginEditor.h"
#include "plugin/Presets.h"

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include <iostream>

using namespace skitter;

namespace
{

constexpr double sampleRate = 48000.0;
constexpr double bpm = 140.0;
constexpr int blockSize = 512;
constexpr int bars = 8;

int failures = 0;

void check (bool ok, const juce::String& what)
{
    std::cout << (ok ? "ok    " : "FAIL  ") << what << std::endl;
    failures += ok ? 0 : 1;
}

struct PlayHead : juce::AudioPlayHead
{
    juce::int64 samples = 0;

    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setBpm (bpm);
        info.setTimeInSamples (samples);
        info.setPpqPosition ((double) samples * bpm / (60.0 * sampleRate));
        info.setTimeSignature (TimeSignature { 4, 4 });
        info.setIsPlaying (true);
        return info;
    }
};

// A two-bar break with a bass line, synthesised so the repo carries no samples.
juce::AudioBuffer<float> makeBreak()
{
    const auto sixteenth = sampleRate * 60.0 / bpm / 4.0;
    juce::AudioBuffer<float> audio (2, (int) (sixteenth * 16.0 * bars));
    audio.clear();
    juce::Random random (7);

    const auto add = [&] (double start, double seconds, auto&& voice)
    {
        const auto first = (int) start;
        const auto length = juce::jmin ((int) (seconds * sampleRate), audio.getNumSamples() - first);
        for (int i = 0; i < length; ++i)
        {
            const auto t = i / sampleRate;
            const auto fadeOut = juce::jmin (1.0, (length - i) / 200.0);
            const auto frame = voice (t);
            audio.addSample (0, first + i, (float) (frame.first * fadeOut));
            audio.addSample (1, first + i, (float) (frame.second * fadeOut));
        }
    };
    const auto tau = juce::MathConstants<double>::twoPi;

    const juce::String kick  ("x..x..x...x..x..x.x...x....x..x.");
    const juce::String snare ("....x..x.x..x.......x..x.x..x.xx");
    const juce::String hat   ("x.xxx.x.x.xxx.xxx.x.x.xxx.x.xxx.");
    const int bass[] { 33, 0, 0, 33, 0, 36, 0, 0, 33, 0, 0, 45, 0, 40, 0, 0,
                       31, 0, 0, 31, 0, 34, 0, 0, 29, 0, 41, 0, 29, 0, 28, 0 };

    for (int s = 0; s < 16 * bars; ++s)
    {
        const auto at = s * sixteenth;
        const auto p = s % 32;
        if (kick[p] == 'x')
            add (at, 0.3, [&] (double t)
            {
                const auto v = 0.75 * std::exp (-t * 11.0) * std::sin (tau * (48.0 * t + 5.0 * (1.0 - std::exp (-t * 45.0))));
                return std::pair { v, v };
            });
        if (snare[p] == 'x')
            add (at, 0.18, [&] (double t)
            {
                const auto body = 0.3 * std::exp (-t * 25.0) * std::sin (tau * 190.0 * t);
                const auto l = random.nextDouble() - 0.5, r = random.nextDouble() - 0.5;
                const auto e = 0.5 * std::exp (-t * 22.0);
                return std::pair { body + l * e, body + (0.7 * l + 0.3 * r) * e };
            });
        if (hat[p] == 'x')
            add (at, 0.05, [&, last = 0.0] (double t) mutable
            {
                const auto n = random.nextDouble() - 0.5;
                const auto v = (n - last) * 0.22 * std::exp (-t * 90.0);
                last = n;
                return std::pair { v * 0.8, v };
            });
        if (bass[p] > 0)
            add (at, sixteenth * 1.8 / sampleRate, [&, hz = juce::MidiMessage::getMidiNoteInHertz (bass[p])] (double t)
            {
                const auto v = 0.22 * std::tanh (2.5 * std::sin (tau * hz * t + 1.8 * std::exp (-t * 9.0) * std::sin (tau * hz * 2.0 * t)));
                return std::pair { v, v };
            });
    }
    audio.applyGain (0.9f / audio.getMagnitude (0, audio.getNumSamples()));
    return audio;
}

// Loudness of b relative to a, in dB.
double levelChange (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
{
    return juce::Decibels::gainToDecibels (b.getRMSLevel (0, 0, b.getNumSamples()) / a.getRMSLevel (0, 0, a.getNumSamples()));
}

struct Result
{
    juce::AudioBuffer<float> audio;
    double cpuPercent = 0.0;
};

Result render (juce::AudioProcessor& plugin, const juce::AudioBuffer<float>& input, int heldNote = -1)
{
    PlayHead playHead;
    plugin.setPlayHead (&playHead);
    plugin.setRateAndBufferSizeDetails (sampleRate, blockSize);
    plugin.prepareToPlay (sampleRate, blockSize);

    Result result { input, 0.0 };
    const auto started = juce::Time::getMillisecondCounterHiRes();
    for (int pos = 0; pos < input.getNumSamples(); pos += blockSize)
    {
        const auto n = juce::jmin (blockSize, input.getNumSamples() - pos);
        juce::AudioBuffer<float> block (result.audio.getArrayOfWritePointers(), 2, pos, n);
        juce::MidiBuffer midi;
        if (heldNote >= 0 && pos == 0)
            midi.addEvent (juce::MidiMessage::noteOn (1, heldNote, (juce::uint8) 1), 0);
        playHead.samples = pos;
        plugin.processBlock (block, midi);
    }
    const auto elapsed = (juce::Time::getMillisecondCounterHiRes() - started) / 1000.0;
    result.cpuPercent = 100.0 * elapsed / (input.getNumSamples() / sampleRate);

    plugin.releaseResources();
    plugin.setPlayHead (nullptr);
    return result;
}

bool isFinite (const juce::AudioBuffer<float>& audio)
{
    for (int ch = 0; ch < audio.getNumChannels(); ++ch)
        for (int i = 0; i < audio.getNumSamples(); ++i)
            if (! std::isfinite (audio.getSample (ch, i)))
                return false;
    return true;
}

// Fraction of samples that audibly differ.
double difference (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
{
    int changed = 0;
    for (int i = 0; i < a.getNumSamples(); ++i)
        changed += std::abs (a.getSample (0, i) - b.getSample (0, i)) > 0.01f ? 1 : 0;
    return (double) changed / a.getNumSamples();
}

void writeWav (const juce::File& file, const juce::AudioBuffer<float>& audio)
{
    file.deleteFile();
    juce::WavAudioFormat format;
    std::unique_ptr<juce::OutputStream> stream = file.createOutputStream();
    const auto options = juce::AudioFormatWriterOptions {}.withSampleRate (sampleRate)
                                                          .withNumChannels (2)
                                                          .withBitsPerSample (24);
    if (auto writer = format.createWriterFor (stream, options))
        writer->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples());
}

void copyParameters (juce::AudioProcessor& from, juce::AudioProcessor& to)
{
    for (auto* source : from.getParameters())
        for (auto* target : to.getParameters())
            if (source->getName (100) == target->getName (100))
                target->setValue (source->getValue());
}

bool parametersMatch (juce::AudioProcessor& expected, juce::AudioProcessor& actual)
{
    for (auto* parameter : expected.getParameters())
    {
        const auto& others = actual.getParameters();
        const auto match = std::find_if (others.begin(), others.end(), [&] (auto* other)
        {
            return other->getName (100) == parameter->getName (100)
                && std::abs (other->getValue() - parameter->getValue()) < 1.0e-4f;
        });
        if (match == others.end())
        {
            std::cout << "      lost: " << parameter->getName (100) << std::endl;
            return false;
        }
    }
    return true;
}

void writeScreenshot (const juce::File& file, int preset)
{
    SkitterProcessor processor;
    loadPreset (processor.state, preset);
    render (processor, makeBreak());

    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    juce::MessageManager::getInstance()->runDispatchLoopUntil (150);
    const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.5f);
    file.deleteFile();
    if (const auto stream = file.createOutputStream())
        juce::PNGImageFormat().writeImageToStream (image, *stream);
}

} // namespace

int main (int argc, char* argv[])
{
    if (argc < 3)
    {
        std::cout << "usage: skitter_hostcheck <Skitter.vst3> <output folder>" << std::endl;
        return 2;
    }

    const juce::ScopedJuceInitialiser_GUI juceRuntime;
    const auto here = juce::File::getCurrentWorkingDirectory();
    const auto pluginFile = here.getChildFile (juce::String::fromUTF8 (argv[1]));
    const auto output = here.getChildFile (juce::String::fromUTF8 (argv[2]));
    output.createDirectory();

    juce::VST3PluginFormat format;
    juce::OwnedArray<juce::PluginDescription> found;
    format.findAllTypesForFile (found, pluginFile.getFullPathName());
    check (found.size() == 1, "a host scan finds one plugin");
    if (found.isEmpty())
        return 1;
    check (! found[0]->isInstrument, "it is listed as an effect, category " + found[0]->category);

    const auto load = [&]
    {
        juce::String error;
        auto instance = format.createInstanceFromDescription (*found[0], sampleRate, blockSize, error);
        if (instance == nullptr)
            std::cout << error << std::endl;
        return instance;
    };
    const auto plugin = load();
    check (plugin != nullptr, "it loads");
    if (plugin == nullptr)
        return 1;
    check (plugin->getLatencySamples() == 0, "it reports zero latency");
    check (plugin->acceptsMidi(), "it accepts MIDI");

    const auto dry = makeBreak();
    writeWav (output.getChildFile ("00 Dry.wav"), dry);

    for (int i = 0; i < (int) factoryPresets().size(); ++i)
    {
        SkitterProcessor source;
        loadPreset (source.state, i);
        copyParameters (source, *plugin);
        const auto result = render (*plugin, dry);

        const juce::String name (factoryPresets()[(size_t) i].name);
        const auto peak = result.audio.getMagnitude (0, result.audio.getNumSamples());
        const auto changed = difference (dry, result.audio);
        const auto isInit = i == 0;
        check (isFinite (result.audio) && peak > 0.1f && peak < 2.0f && (isInit ? changed == 0.0 : changed > 0.1),
               name.paddedRight (' ', 16) + "peak " + juce::String (peak, 2) + ", changes "
                   + juce::String (juce::roundToInt (changed * 100.0)) + " %, level "
                   + juce::String (levelChange (dry, result.audio), 1) + " dB, CPU " + juce::String (result.cpuPercent, 2) + " %");
        if (! isInit)
            writeWav (output.getChildFile (juce::String (i).paddedLeft ('0', 2) + " " + name + ".wav"), result.audio);
    }

    {
        SkitterProcessor init;
        copyParameters (init, *plugin);
        const auto gateNote = firstFxNote + (int) Fx::Gate - firstAudibleFx;
        const auto result = render (*plugin, dry, gateNote);
        check (difference (dry, result.audio) > 0.5, "a MIDI note plays an effect through the host");
    }

    {
        SkitterProcessor source;
        loadPreset (source.state, 2);
        copyParameters (source, *plugin);
        render (*plugin, dry); // hosts deliver parameter changes with audio
        juce::MemoryBlock saved;
        plugin->getStateInformation (saved);
        const auto reloaded = load();
        reloaded->setStateInformation (saved.getData(), (int) saved.getSize());
        check (parametersMatch (source, *reloaded), "saving and reopening a project restores every parameter");
    }

    {
        const std::unique_ptr<juce::AudioProcessorEditor> editor (plugin->createEditorAndMakeActive());
        check (editor != nullptr && editor->getWidth() >= MainPanel::width * 3 / 4, "the host can open its editor");
    }

    writeScreenshot (output.getChildFile ("ui-init.png"), 0);
    writeScreenshot (output.getChildFile ("ui-hyperglitch.png"), 2);
    writeScreenshot (output.getChildFile ("ui-codec-rot.png"), 4);

    std::cout << (failures == 0 ? "all checks passed" : juce::String (failures) + " checks failed") << std::endl;
    return failures;
}
