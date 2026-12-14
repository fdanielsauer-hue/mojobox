#pragma once

#include "PluginProcessor.h"

class MojoBoxAudioProcessorEditor final : public juce::AudioProcessorEditor
{
public:
    explicit MojoBoxAudioProcessorEditor (MojoBoxAudioProcessor&);
    ~MojoBoxAudioProcessorEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override {}

private:
    MojoBoxAudioProcessor& processor;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MojoBoxAudioProcessorEditor)
};
