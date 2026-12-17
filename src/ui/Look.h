#pragma once
// Design language from the internal (unpublished) UI specification, §4, and its
// HTML prototype: black grained panel, red bars, light fixed from the top left,
// soft shadows, aluminium caps, silver buttons.

#include <juce_gui_basics/juce_gui_basics.h>

namespace ui
{
namespace col
{
    const juce::Colour panel      { 0xff1b1a19 };
    const juce::Colour panelTop   { 0xff232221 };
    const juce::Colour panelBot   { 0xff161514 };
    const juce::Colour stripe     { 0xffb8301a };
    const juce::Colour stripeHi   { 0xffcf3d25 };
    const juce::Colour stripeLo   { 0xff9a2612 };
    const juce::Colour line       { 0xffd8d4cc };
    const juce::Colour text       { 0xffe9e6df };
    const juce::Colour print      { 0xfff1eee8 };   // scales and glyphs
    const juce::Colour bar        { 0xff26272a };   // top bar (flat)
    const juce::Colour foot       { 0xff1a1b1e };   // footer (flat)
    const juce::Colour field      { 0xff18191b };
    const juce::Colour accent     { 0xffe0492f };
    const juce::Colour led        { 0xffff3b22 };
    const juce::Colour ok         { 0xff58c27d };
}

juce::Font font (float size, bool bold = true);

/** UTF-8 literal -> juce::String (juce::String (const char*) expects ASCII). */
inline juce::String T (const char* utf8) { return juce::String::fromUTF8 (utf8); }

/** Grain as in the prototype (feTurbulence): white noise at low opacity, tiled. */
void fillGrain (juce::Graphics&, juce::Rectangle<float> area, float opacity = 1.0f);

/** Printed red surface (bars, stripes) with grain and a highlight edge. */
void paintRedBar (juce::Graphics&, juce::Rectangle<float> r, float corner = 1.5f);

/** Glyphs from the prototype (Saw, Pulse, Square, Sine, Normal, Inverted, ENV, Gate),
    centred at c, width ~12 * scale. Returns false if there is no such glyph. */
bool drawGlyph (juce::Graphics&, const juce::String& name, juce::Point<float> c, float scale = 1.0f,
                juce::Colour colour = col::print);

/** Soft shadow of a circle (light from the top left -> shadow towards the bottom right). */
void knobShadow (juce::Graphics&, juce::Point<float> c, float diameter);
void rectShadow (juce::Graphics&, juce::Rectangle<float> r, float corner, float radius, juce::Point<int> offset, float alpha);

/** Ring of ticks: 11 ticks (0, 5, 10 longer) over 300°, as on the PG-200. */
void drawScale (juce::Graphics&, juce::Point<float> c, float rInner, float rOuter, float rLong);

/** Text with a slight print shadow. */
void printText (juce::Graphics&, const juce::String&, juce::Rectangle<float>, juce::Justification,
                float size, bool bold = true, juce::Colour = col::text);

/** Arrow from a to b (head at b). */
void drawArrow (juce::Graphics&, juce::Point<float> a, juce::Point<float> b, float thickness = 1.5f);

/** Flat control look for the top bar and footer. */
class FlatLook : public juce::LookAndFeel_V4
{
public:
    FlatLook();
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override;
    juce::Font getPopupMenuFont() override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int, int, int, int, juce::ComboBox&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
};
} // namespace ui
