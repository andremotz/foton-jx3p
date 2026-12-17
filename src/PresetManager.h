#pragma once
// The plugin's presets. The mod knows neither SysEx nor dump requests, so a sound
// lives in the plugin (project + preset files) and is sent to the JX-3P's edit buffer
// as 32 CCs when loaded. It only reaches the device's memory banks C/D through the
// Write button on the JX-3P itself.

#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include "generated/ParamTable.h"

#include <optional>

namespace jx3p
{
using Patch = std::array<int, numParams>;   // natural values, see MidiMapping.h

Patch initPatch();

class PresetManager
{
public:
    explicit PresetManager (juce::File folder = defaultFolder());

    static juce::File defaultFolder();
    static constexpr const char* extension = ".jx3p";

    juce::File getFolder() const { return folder; }
    juce::Array<juce::File> list() const;   // alphabetical

    // File format .jx3p (XML)
    static bool save (const juce::File&, const juce::String& name, const Patch&);
    static std::optional<Patch> load (const juce::File&, juce::String* nameOut = nullptr);

    // Exchange with other tools: Standard MIDI File with the 32 CCs, as sent by
    // the Manual button of a PG-200 with this mod (manual, chapter 4).
    static bool exportMidiFile (const juce::File&, const Patch&, int channel);
    /** Missing parameters keep the value passed in via 'inOut'. Returns the number of parameters found (0 = error). */
    static int importMidiFile (const juce::File&, Patch& inOut);

    juce::File fileForName (const juce::String& name) const;

private:
    juce::File folder;
};
} // namespace jx3p
