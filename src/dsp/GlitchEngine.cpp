#include "GlitchEngine.h"

#include <algorithm>
#include <cmath>

namespace skitter
{

namespace
{
constexpr double captureSeconds = 20.0;
constexpr double jumpTolerance = 0.01; // beats; a bigger gap means the playhead moved

int64_t floorDiv (int64_t a, int64_t b)
{
    const auto q = a / b;
    return a % b < 0 ? q - 1 : q;
}
}

void GlitchEngine::prepare (double newSampleRate)
{
    sampleRate = newSampleRate;
    smoothing = 1.0f - std::exp (-1.0f / (float) (0.01 * sampleRate));
    capture.prepare (sampleRate, captureSeconds);
    for (auto& voice : voices)
        voice.prepare (sampleRate);
    reset();
}

void GlitchEngine::reset()
{
    capture.reset();
    for (auto& voice : voices)
        voice.stop();
    fadeRemaining = 0;
    expectedPpq = 0.0;
    needsStep = true;
    feedbackFrame = {};
    noteCount = 0;
    mix.primed = output.primed = feedback.primed = drive.primed = false;
    allNotesOff();
    noteReleased = false;
}

void GlitchEngine::noteOn (int note, Fx fx, float velocity)
{
    heldNote = note;
    noteFx = fx;
    noteX = velocity;
    notePending = true;
}

void GlitchEngine::noteOff (int note)
{
    if (note == heldNote)
        allNotesOff();
}

void GlitchEngine::allNotesOff()
{
    if (heldNote >= 0)
        needsStep = noteReleased = true; // drop back into whatever the pattern is doing
    heldNote = -1;
    notePending = false;
}

GlitchEngine::StepPosition GlitchEngine::locate (double ppq, const EngineParams& p)
{
    const auto pairBeats = p.stepBeats * 2.0;
    const auto pair = std::floor (ppq / pairBeats);
    const auto phase = ppq / pairBeats - pair;
    const auto split = 0.5 + 0.25 * (double) p.swing;
    const bool second = phase >= split;
    return { (int64_t) pair * 2 + (second ? 1 : 0), (second ? 1.0 - split : split) * pairBeats };
}

// Dice depend only on seed and song position, so the same bar always renders the
// same way. Evolve decides, per step and per loop, whether to use fresh dice.
GlitchEngine::Resolved GlitchEngine::resolve (int64_t step, const EngineParams& p)
{
    const auto loop = floorDiv (step, p.length);
    const auto slot = (int) (step - loop * p.length);
    const auto& spec = p.steps[(size_t) slot];

    const bool fresh = Rng (hashOf (p.seed, (uint64_t) slot + 1000, (uint64_t) loop)).uniform() < p.evolve;
    Rng dice (hashOf (p.seed, (uint64_t) slot, fresh ? (uint64_t) loop + 1 : 0));

    const auto chanceRoll = dice.uniform();
    const auto chaosRoll = dice.uniform();
    const auto randomFx = (Fx) dice.range (firstAudibleFx, numFx - 1);
    const auto randomX = dice.uniform();
    const auto randomY = dice.uniform();
    const auto seed = dice.next();

    if (chaosRoll < p.chaos)
        return { randomFx, randomX, randomY, seed };
    if (chanceRoll >= spec.chance)
        return { Fx::None, 0.5f, 0.5f, seed };
    return { spec.fx, spec.x, spec.y, seed };
}

void GlitchEngine::trigger (Fx fx, float x, float y, double stepSamples, float smoothMs, uint64_t seed)
{
    shownFx.store ((int) fx, std::memory_order_relaxed);
    if (fx == Fx::None && voices[(size_t) active].currentFx() == Fx::None)
        return;

    const auto declick = (double) smoothMs * 0.001 * sampleRate;
    active = 1 - active;
    voices[(size_t) active].start (fx, x, y, stepSamples, declick, capture, capture.newest() + 1, seed);
    fadeLength = std::max (1, (int) std::min (declick, stepSamples * 0.5));
    fadeRemaining = fadeLength - 1;
}

void GlitchEngine::enterStep (StepPosition position, const EngineParams& p, double samplesPerBeat)
{
    lastStep = position.index;
    needsStep = false;
    shownStep.store ((int) (position.index - floorDiv (position.index, p.length) * p.length),
                     std::memory_order_relaxed);

    if (heldNote >= 0)
        return;

    auto step = resolve (position.index, p);
    if (step.fx == Fx::Hold && noteReleased)
        step.fx = Fx::None; // nothing of the pattern's to hold, only the note's effect
    noteReleased = false;

    if (step.fx != Fx::Hold)
        trigger (step.fx, step.x, step.y, position.beats * samplesPerBeat, p.smoothMs, step.seed);
}

Frame GlitchEngine::runVoice (GlitchVoice& voice, Frame in, float driveAmount)
{
    auto out = voice.process (in, capture);
    if (driveAmount <= 0.0f || voice.currentFx() == Fx::None)
        return out;

    // Only glitched audio is driven, so the clean parts of the groove stay clean.
    const auto gain = 1.0f + driveAmount * 20.0f;
    const auto makeup = 1.0f / std::sqrt (gain); // keeps loudness roughly level
    const auto wet = std::min (1.0f, driveAmount * 4.0f);
    out.l += (std::tanh (out.l * gain) * makeup - out.l) * wet;
    out.r += (std::tanh (out.r * gain) * makeup - out.r) * wet;
    return out;
}

void GlitchEngine::process (float* left, float* right, int numSamples,
                            const EngineParams& p, const Transport& transport)
{
    const auto beatsPerSample = transport.bpm / (60.0 * sampleRate);
    const auto blockStart = transport.playing ? transport.ppq : expectedPpq;
    if (std::abs (blockStart - expectedPpq) > jumpTolerance)
        needsStep = true;

    for (int i = 0; i < numSamples; ++i)
    {
        // The nudge stops rounding from putting a boundary one sample late.
        const auto position = locate (blockStart + i * beatsPerSample + 1.0e-7, p);

        // Host positions jitter slightly between blocks. Without a real jump, a step
        // back by one is that jitter and must not retrigger the step just left.
        if (needsStep || (position.index != lastStep && position.index != lastStep - 1))
            enterStep (position, p, 1.0 / beatsPerSample);

        if (notePending)
        {
            notePending = false;
            trigger (noteFx, noteX, p.midiY, position.beats / beatsPerSample, p.smoothMs,
                     hashOf (p.seed, 77, ++noteCount));
        }

        const Frame in { left[i], right[i] };

        // Crossfade between input and fed-back glitch while recording, rather than
        // adding them, so the level can't build up however long it recirculates.
        const bool glitching = voices[(size_t) active].currentFx() != Fx::None;
        const auto fb = feedback.next (p.feedback, smoothing) * (glitching ? 1.0f : 0.0f);
        capture.write (in.l + (std::tanh (feedbackFrame.l) - in.l) * fb,
                       in.r + (std::tanh (feedbackFrame.r) - in.r) * fb);

        const auto driveNow = drive.next (p.drive, smoothing);
        auto wet = runVoice (voices[(size_t) active], in, driveNow);
        if (fadeRemaining > 0)
        {
            const auto old = runVoice (voices[(size_t) (1 - active)], in, driveNow);
            const auto g = (float) fadeRemaining / (float) fadeLength;
            wet.l += (old.l - wet.l) * g;
            wet.r += (old.r - wet.r) * g;
            --fadeRemaining;
        }
        feedbackFrame = wet;

        const auto m = mix.next (p.mix, smoothing);
        const auto g = output.next (p.outputGain, smoothing);
        left[i] = (in.l + (wet.l - in.l) * m) * g;
        right[i] = (in.r + (wet.r - in.r) * m) * g;
    }

    expectedPpq = blockStart + numSamples * beatsPerSample;
}

} // namespace skitter
