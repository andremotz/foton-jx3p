#include "Panel.h"
#include "../PluginProcessor.h"
#include "../MidiMapping.h"

namespace ui
{
namespace
{
constexpr float knobD = 46.0f;   // rotary knobs
constexpr float selD = 54.0f;    // selectors (larger on the PG-200)

// columns and rows (centres)
constexpr float xD1 = 120.0f, xD2a = 278.0f, xD2b = 398.0f;
constexpr float xF1 = 535.0f, xF2 = 650.0f, xA = 785.0f;
constexpr float y1 = 112.0f, y2 = 222.0f, y3 = 322.0f, y4 = 428.0f, y5 = 566.0f;
constexpr float xSep1 = 212.0f, xSep2 = 470.0f, xSep3 = 718.0f;
constexpr float stripeTop = 12.0f, stripeH = 26.0f;
constexpr float cheek = 22.0f;
} // namespace

Panel::Panel (FotonJX3PProcessor& p) : proc (p)
{
    setOpaque (true);

    // DCO-1
    addKnob ("dco1_range", xD1, y1, selD);
    addKnob ("dco1_waveform", xD1, y2, selD);
    addSwitch ("dco1_fmod_lfo", xD1 - 28.0f, y3 + 6.0f);
    addSwitch ("dco1_fmod_env", xD1 + 28.0f, y3 + 6.0f);
    // DCO-2
    addKnob ("dco2_range", xD2a, y1, selD);
    addKnob ("dco2_tune", xD2b, y1, knobD);
    addKnob ("dco2_waveform", xD2a, y2, selD);
    addKnob ("dco2_fine", xD2b, y2, knobD);
    addKnob ("dco2_crossmod", xD2a, y3, selD);
    addSwitch ("dco2_fmod_lfo", xD2b - 34.0f, y3 + 6.0f);
    addSwitch ("dco2_fmod_env", xD2b + 12.0f, y3 + 6.0f);
    // DCO modulation (below DCO-1/DCO-2, without a heading of its own, as on the PG-200)
    addKnob ("dco_lfo_depth", xD1, y4, knobD);
    addKnob ("dco_env_depth", xD2a, y4, knobD);
    addSwitch ("dco_env_polarity", xD2b - 12.0f, y4 - 4.0f);
    // VCF
    addKnob ("vcf_source_mix", xF1, y1, knobD);
    addKnob ("vcf_hpf", xF2, y1, knobD);
    addKnob ("vcf_cutoff", xF1, y2, knobD);
    addKnob ("vcf_resonance", xF2, y2, knobD);
    addKnob ("vcf_lfo_mod", xF1, y3, knobD);
    addKnob ("vcf_env_mod", xF2, y3, knobD);
    addKnob ("vcf_pitch_follow", xF1, y4, knobD);
    addSwitch ("vcf_env_polarity", xF2 - 8.0f, y4 - 4.0f);
    // VCA + Chorus
    addSwitch ("vca_mode", xA - 14.0f, y1 - 14.0f);
    addKnob ("vca_level", xA, y2, knobD);
    addSwitch ("chorus", xA - 14.0f, y4 - 4.0f);
    // LFO + Envelope
    addKnob ("lfo_waveform", 112.0f, y5, selD);
    addKnob ("lfo_delay", 238.0f, y5, knobD);
    addKnob ("lfo_rate", 350.0f, y5, knobD);
    addKnob ("env_attack", 500.0f, y5, knobD);
    addKnob ("env_decay", 610.0f, y5, knobD);
    addKnob ("env_sustain", 720.0f, y5, knobD);
    addKnob ("env_release", 830.0f, y5, knobD);

    for (auto* b : { &manual, &write })
    {
        addAndMakeVisible (b);
        b->onHint = [this] (const juce::String& s) { if (onTextHint) onTextHint (s); };
    }
    manual.setBounds (juce::Rectangle<int> (68, 56).withCentre ({ 975, (int) y5 + 6 }));
    write.setBounds (juce::Rectangle<int> (68, 56).withCentre ({ 1085, (int) y5 + 6 }));
    manual.onClick = [this] { if (onManual) onManual(); };
    write.onClick = [this] { if (onWrite) onWrite(); };
}

void Panel::addKnob (const char* id, float x, float y, float d)
{
    const int i = jx3p::paramIndexForId (id);
    jassert (i >= 0);
    auto* k = knobs.add (new Knob (*proc.param (i), i, d));
    const int box = (int) d + (jx3p::params[(size_t) i].kind == jx3p::Kind::knob ? 24 : 40);
    k->setBounds (juce::Rectangle<int> (box, box).withCentre ({ juce::roundToInt (x), juce::roundToInt (y) }));
    k->onHint = [this] (int idx) { if (onParamHint) onParamHint (idx); };
    addAndMakeVisible (k);
    knobPos.add ({ i, { x, y } });
}

void Panel::addSwitch (const char* id, float x, float y)
{
    const int i = jx3p::paramIndexForId (id);
    jassert (i >= 0);
    auto* s = switches.add (new SlideSwitch (*proc.param (i), i));
    s->setBounds (juce::Rectangle<int> (26, 48).withCentre ({ juce::roundToInt (x), juce::roundToInt (y) }));
    s->onHint = [this] (int idx) { if (onParamHint) onParamHint (idx); };
    addAndMakeVisible (s);
    switchPos.add ({ i, { x, y } });
}

// ---------------------------------------------------------------- background (cached)

void Panel::paint (juce::Graphics& g)
{
    const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
    if (cache.isNull() || std::abs (scale - cacheScale) > 0.01f)
    {
        cacheScale = scale;
        cache = juce::Image (juce::Image::RGB, juce::jmax (1, juce::roundToInt (width * scale)),
                             juce::jmax (1, juce::roundToInt (height * scale)), true);
        juce::Graphics cg (cache);
        cg.addTransform (juce::AffineTransform::scale (scale));
        paintStatic (cg);
    }
    g.drawImageTransformed (cache, juce::AffineTransform::scale (1.0f / cacheScale));
}

void Panel::paintStatic (juce::Graphics& g)
{
    const auto all = juce::Rectangle<float> ((float) width, (float) height);

    // base surface with soft light from above
    g.setGradientFill (juce::ColourGradient (col::panelTop, 0, 0, col::panelBot, 0, (float) height, false));
    g.fillRect (all);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.07f), width * 0.45f, 0.0f,
                                             juce::Colours::transparentWhite, width * 0.45f, height * 0.75f, true));
    g.fillRect (all);
    fillGrain (g, all);

    // side cheeks of the case
    for (float x : { 0.0f, (float) width - cheek })
    {
        juce::ColourGradient cg (juce::Colour (0xff060606), x, 0, juce::Colour (0xff050505), x + cheek, 0, false);
        cg.addColour (0.35, juce::Colour (0xff2b2a29));
        cg.addColour (0.60, juce::Colour (0xff1a1918));
        g.setGradientFill (cg);
        g.fillRect (x, 0.0f, cheek, (float) height);
    }

    const auto inner = all.withTrimmedLeft (cheek).withTrimmedRight (cheek);

    // red stripe at the top with the section titles, red stripe at the bottom
    paintRedBar (g, inner.withY (stripeTop).withHeight (stripeH), 0.0f);
    paintRedBar (g, inner.withY ((float) height - 34.0f).withHeight (18.0f), 0.0f);
    const auto title = [&] (const char* t, float x0, float x1)
    { printText (g, t, { x0, stripeTop, x1 - x0, stripeH }, juce::Justification::centred, 15.0f, true, juce::Colours::white); };
    title ("DCO-1", cheek, xSep1);
    title ("DCO-2", xSep1, xSep2);
    title ("VCF", xSep2, xSep3);
    title ("VCA", xSep3, 860.0f);

    // separator lines
    g.setColour (col::line.withAlpha (0.85f));
    g.fillRect (xSep1, stripeTop + stripeH + 12.0f, 1.6f, 330.0f - stripeTop);
    g.fillRect (xSep2, stripeTop + stripeH + 12.0f, 1.6f, y4 + 40.0f - stripeTop - stripeH);
    g.fillRect (xSep3, stripeTop + stripeH + 12.0f, 1.6f, y4 + 40.0f - stripeTop - stripeH);
    g.fillRect (425.0f, 490.0f, 1.6f, 118.0f);   // LFO | Envelope

    // Freq Mod connections: both LFO switches -> LFO knob, both ENV switches -> ENV knob
    {
        const float yl = y3 + 46.0f;
        g.drawLine (xD1 - 28.0f, y3 + 30.0f, xD1 - 28.0f, yl, 1.5f);
        g.drawLine (xD1 + 28.0f, y3 + 30.0f, xD1 + 28.0f, yl, 1.5f);
        g.drawLine (xD2b - 34.0f, y3 + 30.0f, xD2b - 34.0f, yl, 1.5f);
        g.drawLine (xD2b + 12.0f, y3 + 30.0f, xD2b + 12.0f, yl, 1.5f);
        g.drawLine (xD1 - 28.0f, yl, xD2b + 12.0f, yl, 1.5f);
        g.drawLine (xD1, yl, xD1, y4 - 56.0f, 1.5f);
        g.drawLine (xD2a, yl, xD2a, y4 - 56.0f, 1.5f);
    }
    // polarity arrows
    drawArrow (g, { xD2b - 22.0f, y4 + 4.0f }, { xD2a + 36.0f, y4 + 4.0f });
    drawArrow (g, { xF2 - 8.0f, y4 - 30.0f }, { xF2 - 8.0f, y3 + 50.0f });

    // sub-headings (white, no bar – as on the PG-200)
    printText (g, "Freq Mod", { xD1 - 60.0f, y3 - 52.0f, 120.0f, 16.0f }, juce::Justification::centred, 13.0f);
    printText (g, "Freq Mod", { xD2b - 71.0f, y3 - 52.0f, 120.0f, 16.0f }, juce::Justification::centred, 13.0f);
    printText (g, "Chorus", { xA - 50.0f, y4 - 58.0f, 100.0f, 18.0f }, juce::Justification::centred, 15.0f);
    printText (g, "LFO", { 40.0f, 480.0f, 360.0f, 20.0f }, juce::Justification::centred, 16.0f);
    printText (g, "Envelope", { 445.0f, 480.0f, 440.0f, 20.0f }, juce::Justification::centred, 16.0f);
    printText (g, "Manual", { 935.0f, y5 - 52.0f, 80.0f, 16.0f }, juce::Justification::centred, 13.0f);
    printText (g, "Write", { 1045.0f, y5 - 52.0f, 80.0f, 16.0f }, juce::Justification::centred, 13.0f);

    // shadows and legends of the controls
    for (int k = 0; k < knobs.size(); ++k)
        paintKnobPrint (g, *knobs[k], knobPos[k].c);
    for (int k = 0; k < switches.size(); ++k)
        paintSwitchPrint (g, *switches[k], switchPos[k].c);
    for (auto* b : { &manual, &write })
        rectShadow (g, b->getBounds().toFloat(), 4.0f, 6.0f, { 1, 4 }, 0.7f);

    // logotype at the top right (placeholder "FotonJX3P", not a manufacturer logo)
    {
        const float lx = 885.0f, ly = 64.0f;
        juce::Path para;   // red parallelogram bar as on the original
        para.startNewSubPath (lx + 40.0f, ly);
        para.lineTo (lx + 280.0f, ly);
        para.lineTo (lx + 250.0f, ly + 34.0f);
        para.lineTo (lx + 10.0f, ly + 34.0f);
        para.closeSubPath();
        g.setColour (col::stripe.darker (0.15f));
        g.fillPath (para);
        {
            juce::Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (para);
            fillGrain (g, para.getBounds(), 0.6f);
        }
        printText (g, "Programmer", { lx + 150.0f, ly - 26.0f, 140.0f, 18.0f }, juce::Justification::centredRight, 14.0f);

        printText (g, "foton", { lx + 6.0f, ly + 52.0f, 200.0f, 30.0f }, juce::Justification::centredLeft, 30.0f, true);

        juce::GlyphArrangement ga;
        ga.addLineOfText (font (118.0f, true).withExtraKerningFactor (0.02f), "JX3P", lx, ly + 190.0f);
        juce::Path text;
        ga.createPath (text);
        text.applyTransform (juce::AffineTransform::shear (-0.12f, 0.0f).translated (24.0f, 0.0f));
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.strokePath (text, juce::PathStrokeType (2.6f), juce::AffineTransform::translation (0.0f, 1.5f));
        g.setColour (juce::Colour (0xffdedbd4));
        g.strokePath (text, juce::PathStrokeType (2.2f));

        printText (g, "MIDI PROGRAMMER FOR JX-3P", { lx, ly + 206.0f, 285.0f, 16.0f }, juce::Justification::centredLeft, 11.0f);
    }
}

