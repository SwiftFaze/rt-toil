#include "Processor.h"

#include "Editor.h"

namespace toil
{

namespace
{
// How each global is named in saved projects. Never change one. OTT's, "ott", is read
// once more from older projects, for the OTT block they get.
constexpr std::array<const char*, numGlobals> globalIds { "mix", "morphTime", "keepHits" };
}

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
    mixValue = state.getRawParameterValue (id::mix);
    outputValue = state.getRawParameterValue (id::output);
    keepHitsValue = state.getRawParameterValue (id::keepHits);
    randomValue = state.getRawParameterValue (id::random);
    morphValue = state.getRawParameterValue (id::morph);
    rolling = rollingOnAudio = library.rollSettings();
    morphTimeValue = state.getRawParameterValue (id::morphTime);
    morphTimeParameter = state.getParameter (id::morphTime);

    held = edited;
    visited.push_back (held);
    const juce::WeakReference<Processor> first (this); // makes the shared pointer before other threads need it
    formats.registerBasicFormats();
    readAhead.startThread();
}

Processor::~Processor()
{
    takeTransport.setSource (nullptr);
}

// Lock bits for modules follow the modules as they move.
namespace
{
int moveBits (int bits, const std::function<int (int)>& newSlotOf)
{
    auto out = bits & ~((1 << maxModules) - 1);
    for (int s = 0; s < maxModules; ++s)
        if ((bits >> s & 1) != 0)
            if (const auto to = newSlotOf (s); to >= 0 && to < maxModules)
                out |= 1 << to;
    return out;
}
}

//== The sound

Patch Processor::editedPatch() const
{
    const juce::SpinLock::ScopedLockType lock (editedLock);
    return edited;
}

Patch Processor::shownPatch() const
{
    if (overlayIsShown)
    {
        const juce::SpinLock::ScopedLockType lock (shownLock);
        return overlayShown;
    }
    return editedPatch();
}

void Processor::apply (const Patch& patch, Apply how)
{
    {
        const juce::SpinLock::ScopedLockType lock (editedLock);
        edited = patch;
    }
    {
        const juce::SpinLock::ScopedLockType lock (incomingLock);
        // A morph still on its way stays a morph, even if an edit follows it at once.
        const auto morph = how == Apply::WithMorph || (incoming.waiting && incoming.how == Apply::WithMorph);
        incoming = { patch, morph ? Apply::WithMorph : Apply::Silently, true };
    }
    overlayIsShown = false;
    updateHostDisplay (ChangeDetails {}.withNonParameterStateChanged (true));
}

void Processor::edit (const std::function<void (Patch&)>& change)
{
    auto patch = shownPatch(); // an automated roll, if one is showing, is kept and edited
    change (patch);
    apply (patch, Apply::Silently);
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

RollSettings Processor::rollSettings() const
{
    const juce::SpinLock::ScopedLockType lock (rollingLock);
    return rolling;
}

void Processor::setRollSettings (const RollSettings& s)
{
    {
        const juce::SpinLock::ScopedLockType lock (rollingLock);
        rolling = s;
    }
    library.setRollSettings (s);
}

// Before the sound changes: the morph it changes with, if Random picks it.
void Processor::pickMorph()
{
    const auto set = [] (juce::RangedAudioParameter* p, float value)
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (value));
        p->endChangeGesture();
    };
    if (library.rollsMorph())
        set (state.getParameter (id::morph), (float) random.nextInt ((int) Morph::Melt + 1));
    if (library.rollsMorphTime())
    {
        const auto r = random.nextFloat();
        set (state.getParameter (id::morphTime), 0.05f + 2.5f * r * r); // mostly short
    }
}

void Processor::roll()
{
    const auto base = shownPatch();
    const auto locked = locks();
    const auto settings = rollSettings();
    pickMorph();
    recall (findGoodRoll ([&] (int n) { return makeRoll (n, base, locked, settings); }));
    dropMovementsOfGoneSources();
}

