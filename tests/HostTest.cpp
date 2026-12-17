// Test with the finished plugin binary (VST3 or AU), loaded as in a DAW.
// Deliberately without a MIDI port: the plugin must not send anything without a
// selection. Port, state and pass-through are covered by tests/StateTest.cpp with
// the same plugin code.
//   FotonJX3PHostTest <path/to/plugin.vst3|.component>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_devices/juce_audio_devices.h>

namespace
{
int failures = 0;
void check (bool ok, const juce::String& what)
{
    std::cout << (ok ? "  ok    " : "  FAIL  ") << what << std::endl;
    failures += ok ? 0 : 1;
}
} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 2) { std::cerr << "Path to the plugin is missing" << std::endl; return 2; }
    const juce::String path (argv[1]);

    juce::AudioPluginFormatManager fm;
    juce::addDefaultFormatsToManager (fm);

    juce::OwnedArray<juce::PluginDescription> found;
    for (auto* f : fm.getFormats())
        if (f->fileMightContainThisPluginType (path))
        {
            juce::KnownPluginList list;
            list.scanAndAddFile (path, true, found, *f);
            if (! found.isEmpty()) break;
        }
    if (found.isEmpty()) { std::cerr << "Plugin not found: " << path << std::endl; return 2; }
    std::cout << "Plugin: " << found[0]->name << " (" << found[0]->pluginFormatName << ")" << std::endl;

    juce::String err;
    auto plugin = fm.createPluginInstance (*found[0], 48000.0, 512, err);
    if (plugin == nullptr) { std::cerr << err << std::endl; return 2; }

    plugin->prepareToPlay (48000.0, 512);
    juce::AudioBuffer<float> audio (2, 512);

    // Without a selected port the plugin must not send or output anything
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 10);
    midi.addEvent (juce::MidiMessage::programChange (1, 7), 20);
    plugin->processBlock (audio, midi);
    check (midi.isEmpty(), "default (direct port, none selected): host MIDI output empty");
    check (audio.getMagnitude (0, 512) == 0.0f, "audio output silent");

    int named = 0;
    juce::AudioProcessorParameter* cutoff = nullptr;
    for (auto* p : plugin->getParameters())
    {
        named += p->getName (64).startsWith ("DCO") || p->getName (64).startsWith ("VCF") || p->getName (64).startsWith ("VCA")
               || p->getName (64).startsWith ("LFO") || p->getName (64).startsWith ("Envelope") || p->getName (64).startsWith ("Chorus");
        if (p->getName (64) == "VCF Cutoff Freq") cutoff = p;
    }
    check (named == 32, "32 sound parameters visible (" + juce::String (named) + ")");
    if (cutoff != nullptr)
    {
        cutoff->setValueNotifyingHost (1.0f);
        check (cutoff->getText (cutoff->getValue(), 16) == "10.0", "Cutoff display fully open = 10.0 (" + cutoff->getText (cutoff->getValue(), 16) + ")");
    }

    juce::MemoryBlock st;
    plugin->getStateInformation (st);
    cutoff->setValueNotifyingHost (0.0f);
    plugin->setStateInformation (st.getData(), (int) st.getSize());
    check (cutoff->getValue() > 0.99f, "save/load state through the plugin format");

    plugin->releaseResources();
    plugin.reset();
    std::cout << (failures == 0 ? "HOST TEST PASSED" : "HOST TEST FAILED") << std::endl;
    return failures == 0 ? 0 : 1;
}
