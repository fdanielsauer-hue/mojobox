#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Presets.h"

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
    pTrDrive    = apvts.getRawParameterValue (ParamID::trDrive);
    pEqHigh     = apvts.getRawParameterValue (ParamID::eqHigh);
    pEqBass     = apvts.getRawParameterValue (ParamID::eqBass);
    pWoodType   = apvts.getRawParameterValue (ParamID::woodType);
    pWoodSelect = apvts.getRawParameterValue (ParamID::woodSelect);
    pWoodDepth  = apvts.getRawParameterValue (ParamID::woodDepth);
    pWeaveInput = apvts.getRawParameterValue (ParamID::weaveInput);
    pTubeInput  = apvts.getRawParameterValue (ParamID::tubeInput);
    pTubeTube   = apvts.getRawParameterValue (ParamID::tubeTube);
    pMix          = apvts.getRawParameterValue (ParamID::mix);
    pAutoGain     = apvts.getRawParameterValue (ParamID::autoGain);
    pOversampling = apvts.getRawParameterValue (ParamID::oversampling);

    auto tr = std::make_unique<TransistorModule>(); transistorModule = tr.get(); slots[transistor].setModule (std::move (tr));
    auto eq = std::make_unique<PearLiteEQModule>(); pearModule       = eq.get(); slots[pearLiteEQ].setModule (std::move (eq));
    auto wd = std::make_unique<WoodenModule>();     woodenModule     = wd.get(); slots[wooden].setModule (std::move (wd));
    auto wv = std::make_unique<WeaveModule>();      weaveModule      = wv.get(); slots[weave].setModule (std::move (wv));
    auto t2 = std::make_unique<Tube2Module>();      tube2Module      = t2.get(); slots[tube2].setModule (std::move (t2));

    // Oversampler einmalig anlegen (linearphasige Halbband-FIR, ganzzahlige Latenz)
    using OS = juce::dsp::Oversampling<double>;
    // useIntegerLatency = false: den Bruchteil gleichen wir selbst hochwertig aus (FractionalDelay)
    oversamplers[1] = std::make_unique<OS> (2, 1, OS::filterHalfBandFIREquiripple, true, false);
    oversamplers[2] = std::make_unique<OS> (2, 2, OS::filterHalfBandFIREquiripple, true, false);

    // Bruchteil-Latenz je Faktor ermitteln und Ausgleichsfilter vorbereiten.
    // Die Filterlatenz (in Samples) haengt nicht von der Samplerate ab.
    for (size_t i = 1; i < oversamplers.size(); ++i)
    {
        const double raw = oversamplers[i]->getLatencyInSamples();
        const double frac = std::ceil (raw - 1.0e-9) - raw;   // 0..1
        needsFrac[i] = frac > 1.0e-9;
        fracDelays[i].prepare (needsFrac[i] ? frac : 0.0);
    }

    // Latenz schon beim Laden korrekt melden (nicht erst beim Start der Wiedergabe)
    setLatencySamples (latencyFor (juce::jlimit (0, 2, (int) std::lround (pOversampling->load()))));
}

bool MojoBoxAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // Nur Stereo rein / Stereo raus
    return layouts.getMainInputChannelSet()  == juce::AudioChannelSet::stereo()
        && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

int MojoBoxAudioProcessor::latencyFor (int index) const
{
    if (index == 0)
        return 0;
    const double raw = oversamplers[(size_t) index]->getLatencyInSamples();
    const int whole = (int) std::ceil (raw - 1.0e-9);
    return needsFrac[(size_t) index] ? whole + FractionalDelay::integerDelay() : whole;
}

void MojoBoxAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    hostRate = sampleRate;
    maxChunk = juce::jmax (1, samplesPerBlock);

    bufL.assign ((size_t) maxChunk, 0.0);
    bufR.assign ((size_t) maxChunk, 0.0);
    rawL.assign ((size_t) maxChunk, 0.0);
    rawR.assign ((size_t) maxChunk, 0.0);

    for (size_t i = 1; i < oversamplers.size(); ++i)
    {
        oversamplers[i]->initProcessing ((size_t) maxChunk);
        oversamplers[i]->reset();
    }

    // Dry-Ringpuffer gross genug fuer die groesste Latenz
    const int maxLatency = juce::jmax (latencyFor (1), latencyFor (2));
    dryRingL.assign ((size_t) (maxLatency + maxChunk + 1), 0.0);
    dryRingR.assign ((size_t) (maxLatency + maxChunk + 1), 0.0);

    // Module fuer die groesste Blocklaenge (4x) anlegen; spaeteres Umschalten reserviert nichts
    for (int s = 0; s < numSlots; ++s)
    {
        slots[(size_t) s].setEnabled (pOn[(size_t) s]->load() > 0.5f);
        slots[(size_t) s].prepare (sampleRate * 4.0, maxChunk * 4);
    }

    inGain.reset (sampleRate, 0.05);
    outGain.reset (sampleRate, 0.05);
    mix.reset (sampleRate, 0.05);
    inGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain ((double) pInGain->load()));
    outGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain ((double) pOutGain->load()));
    mix.setCurrentAndTargetValue ((double) pMix->load() / 100.0);
    autoGain.prepare (sampleRate);
    osFadeStep = 1.0 / juce::jmax (1.0, 0.010 * sampleRate);   // 10 ms

    // Oversampling-Faktor gemaess Parameter einstellen (setzt Modul-Rate und Latenz)
    osIndex = -1;
    applyOversampling (juce::jlimit (0, 2, (int) std::lround (pOversampling->load())));
}

