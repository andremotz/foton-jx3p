#pragma once
// Pure mapping rules between plugin parameters and the MIDI of the
// Series Circuits JX-3P MIDI Upgrade Kit. No threads, no I/O - testable.

#include <juce_audio_basics/juce_audio_basics.h>
#include "generated/ParamTable.h"

#include <array>
#include <atomic>

namespace jx3p
{
/** Natural value of a parameter: knob 0-127, switch/detented knob = index of the position. */
int clampNatural (int paramIndex, int natural) noexcept;

/** CC value (0-127) the device expects for this natural value. */
int ccValueFor (int paramIndex, int natural) noexcept;

/** Inverse for the import (.mid): CC value -> natural value.
    Switches: the position with the largest CC value <= v (otherwise the one with the smallest). */
int naturalFromCcValue (int paramIndex, int ccValue) noexcept;

/** Index of the parameter for a CC number, -1 if none. */
int paramIndexForCc (int ccNumber) noexcept;

int paramIndexForId (const juce::String& id) noexcept;

/** Display text for the hint line and the host: "6.3", "+2.1", "Square" ... */
juce::String formatNatural (int paramIndex, int natural);

/** Passed through to the JX-3P: notes, pitch bend, hold (CC 64), All Notes Off.
    Everything else is dropped - above all Program Change and the parameter CCs
    from the DAW, which would otherwise make device and plugin drift apart.
    On true, 'out' holds the message moved to 'channel' (1-16). */
bool filterForDevice (const juce::MidiMessage& in, int channel, juce::MidiMessage& out);

/** Remembers what was sent last and yields only changes (last value wins).
    Owned by exactly one thread. */
class CcDiffer
{
public:
    CcDiffer() { invalidate(); }
    void invalidate() noexcept { last.fill (-1); }

    /** Calls emit(cc, value) for at most maxCount changed parameters; returns how many. */
    template <typename Emit>
    int emitChanges (const std::array<std::atomic<int>, numParams>& wantedNatural, int maxCount, Emit&& emit)
    {
        int n = 0;
        const int start = cursor;
        for (int k = 0; k < numParams && n < maxCount; ++k)
        {
            const int i = (start + k) % numParams;   // round-robin, so no parameter starves
            const int v = ccValueFor (i, wantedNatural[(size_t) i].load (std::memory_order_relaxed));
            if (v != last[(size_t) i])
            {
                emit (params[(size_t) i].cc, v);
                last[(size_t) i] = v;
                ++n;
                cursor = (i + 1) % numParams;
            }
        }
        return n;
    }

    bool hasChanges (const std::array<std::atomic<int>, numParams>& wantedNatural) const noexcept
    {
        for (int i = 0; i < numParams; ++i)
            if (ccValueFor (i, wantedNatural[(size_t) i].load (std::memory_order_relaxed)) != last[(size_t) i])
                return true;
        return false;
    }

private:
    std::array<int, numParams> last {};
    int cursor = 0;
};
} // namespace jx3p
