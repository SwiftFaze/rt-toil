#pragma once

#include "dsp/Engine.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace toil
{

namespace id
{
inline constexpr auto mix = "mix", output = "output", ott = "ott", ottOn = "ott_on", keepHits = "keep_hits";
inline constexpr auto random = "random", range = "range", morph = "morph", morphTime = "morph_time", sync = "sync";
}

juce::String blockParam (int block); // the on/off switch of a block
inline juce::String knobParam (int knob) { return knobInfo[(size_t) knob].id; }

inline const juce::StringArray morphNames { "Cut", "Fade", "Slide", "Shred", "Melt" };
inline const juce::StringArray moverNames { "None", "LFO 1", "LFO 2", "LFO 3", "LFO 4", "Envelope" };
inline const juce::StringArray shapeNames { "Sine", "Triangle", "Saw up", "Saw down", "Square", "Sample & hold", "Smooth random" };

// What a knob position means in real units, such as "120 ms" or "+7 st".
juce::String knobText (Knob, float value);
juce::String lfoRateText (const Lfo&);
juce::String attackText (float);
juce::String releaseText (float);
juce::String thresholdText (float);

// Moves saved values from knob ids that have been replaced. Patches and projects both
// go through this.
void upgradeKnobIds (juce::XmlElement& parent, const juce::String& childTag, const juce::String& idAttribute);

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

// "RT 0427"
juce::String catalogueNumber (int number);

// A patch as XML, for projects and favourites.
std::unique_ptr<juce::XmlElement> toXml (const Patch&);
Patch patchFromXml (const juce::XmlElement&);

} // namespace toil