void MojoBoxAudioProcessor::applyOversampling (int newIndex)
{
    osIndex = newIndex;
    pendingOsIndex = newIndex;
    const double rate = hostRate * (double) (1 << osIndex);

    // gleiche Blocklaenge wie in prepareToPlay -> keine Speicherreservierung
    for (auto& s : slots)
        s.prepare (rate, maxChunk * 4);

    if (osIndex > 0)
    {
        oversamplers[(size_t) osIndex]->reset();
        fracDelays[(size_t) osIndex].reset();
    }

    dryDelay = latencyFor (osIndex);
    std::fill (dryRingL.begin(), dryRingL.end(), 0.0);
    std::fill (dryRingR.begin(), dryRingR.end(), 0.0);
    dryWrite = 0;
    setLatencySamples (dryDelay);
}

void MojoBoxAudioProcessor::reset()
{
    for (auto& s : slots)
        s.reset();
    for (size_t i = 1; i < oversamplers.size(); ++i)
    {
        oversamplers[i]->reset();
        fracDelays[i].reset();
    }
    std::fill (dryRingL.begin(), dryRingL.end(), 0.0);
    std::fill (dryRingR.begin(), dryRingR.end(), 0.0);
    autoGain.reset();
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
    mix.setTargetValue ((double) pMix->load() / 100.0);
    for (int s = 0; s < numSlots; ++s)
        slots[(size_t) s].setEnabled (pOn[(size_t) s]->load() > 0.5f);

    transistorModule->setParameters (pTrDrive->load());
    pearModule->setParameters (pEqHigh->load(), pEqBass->load());
    woodenModule->setParameters ((int) std::lround (pWoodType->load()), (int) std::lround (pWoodSelect->load()), pWoodDepth->load());
    weaveModule->setParameters (pWeaveInput->load());
    tube2Module->setParameters (pTubeInput->load(), pTubeTube->load());
    pendingOsIndex = juce::jlimit (0, 2, (int) std::lround (pOversampling->load()));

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
    const int ringSize = (int) dryRingL.size();

    // 1. Eingang merken (Referenz fuer die Pegelanpassung), Input-Gain, Dry-Signal verzoegern
    double sumIn = 0.0, sumOut = 0.0;
    for (int i = 0; i < n; ++i)
    {
        rawL[(size_t) i] = (double) outL[i];
        rawR[(size_t) i] = (double) outR[i];
        const double g = inGain.getNextValue();
        L[i] = rawL[(size_t) i] * g;
        R[i] = rawR[(size_t) i] * g;
        dryRingL[(size_t) dryWrite] = L[i];
        dryRingR[(size_t) dryWrite] = R[i];
        sumIn += L[i] * L[i] + R[i] * R[i];
        dryWrite = (dryWrite + 1) % ringSize;
    }

    // 2. Module (mit Oversampling): Transistor -> PearLiteEQ -> Wooden -> Weave -> Tube2
    if (osIndex == 0)
    {
        for (auto& s : slots)
            s.process (L, R, n);
    }
    else
    {
        double* chans[2] = { L, R };
        juce::dsp::AudioBlock<double> block (chans, 2, (size_t) n);
        auto& os = *oversamplers[(size_t) osIndex];
        auto up = os.processSamplesUp (block);
        const int m = (int) up.getNumSamples();
        for (auto& s : slots)
            s.process (up.getChannelPointer (0), up.getChannelPointer (1), m);
        os.processSamplesDown (block);
        if (needsFrac[(size_t) osIndex])
            fracDelays[(size_t) osIndex].process (L, R, n);
    }

    // 3. Mix (Dry zeitlich ausgerichtet), 4. Pegelanpassung, 5. Output-Gain
    const bool autoOn = pAutoGain->load() > 0.5f;
    int readPos = (dryWrite - n - dryDelay) % ringSize;
    if (readPos < 0) readPos += ringSize;

    for (int i = 0; i < n; ++i)
    {
        const double dryL = dryRingL[(size_t) readPos];
        const double dryR = dryRingR[(size_t) readPos];
        readPos = (readPos + 1) % ringSize;

        const double w = mix.getNextValue();
        double yL = dryL + w * (L[i] - dryL);
        double yR = dryR + w * (R[i] - dryR);

        const double ag = autoGain.process (rawL[(size_t) i], rawR[(size_t) i], yL, yR, autoOn);
        const double g = outGain.getNextValue() * ag;

        // Umschalten des Oversamplings: kurz aus- und wieder einblenden
        if (pendingOsIndex != osIndex)
            osFade = juce::jmax (0.0, osFade - osFadeStep);
        else
            osFade = juce::jmin (1.0, osFade + osFadeStep);

        outL[i] = (float) (yL * g * osFade);
        outR[i] = (float) (yR * g * osFade);
        sumOut += (double) outL[i] * outL[i] + (double) outR[i] * outR[i];
    }

    // VU-Messung: mittlere Leistung, einpolig ueber ca. 50 ms geglaettet (Zeigertraegheit macht die Oberflaeche)
    {
        const double a = std::exp (-(double) n / (0.05 * hostRate));
        const double msIn = sumIn / (2.0 * n), msOut = sumOut / (2.0 * n);
        meterMsIn  = msIn  + a * (meterMsIn  - msIn);
        meterMsOut = msOut + a * (meterMsOut - msOut);
        if (! (meterMsIn < 1.0e6)) meterMsIn = 1.0e6;     // auch NaN abfangen
        if (! (meterMsOut < 1.0e6)) meterMsOut = 1.0e6;
        if (meterMsIn < 1.0e-20) meterMsIn = 0.0;          // keine Denormals
        if (meterMsOut < 1.0e-20) meterMsOut = 0.0;
        meterIn.store ((float) std::sqrt (meterMsIn), std::memory_order_relaxed);
        meterOut.store ((float) std::sqrt (meterMsOut), std::memory_order_relaxed);
        meterCounter.fetch_add (1, std::memory_order_relaxed);
    }

    if (pendingOsIndex != osIndex && osFade <= 0.0)
        applyOversampling (pendingOsIndex);   // ab dem naechsten Block mit neuem Faktor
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
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));

            // Jeden Parameter ausdruecklich auf den geladenen Wert bringen. Sonst kann z. B. ein
            // Schalter, den der Host vorher auf 0.9 gesetzt hat, diesen Rohwert behalten.
            for (auto* p : getParameters())
                if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
                    if (auto* raw = apvts.getRawParameterValue (rp->getParameterID()))
                    {
                        const float norm = rp->convertTo0to1 (raw->load());
                        if (std::abs (rp->getValue() - norm) > 1.0e-6f)
                            rp->setValueNotifyingHost (norm);
                    }
        }
}

