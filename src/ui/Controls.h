#pragma once
// The PG-200's controls (specification §5). Scales, legends and shadows are static
// and live in the panel background; these components only draw what moves.

#include <juce_audio_processors/juce_audio_processors.h>
#include "Look.h"

namespace ui
{
/** Common base: bound to a host parameter (gestures for automation) and reports hints. */
class ParamControl : public juce::Component
{
public:
    ParamControl (juce::RangedAudioParameter&, int paramIndex);
    std::function<void (int paramIndex)> onHint;   // mouse over or value changed

    int getNatural() const noexcept { return natural; }
    int getParamIndex() const noexcept { return index; }

protected:
    void setNatural (int v);            // as a complete gesture
    void beginDrag();
    void dragTo (int v);
    void endDrag();
    void mouseEnter (const juce::MouseEvent&) override { if (onHint) onHint (index); }
    virtual void valueChanged() { repaint(); }

    juce::RangedAudioParameter& param;
    const int index;
    int natural = 0;

private:
    juce::ParameterAttachment attachment;
    bool dragging = false;
};

/** Rotary knob (0–127) or detented selector (positions). 300° sweep, or detents at ±45°/±60°. */
class Knob final : public ParamControl
{
public:
    Knob (juce::RangedAudioParameter&, int paramIndex, float diameter);
    float getDiameter() const noexcept { return diameter; }

    /** Angle (degrees, 0 = 12 o'clock) of a position or a value. */
    static float angleFor (int paramIndex, float natural);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    bool isSelector() const;
    int numPositions() const;
    const float diameter;
    float dragAccum = 0.0f, dragStartValue = 0.0f;
    float wheelAccum = 0.0f;
};

/** Slide switch: slot with a bright slider, position 0 at the top. */
class SlideSwitch final : public ParamControl
{
public:
    SlideSwitch (juce::RangedAudioParameter&, int paramIndex);
    static constexpr float slotW = 20.0f, slotH2 = 40.0f;   // 2 positions

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
};

/** Square silver button with an LED window (Manual, Write). */
class CapButton final : public juce::Component, private juce::Timer
{
public:
    explicit CapButton (juce::String hintText) : hint (std::move (hintText)) {}
    std::function<void()> onClick;
    std::function<void (const juce::String&)> onHint;

    void setLed (bool on) { led = on; repaint(); }
    void flash (int ms = 180);              // light up briefly
    void setBlinking (bool b);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { down = true; repaint(); }
    void mouseUp (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { if (onHint) onHint (hint); }

private:
    void timerCallback() override;
    juce::String hint;
    bool led = false, down = false, blinking = false, blinkPhase = false;
    juce::uint32 flashUntil = 0;
};
} // namespace ui
