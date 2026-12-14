#include "Parameters.h"

#include "../dsp/FxMapping.h"

namespace skitter
{

namespace
{
constexpr std::array<double, 6> rateBeats { 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
const juce::StringArray rateNames { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" };
constexpr int defaultRate = 3;

juce::String percent (float v, int = 0) { return juce::String (juce::roundToInt (v * 100.0f)) + " %"; }

juce::String decibels (float db, int = 0)
{
    return (db > 0.0f ? "+" : "") + juce::String (db, 1) + " dB";
}

juce::String milliseconds (double seconds)
{
    const auto ms = seconds * 1000.0;
    return juce::String (ms, ms < 10.0 ? 1 : 0) + " ms";
}

juce::String count (int n, const char* noun)
{
    return juce::String (n) + " " + noun + (n == 1 ? "" : "s");
}

juce::String signedSemitones (double st)
{
    const auto rounded = juce::roundToInt (st);
    return rounded == 0 ? juce::String ("level") : (rounded > 0 ? "+" : "") + juce::String (rounded) + " st";
}
}

juce::String ids::step (int index, StepField field)
{
    constexpr std::array<const char*, 4> suffix { "fx", "x", "y", "chance" };
    return "step" + juce::String (index + 1).paddedLeft ('0', 2) + "_" + suffix[(size_t) field];
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    const auto addFloat = [&] (const String& id, const String& name, NormalisableRange<float> range,
                               float initial, String (*text) (float, int), float textScale)
    {
        layout.add (std::make_unique<AudioParameterFloat> (
            ParameterID { id, 1 }, name, range, initial,
            AudioParameterFloatAttributes()
                .withStringFromValueFunction (text)
                .withValueFromStringFunction ([textScale] (const String& s) { return s.getFloatValue() * textScale; })));
    };
    const auto addPercent = [&] (const String& id, const String& name, float initial, float max = 1.0f)
    {
        addFloat (id, name, { 0.0f, max }, initial, percent, 0.01f);
    };

    addPercent (ids::mix, "Mix", 1.0f);
    addPercent (ids::chaos, "Chaos", 0.0f);
    addPercent (ids::evolve, "Evolve", 0.25f);
    addPercent (ids::feedback, "Feedback", 0.0f, 0.95f);
    addPercent (ids::drive, "Drive", 0.0f);
    addPercent (ids::swing, "Swing", 0.0f);
    addFloat (ids::smooth, "Smooth", { 0.0f, 20.0f, 0.0f, 0.5f }, 2.0f,
              [] (float ms, int) { return String (ms, 1) + " ms"; }, 1.0f);
    addFloat (ids::output, "Output", { -24.0f, 12.0f }, 0.0f, decibels, 1.0f);
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ids::rate, 1 }, "Rate", rateNames, defaultRate));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { ids::length, 1 }, "Length", 1, maxSteps, maxSteps));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { ids::seed, 1 }, "Seed", 0, maxSeed, 1));
    addPercent (ids::midiY, "MIDI Y", 0.5f);

    StringArray fxNames;
    for (const auto& fx : fxInfo)
        fxNames.add (fx.name);

    for (int i = 0; i < maxSteps; ++i)
    {
        using Field = ids::StepField;
        const auto prefix = "Step " + String (i + 1) + " ";
        layout.add (std::make_unique<AudioParameterChoice> (
            ParameterID { ids::step (i, Field::fx), 1 }, prefix + "FX", fxNames, 0));
        addPercent (ids::step (i, Field::x), prefix + "X", 0.5f);
        addPercent (ids::step (i, Field::y), prefix + "Y", 0.5f);
        addPercent (ids::step (i, Field::chance), prefix + "Chance", 1.0f);
    }
    return layout;
}

