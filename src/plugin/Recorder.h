#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

namespace toil
{

// Streams audio to a 24-bit WAV of any length while drawing its waveform.
class Recorder
{
public:
    Recorder();
    ~Recorder();

    // From the message thread.
    bool start (const juce::File&, double sampleRate);
    void stop();
    bool isRecording() const { return recording.load(); }
    const juce::File& file() const { return currentFile; } // the last thing recorded
    double seconds() const { return (double) samples.load() / rate; }
    double sampleRate() const { return rate; }
    juce::AudioThumbnail& waveform() { return thumbnail; }

    // From the audio thread.
    void push (const juce::AudioBuffer<float>&, int numSamples);

private:
    juce::TimeSliceThread thread { "RT-TOIL recorder" };
    juce::AudioFormatManager formats;
    juce::AudioThumbnailCache cache { 1 };
    juce::AudioThumbnail thumbnail { 256, formats, cache };

    juce::SpinLock writerLock;
    std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> writer;
    std::atomic<bool> recording { false };
    std::atomic<juce::int64> samples { 0 };
    juce::File currentFile;
    double rate = 48000.0;
};

// Copies part of a WAV into a new one.
bool copyExcerpt (const juce::File& source, double startSeconds, double endSeconds, const juce::File& destination);

} // namespace toil