void Processor::reroll()
{
    const auto base = shownPatch();
    auto locked = locks();
    locked.chain = true;
    const auto settings = rollSettings();
    pickMorph();
    recall (findGoodRoll ([&] (int n) { return makeRoll (n, base, locked, settings); }));
    dropMovementsOfGoneSources();
}

// Mix, Morph time and Transients let go of an LFO a roll took away.
void Processor::dropMovementsOfGoneSources()
{
    const auto count = shownPatch().sourceCount;
    for (size_t g = 0; g < movements.size(); ++g)
    {
        const auto m = (Mover) movements[g].mover.load();
        if (m != Mover::None && sourceOf (m) >= count)
            setMovement ((Global) g, {});
    }
}

void Processor::reorder()
{
    auto patch = shownPatch();
    if (patch.count < 2)
        return;
    const auto order = shuffledOrder (patch.count, (uint64_t) random.nextInt64());
    reorderModules (patch, order);
    recall (patch);
    lockBits = moveBits (lockBits, [&order, count = patch.count] (int s)
    {
        for (int i = 0; i < count; ++i)
            if (order[(size_t) i] == s)
                return i;
        return s;
    });
}

void Processor::rollOneModule (int slot)
{
    const auto base = shownPatch();
    const auto settings = rollSettings();
    recall (findGoodRoll ([&] (int n) { return rollModule (n, base, slot, settings); }));
}

void Processor::rollOneSource (int index)
{
    const auto base = shownPatch();
    recall (findGoodRoll ([&] (int n) { return rollSource (n, base, index); }));
}

void Processor::reset()
{
    recall (Patch {});
}

void Processor::setKnob (int slot, Knob knob, float value)
{
    edit ([&] (Patch& p)
    {
        if (slot < p.count)
            p.module (slot).value[(size_t) knob] = juce::jlimit (0.0f, 1.0f, value);
    });
}

void Processor::setModuleOn (int slot, bool on)
{
    edit ([&] (Patch& p)
    {
        if (slot < p.count)
            p.module (slot).on = on;
    });
}

void Processor::setModuleSwitch (int slot, int which, bool on)
{
    edit ([&] (Patch& p)
    {
        if (slot < p.count && which < switchCount (p.module (slot).type))
            p.module (slot).switches[(size_t) which] = on;
    });
}

void Processor::setMover (int slot, Knob knob, Mover mover, float amount)
{
    edit ([&] (Patch& p)
    {
        if (slot >= p.count)
            return;
        auto& m = p.module (slot);
        m.mover[(size_t) knob] = mover;
        m.amount[(size_t) knob] = mover == Mover::None ? 0.0f : juce::jlimit (0.0f, 1.0f, amount);
    });
}

bool Processor::addModule (Block type)
{
    auto added = false;
    edit ([&] (Patch& p)
    {
        if (p.count >= maxModules)
            return;
        p.module (p.count++) = Module (type);
        added = true;
    });
    return added;
}

void Processor::removeModule (int slot)
{
    edit ([&] (Patch& p) { toil::removeModule (p, slot); });
    lockBits = moveBits (lockBits, [slot] (int s) { return s < slot ? s : s == slot ? -1 : s - 1; });
}

namespace
{
// Where the block in slot s ends up when the one in from moves to to.
int slotAfterMoving (int s, int from, int to)
{
    if (s == from) return to;
    if (from < to && s > from && s <= to) return s - 1;
    if (to < from && s >= to && s < from) return s + 1;
    return s;
}
} // namespace

bool Processor::insertModule (const Module& module, int at)
{
    auto added = false;
    auto from = 0;
    edit ([&] (Patch& p)
    {
        if (p.count >= maxModules)
            return;
        // Added at the end, then moved into place, so every cable is remapped as for a move.
        from = p.count;
        p.module (p.count++) = module;
        at = juce::jlimit (0, from, at);
        toil::moveModule (p, from, at);
        added = true;
    });
    if (added && at != from)
        lockBits = moveBits (lockBits, [from, at] (int s) { return slotAfterMoving (s, from, at); });
    return added;
}

