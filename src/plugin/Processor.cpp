#include "Processor.h"

#include "Editor.h"

namespace toil
{

namespace
{
constexpr double longestSample = 15.0 * 60.0; // seconds
constexpr size_t historyLimit = 500;

juce::String timestamp() { return juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H.%M.%S"); }

std::shared_ptr<LoadedSample> readSample (juce::AudioFormatManager& formats, const juce::File& file, double rate)
{
    const std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr || reader->lengthInSamples < 2 || reader->sampleRate <= 0.0)
        return nullptr;

    const auto length = (int) juce::jmin ((double) reader->lengthInSamples, longestSample * reader->sampleRate);
    constexpr int padding = 1024; // the resampler reads a little past the end
    juce::AudioBuffer<float> audio (2, length + padding);
    audio.clear();
    reader->read (&audio, 0, length, 0, true, true);

    auto loaded = std::make_shared<LoadedSample>();
    loaded->file = file;
    loaded->rate = rate;
    const auto ratio = reader->sampleRate / rate;
    const auto resampledLength = (size_t) (length / ratio);
    auto* channel = audio.getReadPointer (0);
    for (auto* destination : { &loaded->left, &loaded->right })
    {
        if (std::abs (ratio - 1.0) < 1.0e-9)
        {
            destination->assign (channel, channel + length);
        }
        else
        {
            destination->resize (resampledLength);
            juce::WindowedSincInterpolator interpolator;
            interpolator.process (ratio, channel, destination->data(), (int) resampledLength);
        }
        channel = audio.getReadPointer (1);
    }

    loaded->peaks.assign (2048, 0.0f);
    for (size_t i = 0; i < loaded->size(); ++i)
    {
        auto& peak = loaded->peaks[i * loaded->peaks.size() / loaded->size()];
        peak = juce::jmax (peak, std::abs (loaded->left[i]), std::abs (loaded->right[i]));
    }
    return loaded;
}
}

//==============================================================================

Processor::Processor (juce::File libraryFolder)
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo())
                                       .withOutput ("Output", juce::AudioChannelSet::stereo())),
      library (libraryFolder),
      state (*this, nullptr, "RtToil", createParameterLayout())
{
    for (size_t k = 0; k < knobValues.size(); ++k)
        knobValues[k] = state.getRawParameterValue (knobParam ((int) k));
    for (size_t b = 0; b < blockValues.size(); ++b)
        blockValues[b] = state.getRawParameterValue (blockParam ((int) b));
    mixValue = state.getRawParameterValue (id::mix);
    outputValue = state.getRawParameterValue (id::output);
    ottValue = state.getRawParameterValue (id::ott);
    ottOnValue = state.getRawParameterValue (id::ottOn);
    keepHitsValue = state.getRawParameterValue (id::keepHits);
    randomValue = state.getRawParameterValue (id::random);
    rangeValue = state.getRawParameterValue (id::range);
    morphValue = state.getRawParameterValue (id::morph);
    morphTimeValue = state.getRawParameterValue (id::morphTime);
    morphTimeParameter = state.getParameter (id::morphTime);
    syncValue = state.getRawParameterValue (id::sync);

    setHidden (Patch {});
    held = parameterPatch();
    visited.push_back (held);
    const juce::WeakReference<Processor> first (this); // makes the shared pointer before other threads need it
    formats.registerBasicFormats();
    readAhead.startThread();
}

Processor::~Processor()
{
    takeTransport.setSource (nullptr);
}

//== The sound

Patch Processor::parameterPatch() const
{
    Patch patch;
    patch.number = number.load();
    patch.order = orderFromIndex (order.load());
    patch.sync = syncValue->load() > 0.5f;
    for (size_t b = 0; b < blockValues.size(); ++b)
        patch.on[b] = blockValues[b]->load() > 0.5f;
    for (size_t k = 0; k < knobValues.size(); ++k)
    {
        patch.value[k] = knobValues[k]->load();
        patch.mover[k] = (Mover) movers[k].load();
        patch.amount[k] = amounts[k].load();
    }
    for (size_t i = 0; i < lfos.size(); ++i)
    {
        auto& lfo = patch.lfo[i];
        lfo.shape = (LfoShape) lfos[i].shape.load();
        lfo.rate = lfos[i].rate.load();
        lfo.sync = lfos[i].sync.load();
        lfo.smooth = lfos[i].smooth.load();
        lfo.phase = lfos[i].phase.load();
        lfo.on = lfos[i].on.load();
    }
    patch.envelope = { envelopeAttack.load(), envelopeRelease.load(), envelopeThreshold.load(), envelopeOn.load() };
    return patch;
}

