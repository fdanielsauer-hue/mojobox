#pragma once

#include "PluginProcessor.h"
#include "ui/MojoLookAndFeel.h"
#include "ui/Widgets.h"

// Oberflaeche im Stil eines Vintage-HiFi-Verstaerkers. Alles wird in einer festen
// Grundgroesse (baseW x baseH) gezeichnet und als Ganzes skaliert.
class MojoBoxAudioProcessorEditor final : public juce::AudioProcessorEditor
{
public:
    explicit MojoBoxAudioProcessorEditor (MojoBoxAudioProcessor&);
    ~MojoBoxAudioProcessorEditor() override;

    void resized() override;

    static constexpr int baseW = 1100, baseH = 460;

private:
    class Panel;

    MojoBoxAudioProcessor& proc;
    MojoLookAndFeel lnf;
    std::unique_ptr<Panel> panel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MojoBoxAudioProcessorEditor)
};
