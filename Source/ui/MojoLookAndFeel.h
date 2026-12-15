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

    juce::Typeface::Ptr script, sans, sansBold;
};
