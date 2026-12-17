#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace jx3p;

namespace
{
juce::AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (int i = 0; i < numParams; ++i)
    {
        const auto& p = params[(size_t) i];
        const juce::ParameterID pid { p.id, 1 };
        // "Chorus" is section and label at once: avoid "Chorus Chorus"
        const juce::String name = juce::String (p.section) == p.label ? juce::String (p.label)
                                                                      : juce::String (p.section) + " " + p.label;

        if (p.kind == Kind::knob)
        {
            layout.add (std::make_unique<juce::AudioParameterInt> (
                pid, name, 0, 127, p.defaultValue,
                juce::AudioParameterIntAttributes().withStringFromValueFunction ([i] (int v, int) { return formatNatural (i, v); })));
        }
        else
        {
            juce::StringArray choices;
            for (int k = 0; k < p.numPositions; ++k)
                choices.add (p.positions[k]);
            layout.add (std::make_unique<juce::AudioParameterChoice> (pid, name, choices, p.defaultValue));
        }
    }
    return layout;
}

juce::PropertiesFile::Options propsOptions()
{
    juce::PropertiesFile::Options o;
    o.applicationName = "settings";
    o.folderName = "FotonJX3P";
    o.filenameSuffix = ".xml";
    o.osxLibrarySubFolder = "Application Support";
    o.storageFormat = juce::PropertiesFile::storeAsXML;
    return o;
}
} // namespace

FotonJX3PProcessor::FotonJX3PProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "JX3P", makeLayout())
{
    appProps.setStorageParameters (propsOptions());

    for (int i = 0; i < numParams; ++i)
    {
        paramPtrs[(size_t) i] = apvts.getParameter (params[(size_t) i].id);
        apvts.addParameterListener (params[(size_t) i].id, this);
        link.wanted[(size_t) i].store (params[(size_t) i].defaultValue);
    }

    // New instance: only SUGGEST the last used port (do not open it), adopt the channel.
    // A saved project opens its port in setStateInformation.
    if (auto* s = appProps.getUserSettings())
    {
        link.setChannel (s->getIntValue ("channel", 1));
        suggestedPortId = s->getValue ("portId");
    }

    startTimer (1500);
}

FotonJX3PProcessor::~FotonJX3PProcessor()
{
    stopTimer();
    cancelPendingUpdate();
    for (auto& p : params)
        apvts.removeParameterListener (p.id, this);
}

bool FotonJX3PProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void FotonJX3PProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();   // The sound comes from the JX-3P through the audio interface, not from here.

    const bool toHost = getOutput() == Output::hostMidiOut;
    const bool offline = isNonRealtime();   // hardware cannot be rendered offline
    const int ch = link.getChannel();

    juce::MidiBuffer out;
    for (const auto meta : midi)
    {
        juce::MidiMessage m;
        if (! filterForDevice (meta.getMessage(), ch, m) || offline)
            continue;
        if (toHost)
            out.addEvent (m, meta.samplePosition);
        else
            link.pushFromAudio (m);
    }

    if (toHost && ! offline)
    {
        if (hostDump.exchange (false))
            hostDiffer.invalidate();
        // one CC per 2 ms of audio, regardless of block size (MIDI DIN ~ 3 bytes/ms)
        hostCcBudget = juce::jmin (8.0, hostCcBudget + buffer.getNumSamples() / (hostSampleRate * 0.002));
        const int allowed = (int) hostCcBudget;
        if (allowed > 0)
        {
            const int step = juce::jmax (1, buffer.getNumSamples() / allowed);
            int k = 0;
            hostCcBudget -= hostDiffer.emitChanges (link.wanted, allowed, [&] (int cc, int value)
            { out.addEvent (juce::MidiMessage::controllerEvent (ch, cc, value), juce::jmin (buffer.getNumSamples() - 1, k++ * step)); });
        }
    }

    midi.swapWith (out);
}

void FotonJX3PProcessor::parameterChanged (const juce::String& id, float newValue)
{
    if (const int i = paramIndexForId (id); i >= 0)
    {
        link.wanted[(size_t) i].store (clampNatural (i, juce::roundToInt (newValue)));
        if (! loading)
            modified.store (true);
    }
}

Patch FotonJX3PProcessor::getPatch() const
{
    Patch p {};
    for (int i = 0; i < numParams; ++i)
        p[(size_t) i] = link.wanted[(size_t) i].load();
    return p;
}

// ---------------------------------------------------------------- Device

void FotonJX3PProcessor::selectPort (const juce::String& identifier)
{
    juce::String name;
    for (const auto& d : juce::MidiOutput::getAvailableDevices())
        if (d.identifier == identifier)
            name = d.name;
    {
        const juce::ScopedLock sl (settingsLock);
        wantedPortId = identifier;
        wantedPortName = name;
    }

    if (getOutput() == Output::directPort)
        link.openPort (identifier);
    rememberPortGlobally();
}

void FotonJX3PProcessor::setChannel (int ch)
{
    link.setChannel (ch);
    hostDump.store (true);
    rememberPortGlobally();
}