ParameterReader::ParameterReader (juce::AudioProcessorValueTreeState& state)
{
    const auto find = [&] (const juce::String& id)
    {
        auto* value = state.getRawParameterValue (id);
        jassert (value != nullptr);
        return value;
    };

    mix = find (ids::mix);
    output = find (ids::output);
    rate = find (ids::rate);
    length = find (ids::length);
    swing = find (ids::swing);
    chaos = find (ids::chaos);
    evolve = find (ids::evolve);
    seed = find (ids::seed);
    feedback = find (ids::feedback);
    drive = find (ids::drive);
    smooth = find (ids::smooth);
    midiY = find (ids::midiY);

    using Field = ids::StepField;
    for (int i = 0; i < maxSteps; ++i)
        steps[(size_t) i] = { find (ids::step (i, Field::fx)), find (ids::step (i, Field::x)),
                              find (ids::step (i, Field::y)), find (ids::step (i, Field::chance)) };
}

EngineParams ParameterReader::read() const
{
    const auto get = [] (Value v) { return v->load (std::memory_order_relaxed); };

    EngineParams p;
    for (size_t i = 0; i < steps.size(); ++i)
        p.steps[i] = { (Fx) juce::jlimit (0, numFx - 1, (int) get (steps[i].fx)),
                       get (steps[i].x), get (steps[i].y), get (steps[i].chance) };

    p.length = juce::jlimit (1, maxSteps, (int) get (length));
    p.stepBeats = rateBeats[(size_t) juce::jlimit (0, (int) rateBeats.size() - 1, (int) get (rate))];
    p.swing = get (swing);
    p.chaos = get (chaos);
    p.evolve = get (evolve);
    p.smoothMs = get (smooth);
    p.feedback = get (feedback);
    p.drive = get (drive);
    p.mix = get (mix);
    p.outputGain = juce::Decibels::decibelsToGain (get (output));
    p.midiY = get (midiY);
    p.seed = (uint32_t) get (seed);
    return p;
}

juce::String describeX (Fx fx, float x)
{
    switch (fx)
    {
        case Fx::Stutter:  return count (mapping::stutterSlices (x), "slice");
        case Fx::Reverse:  return juce::String (mapping::reverseSpeed (x), 2) + "x speed";
        case Fx::Tape:     return percent (mapping::tapeTime (x)) + " of step";
        case Fx::Shuffle:  return "up to " + count (mapping::shuffleReach (x), "step") + " back";
        case Fx::Grains:   return milliseconds (mapping::grainSeconds (x)) + " grains";
        case Fx::Freeze:   return signedSemitones (12.0 * std::log2 (mapping::freezeRatio (x)));
        case Fx::Crush:    return "1/" + juce::String (mapping::crushHold (x), 1) + " rate";
        case Fx::BufferFm: return juce::String (juce::roundToInt (mapping::fmHz (x))) + " Hz";
        case Fx::Resonate: return juce::MidiMessage::getMidiNoteName (mapping::resonateNote (x), true, true, 3);
        case Fx::Databend: return percent (mapping::databendOdds (x)) + " of blocks";
        case Fx::Gate:     return percent (x) + " open";
        case Fx::None:
        case Fx::Hold:     break;
    }
    return {};
}

juce::String describeY (Fx fx, float y)
{
    switch (fx)
    {
        case Fx::Stutter:  return signedSemitones (mapping::stutterRamp (y));
        case Fx::Reverse:  return count (mapping::reverseChunks (y), "chunk");
        case Fx::Tape:     return (mapping::tapeStops (y) ? "stop, curve " : "spin up, curve ")
                                  + juce::String (mapping::tapeCurve (y), 1);
        case Fx::Shuffle:  return count (mapping::shuffleSlices (y), "slice");
        case Fx::Grains:   return percent (y);
        case Fx::Freeze:   return "keeps " + juce::String (mapping::freezeKeep (y) * 100.0f, 1) + " %";
        case Fx::Crush:    return juce::String (mapping::crushBits (y), 1) + " bits";
        case Fx::BufferFm: return "+/-" + juce::String (mapping::fmDeviation (y), 2) + "x speed";
        case Fx::Resonate: return percent (y);
        case Fx::Databend: return milliseconds (mapping::databendSeconds (y)) + " blocks";
        case Fx::Gate:     return count (mapping::gatePulses (y), "pulse");
        case Fx::None:
        case Fx::Hold:     break;
    }
    return {};
}

} // namespace skitter