bool Processor::duplicateModule (int slot)
{
    const auto& p = shownPatch();
    if (slot < 0 || slot >= p.count)
        return false;
    auto copy = p.module (slot);
    copy.input = previousBlock; // it follows the original
    return insertModule (copy, slot + 1);
}

void Processor::moveModule (int from, int to)
{
    if (from == to)
        return;
    edit ([&] (Patch& p) { toil::moveModule (p, from, to); });
    lockBits = moveBits (lockBits, [from, to] (int s) { return slotAfterMoving (s, from, to); });
}

void Processor::resetModule (int slot)
{
    edit ([&] (Patch& p) { toil::resetModule (p, slot); });
}

void Processor::setFolded (int slot, bool folded)
{
    edit ([&] (Patch& p)
    {
        if (slot < p.count)
            p.module (slot).folded = folded;
    });
}

void Processor::setInput (int slot, Route route)
{
    edit ([&] (Patch& p)
    {
        if (slot < p.count && blockOf (route) < slot)
            p.module (slot).input = route;
    });
}

void Processor::setSecond (int slot, Route route)
{
    edit ([&] (Patch& p)
    {
        if (slot < p.count && hasSecondInput (p.module (slot).type) && blockOf (route) < slot)
            p.module (slot).second = route;
    });
}

void Processor::setEnvelopeInput (int index, Route route)
{
    edit ([&] (Patch& p)
    {
        if (index < p.sourceCount && p.source (index).kind == SourceKind::Envelope
            && (route == dryInput || (blockOf (route) >= 0 && blockOf (route) < p.count)))
            p.sources[(size_t) index].envelope.input = route;
    });
}

void Processor::setReturn (int slot, Route route)
{
    edit ([&] (Patch& p)
    {
        if (slot < p.count && blockOf (route) < p.count)
            p.module (slot).from = route;
    });
}

void Processor::setSourceMover (int index, int param, Mover mover, float amount)
{
    edit ([&] (Patch& p)
    {
        if (index >= p.sourceCount || param < 0 || param >= numSourceParams || mover == moverOf (index))
            return;
        auto& s = p.sources[(size_t) index];
        s.mover[(size_t) param] = mover;
        s.amount[(size_t) param] = mover == Mover::None ? 0.0f : juce::jlimit (0.0f, 1.0f, amount);
    });
}

void Processor::setSource (int index, const Source& source)
{
    edit ([&] (Patch& p)
    {
        if (index >= p.sourceCount)
            return;
        auto& to = p.sources[(size_t) index];
        const auto movers = to.mover;
        const auto amounts = to.amount;
        to = source;
        to.mover = movers; // set with setSourceMover
        to.amount = amounts;
        auto& lfo = to.lfo;
        lfo.rate = juce::jlimit (0.0f, 1.0f, lfo.rate);
        lfo.smooth = juce::jlimit (0.0f, 1.0f, lfo.smooth);
        lfo.phase = juce::jlimit (0.0f, 1.0f, lfo.phase);
        auto& env = to.envelope;
        env.attack = juce::jlimit (0.0f, 1.0f, env.attack);
        env.release = juce::jlimit (0.0f, 1.0f, env.release);
        env.threshold = juce::jlimit (0.0f, 1.0f, env.threshold);
    });
}

bool Processor::addSource (SourceKind kind)
{
    auto added = false;
    edit ([&] (Patch& p)
    {
        if (p.sourceCount >= maxSources)
            return;
        auto& source = p.sources[(size_t) p.sourceCount++];
        source = {};
        source.kind = kind;
        added = true;
    });
    return added;
}