void FotonJX3PProcessor::setOutput (Output o)
{
    output.store ((int) o);
    if (o == Output::directPort)
        link.openPort (getWantedPortId());
    else
        link.closePort();
    hostDump.store (true);
}

void FotonJX3PProcessor::sendAll()
{
    link.requestFullDump();
    hostDump.store (true);
}

void FotonJX3PProcessor::panic() { link.requestPanic(); }

void FotonJX3PProcessor::handleAsyncUpdate()
{
    if (getOutput() == Output::directPort)
        link.openPort (getWantedPortId());
    else
        link.closePort();
}

void FotonJX3PProcessor::timerCallback()
{
    // Runs even without an open editor: the port is missing when the project loads or
    // was unplugged -> connect as soon as it is back (and send all values).
    const auto portId = getWantedPortId();
    if (getOutput() != Output::directPort || portId.isEmpty())
        return;
    if (link.isOpen())
    {
        bool present = false;
        for (const auto& d : juce::MidiOutput::getAvailableDevices())
            present |= d.identifier == portId;
        if (! present)
            link.closePort(), link.openPort (portId);   // closes and remembers the port; opens it as soon as it is back
        return;
    }
    for (const auto& d : juce::MidiOutput::getAvailableDevices())
        if (d.identifier == portId)
        {
            link.openPort (portId);
            return;
        }
}

void FotonJX3PProcessor::rememberPortGlobally()
{
    if (auto* s = appProps.getUserSettings())
    {
        s->setValue ("portId", getWantedPortId());
        s->setValue ("portName", getWantedPortName());
        s->setValue ("channel", link.getChannel());
        s->saveIfNeeded();
    }
}

// ---------------------------------------------------------------- Presets

void FotonJX3PProcessor::applyPatch (const Patch& patch, const juce::String& name, const juce::File& file)
{
    loading = true;
    for (int i = 0; i < numParams; ++i)
    {
        auto* p = param (i);
        const float norm = p->convertTo0to1 ((float) clampNatural (i, patch[(size_t) i]));
        p->beginChangeGesture();
        p->setValueNotifyingHost (norm);
        p->endChangeGesture();
        link.wanted[(size_t) i].store (clampNatural (i, patch[(size_t) i]));
    }
    loading = false;
    {
        const juce::ScopedLock sl (settingsLock);
        presetName = name;
        presetFile = file;
    }
    modified.store (false);
    sendAll();
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
}

bool FotonJX3PProcessor::savePreset (const juce::String& name)
{
    const auto file = presets.fileForName (name);
    if (! PresetManager::save (file, name, getPatch()))
        return false;
    {
        const juce::ScopedLock sl (settingsLock);
        presetName = name;
        presetFile = file;
    }
    modified.store (false);
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
    return true;
}

void FotonJX3PProcessor::loadInit() { applyPatch (initPatch(), "Init", {}); }

// ---------------------------------------------------------------- State

void FotonJX3PProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.removeChild (state.getChildWithName ("Settings"), nullptr);

    juce::ValueTree s ("Settings");
    {
        const juce::ScopedLock sl (settingsLock);
        s.setProperty ("presetName", presetName, nullptr);
        s.setProperty ("presetFile", presetFile.getFullPathName(), nullptr);
        s.setProperty ("portId", wantedPortId, nullptr);
        s.setProperty ("portName", wantedPortName, nullptr);
    }
    s.setProperty ("modified", modified.load(), nullptr);
    s.setProperty ("channel", link.getChannel(), nullptr);
    s.setProperty ("output", (int) getOutput(), nullptr);
    state.appendChild (s, nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, dest);
}

void FotonJX3PProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;

    auto tree = juce::ValueTree::fromXml (*xml);
    const auto s = tree.getChildWithName ("Settings");

    loading = true;
    apvts.replaceState (tree);
    for (int i = 0; i < numParams; ++i)   // in case the host triggers no listener callbacks
        link.wanted[(size_t) i].store (clampNatural (i, juce::roundToInt (param (i)->convertFrom0to1 (param (i)->getValue()))));
    loading = false;

    if (s.isValid())
    {
        {
            const juce::ScopedLock sl (settingsLock);
            presetName = s.getProperty ("presetName", "Init").toString();
            const auto pf = s.getProperty ("presetFile").toString();
            presetFile = juce::File::isAbsolutePath (pf) ? juce::File (pf) : juce::File();
            wantedPortId = s.getProperty ("portId").toString();
            wantedPortName = s.getProperty ("portName").toString();
        }
        modified.store ((bool) s.getProperty ("modified", false));
        link.setChannel ((int) s.getProperty ("channel", 1));
        output.store ((int) s.getProperty ("output", 0));
    }

    sendAll();              // project loaded -> bring the device to this sound
    triggerAsyncUpdate();   // open the port on the message thread
}

juce::AudioProcessorEditor* FotonJX3PProcessor::createEditor() { return new FotonJX3PEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new FotonJX3PProcessor(); }
