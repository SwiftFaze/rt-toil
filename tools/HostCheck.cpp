// Loads the built RT-TOIL.vst3 the way a DAW does and checks that it behaves, then checks
// recording, samples, rolls and saving on the processor itself:
//   toil_hostcheck <RT-TOIL.vst3> <output folder>
// Writes demo WAVs and screenshots to the output folder. Never touches your favourites
// or your takes folder.

#include <set>
#include "plugin/Editor.h"

#include <algorithm>
#include <iostream>
#include <thread>

using namespace toil;

namespace
{

constexpr double sampleRate = 48000.0;
constexpr double bpm = 140.0;
constexpr int blockSize = 512;

int failures = 0;

void check (bool ok, const juce::String& what)
{
    std::cout << (ok ? "ok    " : "FAIL  ") << what << std::endl;
    failures += ok ? 0 : 1;
}

void runMessages (int milliseconds) { juce::MessageManager::getInstance()->runDispatchLoopUntil (milliseconds); }

struct PlayHead : juce::AudioPlayHead
{
    juce::int64 samples = 0;
    double ppq() const { return (double) samples * bpm / (60.0 * sampleRate); }

    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setBpm (bpm);
        info.setTimeInSamples (samples);
        info.setPpqPosition (ppq());
        info.setTimeSignature (TimeSignature { 4, 4 });
        info.setIsPlaying (true);
        return info;
    }
};

// A break with a bass line, synthesised so the repo carries no samples.
juce::AudioBuffer<float> makeBreak (int bars)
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
            const auto value = voice (i / sampleRate) * juce::jmin (1.0, (length - i) / 200.0);
            audio.addSample (0, first + i, (float) value);
            audio.addSample (1, first + i, (float) value);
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
            add (at, 0.3, [&] (double t) { return 0.75 * std::exp (-t * 11.0) * std::sin (tau * (48.0 * t + 5.0 * (1.0 - std::exp (-t * 45.0)))); });
        if (snare[p] == 'x')
            add (at, 0.18, [&] (double t) { return 0.3 * std::exp (-t * 25.0) * std::sin (tau * 190.0 * t) + 0.5 * std::exp (-t * 22.0) * (random.nextDouble() - 0.5); });
        if (hat[p] == 'x')
            add (at, 0.05, [&, last = 0.0] (double t) mutable
            {
                const auto n = random.nextDouble() - 0.5, v = (n - last) * 0.2 * std::exp (-t * 90.0);
                last = n;
                return v;
            });
        if (bass[p] > 0)
            add (at, sixteenth * 1.8 / sampleRate, [&, hz = juce::MidiMessage::getMidiNoteInHertz (bass[p])] (double t)
            {
                return 0.22 * std::tanh (2.5 * std::sin (tau * hz * t + 1.8 * std::exp (-t * 9.0) * std::sin (tau * hz * 2.0 * t)));
            });
    }
    audio.applyGain (0.9f / audio.getMagnitude (0, audio.getNumSamples()));
    return audio;
}

struct Result
{
    juce::AudioBuffer<float> audio;
    double cpuPercent = 0.0;
};

// Plays input through a plugin. beforeBlock can move knobs or add MIDI on the way.
Result render (juce::AudioProcessor& plugin, const juce::AudioBuffer<float>& input,
               const std::function<void (double ppq, juce::MidiBuffer&)>& beforeBlock = {}, bool prepare = true)
{
    PlayHead playHead;
    plugin.setPlayHead (&playHead);
    if (prepare)
    {
        plugin.setRateAndBufferSizeDetails (sampleRate, blockSize);
        plugin.prepareToPlay (sampleRate, blockSize);
    }
    Result result { input, 0.0 };
    double ticks = 0.0;
    for (int pos = 0; pos < input.getNumSamples(); pos += blockSize)
    {
        const auto n = juce::jmin (blockSize, input.getNumSamples() - pos);
        juce::AudioBuffer<float> block (result.audio.getArrayOfWritePointers(), 2, pos, n);
        juce::MidiBuffer midi;
        playHead.samples = pos;
        if (beforeBlock)
            beforeBlock (playHead.ppq(), midi);
        const auto started = juce::Time::getMillisecondCounterHiRes();
        plugin.processBlock (block, midi);
        ticks += juce::Time::getMillisecondCounterHiRes() - started;
    }
    result.cpuPercent = 0.1 * ticks / (input.getNumSamples() / sampleRate);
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

float level (const juce::AudioBuffer<float>& a) { return juce::Decibels::gainToDecibels (a.getRMSLevel (0, 0, a.getNumSamples())); }

float largestDifference (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
{
    float most = 0.0f;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < a.getNumSamples(); ++i)
            most = juce::jmax (most, std::abs (a.getSample (ch, i) - b.getSample (ch, i)));
    return most;
}

void writeWav (const juce::File& file, const juce::AudioBuffer<float>& audio, double rate = sampleRate)
{
    file.deleteFile();
    juce::WavAudioFormat format;
    std::unique_ptr<juce::OutputStream> stream = file.createOutputStream();
    if (auto writer = format.createWriterFor (stream, juce::AudioFormatWriterOptions {}.withSampleRate (rate).withNumChannels (2).withBitsPerSample (24)))
        writer->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples());
}

juce::int64 lengthOf (const juce::File& file)
{
    juce::WavAudioFormat format;
    const std::unique_ptr<juce::AudioFormatReader> reader (format.createReaderFor (file.createInputStream().release(), true));
    return reader != nullptr ? reader->lengthInSamples : -1;
}

juce::AudioProcessorParameter* parameter (juce::AudioProcessor& plugin, const juce::String& name)
{
    for (auto* p : plugin.getParameters())
        if (p->getName (100) == name)
            return p;
    return nullptr;
}

void screenshot (juce::AudioProcessorEditor& editor, const juce::File& file)
{
    runMessages (200);
    const auto image = editor.createComponentSnapshot (editor.getLocalBounds(), true, 1.5f);
    file.deleteFile();
    if (const auto stream = file.createOutputStream())
        juce::PNGImageFormat().writeImageToStream (image, *stream);
}

