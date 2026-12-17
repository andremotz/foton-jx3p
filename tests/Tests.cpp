// Tests for the MIDI core. They run without hardware: the loopback test uses a
// virtual CoreMIDI port of this process, not a real interface.

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_events/juce_events.h>
#include "MidiMapping.h"
#include "HardwareLink.h"
#include "PresetManager.h"

#include <mutex>
#include <thread>

using namespace jx3p;

namespace
{
/** Expectation taken directly from the manual V5.02, chapter 6 - deliberately independent of spec/params.json. */
struct Expected { const char* id; int cc; std::vector<int> values; };
const std::vector<Expected> manual {
    { "dco2_fine", 12, {} },        { "dco2_tune", 13, {} },       { "dco_env_depth", 14, {} },
    { "dco_lfo_depth", 15, {} },    { "vcf_source_mix", 16, {} },  { "vcf_hpf", 17, {} },
    { "vcf_resonance", 18, {} },    { "vcf_cutoff", 19, {} },      { "vcf_env_mod", 20, {} },
    { "vcf_lfo_mod", 21, {} },      { "vcf_pitch_follow", 22, {} },{ "vca_level", 23, {} },
    { "lfo_rate", 24, {} },         { "lfo_delay", 25, {} },       { "env_attack", 26, {} },
    { "env_decay", 27, {} },        { "env_sustain", 28, {} },     { "env_release", 29, {} },
    // Switches: values in the UI order of the positions
    { "dco1_range", 72, { 0, 32, 64 } },            // 16' 8' 4'
    { "dco1_waveform", 73, { 0, 32, 64 } },         // Saw Pulse Square
    { "dco2_range", 74, { 0, 32, 64 } },
    { "dco2_waveform", 75, { 0, 32, 64, 96 } },     // + Noise (derived)
    { "dco2_crossmod", 76, { 0, 32, 64 } },         // Off Sync Metal
    { "vcf_env_polarity", 77, { 64, 0 } },          // Normal(64) Inverted(0)
    { "vca_mode", 78, { 64, 0 } },                  // ENV(64) Gate(0)
    { "dco2_fmod_env", 79, { 64, 0 } },             // On Off
    { "dco2_fmod_lfo", 80, { 64, 0 } },
    { "dco1_fmod_env", 81, { 64, 0 } },
    { "dco1_fmod_lfo", 82, { 64, 0 } },
    { "lfo_waveform", 83, { 0, 32, 64, 96 } },      // Tri Square Random FastRandom
    { "dco_env_polarity", 84, { 64, 0 } },
    { "chorus", 85, { 64, 0 } },                    // On Off
};

struct RecordingSink final : MidiSink
{
    void send (const juce::MidiMessage& m) override
    {
        const std::scoped_lock l (lock);
        auto c = m;
        c.setTimeStamp (juce::Time::getMillisecondCounterHiRes());
        log.push_back (c);
    }
    std::vector<juce::MidiMessage> snapshot() { const std::scoped_lock l (lock); return log; }
    void clear() { const std::scoped_lock l (lock); log.clear(); }
    std::mutex lock;
    std::vector<juce::MidiMessage> log;
};

bool waitFor (const std::function<bool()>& cond, int ms = 3000)
{
    const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
    while (juce::Time::getMillisecondCounter() < end)
    {
        if (cond()) return true;
        // Let the message loop run: CoreMIDI reports new ports via the message thread
        if (auto* mm = juce::MessageManager::getInstanceWithoutCreating(); mm != nullptr && mm->isThisTheMessageThread())
            mm->runDispatchLoopUntil (2);
        else
            juce::Thread::sleep (2);
    }
    return cond();
}

std::map<int, int> lastCcValues (const std::vector<juce::MidiMessage>& log, int channel)
{
    std::map<int, int> m;
    for (const auto& e : log)
        if (e.isController() && e.getChannel() == channel)
            m[e.getControllerNumber()] = e.getControllerValue();
    return m;
}
} // namespace

