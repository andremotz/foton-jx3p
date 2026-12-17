#include "MidiMapping.h"

namespace jx3p
{
int clampNatural (int i, int natural) noexcept
{
    const auto& p = params[(size_t) i];
    if (p.kind == Kind::knob)
        return juce::jlimit (0, 127, natural);
    return juce::jlimit (0, p.numPositions - 1, natural);
}

int ccValueFor (int i, int natural) noexcept
{
    const auto& p = params[(size_t) i];
    const int v = clampNatural (i, natural);
    return p.kind == Kind::knob ? v : p.ccValues[v];
}

int naturalFromCcValue (int i, int ccValue) noexcept
{
    const auto& p = params[(size_t) i];
    ccValue = juce::jlimit (0, 127, ccValue);
    if (p.kind == Kind::knob)
        return ccValue;

    int best = -1, lowest = 0;
    for (int k = 0; k < p.numPositions; ++k)
    {
        if (p.ccValues[k] <= ccValue && (best < 0 || p.ccValues[k] > p.ccValues[best]))
            best = k;
        if (p.ccValues[k] < p.ccValues[lowest])
            lowest = k;
    }
    return best >= 0 ? best : lowest;
}

int paramIndexForCc (int cc) noexcept
{
    for (int i = 0; i < numParams; ++i)
        if (params[(size_t) i].cc == cc)
            return i;
    return -1;
}

int paramIndexForId (const juce::String& id) noexcept
{
    for (int i = 0; i < numParams; ++i)
        if (id == params[(size_t) i].id)
            return i;
    return -1;
}

juce::String formatNatural (int i, int natural)
{
    const auto& p = params[(size_t) i];
    const int v = clampNatural (i, natural);
    if (p.kind != Kind::knob)
        return p.positions[v];

    if (p.bipolar)   // centre 64 = 0; scale -5 ... +5, matching the 0-10 scale of the other knobs
    {
        const double x = (v - 64) * (5.0 / 63.5);
        return (x > 0.04 ? "+" : "") + juce::String (x, 1);
    }
    return juce::String (v * 10.0 / 127.0, 1);
}

bool filterForDevice (const juce::MidiMessage& in, int channel, juce::MidiMessage& out)
{
    if (in.isNoteOn())
        out = juce::MidiMessage::noteOn (channel, in.getNoteNumber(), in.getVelocity());
    else if (in.isNoteOff())
        out = juce::MidiMessage::noteOff (channel, in.getNoteNumber(), in.getVelocity());
    else if (in.isPitchWheel())
        out = juce::MidiMessage::pitchWheel (channel, in.getPitchWheelValue());
    else if (in.isSustainPedalOn() || in.isSustainPedalOff())
        out = juce::MidiMessage::controllerEvent (channel, 64, in.getControllerValue());
    else if (in.isAllNotesOff() || in.isAllSoundOff())
        out = juce::MidiMessage::allNotesOff (channel);
    else
        return false;

    out.setTimeStamp (in.getTimeStamp());
    return true;
}
} // namespace jx3p
