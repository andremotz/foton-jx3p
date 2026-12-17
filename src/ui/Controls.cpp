#include "Controls.h"
#include "../generated/ParamTable.h"

namespace ui
{
// ================================================================ ParamControl

ParamControl::ParamControl (juce::RangedAudioParameter& p, int i)
    : param (p), index (i),
      attachment (p, [this] (float v)
                  {
                      natural = juce::roundToInt (v);
                      valueChanged();
                  })
{
    setRepaintsOnMouseActivity (false);
    attachment.sendInitialUpdate();
}

void ParamControl::setNatural (int v)
{
    attachment.setValueAsCompleteGesture ((float) v);
    if (onHint) onHint (index);
}

void ParamControl::beginDrag()
{
    if (! dragging)
    {
        attachment.beginGesture();
        dragging = true;
    }
}

void ParamControl::dragTo (int v)
{
    if (v != natural)
    {
        attachment.setValueAsPartOfGesture ((float) v);
        if (onHint) onHint (index);
    }
}

void ParamControl::endDrag()
{
    if (dragging)
    {
        attachment.endGesture();
        dragging = false;
    }
}

// ================================================================ Knob

Knob::Knob (juce::RangedAudioParameter& p, int i, float d) : ParamControl (p, i), diameter (d)
{
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
}

bool Knob::isSelector() const { return jx3p::params[(size_t) index].kind != jx3p::Kind::knob; }
int Knob::numPositions() const { return jx3p::params[(size_t) index].numPositions; }

float Knob::angleFor (int i, float v)
{
    const auto& p = jx3p::params[(size_t) i];
    if (p.kind == jx3p::Kind::knob)
        return -150.0f + 300.0f * v / 127.0f;
    const float spread = p.numPositions == 3 ? 45.0f : 60.0f;
    const float step = p.numPositions == 4 ? 40.0f : spread;
    return -spread + step * v;
}

void Knob::paint (juce::Graphics& g)
{
    const auto c = getLocalBounds().toFloat().getCentre();
    const float R = diameter * 0.5f;
    const float ang = juce::degreesToRadians (angleFor (index, (float) natural));
    const auto polar = [&] (float a, float r) { return juce::Point<float> (c.x + r * std::sin (a), c.y - r * std::cos (a)); };

    // --- Rim: black, knurled; the knurling rotates with the knob
    const auto skirt = juce::Rectangle<float> (diameter, diameter).withCentre (c);
    g.setColour (juce::Colour (0xff080808));
    g.fillEllipse (skirt);
    g.setColour (juce::Colour (0xff3a3935));
    for (int k = 0; k < 48; ++k)
    {
        const float a = ang + juce::MathConstants<float>::twoPi * (float) k / 48.0f;
        g.drawLine ({ polar (a, R * 0.70f), polar (a, R * 0.985f) }, 1.3f);
    }
    // fixed lighting over the rim (does NOT rotate)
    {
        juce::Graphics::ScopedSaveState ss (g);
        juce::Path clip;
        clip.addEllipse (skirt);
        g.reduceClipRegion (clip);
        juce::ColourGradient lg (juce::Colours::white.withAlpha (0.26f), skirt.getX(), skirt.getY(),
                                 juce::Colours::black.withAlpha (0.55f), skirt.getRight(), skirt.getBottom(), false);
        lg.addColour (0.38, juce::Colours::transparentWhite);
        lg.addColour (0.62, juce::Colours::transparentBlack);
        g.setGradientFill (lg);
        g.fillEllipse (skirt);
    }
    g.setColour (juce::Colours::black);
    g.drawEllipse (skirt.expanded (0.5f), 1.0f);

    // white pointer notch on the rim
    g.setColour (juce::Colour (0xfff5f3ee));
    g.drawLine ({ polar (ang, R * 0.70f), polar (ang, R * 0.99f) }, juce::jmax (2.0f, diameter * 0.06f));

    // --- Aluminium cap: lathe-turned (conical sheen), light fixed
    const float rc = R * 0.66f;
    const auto cap = juce::Rectangle<float> (rc * 2.0f, rc * 2.0f).withCentre (c);
    g.setColour (juce::Colours::black.withAlpha (0.6f));                       // the cap's shadow on the rim
    g.fillEllipse (cap.translated (0.6f, 2.2f).expanded (1.0f));
    g.setColour (juce::Colour (0xff111111));
    g.fillEllipse (cap.expanded (2.0f));

    static const juce::uint32 stops[] = { 0xfffbfaf7, 0xff9a9791, 0xffecebe6, 0xff86837d, 0xfffdfcfa,
                                          0xffa3a09a, 0xffe4e2dd, 0xff8a8781, 0xfffbfaf7 };
    constexpr int wedges = 96;
    for (int k = 0; k < wedges; ++k)
    {
        const float t = (float) k / (float) wedges;
        const float pos = t * 8.0f;
        const int s = (int) pos;
        const auto colour = juce::Colour (stops[s]).interpolatedWith (juce::Colour (stops[s + 1]), pos - (float) s);
        const float a0 = juce::degreesToRadians (25.0f) + juce::MathConstants<float>::twoPi * t;
        const float a1 = a0 + juce::MathConstants<float>::twoPi / (float) wedges + 0.01f;
        juce::Path w;
        w.addPieSegment (cap, a0, a1, 0.0f);
        g.setColour (colour);
        g.fillPath (w);
    }
    // soft centre sheen + edge
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.35f), c.x, c.y,
                                             juce::Colours::transparentWhite, c.x + rc * 0.6f, c.y, true));
    g.fillEllipse (cap);
    g.setColour (juce::Colour (0xff6b6863));
    g.drawEllipse (cap, 1.0f);

    // dark line on the cap
    g.setColour (juce::Colour (0xff45423e));
    g.drawLine ({ polar (ang, rc * 0.25f), polar (ang, rc * 0.92f) }, juce::jmax (1.6f, diameter * 0.045f));
}