void Panel::paintKnobPrint (juce::Graphics& g, const Knob& k, juce::Point<float> c)
{
    const int i = k.getParamIndex();
    const auto& p = jx3p::params[(size_t) i];
    const float R = k.getDiameter() * 0.5f;

    knobShadow (g, c, k.getDiameter());

    // label above the knob; the Freq Mod knobs below the DCOs only say LFO/ENV
    juce::String label = p.label;
    printText (g, label, { c.x - 70.0f, c.y - R - (p.kind == jx3p::Kind::knob ? 32.0f : 40.0f), 140.0f, 16.0f },
               juce::Justification::centred, 13.0f);

    const auto polar = [&] (float deg, float r)
    {
        const float a = juce::degreesToRadians (deg);
        return juce::Point<float> (c.x + r * std::sin (a), c.y - r * std::cos (a));
    };

    if (p.kind == jx3p::Kind::knob)
    {
        drawScale (g, c, R + 3.0f, R + 9.0f, R + 13.0f);
        const juce::String lo = *p.endLow ? p.endLow : (p.bipolar ? "-" : "0");
        const juce::String hi = *p.endHigh ? p.endHigh : (p.bipolar ? "+" : "10");
        const float wEnd = *p.endLow ? 46.0f : 24.0f;
        if (p.markAt < 0.0f)
        {
            printText (g, lo, { c.x - R - wEnd * 0.5f + 2.0f, c.y + R + 6.0f, wEnd, 13.0f }, juce::Justification::centred, 10.5f, false);
            printText (g, hi, { c.x + R - wEnd * 0.5f - 2.0f, c.y + R + 6.0f, wEnd, 13.0f }, juce::Justification::centred, 10.5f, false);
        }
        else   // Pitch Follow: only the "100%" mark
        {
            const auto m = polar (-150.0f + 300.0f * p.markAt, R + 16.0f);
            printText (g, p.markLabel, { m.x, m.y - 7.0f, 40.0f, 14.0f }, juce::Justification::centredLeft, 10.5f, false);
        }
    }
    else
    {
        // detent points with glyph or text
        for (int s = 0; s < p.numPositions; ++s)
        {
            const float a = Knob::angleFor (i, (float) s);
            g.setColour (col::print);
            g.drawLine ({ polar (a, R + 3.0f), polar (a, R + 8.0f) }, 1.6f);
            auto pos = polar (a, R + 19.0f);
            const juce::String name = p.positions[s];
            if (! drawGlyph (g, name, pos, 1.0f))
            {
                const juce::String shown = name == "Fast Random" ? "F.Rnd" : name;
                const float w = 60.0f;
                const auto j = a < -5.0f ? juce::Justification::centredRight
                                         : a > 5.0f ? juce::Justification::centredLeft : juce::Justification::centred;
                const float x = j == juce::Justification::centredRight ? pos.x - w + 8.0f
                              : j == juce::Justification::centredLeft ? pos.x - 8.0f : pos.x - w * 0.5f;
                printText (g, shown, { x, pos.y - 7.0f, w, 14.0f }, j, 10.5f, true);
            }
        }
    }
}

