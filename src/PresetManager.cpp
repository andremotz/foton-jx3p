#include "PresetManager.h"
#include "MidiMapping.h"

namespace jx3p
{
Patch initPatch()
{
    Patch p {};
    for (int i = 0; i < numParams; ++i)
        p[(size_t) i] = params[(size_t) i].defaultValue;
    return p;
}

PresetManager::PresetManager (juce::File f) : folder (std::move (f)) {}

juce::File PresetManager::defaultFolder()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
#if JUCE_MAC
        .getChildFile ("Application Support")
#endif
        .getChildFile ("FotonJX3P")
        .getChildFile ("Presets");
}

juce::Array<juce::File> PresetManager::list() const
{
    auto files = folder.findChildFiles (juce::File::findFiles, false, juce::String ("*") + extension);
    std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b)
               { return a.getFileNameWithoutExtension().compareNatural (b.getFileNameWithoutExtension()) < 0; });
    return files;
}

juce::File PresetManager::fileForName (const juce::String& name) const
{
    auto safe = juce::File::createLegalFileName (name.trim());
    if (safe.isEmpty())
        safe = "Preset";
    return folder.getChildFile (safe + extension);
}

bool PresetManager::save (const juce::File& file, const juce::String& name, const Patch& patch)
{
    juce::XmlElement root ("JX3PPreset");
    root.setAttribute ("version", 1);
    root.setAttribute ("name", name);
    for (int i = 0; i < numParams; ++i)
    {
        auto* e = root.createNewChildElement ("param");
        e->setAttribute ("id", params[(size_t) i].id);
        e->setAttribute ("value", clampNatural (i, patch[(size_t) i]));
    }
    file.getParentDirectory().createDirectory();
    return root.writeTo (file);
}

std::optional<Patch> PresetManager::load (const juce::File& file, juce::String* nameOut)
{
    auto xml = juce::XmlDocument::parse (file);
    if (xml == nullptr || ! xml->hasTagName ("JX3PPreset"))
        return std::nullopt;

    Patch p = initPatch();   // unknown/missing entries: init value
    for (auto* e : xml->getChildWithTagNameIterator ("param"))
        if (const int i = paramIndexForId (e->getStringAttribute ("id")); i >= 0)
            p[(size_t) i] = clampNatural (i, e->getIntAttribute ("value", p[(size_t) i]));

    if (nameOut != nullptr)
        *nameOut = xml->getStringAttribute ("name", file.getFileNameWithoutExtension());
    return p;
}

bool PresetManager::exportMidiFile (const juce::File& file, const Patch& patch, int channel)
{
    juce::MidiMessageSequence seq;
    for (int i = 0; i < numParams; ++i)
    {
        auto m = juce::MidiMessage::controllerEvent (channel, params[(size_t) i].cc, ccValueFor (i, patch[(size_t) i]));
        m.setTimeStamp (i * 4);   // 4 ticks apart, so a player does not send everything at once
        seq.addEvent (m);
    }
    seq.addEvent (juce::MidiMessage::endOfTrack().withTimeStamp (numParams * 4));

    juce::MidiFile mf;
    mf.setTicksPerQuarterNote (96);
    mf.addTrack (seq);

    file.deleteFile();
    juce::FileOutputStream out (file);
    return out.openedOk() && mf.writeTo (out, 0);
}

int PresetManager::importMidiFile (const juce::File& file, Patch& patch)
{
    juce::FileInputStream in (file);
    juce::MidiFile mf;
    if (! in.openedOk() || ! mf.readFrom (in))
        return 0;

    std::array<bool, numParams> seen {};
    for (int t = 0; t < mf.getNumTracks(); ++t)
        for (auto* ev : *mf.getTrack (t))
            if (ev->message.isController())
                if (const int i = paramIndexForCc (ev->message.getControllerNumber()); i >= 0)
                {
                    patch[(size_t) i] = naturalFromCcValue (i, ev->message.getControllerValue());   // last value wins
                    seen[(size_t) i] = true;
                }

    return (int) std::count (seen.begin(), seen.end(), true);
}
} // namespace jx3p
