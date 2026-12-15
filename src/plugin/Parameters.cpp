#include "Parameters.h"

namespace toil
{

namespace
{
juce::String percent (float v) { return juce::String (juce::roundToInt (v * 100.0f)) + " %"; }
juce::String semitones (float v) { return (v > 0.0f ? "+" : "") + juce::String (juce::roundToInt (v)) + " st"; }

juce::String duration (float seconds)
{
    if (seconds < 0.01f)
        return juce::String (seconds * 1000.0f, 1) + " ms";
    return seconds < 1.0f ? juce::String (juce::roundToInt (seconds * 1000.0f)) + " ms"
                          : juce::String (seconds, 2) + " s";
}

juce::String material (float v)
{
    return v < 0.2f ? "String" : v < 0.65f ? "Drum" : "Plate";
}
}

juce::String blockParam (int block) { return juce::String (blockInfo[(size_t) block].id) + "_on"; }

juce::String catalogueNumber (int number) { return "RT " + juce::String (number).paddedLeft ('0', 4); }

juce::String knobText (Knob knob, float v)
{
    using namespace mapping;
    switch (knob)
    {
        case Knob::CutLength:    return duration (cutSeconds (v));
        case Knob::CutJump:      return v < 0.005f ? juce::String ("Off") : duration (cutJumpSeconds (v));
        case Knob::CutPitch:     return juce::String::fromUTF8 ("\xc2\xb1") + juce::String (juce::roundToInt (cutPitchRange (v))) + " st";
        case Knob::BendBlock:    return duration (bendBlockSeconds (v));
        case Knob::BendType:
            return juce::StringArray { "Bits", "Codec", "Skips", "Tearing" }[(int) bendType (v)];
        case Knob::BendCrush:    return v < 0.02f ? juce::String ("Off") : juce::String (crushBits (v), 1) + " bit";
        case Knob::GrainSize:    return duration (grainSeconds (v));
        case Knob::GrainDensity: return "x " + juce::String (grainOverlap (v), 1);
        case Knob::GrainSpray:   return duration (grainSpraySeconds (v));
        case Knob::GrainPitch:   return semitones (grainSemitones (v));
        case Knob::GrainStretch: return "x " + juce::String (1.0f / grainHeadSpeed (v), 1);
        case Knob::SpecShift:    return semitones (spectralSemitones (v));
        case Knob::MetalNote:    return juce::MidiMessage::getMidiNoteName ((int) metalNote (v), true, true, 3);
        case Knob::MetalRing:    return duration (metalRingSeconds (v));
        case Knob::MetalMaterial: return material (v);
        case Knob::CutStutter: case Knob::CutSilence: case Knob::BendDamage: case Knob::SpecFreeze:
        case Knob::SpecSmear: case Knob::MetalFm: case Knob::MetalWet:
            break;
    }
    return percent (v);
}

juce::String lfoRateText (const Lfo& lfo)
{
    if (lfo.sync)
        return mapping::divisionNames[(size_t) mapping::lfoDivision (lfo.rate)];
    const auto hz = mapping::lfoHz (lfo.rate);
    return juce::String (hz, hz < 1.0f ? 2 : 1) + " Hz";
}

juce::String attackText (float v)
{
    const auto seconds = mapping::envelopeAttackSeconds (v);
    return seconds <= 0.0f ? juce::String ("Instant") : duration (seconds);
}

juce::String releaseText (float v) { return duration (mapping::envelopeReleaseSeconds (v)); }

juce::String thresholdText (float v)
{
    return v < 0.005f ? juce::String ("Open") : juce::String (mapping::gateDecibels (v), 1) + " dB";
}

void upgradeKnobIds (juce::XmlElement& parent, const juce::String& childTag, const juce::String& idAttribute)
{
    // Speed and Block used to make things shorter to the right.
    struct Renamed { const char* from; const char* to; };
    constexpr Renamed flipped[] { { "cut_speed", "cut_length" }, { "bend_block", "bend_block_len" } };
    for (auto* child : parent.getChildWithTagNameIterator (childTag))
        for (const auto& r : flipped)
            if (child->getStringAttribute (idAttribute) == r.from)
            {
                child->setAttribute (idAttribute, r.to);
                child->setAttribute ("value", 1.0 - child->getDoubleAttribute ("value", 0.5));
            }
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    using Float = juce::AudioParameterFloat;
    using Bool = juce::AudioParameterBool;
    using Attributes = juce::AudioParameterFloatAttributes;
    const juce::NormalisableRange<float> unit { 0.0f, 1.0f };
    const auto asPercent = Attributes().withStringFromValueFunction ([] (float v, int) { return percent (v); })
                                       .withValueFromStringFunction ([] (const juce::String& t) { return t.getFloatValue() / 100.0f; });
    const auto key = [] (const juce::String& name) { return juce::ParameterID { name, 1 }; };

    // Mix first, since it's the one to automate. The whole list stays under 64, the most
    // Live shows without being asked.
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<Float> (key (id::mix), "Mix", unit, 1.0f, asPercent),
                std::make_unique<Bool> (key (id::random), "Random", false),
                std::make_unique<Float> (key (id::range), "Range", unit, 1.0f, asPercent),
                std::make_unique<juce::AudioParameterChoice> (key (id::morph), "Morph", morphNames, 0));

