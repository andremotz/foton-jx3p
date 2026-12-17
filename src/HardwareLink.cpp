#include "HardwareLink.h"

#if JUCE_WINDOWS
 #include <windows.h>
 #include <timeapi.h>
#endif

namespace jx3p
{
namespace
{
struct PortSink final : MidiSink
{
    explicit PortSink (std::unique_ptr<juce::MidiOutput> o) : out (std::move (o)) {}
    void send (const juce::MidiMessage& m) override { out->sendMessageNow (m); }
    std::unique_ptr<juce::MidiOutput> out;
};
} // namespace

HardwareLink::HardwareLink() : juce::Thread ("fotonJX3P MIDI")
{
    for (int i = 0; i < numParams; ++i)
        wanted[(size_t) i].store (params[(size_t) i].defaultValue);
    startThread (juce::Thread::Priority::high);
}

HardwareLink::~HardwareLink()
{
    stopThread (2000);
    const juce::ScopedLock sl (sinkLock);
    if (sink != nullptr)
        sendPanic (channel.load());
    sink.reset();
}

bool HardwareLink::openPort (const juce::String& identifier)
{
    if (identifier.isEmpty())
    {
        closePort();
        return true;
    }

    auto out = juce::MidiOutput::openDevice (identifier);
    if (out == nullptr)
    {
        closePort();
        portId = identifier;   // remember it so the state keeps it even while the port is missing
        return false;
    }

    {
        const juce::ScopedLock sl (sinkLock);
        if (sink != nullptr)
            sendPanic (channel.load());
        portId = identifier;
        portName = out->getName();
        sink = std::make_unique<PortSink> (std::move (out));
    }
    requestFullDump();
    return true;
}

void HardwareLink::closePort()
{
    const juce::ScopedLock sl (sinkLock);
    if (sink != nullptr)
        sendPanic (channel.load());
    sink.reset();
    portId.clear();
    portName.clear();
}

void HardwareLink::setSinkForTest (std::unique_ptr<MidiSink> s)
{
    const juce::ScopedLock sl (sinkLock);
    sink = std::move (s);
    portId = "test";
    portName = "test";
    requestFullDump();
}

juce::String HardwareLink::getPortIdentifier() const { const juce::ScopedLock sl (sinkLock); return portId; }
juce::String HardwareLink::getPortName() const       { const juce::ScopedLock sl (sinkLock); return portName; }
bool HardwareLink::isOpen() const                    { const juce::ScopedLock sl (sinkLock); return sink != nullptr; }

void HardwareLink::setChannel (int newChannel)
{
    newChannel = juce::jlimit (1, 16, newChannel);
    const int old = channel.exchange (newChannel);
    if (old != newChannel)
    {
        pendingOldChannel.store (old);   // the send thread clears the old notes
        requestFullDump();
    }
}

bool HardwareLink::pushFromAudio (const juce::MidiMessage& m) noexcept
{
    const int size = m.getRawDataSize();
    if (size < 1 || size > 3)
        return false;

    const auto scope = fifo.write (1);
    if (scope.blockSize1 + scope.blockSize2 == 0)
    {
        droppedCount.fetch_add (1);
        return false;
    }
    auto& p = packets[(size_t) (scope.blockSize1 > 0 ? scope.startIndex1 : scope.startIndex2)];
    std::memcpy (p.data, m.getRawData(), (size_t) size);
    p.size = size;
    idle.store (false, std::memory_order_relaxed);
    return true;
}

void HardwareLink::send (const juce::MidiMessage& m)
{
    if (sink == nullptr)
        return;
    sink->send (m);
    sentCount.fetch_add (1);

    // Track notes so that panic / channel change / port change leaves nothing hanging
    const int ch = m.getChannel();
    if (ch >= 1 && ch <= 16)
    {
        auto& notes = activeNotes[(size_t) ch - 1];
        if (m.isNoteOn())
            notes.set ((size_t) m.getNoteNumber());
        else if (m.isNoteOff())
            notes.reset ((size_t) m.getNoteNumber());
        else if (m.isAllNotesOff())
            notes.reset();
    }
}

void HardwareLink::sendPanic (int onChannel)
{
    if (sink == nullptr)
        return;
    auto& notes = activeNotes[(size_t) juce::jlimit (1, 16, onChannel) - 1];
    for (int n = 0; n < 128; ++n)
        if (notes.test ((size_t) n))
            send (juce::MidiMessage::noteOff (onChannel, n));
    send (juce::MidiMessage::controllerEvent (onChannel, 64, 0));
    send (juce::MidiMessage::allNotesOff (onChannel));
}

void HardwareLink::run()
{
   #if JUCE_WINDOWS
    // The default Windows timer ticks every 15.6 ms. The CC pacing needs 1 ms.
    struct TimerResolution { TimerResolution() { timeBeginPeriod (1); } ~TimerResolution() { timeEndPeriod (1); } } timerResolution;
   #endif

    while (! threadShouldExit())
    {
        bool busy = false;
        {
            const juce::ScopedLock sl (sinkLock);

            // 1. Notes and performance controls: everything that is queued, right away
            //    (before the cleanup, otherwise a note from the FIFO would hang after the panic)
            const auto scope = fifo.read (fifo.getNumReady());
            auto drain = [this] (int start, int count)
            {
                for (int k = 0; k < count; ++k)
                {
                    const auto& p = packets[(size_t) (start + k)];
                    send (juce::MidiMessage (p.data, p.size));
                }
            };
            drain (scope.startIndex1, scope.blockSize1);
            drain (scope.startIndex2, scope.blockSize2);

            if (const int old = pendingOldChannel.exchange (0); old != 0)
                sendPanic (old);
            if (panicRequested.exchange (false))
                sendPanic (channel.load());

            // 2. Parameters: one CC per interval, changed values only
            if (dumpRequested.exchange (false))
                differ.invalidate();

            if (sink != nullptr && differ.hasChanges (wanted))
            {
                busy = true;
                const double now = juce::Time::getMillisecondCounterHiRes();
                if (now >= nextCcTime)
                {
                    const int ch = channel.load();
                    differ.emitChanges (wanted, 1, [&] (int cc, int value)
                    {
                        send (juce::MidiMessage::controllerEvent (ch, cc, value));
                        lastCc.store ((cc << 8) | value);
                    });
                    nextCcTime = now + ccIntervalMs.load();
                }
            }
        }

        idle.store (! busy && fifo.getNumReady() == 0);
        wait (busy ? 1 : 2);
    }
}
} // namespace jx3p
