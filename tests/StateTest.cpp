// State and project restore with exactly the code that ships in the plugin
// (links the plugin's SharedCode). Everything runs against virtual CoreMIDI ports.
// The global settings.xml is backed up and restored at the end.

#include "PluginProcessor.h"
#include <CoreFoundation/CoreFoundation.h>
#include <mutex>

using namespace jx3p;

namespace
{
struct Collector final : juce::MidiInputCallback
{
    void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& m) override
    {
        const std::scoped_lock l (lock);
        log.push_back (m);
    }
    std::vector<juce::MidiMessage> snapshot() { const std::scoped_lock l (lock); return log; }
    void clear() { const std::scoped_lock l (lock); log.clear(); }
    std::mutex lock;
    std::vector<juce::MidiMessage> log;
};

bool pump (const std::function<bool()>& cond, int ms)
{
    const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
    while (juce::Time::getMillisecondCounter() < end)
    {
        if (cond()) return true;
        CFRunLoopRunInMode (kCFRunLoopDefaultMode, 0.005, true);   // let the message thread work
    }
    return cond();
}

std::map<int, int> ccs (Collector& c, int ch)
{
    std::map<int, int> m;
    for (const auto& e : c.snapshot())
        if (e.isController() && e.getChannel() == ch && paramIndexForCc (e.getControllerNumber()) >= 0)
            m[e.getControllerNumber()] = e.getControllerValue();
    return m;
}

int failures = 0;
void check (bool ok, const juce::String& what)
{
    std::cout << (ok ? "  ok    " : "  FAIL  ") << what << std::endl;
    failures += ok ? 0 : 1;
}

juce::String findPort (const juce::String& name)
{
    juce::String id;
    pump ([&]
    {
        for (const auto& d : juce::MidiOutput::getAvailableDevices())
            if (d.name == name) { id = d.identifier; return true; }
        return false;
    }, 3000);
    return id;
}

void setNatural (FotonJX3PProcessor& p, const char* id, int v)
{
    auto* prm = p.param (paramIndexForId (id));
    prm->setValueNotifyingHost (prm->convertTo0to1 ((float) v));
}
} // namespace