void Knob::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isCommandDown() || e.mods.isAltDown())
    {
        setNatural (jx3p::params[(size_t) index].defaultValue);
        return;
    }
    beginDrag();
    dragAccum = 0.0f;
    dragStartValue = (float) natural;
}

void Knob::mouseDrag (const juce::MouseEvent& e)
{
    if (e.mods.isCommandDown() || e.mods.isAltDown())
        return;
    const float dy = (float) -e.getDistanceFromDragStartY();
    if (isSelector())
    {
        const int steps = (int) (dy / 18.0f);
        dragTo (juce::jlimit (0, numPositions() - 1, (int) dragStartValue + steps));
    }
    else
    {
        const float range = e.mods.isShiftDown() ? 900.0f : 200.0f;   // pixels for the full travel
        dragTo (juce::jlimit (0, 127, juce::roundToInt (dragStartValue + dy * 127.0f / range)));
    }
}

void Knob::mouseUp (const juce::MouseEvent&) { endDrag(); }

void Knob::mouseDoubleClick (const juce::MouseEvent&)
{
    endDrag();
    setNatural (jx3p::params[(size_t) index].defaultValue);
}

void Knob::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    wheelAccum += (w.isReversed ? -w.deltaY : w.deltaY) + w.deltaX * 0.0f;
    const float unit = isSelector() ? 0.12f : (e.mods.isShiftDown() ? 0.05f : 0.02f);
    const int steps = (int) (wheelAccum / unit);
    if (steps == 0)
        return;
    wheelAccum -= (float) steps * unit;
    const int maxV = isSelector() ? numPositions() - 1 : 127;
    setNatural (juce::jlimit (0, maxV, natural + steps));
}

// ================================================================ SlideSwitch

SlideSwitch::SlideSwitch (juce::RangedAudioParameter& p, int i) : ParamControl (p, i)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void SlideSwitch::paint (juce::Graphics& g)
{
    const int n = jx3p::params[(size_t) index].numPositions;
    const float h = n == 2 ? slotH2 : 56.0f;
    const auto slot = juce::Rectangle<float> (slotW, h).withCentre (getLocalBounds().toFloat().getCentre());

    // recessed slot
    g.setColour (juce::Colour (0xff030303));
    g.fillRoundedRectangle (slot, 3.0f);
    g.setColour (juce::Colour (0xff2a2928));
    g.drawRoundedRectangle (slot, 3.0f, 1.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colours::black, slot.getX(), slot.getY(),
                                             juce::Colours::transparentBlack, slot.getX(), slot.getY() + 6.0f, false));
    g.fillRoundedRectangle (slot.reduced (1.0f), 2.5f);
    g.setColour (juce::Colours::white.withAlpha (0.12f));
    g.drawHorizontalLine ((int) slot.getBottom() + 1, slot.getX() + 2.0f, slot.getRight() - 2.0f);

    // slider
    const float travel = h - 20.0f;
    const auto lever = juce::Rectangle<float> (16.0f, 16.0f)
                           .withPosition (slot.getX() + 2.0f, slot.getY() + 2.0f + travel * (float) natural / (float) (n - 1));
    g.setColour (juce::Colours::black.withAlpha (0.75f));
    g.fillRoundedRectangle (lever.translated (0.0f, 3.0f), 2.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfffbfaf8), lever.getX(), lever.getY(),
                                             juce::Colour (0xff7d7a75), lever.getX(), lever.getBottom(), false));
    g.fillRoundedRectangle (lever, 2.0f);
    g.setColour (juce::Colours::black.withAlpha (0.22f));
    for (float y = lever.getY() + 2.5f; y < lever.getBottom() - 1.0f; y += 2.2f)
        g.drawHorizontalLine ((int) y, lever.getX() + 1.0f, lever.getRight() - 1.0f);
    g.setColour (juce::Colours::white);
    g.drawHorizontalLine ((int) lever.getY(), lever.getX() + 1.5f, lever.getRight() - 1.5f);
}

