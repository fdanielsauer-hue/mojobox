#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "BinaryData.h"

// Gemeinsame Farben, Schriften und das Zeichnen der Drehknoepfe (geraendeltes Metall
// mit Skalenstrichen). Alles wird mit JUCE gezeichnet, es gibt keine Bilddateien.
namespace MojoColours
{
    inline const juce::Colour ink      { 0xff1b1b1c };   // feine schwarze Beschriftung
    inline const juce::Colour inkSoft  { 0xff3a3a3c };
    inline const juce::Colour engraveHi { 0x8cffffff };  // Lichtkante unter Gravuren
    inline const juce::Colour caseBlack { 0xff121212 };
    inline const juce::Colour redScale { 0xffb3241c };
}

class MojoLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    MojoLookAndFeel()
    {
        script   = juce::Typeface::createSystemTypefaceFor (BinaryData::YellowtailRegular_ttf, BinaryData::YellowtailRegular_ttfSize);
        sans     = juce::Typeface::createSystemTypefaceFor (BinaryData::BarlowSemiCondensedMedium_ttf, BinaryData::BarlowSemiCondensedMedium_ttfSize);
        sansBold = juce::Typeface::createSystemTypefaceFor (BinaryData::BarlowSemiCondensedSemiBold_ttf, BinaryData::BarlowSemiCondensedSemiBold_ttfSize);
        setDefaultSansSerifTypeface (sans);

        setColour (juce::BubbleComponent::backgroundColourId, juce::Colour (0xf01c1c1c));
        setColour (juce::BubbleComponent::outlineColourId, juce::Colour (0xff6d6d6d));
        setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xf01c1c1c));
        setColour (juce::TooltipWindow::textColourId, juce::Colour (0xffe9e4d6));
        setColour (juce::TooltipWindow::outlineColourId, juce::Colour (0xff6d6d6d));
    }

    juce::Font labelFont (float height, bool bold = false, float kerning = 0.08f) const
    {
        return juce::Font (juce::FontOptions (bold ? sansBold : sans).withHeight (height).withKerningFactor (kerning));
    }

    juce::Font scriptFont (float height) const
    {
        return juce::Font (juce::FontOptions (script).withHeight (height));
    }

    juce::Font getSliderPopupFont (juce::Slider&) override { return labelFont (14.0f, true, 0.02f); }
    int getSliderPopupPlacement (juce::Slider&) override { return juce::BubbleComponent::above; }

    void drawBubble (juce::Graphics& g, juce::BubbleComponent&, const juce::Point<float>&, const juce::Rectangle<float>& body) override
    {
        g.setColour (juce::Colour (0xf01c1c1c));
        g.fillRoundedRectangle (body, 3.0f);
        g.setColour (juce::Colour (0xff6d6d6d));
        g.drawRoundedRectangle (body.reduced (0.5f), 3.0f, 1.0f);
    }

    void setComponentEffectForBubbleComponent (juce::BubbleComponent& b) override { b.setComponentEffect (nullptr); }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float a0, float a1, juce::Slider& s) override
    {
        using namespace juce;
        const auto area = Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
        const float R = jmin (area.getWidth(), area.getHeight()) * 0.5f;
        const auto c = area.getCentre();
        const int ticks = (int) s.getProperties().getWithDefault ("ticks", 11);
        const float rKnob = R * (float) (double) s.getProperties().getWithDefault ("knobRatio", 0.74);
        const float angle = a0 + pos * (a1 - a0);

        auto pt = [c] (float a, float r) { return Point<float> (c.x + r * std::sin (a), c.y - r * std::cos (a)); };

        // Skalenstriche auf der Frontplatte (graviert: dunkel mit Lichtkante)
        for (int i = 0; i < ticks; ++i)
        {
            const float t = ticks > 1 ? (float) i / (float) (ticks - 1) : 0.0f;
            const float a = a0 + t * (a1 - a0);
            const bool major = (i == 0 || i == ticks - 1 || ((ticks % 2) == 1 && i == ticks / 2));
            const float r1 = rKnob + R * 0.09f, r2 = major ? R * 0.99f : R * 0.93f;
            const auto ln = Line<float> (pt (a, r1), pt (a, r2));
            const float wd = major ? 1.4f : 1.0f;
            g.setColour (MojoColours::engraveHi);
            g.drawLine (ln.getStartX(), ln.getStartY() + 0.8f, ln.getEndX(), ln.getEndY() + 0.8f, wd);
            g.setColour (MojoColours::ink);
            g.drawLine (ln, wd);
        }

        // Schlagschatten des Knopfes
        {
            ColourGradient sh (Colour (0x66000000), c.x + rKnob * 0.06f, c.y + rKnob * 0.16f,
                               Colour (0x00000000), c.x + rKnob * 0.06f, c.y + rKnob * 1.32f, true);
            g.setGradientFill (sh);
            g.fillEllipse (Rectangle<float> (rKnob * 2.64f, rKnob * 2.64f).withCentre (c.translated (rKnob * 0.06f, rKnob * 0.16f)));
        }

        // Geraendelter Rand: Zaehne, die sich mit dem Knopf drehen; Licht von links oben
        g.setColour (Colour (0xff4a4a4a));
        g.fillEllipse (Rectangle<float> (rKnob * 2.0f, rKnob * 2.0f).withCentre (c));
        const int teeth = rKnob > 34.0f ? 84 : (rKnob > 20.0f ? 60 : 44);
        const float lightA = -MathConstants<float>::pi * 0.28f;   // Lichtrichtung (von oben links)
        const float toothW = jmax (0.8f, MathConstants<float>::twoPi * rKnob / (float) teeth * 0.52f);
        for (int i = 0; i < teeth; ++i)
        {
            const float th = angle + (float) i * MathConstants<float>::twoPi / (float) teeth;
            const float lit = 0.5f + 0.5f * std::cos (th - lightA);
            const float v = 0.30f + 0.62f * lit;
            g.setColour (Colour::fromFloatRGBA (v, v, v * 0.985f, 1.0f));
            g.drawLine (Line<float> (pt (th, rKnob * 0.80f), pt (th, rKnob * 0.985f)), toothW);
        }

        // Deckel: gedrehtes Aluminium (Reflexe als Kreissegmente, stehen still)
        const float capR = rKnob * 0.80f;
        const int segs = 48;
        for (int i = 0; i < segs; ++i)
        {
            const float p0 = (float) i * MathConstants<float>::twoPi / (float) segs;
            const float pm = p0 + MathConstants<float>::pi / (float) segs;
            const float v = 0.70f + 0.17f * std::cos (2.0f * (pm - lightA)) + 0.07f * std::cos (pm - lightA);
            Path seg;
            seg.addPieSegment (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f, p0, p0 + MathConstants<float>::twoPi / (float) segs + 0.02f, 0.0f);
            g.setColour (Colour::fromFloatRGBA (v, v, v * 0.98f, 1.0f));
            g.fillPath (seg);
        }
        // feine konzentrische Drehrillen
        for (int i = 1; i < 9; ++i)
        {
            const float r = capR * (0.15f + 0.1f * (float) i);
            g.setColour ((i % 2) ? Colour (0x12000000) : Colour (0x16ffffff));
            g.drawEllipse (Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c), 0.8f);
        }
        // Fase am Deckelrand
        {
            ColourGradient bevel (Colour (0xccffffff), c.x - capR, c.y - capR,
                                  Colour (0x99000000), c.x + capR * 0.6f, c.y + capR, false);
            g.setGradientFill (bevel);
            g.drawEllipse (Rectangle<float> (capR * 2.0f, capR * 2.0f).withCentre (c), jmax (1.0f, capR * 0.05f));
        }

        // Zeigerstrich (graviert)
        const float pw = jmax (1.6f, capR * 0.085f);
        g.setColour (Colour (0x80ffffff));
        g.drawLine (Line<float> (pt (angle, capR * 0.30f), pt (angle, capR * 0.93f)), pw + 1.2f);
        g.setColour (MojoColours::ink);
        g.drawLine (Line<float> (pt (angle, capR * 0.30f), pt (angle, capR * 0.93f)), pw);

        if (! s.isEnabled())
        {
            g.setColour (Colour (0x55000000));
            g.fillEllipse (Rectangle<float> (rKnob * 2.0f, rKnob * 2.0f).withCentre (c));
        }
    }

    juce::Typeface::Ptr script, sans, sansBold;
};