int main()
{
    juce::ScopedJuceInitialiser_GUI init;

    const auto settingsFile = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                                  .getChildFile ("Application Support/FotonJX3P/settings.xml");
    const bool hadSettings = settingsFile.existsAsFile();
    const auto oldSettings = hadSettings ? settingsFile.loadFileAsString() : juce::String();

    {
        const juce::String portName = "fotonJX3P StateTest";
        Collector col;
        auto in = juce::MidiInput::createNewDevice (portName, &col);
        in->start();
        const auto portId = findPort (portName);
        check (portId.isNotEmpty(), "virtual port present");

        // --- A: user picks port and channel 2, turns Cutoff, switches Chorus on, saves the project
        juce::MemoryBlock state;
        {
            FotonJX3PProcessor a;
            check (! a.link.isOpen(), "fresh instance does not open a port on its own");
            a.setChannel (2);
            a.selectPort (portId);
            check (a.link.isOpen(), "port open after selection");
            setNatural (a, "vcf_cutoff", 101);
            setNatural (a, "chorus", 0);          // On
            setNatural (a, "dco2_waveform", 3);   // Noise
            check (pump ([&] { auto m = ccs (col, 2); return m.size() == 32 && m[19] == 101 && m[85] == 64 && m[75] == 96; }, 3000),
                   "A: all 32 CCs on channel 2, Cutoff 101, Chorus On, Noise");
            a.getStateInformation (state);
        }

        // --- B: fresh instance (e.g. the next load) - must not send anything until the state arrives
        col.clear();
        {
            FotonJX3PProcessor b;
            pump ([] { return false; }, 400);
            check (col.snapshot().empty(), "fresh instance sends nothing to the (last used) port");
            check (b.getSuggestedPortId() == portId, "last used port is suggested");

            b.setStateInformation (state.getData(), (int) state.getSize());
            check (pump ([&] { auto m = ccs (col, 2); return b.link.isOpen() && m.size() == 32; }, 3000),
                   "project loaded: port open, all 32 CCs on channel 2");
            auto m = ccs (col, 2);
            check (m[19] == 101 && m[85] == 64 && m[75] == 96, "restored values sent (Cutoff 101, Chorus On, Noise)");
            check (b.link.getChannel() == 2, "channel restored");

            // notes through processBlock
            col.clear();
            b.prepareToPlay (48000.0, 256);
            juce::AudioBuffer<float> audio (2, 256);
            juce::MidiBuffer midi;
            midi.addEvent (juce::MidiMessage::noteOn (1, 62, (juce::uint8) 90), 5);
            midi.addEvent (juce::MidiMessage::controllerEvent (1, 64, 127), 6);
            b.processBlock (audio, midi);
            check (pump ([&]
            {
                bool note = false, hold = false;
                for (const auto& e : col.snapshot())
                {
                    note |= e.isNoteOn() && e.getNoteNumber() == 62 && e.getChannel() == 2;
                    hold |= e.isSustainPedalOn() && e.getChannel() == 2;
                }
                return note && hold;
            }, 2000), "note and Hold from the DAW on channel 2");

            // load a preset -> full resync
            col.clear();
            b.applyPatch (initPatch(), "Init", {});
            check (pump ([&] { return ccs (col, 2).size() == 32; }, 3000), "loading a preset sends all 32 values");
            check (ccs (col, 2)[19] == params[(size_t) paramIndexForId ("vcf_cutoff")].defaultValue, "init value of Cutoff sent");
            check (! b.isModified(), "not marked as modified after loading");
            setNatural (b, "vcf_cutoff", 3);
            check (b.isModified(), "knob movement marks as modified");

            // Host MIDI output: CC pacing independent of the block size
            b.setOutput (FotonJX3PProcessor::Output::hostMidiOut);
            check (! b.link.isOpen(), "host output: direct port closed");
            b.prepareToPlay (48000.0, 64);
            juce::AudioBuffer<float> small (2, 64);
            int total = 0, blocks = 0, maxPerBlock = 0;
            for (; blocks < 200 && total < 32; ++blocks)
            {
                juce::MidiBuffer mb;
                b.processBlock (small, mb);
                int n = 0;
                for (const auto meta : mb) n += meta.getMessage().isController() ? 1 : 0;
                total += n;
                maxPerBlock = juce::jmax (maxPerBlock, n);
            }
            const double ms = blocks * 64 / 48.0;
            check (total == 32, "host output: all 32 CCs in the plugin's MIDI output");
            check (ms / total >= 1.8, "host output: at most one CC per ~2 ms (" + juce::String (ms / total, 2) + " ms/CC, max. " + juce::String (maxPerBlock) + " per 64-sample block)");
            juce::MidiBuffer mb;
            mb.addEvent (juce::MidiMessage::noteOn (1, 70, (juce::uint8) 80), 3);
            b.processBlock (small, mb);
            bool noteOut = false;
            for (const auto meta : mb) noteOut |= meta.getMessage().isNoteOn() && meta.getMessage().getChannel() == 2;
            check (noteOut, "host output: note in the MIDI output on channel 2");
        }

        // --- C: project loaded, interface only appears later
        in->stop();
        in.reset();
        pump ([&] { return findPort (portName).isEmpty(); }, 2000);
        col.clear();
        {
            FotonJX3PProcessor c;
            c.setStateInformation (state.getData(), (int) state.getSize());
            pump ([] { return false; }, 300);
            check (! c.link.isOpen(), "port missing on load: not connected");
            auto in2 = juce::MidiInput::createNewDevice (portName, &col);
            in2->start();
            const auto id2 = findPort (portName);
            if (id2 != portId)
                std::cout << "  skip  port appears later: CoreMIDI assigns a new identifier (" << id2 << " instead of " << portId << ")" << std::endl;
            else
                check (pump ([&] { return c.link.isOpen() && ccs (col, 2).size() == 32; }, 5000),
                       "port appears -> connected automatically, all 32 values sent");
            in2->stop();
        }
    }

    if (hadSettings) settingsFile.replaceWithText (oldSettings);
    else settingsFile.deleteFile();

    std::cout << (failures == 0 ? "STATE TEST PASSED" : "STATE TEST FAILED") << std::endl;
    return failures == 0 ? 0 : 1;
}
