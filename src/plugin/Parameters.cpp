#include "Parameters.h"

namespace toil
{

namespace
{
juce::String percent (float v) { return juce::String (juce::roundToInt (v * 100.0f)) + " %"; }
juce::String hertz (float hz)
{
    const auto a = std::abs (hz);
    return a >= 1000.0f ? juce::String (hz / 1000.0f, 1) + " kHz" : juce::String (hz, a < 10.0f ? 1 : 0) + " Hz";
}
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

juce::String sourceName (const Patch& patch, int index)
{
    const auto kind = patch.source (index).kind;
    int nth = 0, all = 0;
    for (int i = 0; i < patch.sourceCount; ++i)
        if (patch.source (i).kind == kind)
        {
            ++all;
            nth += i <= index ? 1 : 0;
        }
    if (kind == SourceKind::Lfo)
        return "LFO " + juce::String (nth);
    return all > 1 ? "Env " + juce::String (nth) : juce::String ("Env");
}

juce::String moverName (const Patch& patch, Mover mover)
{
    const auto source = sourceOf (mover);
    return source < 0 || source >= patch.sourceCount ? juce::String ("None") : sourceName (patch, source);
}

juce::String moduleName (const Patch& patch, int slot)
{
    const auto type = patch.module (slot).type;
    int nth = 0, all = 0;
    for (int i = 0; i < patch.count; ++i)
        if (patch.module (i).type == type)
        {
            ++all;
            nth += i <= slot ? 1 : 0;
        }
    const juce::String name (infoOf (type).name);
    return all > 1 ? name + " " + juce::String (nth) : name;
}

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
        case Knob::VcaVolume:
        {
            const auto gain = vcaGain (v);
            return gain < 1.0e-4f ? juce::String ("-inf dB") : juce::String (juce::Decibels::gainToDecibels (gain), 1) + " dB";
        }
        case Knob::DistMode:     return distModeNames[(size_t) distMode (v)];
        case Knob::DistDrive:    return "+" + juce::String (distDriveDb (v), 1) + " dB";
        case Knob::DistFeedback: case Knob::DistBias: case Knob::DistTone: case Knob::DelayTone:
        {
            const auto b = juce::roundToInt (bipolar (v) * 100.0f);
            return (b > 0 ? "+" : "") + juce::String (b) + " %";
        }
        case Knob::DelayTime:    return duration (delaySeconds (v)) + " / " + divisionNames[(size_t) delayDivision (v)];
        case Knob::DelayTaps:    return juce::String (delayTaps (v)) + (delayTaps (v) == 1 ? " tap" : " taps");
        case Knob::SlowSpeed:    return "x " + juce::String (slowSpeed (v), 2);
        case Knob::SlowLength:   return slowLengthNames[(size_t) slowLength (v)];
        case Knob::FbTime:       return duration (feedbackSeconds (v)) + " / " + divisionNames[(size_t) delayDivision (v)];
        case Knob::FbDrive:      return "+" + juce::String (feedbackDriveDb (v), 1) + " dB";
        case Knob::FbAmount:     return percent (feedbackGain (v));
        case Knob::RollRepeats:  return juce::String (rollRepeats (v)) + " hits";
        case Knob::RollCurve:
        {
            const auto b = bipolar (v);
            return b > 0.0f ? juce::String ("Faster") : b < 0.0f ? juce::String ("Slower") : juce::String ("Even");
        }
        case Knob::RollPitch:    return semitones (rollSemitones (v)) + " each";
        case Knob::SieveKeep:    return juce::String (sievePartials (v)) + " partials";
        case Knob::SieveHold:    return v < 0.02f ? juce::String ("Off") : duration (sieveHoldSeconds (v));
        case Knob::DiveDepth:    return semitones (std::round (diveSemitones (v)));
        case Knob::DiveTime:     return duration (diveSeconds (v));
        case Knob::DiveCurve:    return "^ " + juce::String (diveCurve (v), 2);
        case Knob::SplitRate:    return splitNames[(size_t) splitRate (v)];
        case Knob::SplitHaas:    return duration (splitHaasSeconds (v));
        case Knob::CodeSteps:    return juce::String (codeSteps (v)) + " steps";
        case Knob::CodeHits:     return juce::String (codeHits (v, 16)) + " in 16";
        case Knob::CodeSize:     return codeNames[(size_t) codeSize (v)];
        case Knob::RewindLength: return juce::String (rewindBeats (v), 2) + " beats";
        case Knob::RewindSpin:   return "x " + juce::String (rewindSpin (v), 1);
        case Knob::SpiralShift:  return (spiralHz (v) > 0.0f ? "+" : "") + hertz (spiralHz (v));
        case Knob::SpiralDelay:  return duration (spiralSeconds (v));
        case Knob::BoostGain:    return "+" + juce::String (boostDb (v), 1) + " dB";
        case Knob::SwitchRate:   return switchNames[(size_t) switchRate (v)];
        case Knob::SwitchFade:   return duration (switchFadeSeconds (v));
        case Knob::MixBalance:
        {
            const auto second = juce::roundToInt (v * 100.0f);
            return juce::String (100 - second) + " / " + juce::String (second);
        }
        case Knob::FbTone: case Knob::SpiralSpread:
        case Knob::RollChance: case Knob::RollFade: case Knob::RollWet: case Knob::SieveFlicker: case Knob::SieveNoise:
        case Knob::SieveWet: case Knob::DiveSense: case Knob::DiveWet: case Knob::SplitChaos: case Knob::SplitHollow:
        case Knob::SplitWet: case Knob::CodeRotate: case Knob::CodeGate: case Knob::CodeFilter: case Knob::RewindChance:
        case Knob::RewindBrake: case Knob::RewindWet: case Knob::SpiralFeedback: case Knob::SpiralWet:
        case Knob::OttAmount: case Knob::SwitchChance:
        case Knob::CutStutter: case Knob::CutSilence: case Knob::BendDamage: case Knob::SpecFreeze:
        case Knob::SpecSmear: case Knob::MetalFm: case Knob::MetalWet: case Knob::DistCharacter: case Knob::DistPunch:
        case Knob::DistWet: case Knob::DelayFeedback: case Knob::DelaySpread: case Knob::DelayDiffusion:
        case Knob::DelayWobble: case Knob::DelayWet: case Knob::SlowRamp: case Knob::SlowWet:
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

