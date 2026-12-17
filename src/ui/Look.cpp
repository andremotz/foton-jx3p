#include "Look.h"

namespace ui
{
juce::Font font (float size, bool bold)
{
   #if JUCE_MAC
    const juce::String face ("Helvetica Neue");
   #elif JUCE_WINDOWS
    const juce::String face ("Arial");
   #else
    const juce::String face (juce::Font::getDefaultSansSerifFontName());
   #endif
    return juce::Font (juce::FontOptions (face, size, bold ? juce::Font::bold : juce::Font::plain));
}

static const juce::Image& grainTile()
{
    static const juce::Image img = []
    {
        constexpr int n = 192;
        juce::Image im (juce::Image::ARGB, n, n, true);
        juce::Random rnd (0x3b0f);
        juce::Image::BitmapData bd (im, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < n; ++y)
            for (int x = 0; x < n; ++x)
            {
                // two octaves: fine grain + slightly coarser blotches
                const float fine = rnd.nextFloat();
                const float coarse = 0.5f + 0.5f * std::sin ((float) x * 0.21f + (float) y * 0.13f + rnd.nextFloat() * 1.3f);
                const float v = fine * 0.8f + coarse * 0.2f;
                const auto a = (juce::uint8) juce::jlimit (0, 255, (int) ((v - 0.40f) * 70.0f));
                bd.setPixelColour (x, y, juce::Colour::fromRGBA (255, 255, 255, a));
            }
        return im;
    }();
    return img;
}

void fillGrain (juce::Graphics& g, juce::Rectangle<float> area, float opacity)
{
    juce::Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (area.getSmallestIntegerContainer());
    g.setTiledImageFill (grainTile(), 0, 0, opacity * 0.55f);
    g.fillRect (area);
}

void paintRedBar (juce::Graphics& g, juce::Rectangle<float> r, float corner)
{
    g.setGradientFill (juce::ColourGradient (col::stripeHi, r.getX(), r.getY(), col::stripeLo, r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, corner);
    fillGrain (g, r, 0.6f);
    g.setColour (juce::Colours::white.withAlpha (0.16f));
    g.drawHorizontalLine ((int) r.getY(), r.getX() + corner, r.getRight() - corner);
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.drawHorizontalLine ((int) r.getBottom(), r.getX(), r.getRight());
}

bool drawGlyph (juce::Graphics& g, const juce::String& name, juce::Point<float> c, float scale, juce::Colour colour)
{
    static const std::map<juce::String, juce::String> glyphs {
        { "Saw",      "M-5,3 L4,-3 L4,3" },
        { "Pulse",    "M-5,3 V-3 H-2 V3 H5" },
        { "Square",   "M-5,3 V-3 H0 V3 H5" },
        { "Sine",     "M-5,0 Q-2.5,-7 0,0 T5,0" },
        { "Normal",   "M-6,3 L-3,-3 L0,0 H3 L6,3" },
        { "Inverted", "M-6,-3 L-3,3 L0,0 H3 L6,-3" },
        { "ENV",      "M-6,3 L-3,-3 L0,0 H3 L6,3" },
        { "Gate",     "M-6,3 V-3 H4 V3 H6" },
    };
    const auto it = glyphs.find (name);
    if (it == glyphs.end())
        return false;

    auto p = juce::Drawable::parseSVGPath (it->second);
    p.applyTransform (juce::AffineTransform::scale (scale).translated (c));
    g.setColour (colour);
    g.strokePath (p, juce::PathStrokeType (1.25f * std::sqrt (scale), juce::PathStrokeType::mitered, juce::PathStrokeType::butt));
    return true;
}

void knobShadow (juce::Graphics& g, juce::Point<float> c, float d)
{
    // soft ellipses instead of an image convolution: fast enough for the background cache
    for (int k = 0; k < 10; ++k)
    {
        const float t = (float) k / 9.0f;
        const float grow = d * (0.62f - 0.12f * t);
        g.setColour (juce::Colours::black.withAlpha (0.055f + 0.05f * t));
        g.fillEllipse (juce::Rectangle<float> (grow * 2.0f, grow * 2.0f * 0.96f).withCentre (c.translated (d * 0.09f, d * 0.22f)));
    }
}

void rectShadow (juce::Graphics& g, juce::Rectangle<float> r, float corner, float radius, juce::Point<int> offset, float alpha)
{
    juce::Path p;
    p.addRoundedRectangle (r, corner);
    juce::DropShadow (juce::Colours::black.withAlpha (alpha), (int) radius, offset).drawForPath (g, p);
}

void drawScale (juce::Graphics& g, juce::Point<float> c, float rIn, float rOut, float rLong)
{
    g.setColour (col::print);
    for (int i = 0; i <= 10; ++i)
    {
        const float a = juce::degreesToRadians (-150.0f + 30.0f * (float) i);
        const bool big = i % 5 == 0;
        const float r2 = big ? rLong : rOut;
        g.drawLine (c.x + rIn * std::sin (a), c.y - rIn * std::cos (a), c.x + r2 * std::sin (a), c.y - r2 * std::cos (a), big ? 1.6f : 1.1f);
    }
}

void printText (juce::Graphics& g, const juce::String& s, juce::Rectangle<float> r, juce::Justification j,
                float size, bool bold, juce::Colour colour)
{
    g.setFont (font (size, bold));
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.drawText (s, r.translated (0.0f, 0.8f), j, false);
    g.setColour (colour);
    g.drawText (s, r, j, false);
}

void drawArrow (juce::Graphics& g, juce::Point<float> a, juce::Point<float> b, float thickness)
{
    g.setColour (col::line);
    juce::Path p;
    p.addArrow ({ a, b }, thickness, thickness * 5.0f, thickness * 5.0f);
    g.fillPath (p);
}

// ---------------------------------------------------------------- FlatLook

FlatLook::FlatLook()
{
    setColour (juce::ComboBox::backgroundColourId, col::field);
    setColour (juce::ComboBox::textColourId, juce::Colour (0xffe8e8e8));
    setColour (juce::ComboBox::outlineColourId, juce::Colours::transparentBlack);
    setColour (juce::ComboBox::arrowColourId, juce::Colour (0xffbbbbbb));
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff2a2b2e));
    setColour (juce::PopupMenu::textColourId, juce::Colour (0xffe8e8e8));
    setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff3a3c40));
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::PopupMenu::headerTextColourId, juce::Colour (0xff9a9a9a));
    setColour (juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
    setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff34363a));
    setColour (juce::TextButton::textColourOffId, juce::Colour (0xffdddddd));
    setColour (juce::TextButton::textColourOnId, col::accent);
    setColour (juce::AlertWindow::backgroundColourId, juce::Colour (0xff2a2b2e));
    setColour (juce::AlertWindow::textColourId, juce::Colour (0xffe8e8e8));
    setColour (juce::TextEditor::backgroundColourId, col::field);
    setColour (juce::TextEditor::textColourId, juce::Colours::white);
    setColour (juce::TextEditor::outlineColourId, juce::Colour (0xff44464a));
    setColour (juce::TextEditor::focusedOutlineColourId, col::accent);
}

juce::Font FlatLook::getComboBoxFont (juce::ComboBox&) { return font (14.0f, false); }
juce::Font FlatLook::getTextButtonFont (juce::TextButton&, int) { return font (14.0f, false); }
juce::Font FlatLook::getPopupMenuFont() { return font (14.0f, false); }

void FlatLook::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    const auto r = juce::Rectangle<float> ((float) w, (float) h);
    g.setColour (box.findColour (juce::ComboBox::backgroundColourId).brighter (box.isMouseOver (true) ? 0.08f : 0.0f));
    g.fillRoundedRectangle (r, 6.0f);
    juce::Path arrow;
    const float cx = (float) w - 14.0f, cy = (float) h * 0.5f;
    arrow.addTriangle (cx - 4.0f, cy - 2.0f, cx + 4.0f, cy - 2.0f, cx, cy + 3.0f);
    g.setColour (box.findColour (juce::ComboBox::arrowColourId));
    g.fillPath (arrow);
}

void FlatLook::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    if (over || down || b.getToggleState())
    {
        g.setColour (juce::Colour (0xff34363a).brighter (down ? 0.1f : 0.0f));
        g.fillRoundedRectangle (b.getLocalBounds().toFloat(), 6.0f);
    }
}
} // namespace ui
