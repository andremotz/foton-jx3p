#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_data_structures/juce_data_structures.h>
#include "HardwareLink.h"
#include "PresetManager.h"

class FotonJX3PProcessor final : public juce::AudioProcessor,
                                 private juce::AudioProcessorValueTreeState::Listener,
                                 private juce::AsyncUpdater,
                                 private juce::Timer
{
public:
    /** Where the MIDI data goes. */
    enum class Output { directPort = 0, hostMidiOut = 1 };

    FotonJX3PProcessor();
    ~FotonJX3PProcessor() override;

    // ---- AudioProcessor ----
    void prepareToPlay (double sr, int) override { hostSampleRate = sr > 0 ? sr : 48000.0; }
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return getPresetName(); }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- Parameters ----
    juce::AudioProcessorValueTreeState apvts;
    juce::RangedAudioParameter* param (int index) const { return paramPtrs[(size_t) index]; }
    jx3p::Patch getPatch() const;

    // ---- Device (message thread) ----
    jx3p::HardwareLink link;
    void selectPort (const juce::String& identifier);   // empty = none
    juce::String getWantedPortId() const { const juce::ScopedLock sl (settingsLock); return wantedPortId; }
    juce::String getWantedPortName() const { const juce::ScopedLock sl (settingsLock); return wantedPortName; }
    /** Port last chosen in any instance: only a suggestion in the list; a new
        instance does NOT open it on its own (otherwise every load of the plugin -
        including by pluginval/auval - would overwrite the JX-3P's edit buffer). */
    juce::String getSuggestedPortId() const { return suggestedPortId; }
    void setChannel (int ch);
    void setOutput (Output);
    Output getOutput() const noexcept { return (Output) output.load(); }
    void sendAll();       // "Manual": resend all 32 values
    void panic();

    // ---- Presets (message thread) ----
    jx3p::PresetManager presets;
    void applyPatch (const jx3p::Patch&, const juce::String& name, const juce::File& file);
    bool savePreset (const juce::String& name);    // into the preset folder
    void loadInit();
    juce::String getPresetName() const { const juce::ScopedLock sl (settingsLock); return presetName; }
    juce::File getPresetFile() const { const juce::ScopedLock sl (settingsLock); return presetFile; }
    bool isModified() const noexcept { return modified.load(); }

private:
    void parameterChanged (const juce::String& id, float newValue) override;
    void handleAsyncUpdate() override;   // open the port after setStateInformation
    void timerCallback() override;       // reconnect the wanted port (interface unplugged/replugged)
    void rememberPortGlobally();

    std::array<juce::RangedAudioParameter*, jx3p::numParams> paramPtrs {};
    std::atomic<int> output { (int) Output::directPort };
    std::atomic<bool> hostDump { true }, modified { false };
    bool loading = false;
    jx3p::CcDiffer hostDiffer;   // audio thread only

    // Strings: setStateInformation may arrive on any thread
    mutable juce::CriticalSection settingsLock;
    juce::String presetName { "Init" };
    juce::File presetFile;
    juce::String wantedPortId, wantedPortName;
    juce::String suggestedPortId;   // message thread only

    double hostSampleRate = 48000.0;
    double hostCcBudget = 0.0;      // audio thread only

    juce::ApplicationProperties appProps;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FotonJX3PProcessor)
};