    // Mix first, since it's the one to automate.
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<Float> (key (id::mix), "Mix", unit, 1.0f, asPercent),
                std::make_unique<Bool> (key (id::random), "Random", false),
                std::make_unique<juce::AudioParameterChoice> (key (id::morph), "Morph", morphNames, 0));

    juce::NormalisableRange<float> seconds { 0.0f, 10.0f };
    seconds.setSkewForCentre (1.5f);
    layout.add (std::make_unique<Float> (key (id::morphTime), "Morph time", seconds, 1.0f,
                    Attributes().withStringFromValueFunction ([] (float v, int) { return duration (v); })),
                std::make_unique<Float> (key (id::keepHits), "Transients", unit, 0.0f, asPercent),
                std::make_unique<Float> (key (id::output), "Output", juce::NormalisableRange<float> { -24.0f, 12.0f }, 0.0f,
                    Attributes().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " dB"; })));

    // The modules' knobs aren't host parameters: there can be any number of modules, in
    // any order. They are saved with the project.
    return layout;
}

namespace
{
const juce::StringArray sourceKinds { "lfo", "envelope" };

// The five blocks as they were before the chain: always all there, in one of 120 orders.
std::array<Block, 5> legacyOrder (int index)
{
    std::array<Block, 5> order { Block::Cuts, Block::Databend, Block::Grains, Block::Spectral, Block::Metal };
    int radix = 24;
    for (int i = 0; i < 4; ++i)
    {
        const int pick = index / radix;
        index %= radix;
        std::rotate (order.begin() + i, order.begin() + i + pick, order.begin() + i + pick + 1);
        radix /= 4 - i;
    }
    return order;
}

float unitAttribute (const juce::XmlElement& e, const char* name, float fallback)
{
    return juce::jlimit (0.0f, 1.0f, (float) e.getDoubleAttribute (name, fallback));
}

void readLfo (const juce::XmlElement& e, Lfo& lfo)
{
    const auto shape = e.getStringAttribute ("shape");
    lfo.shape = shape == "Steps" ? LfoShape::SampleHold : shape == "Drift" ? LfoShape::SmoothRandom // the old names
              : (LfoShape) juce::jmax (0, shapeNames.indexOf (shape));
    lfo.rate = unitAttribute (e, "rate", lfo.rate);
    lfo.sync = e.getBoolAttribute ("sync", lfo.sync);
    lfo.smooth = unitAttribute (e, "smooth", lfo.smooth);
    lfo.phase = unitAttribute (e, "phase", lfo.phase);
    lfo.on = e.getBoolAttribute ("on", true);
}

void readEnvelope (const juce::XmlElement& e, Envelope& to)
{
    to.attack = unitAttribute (e, "attack", to.attack);
    to.release = unitAttribute (e, "release", to.release);
    to.threshold = unitAttribute (e, "threshold", 0.0f);
    to.on = e.getBoolAttribute ("on", true);
    to.input = (Route) juce::jlimit (0, 255, e.getIntAttribute ("input", dryInput)); // checked once the blocks are known
}

Mover moverAttribute (const juce::XmlElement& e, int sourceCount)
{
    const auto m = e.getIntAttribute ("mover", 0);
    return m >= 1 && m <= sourceCount ? (Mover) m : Mover::None;
}

// Patches from before the chain: five blocks, four LFOs and an envelope, movers by name.
Patch legacyPatch (const juce::XmlElement& xml)
{
    const auto moverFrom = [] (const juce::String& name)
    {
        if (name == "Wander") return moverOf (0); // before the LFOs could be set
        if (name == "Jump") return moverOf (1);
        if (name == "Level" || name == "Envelope") return moverOf (4);
        for (int i = 0; i < 4; ++i)
            if (name == "LFO " + juce::String (i + 1))
                return moverOf (i);
        return Mover::None;
    };

    Patch patch;
    patch.number = juce::jlimit (0, 9999, xml.getIntAttribute ("number"));
    patch.sources = defaultSources();
    patch.sourceCount = 5;
    const auto order = legacyOrder (juce::jlimit (0, 119, xml.getIntAttribute ("order")));
    patch.count = 5;
    for (int i = 0; i < 5; ++i)
    {
        auto& m = patch.module (i);
        m = Module (order[(size_t) i]);
        m.on = xml.getBoolAttribute (juce::String (infoOf (m.type).id) + "_on", m.type == Block::Cuts);
        if (m.type == Block::Cuts)
            m.switches[0] = xml.getBoolAttribute ("sync");
        for (const auto* knob : xml.getChildWithTagNameIterator ("Knob"))
            for (int k = m.firstKnob(); k < m.firstKnob() + m.knobCount(); ++k)
                if (knob->getStringAttribute ("id") == knobInfo[(size_t) k].id)
                {
                    m.value[(size_t) k] = unitAttribute (*knob, "value", m.value[(size_t) k]);
                    m.mover[(size_t) k] = moverFrom (knob->getStringAttribute ("mover"));
                    m.amount[(size_t) k] = unitAttribute (*knob, "amount", 0.0f);
                }
    }
    for (const auto* e : xml.getChildWithTagNameIterator ("Lfo"))
    {
        const auto i = e->getIntAttribute ("index", -1);
        if (i >= 0 && i < 4)
            readLfo (*e, patch.sources[(size_t) i].lfo);
    }
    const auto* envelope = xml.getChildByName ("Envelope");
    if (envelope == nullptr)
        envelope = xml.getChildByName ("Level");
    if (envelope != nullptr)
        readEnvelope (*envelope, patch.sources[4].envelope);
    return patch;
}
}