    juce::NormalisableRange<float> seconds { 0.0f, 10.0f };
    seconds.setSkewForCentre (1.5f);
    layout.add (std::make_unique<Float> (key (id::morphTime), "Morph time", seconds, 1.0f,
                    Attributes().withStringFromValueFunction ([] (float v, int) { return duration (v); })),
                std::make_unique<Float> (key (id::keepHits), "Keep hits", unit, 0.0f, asPercent),
                std::make_unique<Float> (key (id::ott), "OTT", unit, 0.4f, asPercent),
                std::make_unique<Bool> (key (id::ottOn), "OTT On", true),
                std::make_unique<Float> (key (id::output), "Output", juce::NormalisableRange<float> { -24.0f, 12.0f }, 0.0f,
                    Attributes().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " dB"; })),
                std::make_unique<Bool> (key (id::sync), "Cuts Sync", false));

    for (int b = 0; b < numBlocks; ++b)
    {
        const auto& block = blockInfo[(size_t) b];
        layout.add (std::make_unique<Bool> (key (blockParam (b)), juce::String (block.name) + " On", Patch().on[(size_t) b]));
        for (int k = block.firstKnob; k < block.firstKnob + block.knobCount; ++k)
        {
            const auto& info = knobInfo[(size_t) k];
            layout.add (std::make_unique<Float> (key (info.id), juce::String (block.name) + " " + info.name, unit, info.initial,
                Attributes().withStringFromValueFunction ([k] (float v, int) { return knobText ((Knob) k, v); })
                            .withValueFromStringFunction ([] (const juce::String& t) { return t.getFloatValue() / 100.0f; })));
        }
    }
    return layout;
}

std::unique_ptr<juce::XmlElement> toXml (const Patch& patch)
{
    auto xml = std::make_unique<juce::XmlElement> ("Patch");
    xml->setAttribute ("number", patch.number);
    xml->setAttribute ("order", indexFromOrder (patch.order));
    xml->setAttribute ("sync", patch.sync);
    for (int b = 0; b < numBlocks; ++b)
        xml->setAttribute (blockParam (b), patch.on[(size_t) b]);
    for (size_t k = 0; k < (size_t) numKnobs; ++k)
    {
        auto* knob = xml->createNewChildElement ("Knob");
        knob->setAttribute ("id", knobInfo[k].id);
        knob->setAttribute ("value", patch.value[k]);
        if (patch.mover[k] != Mover::None)
        {
            knob->setAttribute ("mover", moverNames[(int) patch.mover[k]]);
            knob->setAttribute ("amount", patch.amount[k]);
        }
    }
    for (size_t i = 0; i < patch.lfo.size(); ++i)
    {
        const auto& lfo = patch.lfo[i];
        auto* e = xml->createNewChildElement ("Lfo");
        e->setAttribute ("index", (int) i);
        e->setAttribute ("shape", shapeNames[(int) lfo.shape]);
        e->setAttribute ("rate", lfo.rate);
        e->setAttribute ("sync", lfo.sync);
        e->setAttribute ("smooth", lfo.smooth);
        e->setAttribute ("phase", lfo.phase);
        e->setAttribute ("on", lfo.on);
    }
    auto* envelope = xml->createNewChildElement ("Envelope");
    envelope->setAttribute ("attack", patch.envelope.attack);
    envelope->setAttribute ("release", patch.envelope.release);
    envelope->setAttribute ("threshold", patch.envelope.threshold);
    envelope->setAttribute ("on", patch.envelope.on);
    return xml;
}