// =============================================================================
struct MappingTest final : juce::UnitTest
{
    MappingTest() : juce::UnitTest ("Mapping against the manual") {}
    void runTest() override
    {
        beginTest ("32 parameters, CC numbers and values as in the manual");
        expectEquals ((int) manual.size(), numParams);
        for (const auto& e : manual)
        {
            const int i = paramIndexForId (e.id);
            expect (i >= 0, e.id);
            if (i < 0) continue;
            expectEquals (params[(size_t) i].cc, e.cc, e.id);
            expectEquals (paramIndexForCc (e.cc), i);
            if (e.values.empty())
            {
                expect (params[(size_t) i].kind == Kind::knob, e.id);
                for (int v : { 0, 1, 63, 64, 127 })
                    expectEquals (ccValueFor (i, v), v);
                expectEquals (ccValueFor (i, 200), 127);
                expectEquals (ccValueFor (i, -5), 0);
            }
            else
            {
                expectEquals (params[(size_t) i].numPositions, (int) e.values.size(), e.id);
                for (int k = 0; k < (int) e.values.size(); ++k)
                {
                    expectEquals (ccValueFor (i, k), e.values[(size_t) k], juce::String (e.id) + " position " + juce::String (k));
                    expectEquals (naturalFromCcValue (i, e.values[(size_t) k]), k, "round trip");
                }
            }
        }

        beginTest ("Bipolar knobs: default at the centre");
        expectEquals (params[(size_t) paramIndexForId ("dco2_tune")].defaultValue, 64);
        expectEquals (params[(size_t) paramIndexForId ("dco2_fine")].defaultValue, 64);
        expectEquals (formatNatural (paramIndexForId ("dco2_tune"), 64), juce::String ("0.0"));

        beginTest ("Import: thresholds for switches");
        const int chorus = paramIndexForId ("chorus");
        expectEquals (naturalFromCcValue (chorus, 100), 0);   // >= 64 -> On (Index 0)
        expectEquals (naturalFromCcValue (chorus, 10), 1);    // < 64 -> Off
        const int range = paramIndexForId ("dco1_range");
        expectEquals (naturalFromCcValue (range, 40), 1);     // 32..63 -> 8'
        expectEquals (naturalFromCcValue (range, 127), 2);
    }
};

// =============================================================================
struct FilterTest final : juce::UnitTest
{
    FilterTest() : juce::UnitTest ("Pass-through to the JX-3P") {}
    void runTest() override
    {
        juce::MidiMessage out;
        beginTest ("Notes are moved to the device channel");
        expect (filterForDevice (juce::MidiMessage::noteOn (5, 60, (juce::uint8) 100), 2, out));
        expect (out.isNoteOn() && out.getChannel() == 2 && out.getNoteNumber() == 60 && out.getVelocity() == 100);
        expect (filterForDevice (juce::MidiMessage::noteOff (5, 60), 2, out));
        expect (out.isNoteOff() && out.getChannel() == 2);
        expect (filterForDevice (juce::MidiMessage::noteOn (1, 40, (juce::uint8) 0), 3, out));   // Note-On 0 = Note-Off
        expect (out.isNoteOff() && out.getChannel() == 3);

        beginTest ("Pitch Bend, Hold, All Notes Off");
        expect (filterForDevice (juce::MidiMessage::pitchWheel (9, 12000), 1, out));
        expect (out.isPitchWheel() && out.getPitchWheelValue() == 12000 && out.getChannel() == 1);
        expect (filterForDevice (juce::MidiMessage::controllerEvent (4, 64, 127), 1, out));
        expect (out.isSustainPedalOn() && out.getChannel() == 1);
        expect (filterForDevice (juce::MidiMessage::allNotesOff (4), 1, out));
        expect (out.isAllNotesOff());

        beginTest ("Dropped: Program Change, parameter CCs, other CCs, SysEx, aftertouch");
        expect (! filterForDevice (juce::MidiMessage::programChange (1, 5), 1, out));
        expect (! filterForDevice (juce::MidiMessage::controllerEvent (1, 19, 80), 1, out));
        expect (! filterForDevice (juce::MidiMessage::controllerEvent (1, 85, 64), 1, out));
        expect (! filterForDevice (juce::MidiMessage::controllerEvent (1, 1, 64), 1, out));
        expect (! filterForDevice (juce::MidiMessage::channelPressureChange (1, 64), 1, out));
        const juce::uint8 sx[] = { 0x41, 0x10, 0x42 };
        expect (! filterForDevice (juce::MidiMessage::createSysExMessage (sx, 3), 1, out));
        expect (! filterForDevice (juce::MidiMessage::midiClock(), 1, out));
    }
};

// =============================================================================
struct DifferTest final : juce::UnitTest
{
    DifferTest() : juce::UnitTest ("Coalescing (last value wins)") {}
    void runTest() override
    {
        std::array<std::atomic<int>, numParams> wanted {};
        for (int i = 0; i < numParams; ++i) wanted[(size_t) i].store (params[(size_t) i].defaultValue);

        CcDiffer d;
        std::map<int, int> sent;
        auto emit = [&] (int cc, int v) { sent[cc] = v; };

        beginTest ("First pass sends all 32");
        expectEquals (d.emitChanges (wanted, 100, emit), 32);
        expect (! d.hasChanges (wanted));

        beginTest ("Only changes, and only the last value");
        const int cut = paramIndexForId ("vcf_cutoff");
        sent.clear();
        for (int v = 0; v < 128; ++v) wanted[(size_t) cut].store (v);
        expectEquals (d.emitChanges (wanted, 100, emit), 1);
        expectEquals (sent[19], 127);

        beginTest ("Switch: CC value changes, channel stays");
        const int ch = paramIndexForId ("chorus");
        sent.clear();
        wanted[(size_t) ch].store (0);   // On
        d.emitChanges (wanted, 100, emit);
        expectEquals (sent[85], 64);

        beginTest ("invalidate() = full resync, maxCount limits");
        d.invalidate();
        expectEquals (d.emitChanges (wanted, 5, emit), 5);
        expectEquals (d.emitChanges (wanted, 100, emit), 27);
    }
};