int Processor::duplicateSource (int index)
{
    auto added = -1;
    edit ([&] (Patch& p)
    {
        if (index < 0 || index >= p.sourceCount || p.sourceCount >= maxSources)
            return;
        // Added last, so no other source changes its number and nothing needs remapping.
        p.sources[(size_t) p.sourceCount] = p.sources[(size_t) index];
        added = p.sourceCount++;
    });
    return added;
}

void Processor::removeSource (int index)
{
    edit ([&] (Patch& p)
    {
        if (index < p.sourceCount)
            toil::removeSource (p, index);
    });
    for (auto& m : movements)
    {
        const auto now = afterRemoving ((Mover) m.mover.load(), index);
        if (now == Mover::None)
            m.amount = 0.0f;
        m.mover = (int) now;
    }
    // Locks on the sources after it move down one.
    const auto bits = lockBits.load();
    auto out = bits & ~(((1 << maxSources) - 1) << sourceLockShift);
    for (int i = 0; i < maxSources; ++i)
        if (i != index && (bits >> (sourceLockShift + i) & 1) != 0)
            out |= 1 << (sourceLockShift + (i < index ? i : i - 1));
    lockBits = out;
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
    for (size_t s = 0; s < result.module.size(); ++s)
        result.module[s] = (bits >> s & 1) != 0;
    for (size_t i = 0; i < result.source.size(); ++i)
        result.source[i] = (bits >> (sourceLockShift + (int) i) & 1) != 0;
    result.chain = (bits & chainLockBit) != 0;
    return result;
}

namespace
{
int withBit (int bits, int bit, bool on) { return on ? bits | bit : bits & ~bit; }
}

void Processor::setModuleLocked (int slot, bool locked) { lockBits = withBit (lockBits, 1 << slot, locked); }
void Processor::setSourceLocked (int index, bool locked) { lockBits = withBit (lockBits, 1 << (sourceLockShift + index), locked); }
void Processor::setChainLocked (bool locked) { lockBits = withBit (lockBits, chainLockBit, locked); }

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
    // Preparing empties the engine's chains. Hosts do it again whenever the plugin is
    // switched back on, so what was playing goes straight back in: a roll from
    // automation too, which plays on until playback starts again as ever.
    engine.prepare (sampleRate);
    engine.roll (overlayOn ? overlay : held, Morph::Cut, 0.0f);
    takeTransport.prepareToPlay (samplesPerBlock, sampleRate);
    released = false;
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
    Settings settings;
    settings.patch = overlayOn ? overlay : held;
    settings.morph = (Morph) juce::roundToInt (morphValue->load());
    settings.morphSeconds = morphTimeValue->load();
    settings.keepHits = keepHitsValue->load();
    settings.mix = mixValue->load();
    const auto mixMovement = movement (Global::Mix);
    settings.mixMover = mixMovement.mover;
    settings.mixAmount = mixMovement.amount;
    const auto hitsMovement = movement (Global::KeepHits);
    settings.keepHitsMover = hitsMovement.mover;
    settings.keepHitsAmount = hitsMovement.amount;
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
    if (incoming.how == Apply::Silently && overlayOn)
        overlayIsShown = false; // the roll was kept, and is now held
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
    {
        const juce::SpinLock::ScopedTryLockType lock (rollingLock);
        if (lock.isLocked())
            rollingOnAudio = rolling;
    }
    overlay = makeRoll (rolled, held, locks(), rollingOnAudio);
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

void Processor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    hostBypassed = true;
    AudioProcessor::processBlockBypassed (buffer, midi);
}

void Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    hostBypassed = false;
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
    xml.addChildElement (toXml (editedPatch()).release());
    xml.setAttribute ("locks", lockBits.load());
    for (int g = 0; g < numGlobals; ++g)
    {
        const auto which = (Global) g;
        const auto* name = globalIds[(size_t) g];
        const auto m = movement (which);
        if (m.mover == Mover::None)
            continue;
        auto* e = xml.createNewChildElement ("Movement");
        e->setAttribute ("of", name);
        e->setAttribute ("mover", (int) m.mover);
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

    Patch patch;
    const auto* patchXml = xml->getChildByName ("Patch");
    if (patchXml != nullptr)
        patch = patchFromXml (*patchXml);
    const auto* saved = xml->getChildByName (state.state.getType());
    if (saved != nullptr)
        state.replaceState (juce::ValueTree::fromXml (*saved));

    // OTT used to sit after the chain, on unless switched off. Older projects that had it
    // on get an OTT block at the end, set as it was, moved by what moved it.
    if (patchXml == nullptr || patchXml->getIntAttribute ("format", 1) < 3)
    {
        auto ottOn = true;
        auto amount = 0.4f; // the old defaults
        if (saved != nullptr)
            for (const auto* p : saved->getChildWithTagNameIterator ("PARAM"))
            {
                if (p->getStringAttribute ("id") == id::oldOttOn)
                    ottOn = p->getDoubleAttribute ("value") > 0.5;
                if (p->getStringAttribute ("id") == id::oldOtt)
                    amount = juce::jlimit (0.0f, 1.0f, (float) p->getDoubleAttribute ("value"));
            }
        if (ottOn && amount > 0.001f && patch.count < maxModules)
        {
            auto& ott = patch.module (patch.count++);
            ott = Module (Block::Ott);
            ott.value[(size_t) Knob::OttAmount] = amount;
            for (const auto* e : xml->getChildWithTagNameIterator ("Movement"))
                if (e->getStringAttribute ("of") == id::oldOtt)
                {
                    const auto mover = e->getIntAttribute ("mover");
                    if (mover >= 1 && mover <= patch.sourceCount)
                    {
                        ott.mover[(size_t) Knob::OttAmount] = (Mover) mover;
                        ott.amount[(size_t) Knob::OttAmount] = juce::jlimit (0.0f, 1.0f, (float) e->getDoubleAttribute ("amount"));
                    }
                }
        }
    }
    apply (patch, Apply::Silently);

    // Projects from before the chain kept five block locks, then five source locks.
    const auto legacy = patchXml != nullptr && patchXml->getIntAttribute ("format", 1) < 2;
    if (legacy)
    {
        const auto old = xml->getIntAttribute ("locks");
        int bits = 0;
        for (int s = 0; s < 5; ++s)
            for (int b = 0; b < 5; ++b)
                if (patch.module (s).type == (Block) b && (old >> b & 1) != 0) // the five old blocks kept their numbers
                    bits |= 1 << s;
        for (int i = 0; i < 5; ++i)
            if ((old >> (5 + i) & 1) != 0)
                bits |= 1 << (sourceLockShift + i);
        lockBits = bits;
    }
    else
    {
        lockBits = xml->getIntAttribute ("locks");
    }
    for (auto& m : movements)
    {
        m.mover = (int) Mover::None;
        m.amount = 0.0f;
    }
    for (const auto* e : xml->getChildWithTagNameIterator ("Movement"))
    {
        // Older projects named the mover. Those names map onto the first five sources.
        const auto text = e->getStringAttribute ("mover");
        const auto oldNames = juce::StringArray { "None", "LFO 1", "LFO 2", "LFO 3", "LFO 4", "Envelope" };
        const auto mover = text.containsOnly ("0123456789") ? text.getIntValue() : oldNames.indexOf (text);
        if (mover < 1 || mover > patch.sourceCount)
            continue;
        const auto of = juce::StringArray (globalIds.data(), numGlobals).indexOf (e->getStringAttribute ("of"));
        if (of < 0)
            continue;
        auto& to = movements[(size_t) of];
        to.mover = mover;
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
        weak->visited = { weak->editedPatch() };
        weak->cursor = 0;
        if (useSample && file.existsAsFile())
            weak->loadSample (file, false);
    });
}

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor (*this); }

} // namespace toil

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new toil::Processor(); }
