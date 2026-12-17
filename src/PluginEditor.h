#pragma once

#include "PluginProcessor.h"
#include "ui/Panel.h"

class FotonJX3PEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit FotonJX3PEditor (FotonJX3PProcessor&);
    ~FotonJX3PEditor() override;

    static constexpr int topH = 48, footH = 32;
    static constexpr int designW = ui::Panel::width, designH = topH + ui::Panel::height + footH;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    /** Everything in design dimensions; the editor scales this component as a whole. */
    struct Content final : public juce::Component
    {
        explicit Content (FotonJX3PEditor& e) : ed (e) {}
        void paint (juce::Graphics&) override;
        void resized() override;
        FotonJX3PEditor& ed;
    };

    void timerCallback() override;
    void showHint (const juce::String&);
    void paramHint (int index);
    void refreshPorts (bool force);
    void portChosen();
    void showPresetMenu();
    void stepPreset (int delta);
    void writePreset();
    void importFile();
    void exportMidi();
    void deleteCurrentPreset();

    FotonJX3PProcessor& proc;
    ui::FlatLook look;
    Content content { *this };
    ui::Panel panel;

    juce::TextButton prevButton { juce::String::fromUTF8 ("\xe2\x97\x80") }, nextButton { juce::String::fromUTF8 ("\xe2\x96\xb6") };
    juce::TextButton presetButton, menuButton { juce::String::fromUTF8 ("\xe2\x98\xb0") };
    juce::ComboBox portBox, channelBox;
    juce::TextButton panicButton { "Panic" };

    juce::String hint, lastHintTime;
    juce::StringArray portIds;           // index i -> ComboBox ID i + 1
    juce::Array<juce::MidiDeviceInfo> lastDevices;
    int lastSent = -1, lastCc = -1;
    bool lastModified = false;
    juce::String lastPresetName;

    std::unique_ptr<juce::FileChooser> chooser;
    std::unique_ptr<juce::AlertWindow> alert;
    juce::ComponentBoundsConstrainer constrainer;

    static constexpr int idNone = 1000, idHost = 1001;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FotonJX3PEditor)
};
