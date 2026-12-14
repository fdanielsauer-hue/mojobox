#include "PluginProcessor.h"
#include "PluginEditor.h"

MojoBoxAudioProcessor::MojoBoxAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "MojoBoxState", createParameterLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout MojoBoxAudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    // Etappe 1: noch keine Parameter
    return layout;
}

bool MojoBoxAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // Nur Stereo rein / Stereo raus
    return layouts.getMainInputChannelSet()  == juce::AudioChannelSet::stereo()
        && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void MojoBoxAudioProcessor::prepareToPlay (double, int)
{
}

void MojoBoxAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    // Etappe 1: reines Durchreichen (Stereo-In == Stereo-Out, nichts zu tun)
    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());
}

void MojoBoxAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void MojoBoxAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* MojoBoxAudioProcessor::createEditor()
{
    return new MojoBoxAudioProcessorEditor (*this);
}

#if ! MOJOBOX_OFFLINE_TEST
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MojoBoxAudioProcessor();
}
#endif