Patch Processor::shownPatch() const
{
    if (overlayIsShown)
    {
        const juce::SpinLock::ScopedLockType lock (shownLock);
        return overlayShown;
    }
    return parameterPatch();
}

void Processor::setParameter (const juce::String& name, float value)
{
    auto* parameter = state.getParameter (name);
    const auto normalised = parameter->convertTo0to1 (value);
    if (std::abs (parameter->getValue() - normalised) < 1.0e-7f)
        return;
    parameter->beginChangeGesture();
    parameter->setValueNotifyingHost (normalised);
    parameter->endChangeGesture();
}

void Processor::setHidden (const Patch& patch)
{
    number = patch.number;
    order = indexFromOrder (patch.order);
    for (size_t k = 0; k < movers.size(); ++k)
    {
        movers[k] = (int) patch.mover[k];
        amounts[k] = patch.amount[k];
    }
    for (size_t i = 0; i < lfos.size(); ++i)
    {
        const auto& lfo = patch.lfo[i];
        lfos[i].shape = (int) lfo.shape;
        lfos[i].rate = lfo.rate;
        lfos[i].sync = lfo.sync;
        lfos[i].smooth = lfo.smooth;
        lfos[i].phase = lfo.phase;
        lfos[i].on = lfo.on;
    }
    envelopeAttack = patch.envelope.attack;
    envelopeRelease = patch.envelope.release;
    envelopeThreshold = patch.envelope.threshold;
    envelopeOn = patch.envelope.on;
}

void Processor::apply (const Patch& patch, Apply how)
{
    {
        const juce::SpinLock::ScopedLockType lock (incomingLock);
        incoming = { patch, how, true };
        writing = true;
    }
    setHidden (patch);
    setParameter (id::sync, patch.sync ? 1.0f : 0.0f);
    for (int b = 0; b < numBlocks; ++b)
        setParameter (blockParam (b), patch.on[(size_t) b] ? 1.0f : 0.0f);
    for (int k = 0; k < numKnobs; ++k)
        setParameter (knobParam (k), patch.value[(size_t) k]);
    writing = false;
    overlayIsShown = false;
    updateHostDisplay (ChangeDetails {}.withNonParameterStateChanged (true));
}

void Processor::keepRoll()
{
    if (overlayIsShown)
        apply (shownPatch(), Apply::Silently);
}

void Processor::remember (const Patch& patch)
{
    visited.resize (cursor + 1);
    visited.push_back (patch);
    if (visited.size() > historyLimit)
        visited.erase (visited.begin());
    cursor = visited.size() - 1;
}

void Processor::travel (int steps)
{
    const auto target = (int) cursor + steps;
    if (target < 0 || target >= (int) visited.size())
        return;
    visited[cursor] = shownPatch(); // with any tweaks made since
    cursor = (size_t) target;
    apply (visited[cursor], Apply::WithMorph);
}

void Processor::recall (const Patch& patch)
{
    visited[cursor] = shownPatch();
    remember (patch);
    apply (patch, Apply::WithMorph);
}

