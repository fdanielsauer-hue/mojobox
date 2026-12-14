#pragma once

#include "PluginProcessor.h"

// Vorlaeufige Oberflaeche bis Etappe 5: alle Parameter als einfache Regler/Schalter.
class MojoBoxAudioProcessorEditor final : public juce::GenericAudioProcessorEditor
{
public:
    explicit MojoBoxAudioProcessorEditor (MojoBoxAudioProcessor& p)
        : GenericAudioProcessorEditor (p)
    {
        setSize (460, 420);
    }
};