void SlideSwitch::mouseDown (const juce::MouseEvent& e)
{
    const int n = jx3p::params[(size_t) index].numPositions;
    if (e.mods.isCommandDown() || e.mods.isAltDown())
        setNatural (jx3p::params[(size_t) index].defaultValue);
    else
        setNatural ((natural + 1) % n);   // every click toggles, including fast double clicks
}

void SlideSwitch::mouseDoubleClick (const juce::MouseEvent&) {}   // two clicks = toggle twice

void SlideSwitch::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    const int n = jx3p::params[(size_t) index].numPositions;
    if (std::abs (w.deltaY) > 0.05f)
        setNatural (juce::jlimit (0, n - 1, natural + (w.deltaY > 0 ? -1 : 1)));
}

// ================================================================ CapButton

void CapButton::flash (int ms)
{
    flashUntil = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
    led = true;
    repaint();
    startTimer (40);
}

void CapButton::setBlinking (bool b)
{
    blinking = b;
    blinkPhase = b;
    if (b) startTimer (250);
    else { stopTimer(); led = false; }
    repaint();
}

void CapButton::timerCallback()
{
    if (blinking)
    {
        blinkPhase = ! blinkPhase;
        repaint();
        return;
    }
    if (juce::Time::getMillisecondCounter() >= flashUntil)
    {
        led = false;
        stopTimer();
        repaint();
    }
}

void CapButton::mouseUp (const juce::MouseEvent& e)
{
    down = false;
    repaint();
    if (getLocalBounds().contains (e.getPosition()) && onClick)
        onClick();
}

void CapButton::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    // recess
    g.setColour (juce::Colour (0xff050505));
    g.fillRoundedRectangle (b, 4.0f);
    g.setColour (juce::Colours::white.withAlpha (0.1f));
    g.drawHorizontalLine ((int) b.getBottom() - 1, b.getX() + 3.0f, b.getRight() - 3.0f);

    auto cap = b.reduced (3.0f, 3.0f).withTrimmedBottom (2.0f);
    if (down) cap = cap.translated (0.0f, 1.5f);

    g.setColour (juce::Colours::black.withAlpha (0.8f));
    g.fillRoundedRectangle (cap.translated (0.0f, down ? 1.0f : 3.0f), 2.5f);

    juce::ColourGradient cg (juce::Colour (0xfffdfcfa), cap.getX(), cap.getY(), juce::Colour (0xff8d8a84), cap.getX(), cap.getBottom(), false);
    cg.addColour (0.09, juce::Colour (0xffe2e0db));
    cg.addColour (0.55, juce::Colour (0xffcecbc5));
    cg.addColour (0.90, juce::Colour (0xffb4b1ab));
    g.setGradientFill (cg);
    g.fillRoundedRectangle (cap, 2.5f);
    if (down) { g.setColour (juce::Colours::black.withAlpha (0.07f)); g.fillRoundedRectangle (cap, 2.5f); }

    // brushed (vertical hairlines)
    g.setColour (juce::Colours::white.withAlpha (0.07f));
    for (float x = cap.getX() + 1.0f; x < cap.getRight(); x += 2.3f)
        g.drawVerticalLine ((int) x, cap.getY() + 1.0f, cap.getBottom() - 1.0f);
    g.setColour (juce::Colours::white);
    g.drawHorizontalLine ((int) cap.getY(), cap.getX() + 2.0f, cap.getRight() - 2.0f);
    g.setColour (juce::Colours::black.withAlpha (0.25f));
    g.drawHorizontalLine ((int) cap.getBottom() - 1, cap.getX() + 2.0f, cap.getRight() - 2.0f);

    // LED window in the upper third
    const auto win = juce::Rectangle<float> (cap.getWidth() * 0.32f, 7.0f).withCentre ({ cap.getCentreX(), cap.getY() + 9.5f });
    const bool lit = blinking ? blinkPhase : led;
    if (lit)
    {
        for (int k = 4; k >= 1; --k)
        {
            g.setColour (col::led.withAlpha (0.10f));
            g.fillRoundedRectangle (win.expanded ((float) k * 3.0f), 4.0f + (float) k);
        }
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfffff1cf), win.getCentreX(), win.getY() + 2.0f,
                                                 juce::Colour (0xffe3290f), win.getRight(), win.getBottom(), true));
    }
    else
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2a0906), win.getX(), win.getY(), juce::Colour (0xff5c1c13), win.getX(), win.getBottom(), false));
    g.fillRoundedRectangle (win, 1.5f);
    g.setColour (juce::Colours::white.withAlpha (0.6f));
    g.drawHorizontalLine ((int) win.getBottom() + 1, win.getX(), win.getRight());
}
} // namespace ui