Patch Processor::findGoodRoll (const std::function<Patch (int)>& make)
{
    if (! testerReady)
    {
        tester.prepare (48000.0);
        testerReady = true;
    }

    // Judge by the loaded sample where it's playing now, or by a built-in break.
    SampleData excerpt;
    if (usesSample() && shownSample != nullptr)
    {
        const auto size = shownSample->size();
        const auto from = juce::jmin (size - 1, (size_t) (display().shownProgress() * (float) size));
        const auto to = juce::jmin (size, from + 40000);
        excerpt.left.assign (shownSample->left.begin() + (std::ptrdiff_t) from, shownSample->left.begin() + (std::ptrdiff_t) to);
        excerpt.right.assign (shownSample->right.begin() + (std::ptrdiff_t) from, shownSample->right.begin() + (std::ptrdiff_t) to);
    }

    Patch patch;
    for (int tries = 0; tries < 6; ++tries)
    {
        patch = make (random.nextInt (numRolls));
        if (tester.test (patch, &excerpt).good())
            break;
    }
    return patch;
}

void Processor::roll()
{
    const auto base = shownPatch();
    const auto range = rangeValue->load();
    const auto locked = locks();
    recall (findGoodRoll ([&] (int n) { return makeRoll (n, base, range, locked); }));
}

void Processor::rollOneBlock (int block)
{
    const auto base = shownPatch();
    const auto range = rangeValue->load();
    recall (findGoodRoll ([&] (int n) { return rollBlock (n, base, range, (Block) block); }));
}

void Processor::rollOneLfo (int pane)
{
    const auto base = shownPatch();
    const auto range = rangeValue->load();
    recall (findGoodRoll ([&] (int n) { return rollLfo (n, base, range, pane); }));
}

void Processor::reset()
{
    recall (Patch {});
}

void Processor::setOrder (const std::array<Block, numBlocks>& newOrder)
{
    keepRoll();
    order = indexFromOrder (newOrder);
    updateHostDisplay (ChangeDetails {}.withNonParameterStateChanged (true));
}

void Processor::setMover (int knob, Mover mover, float amount)
{
    keepRoll();
    movers[(size_t) knob] = (int) mover;
    amounts[(size_t) knob] = juce::jlimit (0.0f, 1.0f, amount);
    updateHostDisplay (ChangeDetails {}.withNonParameterStateChanged (true));
}

void Processor::setLfo (int index, const Lfo& lfo)
{
    keepRoll();
    auto& slot = lfos[(size_t) index];
    slot.shape = (int) lfo.shape;
    slot.rate = juce::jlimit (0.0f, 1.0f, lfo.rate);
    slot.sync = lfo.sync;
    slot.smooth = juce::jlimit (0.0f, 1.0f, lfo.smooth);
    slot.phase = juce::jlimit (0.0f, 1.0f, lfo.phase);
    slot.on = lfo.on;
    updateHostDisplay (ChangeDetails {}.withNonParameterStateChanged (true));
}

void Processor::setEnvelope (const Envelope& envelope)
{
    keepRoll();
    envelopeAttack = juce::jlimit (0.0f, 1.0f, envelope.attack);
    envelopeRelease = juce::jlimit (0.0f, 1.0f, envelope.release);
    envelopeThreshold = juce::jlimit (0.0f, 1.0f, envelope.threshold);
    envelopeOn = envelope.on;
    updateHostDisplay (ChangeDetails {}.withNonParameterStateChanged (true));
}

Movement Processor::movement (Global which) const
{
    const auto& m = movements[(size_t) which];
    return { (Mover) m.mover.load(), m.amount.load() };
}

void Processor::setMovement (Global which, Movement m)
{
    auto& to = movements[(size_t) which];
    to.mover = (int) m.mover;
    to.amount = m.mover == Mover::None ? 0.0f : juce::jlimit (0.0f, 1.0f, m.amount);
    updateHostDisplay (ChangeDetails {}.withNonParameterStateChanged (true));
}

Locks Processor::locks() const
{
    Locks result {};
    const auto bits = lockBits.load();
    for (size_t b = 0; b < result.block.size(); ++b)
        result.block[b] = (bits >> b & 1) != 0;
    for (size_t i = 0; i < result.lfo.size(); ++i)
        result.lfo[i] = (bits >> (numBlocks + i) & 1) != 0;
    return result;
}

void Processor::setLfoLocked (int pane, bool locked)
{
    setLocked (numBlocks + pane, locked);
}

void Processor::setLocked (int block, bool locked)
{
    const auto bit = 1 << block;
    lockBits = locked ? lockBits.load() | bit : lockBits.load() & ~bit;
}

