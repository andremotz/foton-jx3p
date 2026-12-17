#pragma once
// The panel in the PG-200's original layout (almost square, up to four rows):
// DCO-1 · DCO-2 · VCF · VCA at the top, LFO and Envelope below, Manual and Write on the right.
// Dimensions in design units (pt); the window scales the whole thing.

#include "Controls.h"

class FotonJX3PProcessor;

namespace ui
{
class Panel final : public juce::Component
{
public:
    static constexpr int width = 1200, height = 660;

    explicit Panel (FotonJX3PProcessor&);

    std::function<void (int paramIndex)> onParamHint;
    std::function<void (const juce::String&)> onTextHint;
    std::function<void()> onManual, onWrite;

    CapButton& manualButton() { return manual; }
    CapButton& writeButton() { return write; }

    void paint (juce::Graphics&) override;
    void resized() override {}

private:
    struct Placed
    {
        int index;
        juce::Point<float> c;
    };
    void paintStatic (juce::Graphics&);
    void paintKnobPrint (juce::Graphics&, const Knob&, juce::Point<float> c);
    void paintSwitchPrint (juce::Graphics&, const SlideSwitch&, juce::Point<float> c, bool labelsRight = true);
    void addKnob (const char* id, float x, float y, float d);
    void addSwitch (const char* id, float x, float y);

    FotonJX3PProcessor& proc;
    juce::OwnedArray<Knob> knobs;
    juce::OwnedArray<SlideSwitch> switches;
    juce::Array<Placed> knobPos, switchPos;
    CapButton manual { "Manual: resend all 32 values to the JX-3P (sync the edit buffer)" };
    CapButton write  { "Write: save the current sound as a preset in the plugin" };

    juce::Image cache;
    float cacheScale = 0.0f;
};
} // namespace ui
