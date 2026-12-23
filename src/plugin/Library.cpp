#include "Library.h"

namespace toil
{

namespace
{
// A drive letter only means something on Windows: elsewhere it would name a folder in the working directory.
#if JUCE_WINDOWS
const juce::File preferredTakes { "R:\\MUSIC\\SAMPLES\\RT-TOIL" };
#else
const juce::File preferredTakes = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("RT-TOIL");
#endif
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

// Ranges as "2-5"; the kinds Random may not use as their ids, "cuts databend".
RollSettings Library::rollSettings() const
{
    const auto file = load (settingsFile);
    RollSettings s;
    const auto range = [&] (const char* key, int& low, int& high, int lowest, int highest)
    {
        const auto text = file->getStringAttribute (key);
        if (! text.containsChar ('-'))
            return;
        low = juce::jlimit (lowest, highest, text.upToFirstOccurrenceOf ("-", false, false).getIntValue());
        high = juce::jlimit (low, highest, text.fromFirstOccurrenceOf ("-", false, false).getIntValue());
    };
    range ("blocks", s.minBlocks, s.maxBlocks, 1, maxModules);
    range ("modulators", s.minModulators, s.maxModulators, 0, maxSources);
    if (file->hasAttribute ("movement"))
        s.movement = juce::jlimit (0.5f, 2.0f, (float) file->getDoubleAttribute ("movement"));
    s.cables = file->getBoolAttribute ("cables", true);
    const auto never = juce::StringArray::fromTokens (file->getStringAttribute ("never"), " ", "");
    for (size_t t = 0; t < blockInfo.size(); ++t)
        s.allowed[t] = ! never.contains (blockInfo[t].id);
    return s;
}

void Library::setRollSettings (const RollSettings& s)
{
    const auto file = load (settingsFile);
    file->setAttribute ("blocks", juce::String (s.minBlocks) + "-" + juce::String (s.maxBlocks));
    file->setAttribute ("modulators", juce::String (s.minModulators) + "-" + juce::String (s.maxModulators));
    file->setAttribute ("movement", s.movement);
    file->setAttribute ("cables", s.cables);
    juce::StringArray never;
    for (size_t t = 0; t < blockInfo.size(); ++t)
        if (! s.allowed[t])
            never.add (blockInfo[t].id);
    file->setAttribute ("never", never.joinIntoString (" "));
    save (settingsFile, *file);
}

bool Library::rollsMorph() const { return load (settingsFile)->getBoolAttribute ("rollMorph"); }
void Library::setRollsMorph (bool on) { setSetting ("rollMorph", on ? "1" : "0"); }
bool Library::rollsMorphTime() const { return load (settingsFile)->getBoolAttribute ("rollMorphTime"); }
void Library::setRollsMorphTime (bool on) { setSetting ("rollMorphTime", on ? "1" : "0"); }

} // namespace toil