std::unique_ptr<juce::XmlElement> toXml (const Patch& patch)
{
    auto xml = std::make_unique<juce::XmlElement> ("Patch");
    xml->setAttribute ("number", patch.number);
    xml->setAttribute ("format", patchFormat);
    for (int i = 0; i < patch.count; ++i)
    {
        const auto& m = patch.module (i);
        auto* e = xml->createNewChildElement ("Module");
        e->setAttribute ("type", infoOf (m.type).id);
        e->setAttribute ("on", m.on);
        if (m.input != previousBlock)
            e->setAttribute ("input", (int) m.input);
        if (hasSecondInput (m.type) && m.second != dryInput)
            e->setAttribute ("second", (int) m.second);
        if (m.type == Block::Feedback && m.from != chainEnd)
            e->setAttribute ("from", (int) m.from);
        if (m.folded)
            e->setAttribute ("folded", true);
        for (int s = 0; s < switchCount (m.type); ++s)
            e->setAttribute ("switch" + juce::String (s), m.switches[(size_t) s]);
        for (int k = m.firstKnob(); k < m.firstKnob() + m.knobCount(); ++k)
        {
            auto* knob = e->createNewChildElement ("Knob");
            knob->setAttribute ("id", knobInfo[(size_t) k].id);
            knob->setAttribute ("value", m.value[(size_t) k]);
            if (m.mover[(size_t) k] != Mover::None)
            {
                knob->setAttribute ("mover", (int) m.mover[(size_t) k]);
                knob->setAttribute ("amount", m.amount[(size_t) k]);
            }
        }
    }
    for (int i = 0; i < patch.sourceCount; ++i)
    {
        const auto& source = patch.source (i);
        auto* e = xml->createNewChildElement ("Source");
        e->setAttribute ("kind", sourceKinds[(int) source.kind]);
        if (source.kind == SourceKind::Lfo)
        {
            e->setAttribute ("shape", shapeNames[(int) source.lfo.shape]);
            e->setAttribute ("rate", source.lfo.rate);
            e->setAttribute ("sync", source.lfo.sync);
            e->setAttribute ("smooth", source.lfo.smooth);
            e->setAttribute ("phase", source.lfo.phase);
            e->setAttribute ("on", source.lfo.on);
        }
        else
        {
            e->setAttribute ("attack", source.envelope.attack);
            e->setAttribute ("release", source.envelope.release);
            e->setAttribute ("threshold", source.envelope.threshold);
            e->setAttribute ("on", source.envelope.on);
            if (source.envelope.input != dryInput)
                e->setAttribute ("input", (int) source.envelope.input);
        }
        for (int p = 0; p < numSourceParams; ++p)
            if (source.mover[(size_t) p] != Mover::None)
            {
                e->setAttribute ("mover" + juce::String (p), (int) source.mover[(size_t) p]);
                e->setAttribute ("amount" + juce::String (p), source.amount[(size_t) p]);
            }
    }
    return xml;
}

