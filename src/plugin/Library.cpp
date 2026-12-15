#include "Library.h"

namespace toil
{

namespace
{
const juce::File preferredTakes { "R:\\MUSIC\\SAMPLES\\RT-TOIL" };
constexpr auto favouritesFile = "Favourites.xml", settingsFile = "Settings.xml";
}

Library::Library (juce::File folderToUse)
    : folder (folderToUse != juce::File {} ? folderToUse
                                           : juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                                                 .getChildFile ("RAWT").getChildFile ("RT-TOIL"))
{
}

std::unique_ptr<juce::XmlElement> Library::load (const juce::String& name) const
{
    if (auto xml = juce::parseXML (folder.getChildFile (name)))
        return xml;
    return std::make_unique<juce::XmlElement> ("RtToil");
}

void Library::save (const juce::String& name, const juce::XmlElement& xml) const
{
    folder.createDirectory();
    xml.writeTo (folder.getChildFile (name));
    cachedAt = {}; // file times are too coarse to spot our own quick edits
}

const std::vector<Patch>& Library::favourites() const
{
    const auto changed = folder.getChildFile (favouritesFile).getLastModificationTime();
    if (changed != cachedAt)
    {
        cachedAt = changed;
        cached.clear();
        const auto file = load (favouritesFile);
        for (const auto* xml : file->getChildWithTagNameIterator ("Patch"))
            cached.push_back (patchFromXml (*xml));
    }
    return cached;
}

bool Library::isFavourite (const Patch& patch) const
{
    const auto& all = favourites();
    return std::any_of (all.begin(), all.end(), [&] (const Patch& p) { return sameSound (p, patch); });
}

void Library::toggleFavourite (const Patch& patch)
{
    const auto file = load (favouritesFile);
    for (auto* xml : file->getChildWithTagNameIterator ("Patch"))
        if (sameSound (patchFromXml (*xml), patch))
        {
            file->removeChildElement (xml, true);
            save (favouritesFile, *file);
            return;
        }
    file->addChildElement (toXml (patch).release());
    save (favouritesFile, *file);
}

void Library::setSetting (const juce::String& key, const juce::String& value) const
{
    const auto file = load (settingsFile);
    file->setAttribute (key, value);
    save (settingsFile, *file);
}

juce::File Library::takesFolder() const
{
    const auto chosen = load (settingsFile)->getStringAttribute ("takes");
    for (const auto& candidate : { chosen.isNotEmpty() ? juce::File (chosen) : preferredTakes, preferredTakes })
        if (candidate.isDirectory() || candidate.createDirectory().wasOk())
            return candidate;

    // The usual drive isn't plugged in.
    const auto fallback = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("RT-TOIL");
    fallback.createDirectory();
    return fallback;
}

void Library::setTakesFolder (const juce::File& newFolder) { setSetting ("takes", newFolder.getFullPathName()); }
bool Library::lightTheme() const { return load (settingsFile)->getBoolAttribute ("light"); }
void Library::setLightTheme (bool light) { setSetting ("light", light ? "1" : "0"); }

} // namespace toil
