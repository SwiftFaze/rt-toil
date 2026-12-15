#include "Recorder.h"

namespace toil
{

namespace
{
std::unique_ptr<juce::AudioFormatWriter> createWavWriter (const juce::File& file, double sampleRate)
{
    std::unique_ptr<juce::OutputStream> stream = file.createOutputStream();
    if (stream == nullptr)
        return nullptr;
    juce::WavAudioFormat format;
    return format.createWriterFor (stream, juce::AudioFormatWriterOptions {}.withSampleRate (sampleRate)
                                                                            .withNumChannels (2)
                                                                            .withBitsPerSample (24));
}
}

Recorder::Recorder()
{
    formats.registerBasicFormats();
    thread.startThread();
}

Recorder::~Recorder() { stop(); }

bool Recorder::start (const juce::File& destination, double sampleRate)
{
    stop();
    auto wav = createWavWriter (destination, sampleRate);
    if (wav == nullptr)
        return false;

    currentFile = destination;
    rate = sampleRate;
    samples = 0;
    thumbnail.reset (2, sampleRate, 0);
    auto next = std::make_unique<juce::AudioFormatWriter::ThreadedWriter> (wav.release(), thread, 1 << 17);
    next->setDataReceiver (&thumbnail);
    const juce::SpinLock::ScopedLockType lock (writerLock);
    writer = std::move (next);
    recording = true;
    return true;
}

void Recorder::stop()
{
    std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> finished;
    {
        const juce::SpinLock::ScopedLockType lock (writerLock);
        finished = std::move (writer);
        recording = false;
    }
    // Destroying the writer here, outside the lock, flushes what's left to disk.
}

void Recorder::push (const juce::AudioBuffer<float>& audio, int numSamples)
{
    const juce::SpinLock::ScopedTryLockType lock (writerLock);
    if (lock.isLocked() && writer != nullptr && writer->write (audio.getArrayOfReadPointers(), numSamples))
        samples += numSamples;
}

bool copyExcerpt (const juce::File& source, double startSeconds, double endSeconds, const juce::File& destination)
{
    juce::WavAudioFormat format;
    const std::unique_ptr<juce::AudioFormatReader> reader (format.createReaderFor (source.createInputStream().release(), true));
    if (reader == nullptr)
        return false;
    const auto start = juce::jlimit<juce::int64> (0, reader->lengthInSamples, (juce::int64) std::llround (startSeconds * reader->sampleRate));
    const auto end = juce::jlimit<juce::int64> (start, reader->lengthInSamples, (juce::int64) std::llround (endSeconds * reader->sampleRate));
    if (end == start)
        return false;
    destination.deleteFile();
    const auto writer = createWavWriter (destination, reader->sampleRate);
    return writer != nullptr && writer->writeFromAudioReader (*reader, start, end - start);
}

} // namespace toil
