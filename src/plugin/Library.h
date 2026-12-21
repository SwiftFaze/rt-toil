#pragma once

#include "Parameters.h"
#include "dsp/Roll.h"

#include <vector>

namespace toil
{

// What outlives a project: favourites, the takes folder and the theme. Every copy of the
// plugin shares it, so it's read from disk each time.
class Library
{
public:
    // With no folder given, uses the user's application data.
    explicit Library (juce::File folder = {});

    const std::vector<Patch>& favourites() const;
    bool isFavourite (const Patch&) const;
    void toggleFavourite (const Patch&);

    juce::File takesFolder() const; // created if it isn't there yet
    void setTakesFolder (const juce::File&);

    bool lightTheme() const;
    void setLightTheme (bool);

    // The settings page: how Random builds a sound, and whether it picks the morph.
    RollSettings rollSettings() const;
    void setRollSettings (const RollSettings&);
    bool rollsMorph() const;
    void setRollsMorph (bool);
    bool rollsMorphTime() const;
    void setRollsMorphTime (bool);

private:
    std::unique_ptr<juce::XmlElement> load (const juce::String& name) const;
    void save (const juce::String& name, const juce::XmlElement&) const;
    void setSetting (const juce::String& key, const juce::String& value) const;

    juce::File folder;
    mutable std::vector<Patch> cached; // as of the file's last change
    mutable juce::Time cachedAt;
};

} // namespace toil