// =============================================================================
struct LinkTest final : juce::UnitTest
{
    LinkTest() : juce::UnitTest ("HardwareLink (sender thread)") {}
    void runTest() override
    {
        HardwareLink link;
        auto sinkOwner = std::make_unique<RecordingSink>();
        auto* sink = sinkOwner.get();
        link.setChannel (2);
        link.setCcInterval (1.0);
        link.setSinkForTest (std::move (sinkOwner));

        beginTest ("On connect: all 32 values on the device channel, spaced apart");
        expect (waitFor ([&] { return lastCcValues (sink->snapshot(), 2).size() == 32 && link.isIdle(); }));
        {
            const auto log = sink->snapshot();
            auto vals = lastCcValues (log, 2);
            for (int i = 0; i < numParams; ++i)
                expectEquals (vals[params[(size_t) i].cc], ccValueFor (i, params[(size_t) i].defaultValue));
            std::vector<double> ccTimes;   // only parameter CCs on the device channel
            for (const auto& m : log)
                if (m.isController() && m.getChannel() == 2 && paramIndexForCc (m.getControllerNumber()) >= 0)
                    ccTimes.push_back (m.getTimeStamp());
            double minGap = 1e9;
            for (size_t k = 1; k < ccTimes.size(); ++k)
                minGap = std::min (minGap, ccTimes[k] - ccTimes[k - 1]);
            logMessage ("smallest CC gap: " + juce::String (minGap, 2) + " ms over " + juce::String ((int) log.size()) + " messages");
            expect (minGap >= 0.8, "CCs are not sent back to back in a burst");
        }

        beginTest ("Fast knob movement is coalesced");
        sink->clear();
        const int cut = paramIndexForId ("vcf_cutoff");
        for (int v = 0; v < 128; ++v) { link.wanted[(size_t) cut].store (v); if (v % 16 == 0) juce::Thread::sleep (1); }
        expect (waitFor ([&] { return link.isIdle() && lastCcValues (sink->snapshot(), 2)[19] == 127; }));
        const auto n = (int) sink->snapshot().size();
        logMessage ("128 values -> " + juce::String (n) + " CCs sent");
        expect (n < 64);

        beginTest ("Notes from the audio thread arrive and are counted");
        sink->clear();
        expect (link.pushFromAudio (juce::MidiMessage::noteOn (2, 60, (juce::uint8) 90)));
        expect (link.pushFromAudio (juce::MidiMessage::noteOn (2, 64, (juce::uint8) 90)));
        expect (link.pushFromAudio (juce::MidiMessage::noteOff (2, 64)));
        expect (waitFor ([&] { return sink->snapshot().size() >= 3; }));

        beginTest ("Panic: Note-Off for hanging notes, Hold off, All Notes Off");
        sink->clear();
        link.requestPanic();
        expect (waitFor ([&] { return sink->snapshot().size() >= 3; }));
        {
            const auto log = sink->snapshot();
            bool off60 = false, off64 = false, ano = false, hold0 = false;
            for (const auto& m : log)
            {
                off60 |= m.isNoteOff() && m.getNoteNumber() == 60;
                off64 |= m.isNoteOff() && m.getNoteNumber() == 64;
                ano |= m.isAllNotesOff();
                hold0 |= m.isSustainPedalOff();
            }
            expect (off60 && ano && hold0);
            expect (! off64, "an already released note is not ended again");
        }

        beginTest ("Channel change: old channel is cleared, new one gets all values");
        link.pushFromAudio (juce::MidiMessage::noteOn (2, 50, (juce::uint8) 90));
        expect (waitFor ([&] { return link.isIdle(); }));
        sink->clear();
        link.setChannel (3);
        expect (waitFor ([&] { return lastCcValues (sink->snapshot(), 3).size() == 32 && link.isIdle(); }));
        bool cleared = false;
        for (const auto& m : sink->snapshot())
            cleared |= m.isNoteOff() && m.getChannel() == 2 && m.getNoteNumber() == 50;
        expect (cleared);

        beginTest ("FIFO full: drop instead of blocking");
        link.setSinkForTest (nullptr);   // nothing reads faster than we write? The thread still drains -> plausibility check only
        int ok = 0;
        for (int k = 0; k < 5000; ++k) ok += link.pushFromAudio (juce::MidiMessage::noteOn (3, 60, (juce::uint8) 1)) ? 1 : 0;
        expect (ok > 0);
    }
};

