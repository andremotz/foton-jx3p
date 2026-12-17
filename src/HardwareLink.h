#pragma once
// Connection to the JX-3P through a MIDI output that the plugin opens itself.
//
// Threads:
//  - audio thread:   pushFromAudio() (lock-free, the FIFO's only producer)
//  - any thread:     set wanted[] (atomic), requestFullDump(), requestPanic()
//  - message thread: openPort()/closePort()/setSinkForTest()
//  - own send thread: reads the FIFO (notes first), then changed CCs with gaps.
// MIDI DIN carries ~3 bytes per ms, so CCs are coalesced (last value wins)
// and sent spaced apart; notes take priority.

#include <juce_audio_devices/juce_audio_devices.h>
#include "MidiMapping.h"

#include <bitset>

namespace jx3p
{
struct MidiSink
{
    virtual ~MidiSink() = default;
    virtual void send (const juce::MidiMessage&) = 0;
};

class HardwareLink : private juce::Thread
{
public:
    HardwareLink();
    ~HardwareLink() override;

    // ---- Configuration (message thread) ----
    bool openPort (const juce::String& identifier);   // empty = close
    void closePort();
    juce::String getPortIdentifier() const;
    juce::String getPortName() const;
    bool isOpen() const;
    void setSinkForTest (std::unique_ptr<MidiSink>);  // replaces the port (tests)

    void setChannel (int newChannel);                 // 1-16; the mod receives on 1-3
    int getChannel() const noexcept { return channel.load(); }

    /** Gap between two CCs in ms (default 2.0). */
    void setCcInterval (double ms) noexcept { ccIntervalMs.store (ms); }

    // ---- State the device should have (any thread) ----
    std::array<std::atomic<int>, numParams> wanted {};

    void requestFullDump() noexcept { dumpRequested.store (true); idle.store (false); }   // resend all 32 CCs
    void requestPanic() noexcept { panicRequested.store (true); idle.store (false); }     // note-offs + All Notes Off

    // ---- Audio thread ----
    /** The message is already filtered and set to the channel. Returns false if the FIFO is full. */
    bool pushFromAudio (const juce::MidiMessage&) noexcept;

    // ---- Statistics (any thread) ----
    int getSentCount() const noexcept { return sentCount.load(); }
    int getDroppedCount() const noexcept { return droppedCount.load(); }
    /** Last CC sent as (cc << 8 | value), -1 if none. */
    int getLastCc() const noexcept { return lastCc.load(); }
    bool isIdle() const noexcept { return idle.load(); }

private:
    void run() override;
    void send (const juce::MidiMessage&);   // send thread only, under sinkLock
    void sendPanic (int onChannel);

    struct Packet { juce::uint8 data[3]; int size; };
    static constexpr int fifoSize = 2048;
    juce::AbstractFifo fifo { fifoSize };
    std::array<Packet, fifoSize> packets {};

    mutable juce::CriticalSection sinkLock;
    std::unique_ptr<MidiSink> sink;
    juce::String portId, portName;

    std::atomic<int> channel { 1 };
    std::atomic<double> ccIntervalMs { 2.0 };
    std::atomic<bool> dumpRequested { true }, panicRequested { false }, idle { true };
    std::atomic<int> pendingOldChannel { 0 };
    std::atomic<int> sentCount { 0 }, droppedCount { 0 }, lastCc { -1 };

    // send thread only
    CcDiffer differ;
    std::array<std::bitset<128>, 16> activeNotes;
    double nextCcTime = 0;
};
} // namespace jx3p
