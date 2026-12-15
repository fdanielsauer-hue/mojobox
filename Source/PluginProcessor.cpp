#include "PluginProcessor.h"
#include "PluginEditor.h"

MojoBoxAudioProcessor::MojoBoxAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "MojoBoxState", createMojoParameterLayout())
{
    pInGain  = apvts.getRawParameterValue (ParamID::inputGain);
    pOutGain = apvts.getRawParameterValue (ParamID::outputGain);
    pOn[transistor] = apvts.getRawParameterValue (ParamID::transistorOn);
    pOn[pearLiteEQ] = apvts.getRawParameterValue (ParamID::pearOn);
    pOn[wooden]     = apvts.getRawParameterValue (ParamID::woodenOn);
    pOn[weave]      = apvts.getRawParameterValue (ParamID::weaveOn);
    pOn[tube2]      = apvts.getRawParameterValue (ParamID::tubeOn);
    pTrDrive = apvts.getRawParameterValue (ParamID::trDrive);
    pEqHigh = apvts.getRawParameterValue (ParamID::eqHigh);
    pEqBass = apvts.getRawParameterValue (ParamID::eqBass);
    pWoodType   = apvts.getRawParameterValue (ParamID::woodType);
    pWoodSelect = apvts.getRawParameterValue (ParamID::woodSelect);
    pWoodDepth  = apvts.getRawParameterValue (ParamID::woodDepth);
    pWeaveInput = apvts.getRawParameterValue (ParamID::weaveInput);
    pTubeInput = apvts.getRawParameterValue (ParamID::tubeInput);
    pTubeTube  = apvts.getRawParameterValue (ParamID::tubeTube);

    auto tr = std::make_unique<TransistorModule>();
    transistorModule = tr.get();
    slots[transistor].setModule (std::move (tr));

    auto eq = std::make_unique<PearLiteEQModule>();
    pearModule = eq.get();
    slots[pearLiteEQ].setModule (std::move (eq));

    auto wd = std::make_unique<WoodenModule>();
    woodenModule = wd.get();
    slots[wooden].setModule (std::move (wd));

    auto wv = std::make_unique<WeaveModule>();
    weaveModule = wv.get();
    slots[weave].setModule (std::move (wv));

    auto t2 = std::make_unique<Tube2Module>();
    tube2Module = t2.get();
    slots[tube2].setModule (std::move (t2));
}

bool MojoBoxAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // Nur Stereo rein / Stereo raus
    return layouts.getMainInputChannelSet()  == juce::AudioChannelSet::stereo()
        && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void MojoBoxAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    maxChunk = juce::jmax (1, samplesPerBlock);
    bufL.assign ((size_t) maxChunk, 0.0);
    bufR.assign ((size_t) maxChunk, 0.0);

    for (int s = 0; s < numSlots; ++s)
    {
        slots[(size_t) s].setEnabled (pOn[(size_t) s]->load() > 0.5f);
        slots[(size_t) s].prepare (sampleRate, maxChunk);
    }

    inGain.reset (sampleRate, 0.05);
    outGain.reset (sampleRate, 0.05);
    inGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain ((double) pInGain->load()));
    outGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain ((double) pOutGain->load()));
}

void MojoBoxAudioProcessor::reset()
{
    for (auto& s : slots)
        s.reset();
}

void MojoBoxAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2 || numSamples == 0 || maxChunk == 0)
        return;

    // Parameter einmal pro Block lesen
    inGain.setTargetValue  (juce::Decibels::decibelsToGain ((double) pInGain->load()));
    outGain.setTargetValue (juce::Decibels::decibelsToGain ((double) pOutGain->load()));
    for (int s = 0; s < numSlots; ++s)
        slots[(size_t) s].setEnabled (pOn[(size_t) s]->load() > 0.5f);

    transistorModule->setParameters (pTrDrive->load());
    pearModule->setParameters (pEqHigh->load(), pEqBass->load());
    woodenModule->setParameters ((int) std::lround (pWoodType->load()), (int) std::lround (pWoodSelect->load()), pWoodDepth->load());
    weaveModule->setParameters (pWeaveInput->load());
    tube2Module->setParameters (pTubeInput->load(), pTubeTube->load());

    float* L = buffer.getWritePointer (0);
    float* R = buffer.getWritePointer (1);

    // Falls der Host groessere Bloecke schickt als angekuendigt: in Stuecken verarbeiten
    for (int pos = 0; pos < numSamples; pos += maxChunk)
        processChunk (L + pos, R + pos, juce::jmin (maxChunk, numSamples - pos));
}

void MojoBoxAudioProcessor::processChunk (float* outL, float* outR, int n)
{
    double* L = bufL.data();
    double* R = bufR.data();

    // 1. Input-Gain
    for (int i = 0; i < n; ++i)
    {
        const double g = inGain.getNextValue();
        L[i] = (double) outL[i] * g;
        R[i] = (double) outR[i] * g;
    }

    // 2. Module: Transistor -> PearLiteEQ -> Wooden -> Weave -> Tube2
    for (auto& s : slots)
        s.process (L, R, n);

    // 3. (Etappe 4: Mix, automatische Pegelanpassung)

    // 4. Output-Gain
    for (int i = 0; i < n; ++i)
    {
        const double g = outGain.getNextValue();
        outL[i] = (float) (L[i] * g);
        outR[i] = (float) (R[i] * g);
    }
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