// =============================================================================
struct PresetTest final : juce::UnitTest
{
    PresetTest() : juce::UnitTest ("Presets") {}
    void runTest() override
    {
        const auto dir = juce::File::createTempFile ("jx3p-presets");
        dir.createDirectory();
        PresetManager pm (dir);

        Patch p = initPatch();
        p[(size_t) paramIndexForId ("vcf_cutoff")] = 17;
        p[(size_t) paramIndexForId ("dco2_waveform")] = 3;
        p[(size_t) paramIndexForId ("chorus")] = 0;

        beginTest ("Save and load .jx3p");
        const auto f = pm.fileForName ("Fat / Fifth");
        expect (PresetManager::save (f, "Fat / Fifth", p));
        expectEquals (pm.list().size(), 1);
        juce::String name;
        auto back = PresetManager::load (f, &name);
        expect (back.has_value());
        expect (back.has_value() && *back == p);
        expectEquals (name, juce::String ("Fat / Fifth"));

        beginTest ("Export and import a MIDI file");
        const auto mid = dir.getChildFile ("x.mid");
        expect (PresetManager::exportMidiFile (mid, p, 1));
        Patch q = initPatch();
        expectEquals (PresetManager::importMidiFile (mid, q), 32);
        expect (q == p);

        beginTest ("Invalid file");
        const auto bad = dir.getChildFile ("bad.jx3p");
        bad.replaceWithText ("not xml");
        expect (! PresetManager::load (bad).has_value());

        dir.deleteRecursively();
    }
};

// =============================================================================
struct LoopbackTest final : juce::UnitTest
{
    LoopbackTest() : juce::UnitTest ("CoreMIDI loopback (virtual port)") {}

    struct Collector final : juce::MidiInputCallback
    {
        void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& m) override
        {
            const std::scoped_lock l (lock);
            log.push_back (m);
        }
        std::vector<juce::MidiMessage> snapshot() { const std::scoped_lock l (lock); return log; }
        std::mutex lock;
        std::vector<juce::MidiMessage> log;
    };

    void runTest() override
    {
        beginTest ("Plugin core sends through a real CoreMIDI port");
        Collector col;
        auto in = juce::MidiInput::createNewDevice ("fotonJX3P Loopback Test", &col);
        if (in == nullptr)
        {
            logMessage ("Virtual port not available - test skipped");
            return;
        }
        in->start();

        juce::String id;
        expect (waitFor ([&]
        {
            for (const auto& d : juce::MidiOutput::getAvailableDevices())
                if (d.name.contains ("fotonJX3P Loopback Test")) { id = d.identifier; return true; }
            return false;
        }), "virtual port shows up as an output");
        if (id.isEmpty()) return;

        HardwareLink link;
        link.setChannel (1);
        expect (link.openPort (id));
        link.pushFromAudio (juce::MidiMessage::noteOn (1, 48, (juce::uint8) 100));
        link.pushFromAudio (juce::MidiMessage::noteOff (1, 48));

        expect (waitFor ([&] { return lastCcValues (col.snapshot(), 1).size() == 32; }, 5000));
        const auto log = col.snapshot();
        auto vals = lastCcValues (log, 1);
        for (int i = 0; i < numParams; ++i)
            expectEquals (vals[params[(size_t) i].cc], ccValueFor (i, params[(size_t) i].defaultValue));
        bool note = false;
        for (const auto& m : log) note |= m.isNoteOn() && m.getNoteNumber() == 48;
        expect (note);
        logMessage ("received via CoreMIDI: " + juce::String ((int) log.size()) + " messages");

        link.closePort();
        in->stop();
    }
};

static MappingTest mappingTest;
static FilterTest filterTest;
static DifferTest differTest;
static LinkTest linkTest;
static PresetTest presetTest;
#if JUCE_MAC
static LoopbackTest loopbackTest;   // needs a virtual MIDI port, which only CoreMIDI offers reliably
#endif

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    juce::UnitTestRunner runner;
    runner.setAssertOnFailure (false);
    runner.runAllTests();

    int failures = 0;
    for (int i = 0; i < runner.getNumResults(); ++i)
        failures += runner.getResult (i)->failures;
    std::cout << (failures == 0 ? "ALL TESTS PASSED" : "FAILED: " + std::to_string (failures)) << std::endl;
    return failures == 0 ? 0 : 1;
}
