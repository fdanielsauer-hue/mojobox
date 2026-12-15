#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "Params.h"
#include "dsp/ModuleSlot.h"
#include "dsp/TransistorModule.h"
#include "dsp/PearLiteEQModule.h"
#include "dsp/WoodenModule.h"
#include "dsp/WeaveModule.h"
#include "dsp/Tube2Module.h"
#include "dsp/AutoGain.h"
#include "dsp/FractionalDelay.h"

#include <array>
#include <memory>
#include <vector>

class MojoBoxAudioProcessor final : public juce::AudioProcessor,
                                    private juce::AsyncUpdater
{
public:
    // Reihenfolge der Module in der Kette (fest)
    enum Slot { transistor = 0, pearLiteEQ, wooden, weave, tube2, numSlots };

    MojoBoxAudioProcessor();
    ~MojoBoxAudioProcessor() override { cancelPendingUpdate(); }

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
    double getTailLengthSeconds() const override { return 0.1; }

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // fuer Tests / Anzeige
    int getOversamplingFactor() const { return 1 << osIndex; }
    double getAutoGainDb() const { return autoGain.getGainDb(); }
    const AutoGain& getAutoGain() const { return autoGain; }

    // VU-Anzeige: geglaetteter Effektivwert (linear, Stereo-Mittel), lock-frei fuer die Oberflaeche
    float getMeterLevel (bool output) const { return (output ? meterOut : meterIn).load (std::memory_order_relaxed); }
    juce::uint32 getMeterCounter() const { return meterCounter.load (std::memory_order_relaxed); }

private:
    void processChunk (float* outL, float* outR, int n);
    void applyProgram (int index);           // nur Message-Thread
    void handleAsyncUpdate() override;
    std::atomic<int> pendingProgram { -1 };
    void applyOversampling (int newIndex);   // nur im Audio-Thread, ohne Speicherreservierung
    int latencyFor (int index) const;   // ganzzahlige Gesamtlatenz (Oversampling + Bruchteil-Ausgleich)

    std::array<ModuleSlot, numSlots> slots;
    TransistorModule* transistorModule = nullptr;
    PearLiteEQModule* pearModule = nullptr;
    WoodenModule* woodenModule = nullptr;
    WeaveModule* weaveModule = nullptr;
    Tube2Module* tube2Module = nullptr;

    // Parameter (atomar, vom Audio-Thread gelesen)
    std::atomic<float>* pInGain = nullptr;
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
    std::atomic<float>* pTubeTube = nullptr;
    std::atomic<float>* pMix = nullptr;
    std::atomic<float>* pAutoGain = nullptr;
    std::atomic<float>* pOversampling = nullptr;

    juce::SmoothedValue<double, juce::ValueSmoothingTypes::Multiplicative> inGain { 1.0 }, outGain { 1.0 };
    juce::SmoothedValue<double> mix { 1.0 };
    AutoGain autoGain;

    // Oversampling: 1x (kein Objekt), 2x, 4x - alle in prepareToPlay angelegt
    std::array<std::unique_ptr<juce::dsp::Oversampling<double>>, 3> oversamplers;
    std::array<FractionalDelay, 3> fracDelays;   // fuellt die Latenz je Faktor auf eine ganze Zahl auf
    std::array<bool, 3> needsFrac {};
    int osIndex = 1;              // aktiv: 0 = 1x, 1 = 2x, 2 = 4x
    int pendingOsIndex = 1;
    double osFade = 1.0, osFadeStep = 0.01;   // Aus-/Einblenden beim Umschalten des Oversamplings

    // Dry-Signal-Verzoegerung (= Latenz des Oversamplings), Ringpuffer
    std::vector<double> dryRingL, dryRingR;
    int dryWrite = 0, dryDelay = 0;

    // Messung fuer die VU-Anzeige (nur Audio-Thread schreibt)
    std::atomic<float> meterIn { 0.0f }, meterOut { 0.0f };
    std::atomic<juce::uint32> meterCounter { 0 };
    double meterMsIn = 0.0, meterMsOut = 0.0;

    std::vector<double> bufL, bufR, rawL, rawR;   // interne double-Puffer
    int maxChunk = 0;
    double hostRate = 44100.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MojoBoxAudioProcessor)
};