//== The source

void Processor::loadSample (const juce::File& file, bool playWhenReady)
{
    ++loading;
    const auto rate = getSampleRate() > 0.0 ? getSampleRate() : 48000.0;
    loader.addJob ([this, file, rate, playWhenReady, weak = juce::WeakReference<Processor> (this)]
    {
        auto loaded = readSample (formats, file, rate);
        juce::MessageManager::callAsync ([weak, loaded = std::move (loaded), playWhenReady]
        {
            if (weak != nullptr)
                weak->sampleReady (loaded, playWhenReady);
        });
    });
}

void Processor::sampleReady (std::shared_ptr<LoadedSample> loaded, bool play)
{
    --loading;
    if (loaded == nullptr)
        return;
    shownSample = loaded;
    {
        const juce::SpinLock::ScopedLockType lock (sampleLock);
        sampleInTransit = std::move (loaded);
        sampleWaiting = true;
    }
    sampleMode = true;
    samplePlaying = play;
    startTimer (250);
}

void Processor::timerCallback()
{
    // Frees the previous sample once the audio thread has handed it back.
    std::shared_ptr<LoadedSample> finished;
    const juce::SpinLock::ScopedLockType lock (sampleLock);
    if (! sampleWaiting)
    {
        finished = std::move (sampleInTransit);
        stopTimer();
    }
}

void Processor::setUsesSample (bool useSample)
{
    sampleMode = useSample && shownSample != nullptr;
    samplePlaying = false;
}

void Processor::toggleCapture()
{
    if (captureRecorder.isRecording())
    {
        captureRecorder.stop();
        loadSample (captureRecorder.file(), true);
        return;
    }
    const auto folder = library.takesFolder().getChildFile ("Captures");
    folder.createDirectory();
    captureRecorder.start (folder.getNonexistentChildFile ("Capture " + timestamp(), ".wav"), getSampleRate());
}

//== Takes

void Processor::toggleRecording()
{
    if (takeRecorder.isRecording())
    {
        takeRecorder.stop();
        return;
    }
    stopTake();
    const auto name = catalogueNumber (shownPatch().number) + " " + timestamp();
    if (takeRecorder.start (library.takesFolder().getNonexistentChildFile (name, ".wav"), getSampleRate()) && usesSample())
        samplePlaying = true;
}

juce::File Processor::cutFromTake (double start, double end) const
{
    const auto take = takeRecorder.file();
    const auto file = take.getParentDirectory().getNonexistentChildFile (take.getFileNameWithoutExtension() + " cut", ".wav");
    return copyExcerpt (take, start, end, file) ? file : juce::File {};
}

void Processor::playTake (double from)
{
    if (! hasTake())
        return;
    takeTransport.setSource (nullptr);
    takeSource.reset();
    if (auto* reader = formats.createReaderFor (takeRecorder.file()))
    {
        takeSource = std::make_unique<juce::AudioFormatReaderSource> (reader, true);
        takeTransport.setSource (takeSource.get(), 1 << 16, &readAhead, reader->sampleRate);
        takeTransport.setPosition (from);
        takeTransport.start();
        takePlaying = true;
    }
}

void Processor::stopTake()
{
    takePlaying = false;
    takeTransport.stop();
}

//== Audio

void Processor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate);
    takeTransport.prepareToPlay (samplesPerBlock, sampleRate);
    overlayOn = overlayDirty = false;
    overlayIsShown = false;
    wasPlaying = false;
    idleRolls = 0;
    randomWasDown = randomValue->load() > 0.5f;

    if (shownSample != nullptr && std::abs (shownSample->rate - sampleRate) > 0.5)
        loadSample (shownSample->file, false);
}

bool Processor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainInputChannelSet() == juce::AudioChannelSet::stereo()
        && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

Transport Processor::readTransport() const
{
    Transport transport;
    if (auto* host = getPlayHead())
        if (const auto position = host->getPosition())
        {
            transport.bpm = juce::jlimit (20.0, 999.0, position->getBpm().orFallback (120.0));
            if (const auto ppq = position->getPpqPosition())
            {
                transport.ppq = *ppq;
                transport.playing = position->getIsPlaying();
            }
        }
    return transport;
}