void checkHosted (const juce::File& pluginFile, const juce::AudioBuffer<float>& dry)
{
    juce::VST3PluginFormat format;
    juce::OwnedArray<juce::PluginDescription> found;
    format.findAllTypesForFile (found, pluginFile.getFullPathName());
    check (found.size() == 1, "a host scan finds one plugin");
    if (found.isEmpty())
        return;
    check (found[0]->name == "RT-TOIL" && found[0]->manufacturerName == "RAWT" && ! found[0]->isInstrument,
           "it is listed as " + found[0]->manufacturerName + " " + found[0]->name + ", an effect");

    juce::String error;
    const auto load = [&] { return format.createInstanceFromDescription (*found[0], sampleRate, blockSize, error); };
    const auto plugin = load();
    check (plugin != nullptr, "it loads " + error);
    if (plugin == nullptr)
        return;
    check (plugin->getLatencySamples() == 0, "it reports zero latency");
    check (plugin->acceptsMidi(), "it accepts MIDI");
    check (plugin->getParameters()[0]->getName (100) == "Mix" && plugin->getParameters().size() <= 64,
           "Mix comes first of " + juce::String (plugin->getParameters().size()) + " parameters, few enough for Live to list them all");

    parameter (*plugin, "Mix")->setValue (0.0f);
    render (*plugin, dry); // hosts deliver parameter changes with audio
    check (largestDifference (render (*plugin, dry).audio, dry) == 0.0f, "Mix at zero is bit-for-bit dry through the host");
    parameter (*plugin, "Mix")->setValue (1.0f);
    render (*plugin, dry);
    // A new instance has no blocks, so a note rolls some first.
    auto first = true;
    const auto rolled = render (*plugin, dry, [&first] (double, juce::MidiBuffer& midi)
    {
        if (std::exchange (first, false))
            midi.addEvent (juce::MidiMessage::noteOn (1, 60, 1.0f), 0);
    });
    check (largestDifference (rolled.audio, dry) > 0.1f, "after a note rolls a sound, Mix at full is not dry");

    parameter (*plugin, "Transients")->setValue (0.83f);
    render (*plugin, dry);
    juce::MemoryBlock saved;
    plugin->getStateInformation (saved);
    const auto reopened = load();
    reopened->setStateInformation (saved.getData(), (int) saved.getSize());
    auto same = true;
    for (int i = 0; i < plugin->getParameters().size(); ++i)
        same = same && std::abs (plugin->getParameters()[i]->getValue() - reopened->getParameters()[i]->getValue()) < 1.0e-4f;
    check (same, "saving and reopening a project restores every parameter");

    const std::unique_ptr<juce::AudioProcessorEditor> editor (plugin->createEditorAndMakeActive());
    check (editor != nullptr && editor->getWidth() > 600, "the host can open its editor");
}

// The four LFOs and the envelope that patches had before they started empty.
Patch withSources()
{
    Patch patch;
    patch.sources = defaultSources();
    patch.sourceCount = 5;
    return patch;
}

void checkEmptyStart (Processor& processor, const juce::AudioBuffer<float>& dry)
{
    const auto start = processor.shownPatch();
    const auto out = render (processor, dry).audio;
    check (start.count == 0 && start.sourceCount == 0 && largestDifference (out, dry) < 1.0e-5f,
           "a new instance starts with no blocks and no LFOs, and passes the sound through");
    processor.roll();
    check (processor.shownPatch().count >= 2, "Random builds a chain from nothing");
    processor.reset();
    check (processor.shownPatch().count == 0, "Reset empties it again");
}

void checkRolls (Processor& processor, const juce::AudioBuffer<float>& dry, const juce::File& output)
{
    processor.recall (withSources());
    render (processor, dry);
    double loudest = 0.0;
    for (int i = 0; i < 12; ++i)
    {
        processor.roll();
        const auto patch = processor.shownPatch();
        const auto result = render (processor, dry);
        const auto change = level (result.audio) - level (dry);
        loudest = juce::jmax (loudest, result.cpuPercent);
        check (isFinite (result.audio) && result.audio.getMagnitude (0, result.audio.getNumSamples()) <= 0.95f && change > -15.0f,
               catalogueNumber (patch.number) + "  level " + juce::String (change, 1) + " dB, CPU " + juce::String (result.cpuPercent, 1) + " %");
        if (i < 6)
            writeWav (output.getChildFile (catalogueNumber (patch.number) + ".wav"), result.audio);
    }

    const auto last = processor.shownPatch();
    processor.goBack();
    const auto before = processor.shownPatch();
    processor.goForward();
    check (! sameSound (before, last) && sameSound (processor.shownPatch(), last), "back and forward step through the rolls");

    processor.setModuleLocked (0, true);
    processor.roll();
    const auto kept = processor.shownPatch();
    check (sameModule (kept.module (0), last.module (0)), "a locked block survives Random, in its place");
    processor.setModuleLocked (0, false);

    processor.setChainLocked (true);
    processor.roll();
    check (sameShape (processor.shownPatch(), kept) && ! sameSound (processor.shownPatch(), kept),
           "with the chain locked, Random keeps the modules and changes their settings");
    processor.setChainLocked (false);

    RollSettings twoOrMore;
    twoOrMore.minModulators = 2;
    processor.setRollSettings (twoOrMore);
    processor.roll();
    processor.setSourceLocked (1, true);
    const auto sourcesBefore = processor.shownPatch();
    check (sourcesBefore.sourceCount >= 2, "there are two LFOs to lock and dice");
    processor.roll();
    const auto rolledSources = processor.shownPatch();
    processor.rollOneSource (0);
    const auto diced = processor.shownPatch();
    auto onlyThree = diced.source (0) != rolledSources.source (0) && diced.source (1) == rolledSources.source (1) && sameShape (diced, rolledSources);
    for (int i = 0; i < diced.count; ++i)
        onlyThree = onlyThree && sameModule (diced.module (i), rolledSources.module (i));
    auto lockedBefore = sourcesBefore.source (1); // its cable goes if the block it followed did
    if (blockOf (lockedBefore.envelope.input) >= rolledSources.count)
        lockedBefore.envelope.input = dryInput;
    check (rolledSources.source (1) == lockedBefore && onlyThree,
           "a locked LFO survives Random, and an LFO's dice change only that LFO");
    processor.setSourceLocked (1, false);
    processor.setRollSettings ({});

    // The settings page: Random keeps to it, it's saved, and Random can pick the morph.
    {
        RollSettings s;
        s.minBlocks = s.maxBlocks = 6;
        s.minModulators = s.maxModulators = 3;
        s.allowed[(size_t) Block::Cuts] = false;
        s.movement = 2.0f;
        processor.setRollSettings (s);
        check (processor.library.rollSettings() == s, "the Random settings are saved");
        auto keepsTo = true;
        for (int i = 0; i < 5; ++i)
        {
            processor.roll();
            const auto& r = processor.shownPatch();
            keepsTo = keepsTo && r.count == 6 && r.sourceCount == 3;
            for (int b = 0; b < r.count; ++b)
                keepsTo = keepsTo && r.module (b).type != Block::Cuts;
        }
        check (keepsTo, "Random keeps to the settings: six blocks, three LFOs and envelopes, no Cuts");

        processor.library.setRollsMorph (true);
        auto* morph = processor.getParameters()[0];
        for (auto* candidate : processor.getParameters())
            if (auto* named = dynamic_cast<juce::AudioProcessorParameterWithID*> (candidate); named != nullptr && named->getName (20) == "Morph")
                morph = candidate;
        std::set<float> morphs;
        for (int i = 0; i < 20; ++i)
        {
            processor.roll();
            morphs.insert (morph->getValue());
        }
        check (morphs.size() >= 3, "with Random picking the morph, rolls change it");
        processor.library.setRollsMorph (false);
        morph->setValueNotifyingHost (0.0f);
        processor.setRollSettings ({});
    }

    processor.library.toggleFavourite (kept);
    check (processor.library.isFavourite (kept) && processor.library.favourites().size() == 1, "a favourite is saved");
    processor.library.toggleFavourite (kept);
    check (processor.library.favourites().empty(), "and can be removed again");
}

