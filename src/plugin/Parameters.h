#pragma once

#include "dsp/Engine.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace toil
{

namespace id
{
inline constexpr auto mix = "mix", output = "output", keepHits = "keep_hits";
inline constexpr auto random = "random", morph = "morph", morphTime = "morph_time";
// Parameters older projects had. OTT is a block now, and Random always goes all the way.
inline constexpr auto oldOtt = "ott", oldOttOn = "ott_on";
}

inline const juce::StringArray morphNames { "Cut", "Fade", "Slide", "Shred", "Melt" };
inline const juce::StringArray shapeNames { "Sine", "Triangle", "Saw up", "Saw down", "Square", "Sample & hold", "Smooth random" };

// "LFO 2", or "Env" and "Env 2" when there is more than one envelope. Counted within
// each kind, so adding an envelope doesn't rename the LFOs.
juce::String sourceName (const Patch&, int index);
juce::String moverName (const Patch&, Mover); // "None" for Mover::None

// "Delay", or "Delay 2" for the second one in the chain.
juce::String moduleName (const Patch&, int slot);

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

// A patch as XML, for projects and favourites. Reads the older five-block patches too.
// Blocks of kinds that have since been taken out are left out, with every other cable
// kept on the same blocks.
std::unique_ptr<juce::XmlElement> toXml (const Patch&);
Patch patchFromXml (const juce::XmlElement&);
inline constexpr int patchFormat = 3; // 3: VCA tops out at unity, Switch and Mix, folded blocks

} // namespace toil