void Panel::paintSwitchPrint (juce::Graphics& g, const SlideSwitch& s, juce::Point<float> c, bool)
{
    const int i = s.getParamIndex();
    const auto& p = jx3p::params[(size_t) i];
    const auto id = juce::String (p.id);

    // small legend above the switch (LFO / ENV for Freq Mod; Mode for the VCA)
    if (id.contains ("fmod"))
        printText (g, id.endsWith ("lfo") ? "LFO" : "ENV", { c.x - 24.0f, c.y - 39.0f, 48.0f, 14.0f }, juce::Justification::centred, 11.5f);
    else if (id == "vca_mode")
        printText (g, "Mode", { c.x - 30.0f, c.y - 44.0f, 60.0f, 16.0f }, juce::Justification::centred, 13.0f);

    rectShadow (g, juce::Rectangle<float> (SlideSwitch::slotW, SlideSwitch::slotH2).withCentre (c), 3.0f, 4.0f, { 0, 2 }, 0.5f);

    // positions to the right of the slot; for paired Freq Mod switches only on the right one
    const bool leftOfPair = id == "dco1_fmod_lfo" || id == "dco2_fmod_lfo";
    if (leftOfPair)
        return;
    const float yTop = c.y - SlideSwitch::slotH2 * 0.5f + 10.0f, yBot = c.y + SlideSwitch::slotH2 * 0.5f - 10.0f;
    float x = c.x + SlideSwitch::slotW * 0.5f + 6.0f;
    if (id.contains ("fmod"))   // between the two switches, as on the PG-200
        x = c.x + SlideSwitch::slotW * 0.5f + 4.0f;
    for (int k = 0; k < p.numPositions; ++k)
    {
        const float y = k == 0 ? yTop : yBot;
        const juce::String name = p.positions[k];
        if (drawGlyph (g, name, { x + 8.0f, y }, 1.15f))
        {
            if (name == "ENV" || name == "Gate")
                printText (g, name, { x + 18.0f, y - 7.0f, 40.0f, 14.0f }, juce::Justification::centredLeft, 10.5f);
        }
        else
            printText (g, name, { x, y - 7.0f, 40.0f, 14.0f }, juce::Justification::centredLeft, 10.5f);
    }
}
} // namespace ui