void checkAutomation (Processor& processor, const juce::AudioBuffer<float>& dry)
{
    const auto home = processor.shownPatch();
    auto* random = processor.parameters().getParameter (id::random);
    const auto automate = [&] (double ppq, juce::MidiBuffer&) { random->setValueNotifyingHost (std::fmod (ppq, 4.0) < 1.0 ? 1.0f : 0.0f); };
    random->setValueNotifyingHost (0.0f);
    const auto first = render (processor, dry, automate).audio;
    check (! sameSound (processor.shownPatch(), home), "automating Random changes the sound");
    random->setValueNotifyingHost (0.0f);
    const auto second = render (processor, dry, automate).audio;
    check (largestDifference (first, second) == 0.0f, "and every bounce of it is identical");

    random->setValueNotifyingHost (0.0f);
    const auto plain = render (processor, dry).audio;
    const auto played = render (processor, dry, [note = 0] (double ppq, juce::MidiBuffer& midi) mutable
    {
        if (ppq > 4.0 && note++ == 0)
            midi.addEvent (juce::MidiMessage::noteOn (1, 60, 1.0f), 100);
    }).audio;
    check (largestDifference (plain, played) > 0.1f, "a MIDI note rolls too");

    const auto rolled = processor.shownPatch();
    processor.keepRoll();
    check (sameSound (processor.shownPatch(), rolled) && ! processor.isShowingAutomatedRoll(), "touching a knob keeps the automated roll");
    render (processor, dry);
}

// Live's device switch: off releases the plugin or bypasses it, on prepares it again.
// The sound that was playing must still be playing after.
void checkSwitchedOff (Processor& processor, const juce::AudioBuffer<float>& dry)
{
    auto muted = withSources();
    muted.count = 1;
    muted.module (0) = Module (Block::Vca);
    muted.module (0).switches[0] = true; // muted
    processor.recall (muted);
    const auto before = render (processor, dry).audio;
    processor.releaseResources();
    check (processor.isSwitchedOff(), "switched off in the host, the window knows");
    const auto after = render (processor, dry).audio;
    check (! processor.isSwitchedOff(), "and knows when it's back on");
    check (level (before) < -80.0f && level (after) < -80.0f, "switching the plugin off and on keeps the sound it was playing");
    juce::AudioBuffer<float> block (2, blockSize);
    juce::MidiBuffer midi;
    processor.processBlockBypassed (block, midi);
    const auto bypassed = processor.isSwitchedOff();
    processor.processBlock (block, midi);
    check (bypassed && ! processor.isSwitchedOff(), "bypassed in the host, the window knows that too");
}

void checkEditing (Processor& processor, const juce::AudioBuffer<float>& dry)
{
    auto start = withSources();
    start.count = 1; // one Cuts
    processor.recall (start);
    processor.addModule (Block::Distortion);
    processor.addModule (Block::Delay);
    processor.addModule (Block::Delay);
    auto p = processor.shownPatch();
    check (p.count == 4 && p.module (1).type == Block::Distortion && p.module (3).type == Block::Delay,
           "modules can be added, the same kind twice too");
    render (processor, dry);

    processor.setModuleLocked (1, true);
    processor.moveModule (1, 3);
    p = processor.shownPatch();
    check (p.module (3).type == Block::Distortion && p.module (1).type == Block::Delay && processor.locks().module[3] && ! processor.locks().module[1],
           "a module can be moved, and its lock goes with it");
    processor.removeModule (0);
    p = processor.shownPatch();
    check (p.count == 3 && p.module (0).type == Block::Delay && p.module (2).type == Block::Distortion && processor.locks().module[2],
           "and taken out, the ones after it closing up");
    processor.setModuleLocked (2, false);
    for (int i = 0; i < 6; ++i)
        processor.addModule (Block::Vca);
    check (processor.shownPatch().count == maxModules && ! processor.addModule (Block::Slow), "the chain stops at eight");

    processor.setKnob (0, Knob::DelayFeedback, 0.9f);
    processor.setModuleSwitch (0, 1, true);
    check (processor.addSource (SourceKind::Envelope) && processor.shownPatch().sourceCount == 6, "an envelope can be added");
    processor.setMover (0, Knob::DelayTime, moverOf (5), 0.5f);
    processor.setMover (0, Knob::DelayWet, moverOf (2), 0.3f);
    processor.setMovement (Global::Mix, { moverOf (5), 0.4f });
    processor.removeSource (2);
    p = processor.shownPatch();
    const auto& delay = p.module (0);
    check (p.sourceCount == 5 && delay.mover[(size_t) Knob::DelayWet] == Mover::None
           && delay.mover[(size_t) Knob::DelayTime] == moverOf (4) && processor.movement (Global::Mix).mover == moverOf (4)
           && p.source (4).kind == SourceKind::Envelope,
           "taking out an LFO stills what it moved, and the ones after it keep their knobs");
    check (std::abs (delay.value[(size_t) Knob::DelayFeedback] - 0.9f) < 1.0e-6f && delay.switches[1], "knobs and switches are set");
    const auto played = render (processor, dry).audio;
    check (isFinite (played), "a full chain of eight plays");
    processor.setInput (0, dryInput);
    processor.resetModule (0);
    const auto& fresh = processor.shownPatch().module (0);
    check (std::abs (fresh.value[(size_t) Knob::DelayFeedback] - knobInfo[(size_t) Knob::DelayFeedback].initial) < 1.0e-6f
           && ! fresh.switches[1] && fresh.mover[(size_t) Knob::DelayTime] == Mover::None && fresh.input == dryInput,
           "a block resets to its starting settings and keeps its cable");
    processor.setInput (0, previousBlock);
    processor.setMovement (Global::Mix, {});
}

