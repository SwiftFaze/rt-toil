#pragma once

#include "Library.h"
#include "Recorder.h"
#include "dsp/Roll.h"

#include <juce_audio_utils/juce_audio_utils.h>

namespace toil
{

// The global controls an LFO or the envelope can move. Morph time is read as each new
// sound starts.
enum class Global { Mix, MorphTime, KeepHits };
inline constexpr int numGlobals = 3;

struct Movement
{
    Mover mover = Mover::None;
    float amount = 0.0f;
};

struct LoadedSample : SampleData
{
    juce::File file;
    double rate = 0.0;
    std::vector<float> peaks; // for drawing
};

class Processor : public juce::AudioProcessor,
                  private juce::Timer
{
public:
    // libraryFolder is only given by tests.
    explicit Processor (juce::File libraryFolder = {});
    ~Processor() override;

    //== The sound. Message thread.
    Patch shownPatch() const; // what is playing now, which automation may have rolled
    void roll();
    void reroll();  // new settings for the blocks you have, in their order
    void reorder(); // the blocks you have, settings and all, in a new order
    void rollOneModule (int slot);
    void rollOneSource (int index);
    void reset(); // back to the starting sound. Back undoes it
    void goBack() { travel (-1); }
    void goForward() { travel (1); }
    bool canGoBack() const { return cursor > 0; }
    bool canGoForward() const { return cursor + 1 < visited.size(); }
    void recall (const Patch&); // adds it to the history
    bool isShowingAutomatedRoll() const { return overlayIsShown.load(); }
    void keepRoll(); // call before changing anything by hand, so an automated roll can be edited

    // Editing the chain. Slots count from the left.
    void setKnob (int slot, Knob, float value);
    void setModuleOn (int slot, bool);
    void setModuleSwitch (int slot, int which, bool);
    void setMover (int slot, Knob, Mover, float amount);
    bool addModule (Block); // false when the chain is full
    bool insertModule (const Module&, int at); // puts it before the block in slot at; false when full
    bool duplicateModule (int slot);           // a copy, movement and all, straight after it; false when full
    void removeModule (int slot);
    void moveModule (int from, int to);
    void resetModule (int slot);         // knobs, switches and movers as on a new one
    void setFolded (int slot, bool);     // shown minimised
    void setInput (int slot, Route);     // patch a cable into a block
    void setSecond (int slot, Route);    // a Switch or Mix block's other sound
    void setEnvelopeInput (int index, Route); // what an envelope follows: dryInput or a block
    void setReturn (int slot, Route);    // what a Feedback block sends back

    // Editing the LFOs and envelopes.
    void setSource (int index, const Source&);
    bool addSource (SourceKind);
    int duplicateSource (int index); // a copy of its settings, added last; its index, or -1 when full
    void removeSource (int index); // what it moved goes still
    void setSourceMover (int index, int param, Mover, float amount);

    Locks locks() const;
    void setModuleLocked (int slot, bool);
    void setSourceLocked (int index, bool);
    void setChainLocked (bool);

    // The global controls can be moved too. That belongs to the project, not the sound,
    // so Random leaves it alone.
    Movement movement (Global) const;
    void setMovement (Global, Movement);

    //== The settings page. Saved for every instance.
    RollSettings rollSettings() const;
    void setRollSettings (const RollSettings&);

    //== The source
    void loadSample (const juce::File&, bool playWhenReady);
    const LoadedSample* sample() const { return shownSample.get(); }
    bool isLoading() const { return loading > 0; }
    bool usesSample() const { return sampleMode.load(); }
    void setUsesSample (bool);
    bool isSamplePlaying() const { return samplePlaying.load(); }
    void setSamplePlaying (bool play) { samplePlaying = play; }
    void seekSample (float where) { seekTo = where; }
    void toggleCapture(); // records the input, then uses it as the sample
    const Recorder& capture() const { return captureRecorder; }

    //== Takes
    void toggleRecording();
    Recorder& take() { return takeRecorder; }
    bool hasTake() const { return ! takeRecorder.isRecording() && takeRecorder.file().existsAsFile(); }
    juce::File cutFromTake (double startSeconds, double endSeconds) const; // saves the piece, returns the file
    void playTake (double fromSeconds);
    void stopTake();
    bool isTakePlaying() const { return takePlaying.load(); }
    double takePosition() const { return takeTransport.getCurrentPosition(); }

    const Engine& display() const { return engine; }
    juce::AudioProcessorValueTreeState& parameters() { return state; }
    Library library;

    //== AudioProcessor
    void prepareToPlay (double sampleRate, int blockSize) override;
    void releaseResources() override { released = true; }
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    // Switched off in the host: bypassed, or deactivated (Live does either with a
    // device's switch). The window says so.
    bool isSwitchedOff() const { return hostBypassed.load() || released.load(); }
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "RT-TOIL"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 5.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

private:
    enum class Apply { WithMorph, Silently };

    Patch editedPatch() const;
    void edit (const std::function<void (Patch&)>&);
    void apply (const Patch&, Apply);
    void remember (const Patch&);
    void travel (int steps);
    Patch findGoodRoll (const std::function<Patch (int)>& make);
    void sampleReady (std::shared_ptr<LoadedSample>, bool play);
    void timerCallback() override;

    // Audio thread.
    void takeIncoming();
    void rollFromSong (const Transport&);
    void dropOverlay();
    void publishOverlay();
    Settings readSettings();
    float morphSeconds() const;
    Transport readTransport() const;

    juce::AudioProcessorValueTreeState state;

    // The sound as last set by hand or by a roll the user kept. The audio thread gets a
    // copy through incoming.
    mutable juce::SpinLock editedLock;
    Patch edited;

    // Bits 0-7 lock modules by slot, 8-15 sources, 16 the chain.
    static constexpr int sourceLockShift = maxModules, chainLockBit = 1 << (maxModules + maxSources);
    std::atomic<int> lockBits { 0 };
    struct MovementState
    {
        std::atomic<int> mover { 0 };
        std::atomic<float> amount { 0.0f };
    };
    std::array<MovementState, numGlobals> movements; // by Global
    RollSettings rolling;                  // shared with the audio thread's rolls, under rollingLock
    RollSettings rollingOnAudio;           // the audio thread's copy, kept if the lock is busy
    mutable juce::SpinLock rollingLock;
    void pickMorph();                      // before a roll: the morph and its time, if Random picks them
    void dropMovementsOfGoneSources();

    std::atomic<float>* mixValue = nullptr;
    std::atomic<float>* outputValue = nullptr;
    std::atomic<float>* keepHitsValue = nullptr;
    std::atomic<float>* randomValue = nullptr;
    std::atomic<float>* morphValue = nullptr;
    std::atomic<float>* morphTimeValue = nullptr;
    juce::RangedAudioParameter* morphTimeParameter = nullptr;

    // A roll changes many parameters. The audio thread gets the whole patch here first,
    // and leaves the parameters alone until they have all arrived.
    struct Incoming
    {
        Patch patch;
        Apply how = Apply::Silently;
        bool waiting = false;
    };
    juce::SpinLock incomingLock;
    Incoming incoming;

    // Audio thread only.
    Engine engine;
    Patch held, overlay;
    bool overlayOn = false, overlayDirty = false, randomWasDown = false, wasPlaying = false;
    std::atomic<bool> hostBypassed { false }, released { false };
    double lastPpq = 0.0;
    uint64_t idleRolls = 0;

    // What the audio thread rolled, for the display.
    mutable juce::SpinLock shownLock;
    Patch overlayShown;
    std::atomic<bool> overlayIsShown { false };
    std::atomic<bool> dropRequested { false };

    // Message thread only.
    std::vector<Patch> visited;
    size_t cursor = 0;
    juce::Random random;
    RollTester tester;
    bool testerReady = false;

    std::shared_ptr<LoadedSample> shownSample; // message thread
    std::shared_ptr<LoadedSample> playedSample; // audio thread
    juce::SpinLock sampleLock;
    std::shared_ptr<LoadedSample> sampleInTransit; // in on the way to the audio thread, then back out
    bool sampleWaiting = false;
    std::atomic<bool> sampleMode { false }, samplePlaying { false };
    std::atomic<float> seekTo { -1.0f };
    int loading = 0;

    Recorder takeRecorder, captureRecorder;
    juce::AudioFormatManager formats;
    juce::TimeSliceThread readAhead { "RT-TOIL take player" };
    std::unique_ptr<juce::AudioFormatReaderSource> takeSource;
    juce::AudioTransportSource takeTransport;
    std::atomic<bool> takePlaying { false };

    juce::ThreadPool loader { juce::ThreadPoolOptions {}.withNumberOfThreads (1) }; // last, so it stops first

    JUCE_DECLARE_WEAK_REFERENCEABLE (Processor)
    JUCE_DECLARE_NON_COPYABLE (Processor)
};

} // namespace toil