Patch patchFromXml (const juce::XmlElement& original)
{
    juce::XmlElement xml (original);
    upgradeKnobIds (xml, "Knob", "id");
    if (xml.getIntAttribute ("format", 1) < 2)
        return legacyPatch (xml);

    Patch patch;
    patch.number = juce::jlimit (0, 9999, xml.getIntAttribute ("number"));

    // Sources first, so movers can be checked against them.
    patch.sourceCount = 0;
    for (const auto* e : xml.getChildWithTagNameIterator ("Source"))
    {
        if (patch.sourceCount >= maxSources)
            break;
        auto& source = patch.sources[(size_t) patch.sourceCount++];
        source = {};
        source.kind = e->getStringAttribute ("kind") == "envelope" ? SourceKind::Envelope : SourceKind::Lfo;
        if (source.kind == SourceKind::Lfo)
            readLfo (*e, source.lfo);
        else
            readEnvelope (*e, source.envelope);
    }
    // Their movers once all of them are known, as one can move another further down.
    {
        int i = 0;
        for (const auto* e : xml.getChildWithTagNameIterator ("Source"))
        {
            if (i >= patch.sourceCount)
                break;
            auto& source = patch.sources[(size_t) i];
            for (int p = 0; p < numSourceParams; ++p)
            {
                const auto mover = e->getIntAttribute ("mover" + juce::String (p));
                if (mover >= 1 && mover <= patch.sourceCount && mover != (int) moverOf (i))
                {
                    source.mover[(size_t) p] = (Mover) mover;
                    source.amount[(size_t) p] = juce::jlimit (0.0f, 1.0f, (float) e->getDoubleAttribute ("amount" + juce::String (p)));
                }
            }
            ++i;
        }
    }

    // Every module takes its saved place first, even one of a kind that's gone, so the
    // cables read right. Those are taken out afterwards, and the cables with them.
    const auto format = xml.getIntAttribute ("format", 1);
    std::array<bool, maxModules> gone {};
    patch.count = 0;
    for (const auto* e : xml.getChildWithTagNameIterator ("Module"))
    {
        if (patch.count >= maxModules)
            break;
        const auto typeId = e->getStringAttribute ("type");
        int type = -1;
        for (int t = 0; t < numBlockTypes; ++t)
            if (typeId == blockInfo[(size_t) t].id)
                type = t;
        const auto at = patch.count++;
        auto& m = patch.module (at);
        gone[(size_t) at] = type < 0;
        m = Module (type < 0 ? Block::Vca : (Block) type);
        if (type < 0)
            continue;
        m.on = e->getBoolAttribute ("on", true);
        m.folded = e->getBoolAttribute ("folded", false);
        const auto route = [at] (int r, Route fallback)
        {
            return r == dryInput || (r >= 2 && blockOf ((Route) r) < at) ? (Route) r : r == previousBlock ? previousBlock : fallback;
        };
        m.input = route (e->getIntAttribute ("input", previousBlock), previousBlock);
        m.second = route (e->getIntAttribute ("second", dryInput), dryInput);
        const auto from = e->getIntAttribute ("from", chainEnd);
        m.from = from >= 2 && from < 2 + maxModules ? (Route) from : chainEnd;
        for (int s = 0; s < switchCount (m.type); ++s)
            m.switches[(size_t) s] = e->getBoolAttribute ("switch" + juce::String (s));
        for (const auto* knob : e->getChildWithTagNameIterator ("Knob"))
            for (int k = m.firstKnob(); k < m.firstKnob() + m.knobCount(); ++k)
                if (knob->getStringAttribute ("id") == knobInfo[(size_t) k].id)
                {
                    m.value[(size_t) k] = unitAttribute (*knob, "value", m.value[(size_t) k]);
                    m.mover[(size_t) k] = moverAttribute (*knob, patch.sourceCount);
                    m.amount[(size_t) k] = m.mover[(size_t) k] == Mover::None ? 0.0f : unitAttribute (*knob, "amount", 0.0f);
                }
        // VCA used to reach unity at 0.8 and go past it. It keeps its level, up to unity.
        if (format < 3 && m.type == Block::Vca)
            m.value[(size_t) Knob::VcaVolume] = std::min (1.0f, m.value[(size_t) Knob::VcaVolume] / 0.8f);
    }
    // A return may name a block past the end.
    for (int i = 0; i < patch.count; ++i)
        if (blockOf (patch.module (i).from) >= patch.count)
            patch.module (i).from = chainEnd;
    fixEnvelopeInputs (patch); // and an envelope may follow one
    for (int i = patch.count - 1; i >= 0; --i)
        if (gone[(size_t) i])
            removeModule (patch, i);
    return patch;
}

} // namespace toil