void checkSaving (Processor& processor, const juce::File& scratch)
{
    juce::MemoryBlock saved;
    processor.setModuleLocked (3, true);
    processor.setSourceLocked (4, true);
    processor.setChainLocked (true);
    auto lfo = processor.shownPatch().source (2);
    lfo.lfo.shape = LfoShape::SampleHold;
    lfo.lfo.rate = 0.37f;
    lfo.lfo.sync = ! lfo.lfo.sync;
    lfo.lfo.on = false;
    processor.setSource (2, lfo);
    auto envelope = processor.shownPatch().source (4);
    envelope.envelope.threshold = 0.42f;
    envelope.envelope.on = false;
    processor.setSource (4, envelope);
    processor.setMovement (Global::Mix, { moverOf (2), 0.6f });
    processor.setFolded (1, true);
    int follower = 0; // the first envelope
    while (follower < processor.shownPatch().sourceCount && processor.shownPatch().source (follower).kind != SourceKind::Envelope)
        ++follower;
    processor.setEnvelopeInput (follower, fromBlock (0));
    processor.setEnvelopeInput (follower, fromBlock (processor.shownPatch().count)); // past the end: ignored
    processor.getStateInformation (saved);
    Processor reopened (scratch);
    reopened.setStateInformation (saved.getData(), (int) saved.getSize());
    runMessages (50);
    const auto a = processor.shownPatch(), b = reopened.shownPatch();
    auto close = sameShape (a, b) && a.number == b.number && a.sourceCount == b.sourceCount;
    for (int i = 0; i < a.count; ++i)
    {
        const auto& x = a.module (i);
        const auto& y = b.module (i);
        close = close && x.on == y.on && x.switches == y.switches && x.folded == y.folded;
        for (int k = x.firstKnob(); k < x.firstKnob() + x.knobCount(); ++k)
            close = close && x.mover[(size_t) k] == y.mover[(size_t) k] && std::abs (x.value[(size_t) k] - y.value[(size_t) k]) < 1.0e-4f
                          && std::abs (x.amount[(size_t) k] - y.amount[(size_t) k]) < 1.0e-4f;
    }
    for (int i = 0; i < a.sourceCount; ++i)
        close = close && a.source (i) == b.source (i);
    close = close && ! b.source (2).isOn() && ! b.source (4).isOn();
    const auto mixMoved = reopened.movement (Global::Mix);
    close = close && mixMoved.mover == moverOf (2) && std::abs (mixMoved.amount - 0.6f) < 1.0e-5f;
    const auto locks = reopened.locks();
    check (close && b.module (1).folded && locks.module[3] && locks.source[4] && locks.chain,
           "a project brings back the chain, knobs, switches, movers, sources, what moves Mix, minimised blocks, and locks too");
    check (follower < b.sourceCount && b.source (follower).envelope.input == fromBlock (0),
           "an envelope following a block still follows it after reopening");
    processor.setFolded (1, false);
    processor.setEnvelopeInput (follower, dryInput);
    processor.setModuleLocked (3, false);
    processor.setSourceLocked (4, false);
    processor.setChainLocked (false);
    processor.setMovement (Global::Mix, {});
    lfo.lfo.on = true;
    processor.setSource (2, lfo);
    envelope.envelope.on = true;
    processor.setSource (4, envelope);

    // From before the envelope had a gate and the random shapes had their real names.
    const auto levelEra = juce::parseXML (R"(<Patch number="3" order="0"><Knob id="cut_length" value="0.5" mover="Level" amount="0.4"/>
        <Lfo index="0" shape="Drift" rate="0.3"/><Lfo index="1" shape="Steps" rate="0.6"/><Level attack="0.2" release="0.5"/></Patch>)");
    const auto fromLevel = patchFromXml (*levelEra);
    check (fromLevel.module (0).mover[(size_t) Knob::CutLength] == moverOf (4) && fromLevel.source (0).lfo.shape == LfoShape::SmoothRandom
           && fromLevel.source (1).lfo.shape == LfoShape::SampleHold && std::abs (fromLevel.source (4).envelope.attack - 0.2f) < 1.0e-5f
           && fromLevel.source (4).envelope.threshold == 0.0f && fromLevel.source (4).isOn() && fromLevel.source (0).isOn(),
           "sounds saved with Level load with it as the envelope, gate open");

    // Saved before Speed became Length and before the LFOs could be set. Order 119 is
    // the five blocks backwards.
    const auto old = juce::parseXML (R"(<Patch number="12" order="119" sync="1" cuts_on="1" metal_on="1" grains_on="0">
        <Knob id="cut_speed" value="0.2" mover="Wander" amount="0.5"/>
        <Knob id="bend_block" value="0.9" mover="Jump" amount="0.3"/></Patch>)");
    const auto upgraded = patchFromXml (*old);
    const auto& cuts = upgraded.module (4);
    const auto& bend = upgraded.module (3);
    check (upgraded.count == 5 && upgraded.module (0).type == Block::Metal && cuts.type == Block::Cuts && bend.type == Block::Databend
           && upgraded.module (0).on && cuts.on && ! upgraded.module (2).on && cuts.switches[0]
           && std::abs (cuts.value[(size_t) Knob::CutLength] - 0.8f) < 1.0e-5f
           && std::abs (bend.value[(size_t) Knob::BendBlock] - 0.1f) < 1.0e-5f
           && cuts.mover[(size_t) Knob::CutLength] == moverOf (0) && bend.mover[(size_t) Knob::BendBlock] == moverOf (1),
           "sounds saved before the chain load as the five blocks, in their order, with Speed turned into Length");
    check (sameSound (patchFromXml (*toXml (b)), b), "a sound survives being saved as a favourite");

    // A whole project from before the chain: its block locks follow the blocks.
    juce::XmlElement project ("RtToilProject");
    project.setAttribute ("locks", (1 << 4) | (1 << 9)); // Metal, and the envelope
    project.addChildElement (juce::parseXML (R"(<Patch number="5" order="119" metal_on="1"/>)").release());
    auto* movement = project.createNewChildElement ("Movement");
    movement->setAttribute ("of", "mix");
    movement->setAttribute ("mover", "LFO 2");
    movement->setAttribute ("amount", 0.5);
    juce::MemoryBlock oldProject;
    juce::AudioProcessor::copyXmlToBinary (project, oldProject);
    Processor older (scratch);
    older.setStateInformation (oldProject.getData(), (int) oldProject.getSize());
    runMessages (50);
    check (older.shownPatch().count == 6 && older.locks().module[0] && older.locks().source[4] && ! older.locks().module[4]
           && older.movement (Global::Mix).mover == moverOf (1) && older.shownPatch().module (5).type == Block::Ott,
           "a project from before the chain keeps its locks and what moves Mix, and gets OTT as a block");

    // A project from before OTT was a block: OTT on at 60 % and moved by LFO 2, a Laser in
    // the middle of a patched chain, and a VCA past unity.
    juce::XmlElement withOtt ("RtToilProject");
    withOtt.addChildElement (juce::parseXML (R"(<RtToil><PARAM id="ott" value="0.6"/><PARAM id="ott_on" value="1"/></RtToil>)").release());
    withOtt.addChildElement (juce::parseXML (R"(<Patch number="9" format="2">
        <Module type="cuts" on="1"/><Module type="laser" on="1"/><Module type="delay" on="1" input="2"/>
        <Module type="vca" on="1" input="4"><Knob id="vca_volume" value="0.4"/></Module>
        <Module type="feedback" on="1" from="4"/>
        <Source kind="lfo"/><Source kind="lfo"/></Patch>)").release());
    auto* ottMoved = withOtt.createNewChildElement ("Movement");
    ottMoved->setAttribute ("of", "ott");
    ottMoved->setAttribute ("mover", 2);
    ottMoved->setAttribute ("amount", 0.3);
    juce::MemoryBlock ottProject;
    juce::AudioProcessor::copyXmlToBinary (withOtt, ottProject);
    Processor ottEra (scratch);
    ottEra.setStateInformation (ottProject.getData(), (int) ottProject.getSize());
    runMessages (50);
    const auto migrated = ottEra.shownPatch();
    const auto& ottBlock = migrated.module (migrated.count - 1);
    check (migrated.count == 5 && migrated.module (1).type == Block::Delay && migrated.module (1).input == fromBlock (0)
           && migrated.module (2).type == Block::Vca && migrated.module (2).input == fromBlock (1)
           && migrated.module (3).from == fromBlock (1),
           "a removed block is left out of an old project, and every other cable stays on the same blocks");
    check (std::abs (migrated.module (2).value[(size_t) Knob::VcaVolume] - 0.5f) < 1.0e-5f,
           "an old VCA keeps its level now that full is unity");
    check (ottBlock.type == Block::Ott && std::abs (ottBlock.value[(size_t) Knob::OttAmount] - 0.6f) < 1.0e-5f
           && ottBlock.mover[(size_t) Knob::OttAmount] == moverOf (1) && std::abs (ottBlock.amount[(size_t) Knob::OttAmount] - 0.3f) < 1.0e-5f,
           "OTT from an old project comes back as a block at the end, set and moved as it was");

    // Folding is saved with the project.
    auto folded = withSources();
    folded.count = 2;
    folded.module (0) = Module (Block::Cuts);
    folded.module (1) = Module (Block::Mix);
    folded.module (1).folded = true;
    folded.module (1).second = fromBlock (0);
    processor.recall (folded);
    juce::MemoryBlock foldedState;
    processor.getStateInformation (foldedState);
    Processor reloaded (scratch);
    reloaded.setStateInformation (foldedState.getData(), (int) foldedState.getSize());
    runMessages (50);
    check (reloaded.shownPatch().count == 2 && reloaded.shownPatch().module (1).folded && reloaded.shownPatch().module (1).second == fromBlock (0),
           "a folded block, and a Mix block's second cable, come back with the project");
}

void checkSwitchesAndReset (Processor& processor)
{
    processor.recall (withSources());
    processor.roll();
    while (processor.shownPatch().count < 3)
        processor.roll();
    processor.setInput (2, fromBlock (0));
    const auto chain = processor.shownPatch();
    processor.reroll();
    const auto rerolled = processor.shownPatch();
    auto cablesKept = sameShape (rerolled, chain);
    for (int i = 0; cablesKept && i < chain.count; ++i)
        cablesKept = rerolled.module (i).input == chain.module (i).input;
    check (cablesKept && ! sameSound (rerolled, chain), "Reroll gives the same blocks new settings, cables and all");

    processor.reorder();
    const auto reordered = processor.shownPatch();
    std::vector<int> kindsBefore, kindsAfter;
    for (int i = 0; i < chain.count; ++i)
    {
        kindsBefore.push_back ((int) rerolled.module (i).type);
        kindsAfter.push_back ((int) reordered.module (i).type);
    }
    auto changedOrder = false;
    for (int i = 0; i < chain.count; ++i)
        changedOrder = changedOrder || ! sameModule (reordered.module (i), rerolled.module (i));
    std::sort (kindsBefore.begin(), kindsBefore.end());
    std::sort (kindsAfter.begin(), kindsAfter.end());
    processor.goBack();
    check (kindsBefore == kindsAfter && changedOrder && sameSound (processor.shownPatch(), rerolled),
           "Reorder shuffles the same blocks, and Back puts them back");

    processor.setKnob (0, (Knob) processor.shownPatch().module (0).firstKnob(), 0.987f);
    processor.resetModule (0);
    const auto reset0 = processor.shownPatch().module (0);
    check (reset0.value[(size_t) reset0.firstKnob()] == knobInfo[(size_t) reset0.firstKnob()].initial,
           "a block's reset puts its knobs back as on a new one");

    processor.roll();
    const auto before = processor.shownPatch();
    processor.reset();
    const auto afterReset = processor.shownPatch();
    processor.goBack();
    check (sameSound (afterReset, Patch {}) && sameSound (processor.shownPatch(), before),
           "Reset goes back to the starting sound, and Back undoes it");
}

void checkSamplesAndTakes (Processor& processor, const juce::File& scratch)
{
    // One second of 1 kHz at another sample rate, to prove it's converted.
    juce::AudioBuffer<float> tone (2, 44100);
    for (int i = 0; i < tone.getNumSamples(); ++i)
        for (int ch = 0; ch < 2; ++ch)
            tone.setSample (ch, i, 0.5f * (float) std::sin (juce::MathConstants<double>::twoPi * 1000.0 * i / 44100.0));
    const auto toneFile = scratch.getChildFile ("tone.wav");
    writeWav (toneFile, tone, 44100.0);

    Patch off;
    off.module (0).on = false;
    processor.recall (off);
    processor.loadSample (toneFile, true);
    for (int i = 0; i < 100 && processor.sample() == nullptr; ++i)
        runMessages (20);
    check (processor.sample() != nullptr && std::abs ((int) processor.sample()->size() - 48000) < 3, "a 44.1 kHz sample loads and is converted");

    juce::AudioBuffer<float> silence (2, (int) sampleRate * 2);
    silence.clear();
    processor.toggleRecording();
    const auto heard = render (processor, silence).audio;
    processor.toggleRecording();
    int crossings = 0;
    for (int i = 24001; i < 72000; ++i)
        crossings += heard.getSample (0, i - 1) <= 0.0f && heard.getSample (0, i) > 0.0f ? 1 : 0;
    check (std::abs (crossings - 1000) < 8 && heard.getMagnitude (0, 96000) < 0.55f, "it loops at the right pitch");

    const auto take = processor.take().file();
    check (lengthOf (take) == silence.getNumSamples(), "a take holds exactly what was played: " + take.getFileName());
    const auto piece = processor.cutFromTake (0.5, 1.25);
    check (lengthOf (piece) == 36000, "a piece of it can be cut out: " + piece.getFileName());

    processor.setUsesSample (false);
    processor.playTake (0.0);
    runMessages (200);
    const auto preview = render (processor, silence, {}, false).audio;
    check (preview.getMagnitude (0, 48000) > 0.4f, "the take can be played back");
    processor.stopTake();

    processor.toggleCapture();
    render (processor, tone, {}, false);
    processor.toggleCapture();
    for (int i = 0; i < 100 && ! processor.usesSample(); ++i)
        runMessages (20);
    check (processor.usesSample() && (int) processor.sample()->size() == tone.getNumSamples(), "captured input becomes the sample");
}

// Audio on one thread while somebody hits everything on the other, as in a real session.
void checkTogether (const juce::File& scratch, const juce::AudioBuffer<float>& loop)
{
    Processor processor (scratch);
    processor.setRateAndBufferSizeDetails (sampleRate, blockSize);
    processor.prepareToPlay (sampleRate, blockSize);
    const std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditorAndMakeActive());
    const auto sampleFile = scratch.getChildFile ("loop.wav");
    writeWav (sampleFile, loop);

    std::atomic<bool> stop { false }, healthy { true };
    std::atomic<int> blocks { 0 };
    std::thread audio ([&]
    {
        juce::AudioBuffer<float> block (2, blockSize);
        juce::MidiBuffer midi;
        for (int pos = 0; ! stop; pos = (pos + blockSize) % (loop.getNumSamples() - blockSize))
        {
            for (int ch = 0; ch < 2; ++ch)
                block.copyFrom (ch, 0, loop, ch, pos, blockSize);
            midi.clear();
            if (++blocks % 300 == 0)
                midi.addEvent (juce::MidiMessage::noteOn (1, 60, 1.0f), 10);
            processor.processBlock (block, midi);
            healthy = healthy && isFinite (block);
            if (blocks % 8 == 0)
                juce::Thread::sleep (1);
        }
    });

    juce::Random random (3);
    for (int i = 0; i < 250; ++i)
    {
        processor.parameters().getParameter (id::morph)->setValueNotifyingHost (random.nextFloat());
        switch (random.nextInt (12))
        {
            case 0: case 1: case 2: processor.roll(); break;
            case 3: processor.rollOneModule (random.nextInt (processor.shownPatch().count)); break;
            case 4: processor.goBack(); break;
            case 5: processor.goForward(); break;
            case 6: processor.toggleRecording(); break;
            case 7: processor.loadSample (sampleFile, true); break;
            case 8: processor.setUsesSample (random.nextBool()); break;
            case 9: processor.playTake (0.0); break;
            case 10: processor.toggleCapture(); break;
            case 11:
            {
                // The chain changes shape under the audio too.
                const auto pick = random.nextInt (5);
                const auto count = processor.shownPatch().count;
                if (pick == 0) processor.addModule ((Block) random.nextInt (numBlockTypes));
                else if (pick == 1 && count > 1) processor.removeModule (random.nextInt (count));
                else if (pick == 2 && count > 1) processor.moveModule (random.nextInt (count), random.nextInt (count));
                else if (pick == 3 && processor.shownPatch().sourceCount > 1) processor.removeSource (random.nextInt (processor.shownPatch().sourceCount));
                else processor.addSource (random.nextBool() ? SourceKind::Lfo : SourceKind::Envelope);
                break;
            }
            default: break;
        }
        processor.seekSample (random.nextFloat());
        runMessages (15);
    }
    stop = true;
    audio.join();
    check (healthy && blocks > 1000, "250 random clicks while " + juce::String (blocks.load()) + " blocks of audio played");
}

