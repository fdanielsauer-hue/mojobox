#include "PluginEditor.h"

MojoBoxAudioProcessorEditor::MojoBoxAudioProcessorEditor (MojoBoxAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    setSize (640, 260);
}

void MojoBoxAudioProcessorEditor::paint (juce::Graphics& g)
{
    // Platzhalter bis Etappe 5: schlichte silberne Frontplatte
    g.fillAll (juce::Colour (0xffc8c8c4));
    g.setColour (juce::Colour (0xff1a1a1a));
    g.fillRect (getLocalBounds().removeFromTop (28));

    g.setColour (juce::Colours::black);
    g.setFont (juce::FontOptions (34.0f, juce::Font::italic));
    g.drawText ("Mojo Box", getLocalBounds().reduced (10).withTrimmedTop (30).removeFromTop (50),
                juce::Justification::centred);

    g.setFont (juce::FontOptions (14.0f));
    g.drawText ("Etappe 1 - Grundgeruest (Signal wird unveraendert durchgereicht)",
                getLocalBounds().reduced (10).withTrimmedTop (100),
                juce::Justification::centredTop);
}