int MojoBoxAudioProcessor::getNumPrograms()
{
    int n = 0;
    getMojoPresets (n);
    return n;
}

int MojoBoxAudioProcessor::getCurrentProgram()
{
    return juce::jlimit (0, getNumPrograms() - 1, (int) apvts.state.getProperty ("program", 0));
}

const juce::String MojoBoxAudioProcessor::getProgramName (int index)
{
    int n = 0;
    const auto* presets = getMojoPresets (n);
    return juce::isPositiveAndBelow (index, n) ? juce::String::fromUTF8 (presets[index].name) : juce::String();
}

// Laedt ein Werks-Preset (Message-Thread). Alle Klangparameter ausser Oversampling werden gesetzt.
void MojoBoxAudioProcessor::setCurrentProgram (int index)
{
    // VST3 kann die Programmwahl aus dem Audio-Thread melden: dort nichts aendern, sondern
    // an den Message-Thread weiterreichen (keine Speicherreservierung, keine Sperren im Audio-Thread)
    if (! juce::MessageManager::existsAndIsCurrentThread())
    {
        pendingProgram.store (index);
        triggerAsyncUpdate();
        return;
    }
    applyProgram (index);
}

void MojoBoxAudioProcessor::handleAsyncUpdate()
{
    const int index = pendingProgram.exchange (-1);
    if (index >= 0)
        applyProgram (index);
}

void MojoBoxAudioProcessor::applyProgram (int index)
{
    int n = 0;
    const auto* presets = getMojoPresets (n);
    if (! juce::isPositiveAndBelow (index, n))
        return;

    for (auto* p : getParameters())
    {
        auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p);
        if (rp == nullptr || rp->getParameterID() == ParamID::oversampling)
            continue;
        float norm = rp->getDefaultValue();
        for (const auto& kv : presets[index].values)
            if (rp->getParameterID() == kv.first)
                norm = rp->convertTo0to1 (kv.second);
        rp->beginChangeGesture();
        rp->setValueNotifyingHost (norm);
        rp->endChangeGesture();
    }
    apvts.state.setProperty ("program", index, nullptr);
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