Patch patchFromXml (const juce::XmlElement& original)
{
    juce::XmlElement xml (original);
    upgradeKnobIds (xml, "Knob", "id");
    const auto moverFrom = [] (const juce::String& name)
    {
        if (name == "Wander") return Mover::Lfo1; // before the LFOs could be set
        if (name == "Jump") return Mover::Lfo2;
        if (name == "Level") return Mover::Envelope; // before it had a gate
        return (Mover) juce::jmax (0, moverNames.indexOf (name));
    };
    const auto unit = [] (const juce::XmlElement& e, const char* name, float fallback)
    {
        return juce::jlimit (0.0f, 1.0f, (float) e.getDoubleAttribute (name, fallback));
    };

    Patch patch;
    patch.number = juce::jlimit (0, 9999, xml.getIntAttribute ("number"));
    patch.order = orderFromIndex (juce::jlimit (0, numOrders - 1, xml.getIntAttribute ("order")));
    patch.sync = xml.getBoolAttribute ("sync");
    for (int b = 0; b < numBlocks; ++b)
        patch.on[(size_t) b] = xml.getBoolAttribute (blockParam (b), patch.on[(size_t) b]);
    for (const auto* knob : xml.getChildWithTagNameIterator ("Knob"))
        for (size_t k = 0; k < (size_t) numKnobs; ++k)
            if (knob->getStringAttribute ("id") == knobInfo[k].id)
            {
                patch.value[k] = juce::jlimit (0.0f, 1.0f, (float) knob->getDoubleAttribute ("value", patch.value[k]));
                patch.mover[k] = moverFrom (knob->getStringAttribute ("mover"));
                patch.amount[k] = juce::jlimit (0.0f, 1.0f, (float) knob->getDoubleAttribute ("amount"));
            }
    for (const auto* e : xml.getChildWithTagNameIterator ("Lfo"))
    {
        const auto i = e->getIntAttribute ("index", -1);
        if (i < 0 || i >= numLfos)
            continue;
        auto& lfo = patch.lfo[(size_t) i];
        const auto shape = e->getStringAttribute ("shape");
        lfo.shape = shape == "Steps" ? LfoShape::SampleHold : shape == "Drift" ? LfoShape::SmoothRandom // the old names
                  : (LfoShape) juce::jmax (0, shapeNames.indexOf (shape));
        lfo.rate = unit (*e, "rate", lfo.rate);
        lfo.sync = e->getBoolAttribute ("sync", lfo.sync);
        lfo.smooth = unit (*e, "smooth", lfo.smooth);
        lfo.phase = unit (*e, "phase", lfo.phase);
        lfo.on = e->getBoolAttribute ("on", true);
    }
    const auto* envelope = xml.getChildByName ("Envelope");
    if (envelope == nullptr)
        envelope = xml.getChildByName ("Level");
    if (envelope != nullptr)
    {
        auto& to = patch.envelope;
        to.attack = unit (*envelope, "attack", to.attack);
        to.release = unit (*envelope, "release", to.release);
        to.threshold = unit (*envelope, "threshold", 0.0f);
        to.on = envelope->getBoolAttribute ("on", true);
    }
    return patch;
}

} // namespace toil