Settings Processor::readSettings()
{
    if (! writing)
        held = parameterPatch();
    Settings settings;
    settings.patch = overlayOn ? overlay : held;
    settings.morph = (Morph) juce::roundToInt (morphValue->load());
    settings.morphSeconds = morphTimeValue->load();
    settings.keepHits = keepHitsValue->load();
    settings.ott = ottOnValue->load() > 0.5f ? ottValue->load() : 0.0f;
    settings.mix = mixValue->load();
    const auto mixMovement = movement (Global::Mix);
    settings.mixMover = mixMovement.mover;
    settings.mixAmount = mixMovement.amount;
    settings.outputGain = juce::Decibels::decibelsToGain (outputValue->load());
    return settings;
}

// Morph time as it is right now, moved by its LFO or the envelope if it has one.
float Processor::morphSeconds() const
{
    const auto seconds = morphTimeValue->load();
    const auto moved = movement (Global::MorphTime);
    if (moved.mover == Mover::None)
        return seconds;
    const auto where = morphTimeParameter->convertTo0to1 (seconds);
    return morphTimeParameter->convertFrom0to1 (movedValue (where, moved.mover, moved.amount, engine.sources()));
}

void Processor::takeIncoming()
{
    {
        const juce::SpinLock::ScopedTryLockType lock (sampleLock);
        if (lock.isLocked() && sampleWaiting)
        {
            std::swap (playedSample, sampleInTransit);
            engine.player().setSample (playedSample.get());
            sampleWaiting = false;
        }
    }
    engine.setSampleMode (sampleMode && playedSample != nullptr);
    engine.player().setPlaying (samplePlaying);
    if (const auto where = seekTo.exchange (-1.0f); where >= 0.0f)
        engine.player().jump (where);

    const juce::SpinLock::ScopedTryLockType lock (incomingLock);
    if (! lock.isLocked() || ! incoming.waiting)
        return;
    incoming.waiting = false;
    held = incoming.patch;
    overlayOn = overlayDirty = false;
    if (incoming.how == Apply::WithMorph)
        engine.roll (held, (Morph) juce::roundToInt (morphValue->load()), morphSeconds());
}

// Rolls from automation and MIDI. The number comes from the place in the song, to the
// nearest sixteenth, so a bounce gets the same sounds every time. The parameters stay as
// they are: the roll plays on top until playback starts again.
void Processor::rollFromSong (const Transport& transport)
{
    const auto slot = transport.playing ? (uint64_t) std::llround (transport.ppq * 4.0) : ++idleRolls;
    const auto rolled = (int) (hashOf (slot, transport.playing ? 21 : 22, 0) % (uint64_t) numRolls);
    overlay = makeRoll (rolled, held, rangeValue->load(), locks());
    overlayOn = overlayDirty = true;
    engine.roll (overlay, (Morph) juce::roundToInt (morphValue->load()), morphSeconds());
}

void Processor::dropOverlay()
{
    if (! overlayOn)
        return;
    overlayOn = overlayDirty = false;
    overlayIsShown = false;
    engine.roll (held, Morph::Cut, 0.0f);
}

void Processor::publishOverlay()
{
    if (! overlayDirty)
        return;
    const juce::SpinLock::ScopedTryLockType lock (shownLock);
    if (! lock.isLocked())
        return; // try again next block
    overlayShown = overlay;
    overlayIsShown = true;
    overlayDirty = false;
}

void Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    const juce::ScopedNoDenormals noDenormals;
    if (buffer.getNumChannels() < 2)
        return;

    const auto numSamples = buffer.getNumSamples();
    const auto transport = readTransport();
    const auto beatsPerSample = transport.bpm / (60.0 * getSampleRate());

    takeIncoming();
    captureRecorder.push (buffer, numSamples);
    auto settings = readSettings();

    const auto restarted = transport.playing && (! wasPlaying || transport.ppq < lastPpq - 0.01);
    if (restarted || dropRequested.exchange (false))
    {
        dropOverlay();
        settings.patch = held;
    }
    wasPlaying = transport.playing;
    lastPpq = transport.ppq;

    auto* left = buffer.getWritePointer (0);
    auto* right = buffer.getWritePointer (1);
    const auto at = [&] (int sample)
    {
        auto there = transport;
        there.ppq += sample * beatsPerSample;
        return there;
    };
    const auto rollAt = [&] (int sample)
    {
        rollFromSong (at (sample));
        settings.patch = overlay;
    };

    const auto randomIsDown = randomValue->load() > 0.5f;
    if (randomIsDown && ! randomWasDown)
        rollAt (0);
    randomWasDown = randomIsDown;

    int done = 0;
    const auto renderUpTo = [&] (int end)
    {
        if (end <= done)
            return;
        engine.process (left + done, right + done, end - done, settings, at (done));
        done = end;
    };
    for (const auto event : midi)
        if (event.getMessage().isNoteOn())
        {
            const auto when = juce::jlimit (0, numSamples, event.samplePosition);
            renderUpTo (when);
            rollAt (when);
        }
    renderUpTo (numSamples);

    publishOverlay();
    takeRecorder.push (buffer, numSamples);

    if (takePlaying)
    {
        buffer.clear();
        takeTransport.getNextAudioBlock (juce::AudioSourceChannelInfo (buffer));
        if (takeTransport.hasStreamFinished())
            takePlaying = false;
    }
}

//== Saving

void Processor::getStateInformation (juce::MemoryBlock& destination)
{
    juce::XmlElement xml ("RtToilProject");
    xml.addChildElement (state.copyState().createXml().release());
    xml.addChildElement (toXml (parameterPatch()).release());
    xml.setAttribute ("locks", lockBits.load());
    for (const auto [which, name] : { std::pair { Global::Mix, "mix" }, std::pair { Global::MorphTime, "morphTime" } })
    {
        const auto m = movement (which);
        if (m.mover == Mover::None)
            continue;
        auto* e = xml.createNewChildElement ("Movement");
        e->setAttribute ("of", name);
        e->setAttribute ("mover", moverNames[(int) m.mover]);
        e->setAttribute ("amount", m.amount);
    }
    if (shownSample != nullptr)
    {
        xml.setAttribute ("sample", shownSample->file.getFullPathName());
        xml.setAttribute ("useSample", usesSample());
    }
    copyXmlToBinary (xml, destination);
}

void Processor::setStateInformation (const void* data, int size)
{
    const auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName ("RtToilProject"))
        return;

    writing = true;
    if (const auto* patch = xml->getChildByName ("Patch"))
        setHidden (patchFromXml (*patch));
    if (const auto* saved = xml->getChildByName (state.state.getType()))
    {
        juce::XmlElement upgraded (*saved);
        upgradeKnobIds (upgraded, "PARAM", "id");
        state.replaceState (juce::ValueTree::fromXml (upgraded));
    }
    writing = false;
    lockBits = xml->getIntAttribute ("locks");
    for (auto& m : movements)
        m.mover = (int) Mover::None;
    for (const auto* e : xml->getChildWithTagNameIterator ("Movement"))
    {
        const auto mover = moverNames.indexOf (e->getStringAttribute ("mover"));
        auto& to = movements[(size_t) (e->getStringAttribute ("of") == "mix" ? Global::Mix : Global::MorphTime)];
        to.mover = juce::jmax (0, mover);
        to.amount = juce::jlimit (0.0f, 1.0f, (float) e->getDoubleAttribute ("amount"));
    }
    dropRequested = true;
    overlayIsShown = false;

    const juce::File file (xml->getStringAttribute ("sample"));
    const auto useSample = xml->getBoolAttribute ("useSample");
    juce::MessageManager::callAsync ([weak = juce::WeakReference<Processor> (this), file, useSample]
    {
        if (weak == nullptr)
            return;
        weak->visited = { weak->parameterPatch() };
        weak->cursor = 0;
        if (useSample && file.existsAsFile())
            weak->loadSample (file, false);
    });
}

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor (*this); }

} // namespace toil

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new toil::Processor(); }