// A minute of somebody leaning on the Random button, for listening to.
void writeDemo (const juce::File& scratch, const juce::AudioBuffer<float>& loop, const juce::File& file)
{
    Processor processor (scratch);
    juce::AudioBuffer<float> input (2, (int) (sampleRate * 60.0));
    for (int pos = 0; pos < input.getNumSamples(); pos += loop.getNumSamples())
        for (int ch = 0; ch < 2; ++ch)
            input.copyFrom (ch, pos, loop, ch, 0, juce::jmin (loop.getNumSamples(), input.getNumSamples() - pos));
    processor.parameters().getParameter (id::morphTime)->setValueNotifyingHost (0.35f);
    double next = 0.0;
    int count = 0;
    const auto result = render (processor, input, [&] (double ppq, juce::MidiBuffer&)
    {
        if (ppq < next)
            return;
        processor.parameters().getParameter (id::morph)->setValueNotifyingHost ((float) (count++ % 5) / 4.0f);
        processor.roll();
        next += 6.0;
    });
    writeWav (file, result.audio);
    check (isFinite (result.audio) && level (result.audio) > -30.0f, "a minute of rolling, " + juce::String (count) + " sounds, level "
               + juce::String (level (result.audio) - level (input), 1) + " dB against dry");
}

} // namespace

