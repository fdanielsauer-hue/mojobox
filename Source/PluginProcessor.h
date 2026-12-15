#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Params.h"
#include "dsp/ModuleSlot.h"
#include "dsp/Tube2Module.h"
#include "dsp/TransistorModule.h"
#include "dsp/PearLiteEQModule.h"
#include "dsp/WeaveModule.h"
#include "dsp/WoodenModule.h"

#include <array>
#include <vector>

class MojoBoxAudioProcessor final : public juce::AudioProcessor
{
public:
    // Reihenfolge der Module in der Kette (fest)
    enum Slot { transistor = 0, pearLiteEQ, wooden, weave, tube2, numSlots };

    MojoBoxAudioProcessor();
    ~MojoBoxAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Mojo Box"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

private:
    void processChunk (float* outL, float* outR, int n);

    std::array<ModuleSlot, numSlots> slots;

    std::atomic<float>* pInGain  = nullptr;
    std::atomic<float>* pOutGain = nullptr;
    std::array<std::atomic<float>*, numSlots> pOn {};
    std::atomic<float>* pTrDrive = nullptr;
    std::atomic<float>* pEqHigh = nullptr;
    std::atomic<float>* pEqBass = nullptr;
    std::atomic<float>* pWoodType = nullptr;
    std::atomic<float>* pWoodSelect = nullptr;
    std::atomic<float>* pWoodDepth = nullptr;
    std::atomic<float>* pWeaveInput = nullptr;
    std::atomic<float>* pTubeInput = nullptr;
    std::atomic<float>* pTubeTube  = nullptr;

    // Zeiger auf die Module (gehoeren den slots)
    TransistorModule* transistorModule = nullptr;
    PearLiteEQModule* pearModule = nullptr;
    WoodenModule* woodenModule = nullptr;
    WeaveModule* weaveModule = nullptr;
    Tube2Module* tube2Module = nullptr;

    juce::SmoothedValue<double, juce::ValueSmoothingTypes::Multiplicative> inGain { 1.0 }, outGain { 1.0 };

    std::vector<double> bufL, bufR;   // interne double-Puffer, nur in prepareToPlay angelegt
    int maxChunk = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MojoBoxAudioProcessor)
};
