#pragma once

#include "Library.h"
#include "Recorder.h"
#include "dsp/Roll.h"

#include <juce_audio_utils/juce_audio_utils.h>

namespace toil
{

// The two global controls an LFO or the envelope can move.
enum class Global { Mix, MorphTime };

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
    void rollOneBlock (int block);
    void rollOneLfo (int pane); // numLfos for the envelope
    void reset(); // back to the starting sound. Back undoes it
    void goBack() { travel (-1); }
    void goForward() { travel (1); }
    bool canGoBack() const { return cursor > 0; }
    bool canGoForward() const { return cursor + 1 < visited.size(); }
    void recall (const Patch&); // adds it to the history
    bool isShowingAutomatedRoll() const { return overlayIsShown.load(); }
    void keepRoll(); // call before changing anything by hand, so an automated roll can be edited
    void setOrder (const std::array<Block, numBlocks>&);
    void setMover (int knob, Mover, float amount);
    void setLfo (int lfo, const Lfo&);
    void setEnvelope (const Envelope&);
    Locks locks() const;
    void setLocked (int block, bool);
    void setLfoLocked (int pane, bool);

    // Mix and Morph time can be moved too. That belongs to the project, not the sound,
    // so Random leaves it alone.
    Movement movement (Global) const;
    void setMovement (Global, Movement);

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
    void releaseResources() override {}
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

    Patch parameterPatch() const;
    void apply (const Patch&, Apply);
    void remember (const Patch&);
    void travel (int steps);
    Patch findGoodRoll (const std::function<Patch (int)>& make);
    void setParameter (const juce::String& name, float value);
    void setHidden (const Patch&); // what isn't a host parameter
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

    // The parts of a patch that aren't host parameters.
    std::atomic<int> number { 0 }, order { 0 };
    std::array<std::atomic<int>, numKnobs> movers {};
    std::array<std::atomic<float>, numKnobs> amounts {};
    struct LfoState
    {
        std::atomic<int> shape { 0 };
        std::atomic<float> rate { 0.5f }, smooth { 0.0f }, phase { 0.0f };
        std::atomic<bool> sync { false }, on { true };
    };
    std::array<LfoState, numLfos> lfos;
    std::atomic<float> envelopeAttack { 0.0f }, envelopeRelease { 0.0f }, envelopeThreshold { 0.0f };
    std::atomic<bool> envelopeOn { true };
    std::atomic<int> lockBits { 0 };
    struct MovementState
    {
        std::atomic<int> mover { 0 };
        std::atomic<float> amount { 0.0f };
    };
    std::array<MovementState, 2> movements; // by Global

    std::array<std::atomic<float>*, numKnobs> knobValues {};
    std::array<std::atomic<float>*, numBlocks> blockValues {};
    std::atomic<float>* mixValue = nullptr;
    std::atomic<float>* outputValue = nullptr;
    std::atomic<float>* ottValue = nullptr;
    std::atomic<float>* ottOnValue = nullptr;
    std::atomic<float>* keepHitsValue = nullptr;
    std::atomic<float>* randomValue = nullptr;
    std::atomic<float>* rangeValue = nullptr;
    std::atomic<float>* morphValue = nullptr;
    std::atomic<float>* morphTimeValue = nullptr;
    juce::RangedAudioParameter* morphTimeParameter = nullptr;
    std::atomic<float>* syncValue = nullptr;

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
    std::atomic<bool> writing { false };

    // Audio thread only.
    Engine engine;
    Patch held, overlay;
    bool overlayOn = false, overlayDirty = false, randomWasDown = false, wasPlaying = false;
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