int main (int argc, char* argv[])
{
    if (argc < 3)
    {
        std::cout << "usage: toil_hostcheck <RT-TOIL.vst3> <output folder>" << std::endl;
        return 2;
    }
    const juce::ScopedJuceInitialiser_GUI juceRuntime;
    const auto here = juce::File::getCurrentWorkingDirectory();
    const auto output = here.getChildFile (juce::String::fromUTF8 (argv[2]));
    output.createDirectory();
    const auto scratch = output.getChildFile ("scratch");
    scratch.deleteRecursively();
    scratch.createDirectory();
    Library (scratch).setTakesFolder (scratch);

    const auto dry = makeBreak (4);
    writeWav (output.getChildFile ("00 Dry.wav"), dry);
    checkHosted (here.getChildFile (juce::String::fromUTF8 (argv[1])), dry);
    {
        Processor processor (scratch);
        {
            const std::unique_ptr<juce::AudioProcessorEditor> fresh (processor.createEditorAndMakeActive());
            dynamic_cast<Editor&> (*fresh).panel.setLight (false);
            screenshot (*fresh, output.getChildFile ("ui-empty.png"));
            processor.editorBeingDeleted (fresh.get()); // as a host does, or the next editor is this one
        }
        checkEmptyStart (processor, dry);
        checkRolls (processor, dry, output);
        checkAutomation (processor, dry);
        checkSwitchedOff (processor, dry);
        checkEditing (processor, dry);
        checkSaving (processor, scratch);
        checkSwitchesAndReset (processor);

        const std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditorAndMakeActive());
        processor.library.setLightTheme (false);
        dynamic_cast<Editor&> (*editor).panel.setLight (false);
        processor.recall (withSources()); // the four LFOs and the envelope again
        processor.roll();
        render (processor, dry, {}, false);
        screenshot (*editor, output.getChildFile ("ui-dark.png"));

        // Every kind of module, so the rack scrolls.
        auto all = withSources();
        all.count = 0;
        for (const auto type : { Block::Slow, Block::Cuts, Block::Distortion, Block::Delay, Block::Vca, Block::Metal, Block::Grains })
            all.module (all.count++) = Module (type);
        all.module (2).mover[(size_t) Knob::DistDrive] = moverOf (0);
        all.module (2).amount[(size_t) Knob::DistDrive] = 0.5f;
        all.module (3).switches = { true, true, false };
        processor.recall (all);
        render (processor, dry, {}, false);
        screenshot (*editor, output.getChildFile ("ui-chain.png"));
        {
            // Scrolled partway, with LFOs moving blocks on both sides of the view's edges.
            auto moved = all;
            for (const auto slot : { 0, 3, 6, 7 })
                if (slot < moved.count && blockInfo[(size_t) moved.module (slot).type].knobCount > 0)
                {
                    const auto knob = (size_t) blockInfo[(size_t) moved.module (slot).type].firstKnob;
                    moved.module (slot).mover[knob] = moverOf (slot % 2);
                    moved.module (slot).amount[knob] = 0.5f;
                }
            processor.recall (moved);
            auto& scrolled = dynamic_cast<Editor&> (*editor).panel;
            scrolled.refresh();
            scrolled.scrollRackTo (300);
            render (processor, dry, {}, false);
            screenshot (*editor, output.getChildFile ("ui-scrolled.png"));
            scrolled.scrollRackTo (0);
        }

        // The block grid: one column for Spectral and VCA, three for Delay, and a
        // minimised Databend.
        auto grid = withSources();
        grid.count = 0;
        for (const auto type : { Block::Spectral, Block::Cuts, Block::Databend, Block::Delay, Block::Vca, Block::Code })
            grid.module (grid.count++) = Module (type);
        grid.module (2).folded = true;
        grid.module (4).on = false;
        grid.module (3).switches = { true, false, true };
        processor.recall (grid);
        render (processor, dry, {}, false);
        screenshot (*editor, output.getChildFile ("ui-grid.png"));

        // The newer blocks, patched: Switch flips between Roll and the dry sound, Mix
        // blends Code with Roll, and Feedback sends Switch back.
        auto patched = withSources();
        patched.count = 0;
        for (const auto type : { Block::Roll, Block::Feedback, Block::Switch, Block::Code, Block::Mix })
            patched.module (patched.count++) = Module (type);
        patched.module (1).from = fromBlock (2);
        patched.module (3).input = dryInput;
        patched.module (4).second = fromBlock (0);
        patched.module (2).mover[(size_t) Knob::SwitchChance] = moverOf (1);
        patched.module (2).amount[(size_t) Knob::SwitchChance] = 0.6f;
        processor.recall (patched);
        render (processor, dry, {}, false);
        screenshot (*editor, output.getChildFile ("ui-cables.png"));

        // Many cables at once: five sources on ten knobs, two branches, an envelope following
        // a block and a block running past the edge. Then the same a third of the way into
        // a roll, with the cables drawing themselves in.
        auto busy = withSources();
        busy.count = 0;
        for (const auto type : { Block::Spectral, Block::Cuts, Block::Databend, Block::Delay, Block::Switch, Block::Grains })
            busy.module (busy.count++) = Module (type);
        busy.module (2).folded = true;
        busy.module (3).input = dryInput;
        busy.module (4).input = fromBlock (2);
        busy.module (4).second = fromBlock (3);
        busy.sources[4].envelope.input = fromBlock (1);
        const auto move = [&busy] (int slot, int nth, int source, float amount)
        {
            const auto knob = (size_t) (infoOf (busy.module (slot).type).firstKnob + nth);
            busy.module (slot).mover[knob] = moverOf (source);
            busy.module (slot).amount[knob] = amount;
        };
        move (0, 0, 0, 0.5f);
        move (0, 2, 2, 0.4f);
        move (1, 1, 1, 0.6f);
        move (1, 4, 2, 0.3f);
        move (2, 0, 3, 0.5f);
        move (3, 0, 0, 0.4f);
        move (3, 5, 1, 0.5f);
        move (3, 7, 4, 0.7f);
        move (4, 1, 2, 0.5f);
        move (5, 0, 0, 0.5f);
        processor.recall (busy);
        render (processor, dry, {}, false);
        screenshot (*editor, output.getChildFile ("ui-busy.png"));
        {
            auto& panel = dynamic_cast<Editor&> (*editor).panel;
            check (panel.trackClashes() == 0, "no two sound cables share a track where their runs overlap");
            check (panel.turnInCrossings() == 0, "no modulation cable turns in across another's way down");
        }
        dynamic_cast<Editor&> (*editor).panel.showRollAt (230.0);
        screenshot (*editor, output.getChildFile ("ui-roll.png"));
        dynamic_cast<Editor&> (*editor).panel.showRollAt (1.0e9);
        auto rest = withSources();
        rest.count = 0;
        for (const auto type : { Block::Sieve, Block::Dive, Block::Split, Block::Rewind, Block::Spiral, Block::Boost, Block::Ott })
            rest.module (rest.count++) = Module (type);
        rest.module (1).folded = true; // one folded down, to show what that looks like
        processor.recall (rest);
        render (processor, dry, {}, false);
        screenshot (*editor, output.getChildFile ("ui-new.png"));
        processor.library.setLightTheme (true);
        dynamic_cast<Editor&> (*editor).panel.setLight (true);
        processor.recall (patched);
        render (processor, dry, {}, false);
        screenshot (*editor, output.getChildFile ("ui-cables-light.png"));
        processor.library.setLightTheme (false);
        dynamic_cast<Editor&> (*editor).panel.setLight (false);
        processor.goBack();
        processor.goBack();
        processor.goBack();

        auto lastLfo = processor.shownPatch().source (3);
        lastLfo.lfo.on = false; // to show what off looks like
        processor.setSource (3, lastLfo);
        auto gated = processor.shownPatch().source (4);
        gated.envelope.threshold = 0.4f;
        processor.setSource (4, gated);
        processor.setEnvelopeInput (4, fromBlock (1)); // its cable from the second block
        processor.setMovement (Global::Mix, { moverOf (0), 0.5f });
        // The envelope's settings in the strip, and what LFO 1 moves ringed.
        auto& panel = dynamic_cast<Editor&> (*editor).panel;
        panel.pickSource (4);
        panel.showTargetsOf (0);
        render (processor, dry, {}, false);
        screenshot (*editor, output.getChildFile ("ui-lfos.png"));
        panel.showTargetsOf (-1);
        panel.pickSource (0);
        screenshot (*editor, output.getChildFile ("ui-mix-moved.png"));
        panel.showSettings (true);
        screenshot (*editor, output.getChildFile ("ui-settings.png"));
        panel.showSettings (false);
        processor.releaseResources();
        panel.refresh();
        screenshot (*editor, output.getChildFile ("ui-bypassed.png"));
        processor.prepareToPlay (sampleRate, blockSize);
        panel.refresh();
        processor.setMovement (Global::Mix, {});

        // Dragging a block past a neighbour moves it once its leading edge crosses the
        // neighbour's middle, whatever its own width. Delay is 316 wide, OTT 116; the
        // first block starts at 60, so OTT's middle is at 466 and Delay swaps once its
        // left edge passes 150. Back the other way, OTT's middle is at 118.
        {
            const auto before = processor.shownPatch();
            while (processor.shownPatch().count > 0)
                processor.removeModule (0);
            processor.addModule (Block::Delay);
            processor.addModule (Block::Ott);
            const auto order = [&processor] { const auto& p = processor.shownPatch(); return p.count == 2 && p.module (0).type == Block::Delay; };
            panel.dragBlockTo (0, 140);
            check (order(), "a wide block short of a narrow neighbour's middle stays put");
            panel.dragBlockTo (0, 160);
            check (! order(), "a wide block moves right once its right edge passes a narrow neighbour's middle");
            panel.dragBlockTo (1, 130);
            check (! order(), "a wide block short of a narrow neighbour's middle stays put, going left");
            panel.dragBlockTo (1, 110);
            check (order(), "a wide block moves left once its left edge passes a narrow neighbour's middle");

            // A block added between two takes its place in the chain, and locks move with theirs.
            processor.setModuleLocked (1, true);
            processor.insertModule (Module (Block::Cuts), 1);
            const auto& q = processor.shownPatch();
            check (q.count == 3 && q.module (0).type == Block::Delay && q.module (1).type == Block::Cuts && q.module (2).type == Block::Ott
                       && q.module (1).input == previousBlock && q.module (2).input == previousBlock,
                   "a block added between two runs between them");
            check (processor.locks().module[2] && ! processor.locks().module[1], "a lock stays with its block when one is added before it");
            processor.setModuleLocked (2, false);

            // Duplicating a block puts a copy, knobs and movement and all, straight after it.
            {
                auto edited = processor.shownPatch();
                auto& delay = edited.module (0);
                delay.value[(size_t) Knob::DelayTime] = 0.77f;
                delay.mover[(size_t) Knob::DelayTime] = moverOf (0);
                delay.amount[(size_t) Knob::DelayTime] = 0.4f;
                processor.recall (edited);
            }
            processor.duplicateModule (0);
            const auto& d = processor.shownPatch();
            check (d.count == 4 && d.module (1).type == Block::Delay && d.module (1).input == previousBlock
                       && d.module (1).value[(size_t) Knob::DelayTime] == 0.77f && d.module (1).mover[(size_t) Knob::DelayTime] == moverOf (0)
                       && d.module (2).type == Block::Cuts,
                   "a duplicated block comes straight after it, knobs and movement and all");

            // Duplicating an LFO adds a copy of its settings last.
            const auto sourcesBefore = processor.shownPatch().sourceCount;
            check (sourcesBefore > 0 && sourcesBefore < maxSources, "there's an LFO to duplicate, and room for it");
            const auto copy = processor.duplicateSource (0);
            const auto& e = processor.shownPatch();
            check (copy == sourcesBefore && e.sourceCount == sourcesBefore + 1 && e.source (copy) == e.source (0),
                   "a duplicated LFO is a copy of its settings, added last");
            processor.recall (before);
            panel.refresh();
        }

        checkSamplesAndTakes (processor, scratch);
        processor.loadSample (output.getChildFile ("00 Dry.wav"), true);
        runMessages (400);
        processor.roll();
        processor.toggleRecording();
        render (processor, dry, {}, false);
        processor.toggleRecording();
        dynamic_cast<Editor&> (*editor).panel.setLight (true);
        screenshot (*editor, output.getChildFile ("ui-light.png"));
    }
    checkTogether (scratch, dry);
    writeDemo (scratch, dry, output.getChildFile ("A minute of rolling.wav"));
    scratch.deleteRecursively();

    std::cout << (failures == 0 ? "all checks passed" : juce::String (failures) + " checks failed") << std::endl;
    return failures;
}
