// Offline-Tests fuer Mojo Box: laufen ohne DAW und ohne Audiogeraet.
// Prueft: Stille, normale Signale, extrem laute Signale, Denormals, NaN/Inf-Freiheit,
// alle ueblichen Samplerates und Blockgroessen (auch krumme und wechselnde),
// Speicherreservierungen im Audio-Thread, Speichern/Laden des Zustands.

#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include "../Source/dsp/airwindows/Tube2.h"
#include "../Source/dsp/airwindows/PearLiteEQ.h"
#include "../Source/dsp/airwindows/Weave.h"
#include "../Source/dsp/airwindows/WoodenBox.h"
#include "../Source/dsp/airwindows/WoodenChest.h"
#include "reference/RefPlugin.h"

#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <functional>
#include <random>
#include <vector>

//==============================================================================
// Zaehlt Speicherreservierungen ueber operator new, solange "armed" gesetzt ist.
// thread_local: nur Reservierungen im (simulierten) Audio-Thread zaehlen
static thread_local bool allocArmed = false;
static thread_local int  allocCount = 0;

void* operator new (std::size_t n)
{
    if (allocArmed)
        ++allocCount;
    if (void* p = std::malloc (n == 0 ? 1 : n))
        return p;
    throw std::bad_alloc();
}
void* operator new[] (std::size_t n) { return operator new (n); }
void operator delete (void* p) noexcept { std::free (p); }
void operator delete[] (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }
void operator delete[] (void* p, std::size_t) noexcept { std::free (p); }

//==============================================================================
static int failures = 0;

#define CHECK(cond, ...) do { if (! (cond)) { ++failures; std::printf ("  FEHLER: " __VA_ARGS__); std::printf ("\n"); } } while (0)

static void setParam (MojoBoxAudioProcessor& p, const char* id, float realValue)
{
    auto* param = p.apvts.getParameter (id);
    param->setValueNotifyingHost (param->convertTo0to1 (realValue));
}


enum class Signal { silence, sine, loudSine, extremeNoise, denormals, impulse, dcOffset };

static const char* signalName (Signal s)
{
    switch (s)
    {
        case Signal::silence:      return "Stille";
        case Signal::sine:         return "Sinus -12 dBFS";
        case Signal::loudSine:     return "Sinus +24 dBFS";
        case Signal::extremeNoise: return "Rauschen +40 dBFS";
        case Signal::denormals:    return "Denormals";
        case Signal::impulse:      return "Impulse";
        case Signal::dcOffset:     return "DC +6 dBFS";
    }
    return "?";
}

static void fill (juce::AudioBuffer<float>& buf, Signal s, double sr, long long& pos, std::mt19937& rng)
{
    std::uniform_real_distribution<float> uni (-1.0f, 1.0f);
    for (int i = 0; i < buf.getNumSamples(); ++i, ++pos)
    {
        float l = 0.0f, r = 0.0f;
        const double ph = 2.0 * juce::MathConstants<double>::pi * 220.0 * (double) pos / sr;
        switch (s)
        {
            case Signal::silence:      break;
            case Signal::sine:         l = r = (float) (0.25 * std::sin (ph)); r *= 0.9f; break;
            case Signal::loudSine:     l = r = (float) (16.0 * std::sin (ph)); break;
            case Signal::extremeNoise: l = 100.0f * uni (rng); r = 100.0f * uni (rng); break;
            case Signal::denormals:    l = 1.0e-39f; r = -1.0e-40f; break;
            case Signal::impulse:      l = r = (pos % 4096 == 0) ? 1.0f : 0.0f; break;
            case Signal::dcOffset:     l = r = 2.0f; break;
        }
        buf.setSample (0, i, l);
        buf.setSample (1, i, r);
    }
}

static void runCase (double sr, int maxBlock, bool variableBlocks, Signal sig, bool fuzzParams = false)
{
    MojoBoxAudioProcessor proc;
    proc.setPlayConfigDetails (2, 2, sr, maxBlock);
    proc.prepareToPlay (sr, maxBlock);

    juce::AudioBuffer<float> buffer (2, maxBlock);
    juce::MidiBuffer midi;
    std::mt19937 rng (1234);
    long long pos = 0;
    const long long total = (long long) (sr * 2.0); // 2 Sekunden
    float peak = 0.0f;
    bool finite = true;

    while (pos < total)
    {
        int n = maxBlock;
        if (variableBlocks)
            n = 1 + (int) (rng() % (unsigned) maxBlock);

        buffer.setSize (2, n, false, false, true); // kein Realloc: Kapazitaet bleibt

        if (fuzzParams)  // zufaellige Parameterwerte, wie wilde Automation
            for (auto* prm : proc.getParameters())
                prm->setValueNotifyingHost ((float) (rng() % 1000) / 999.0f);
        fill (buffer, sig, sr, pos, rng);

        allocCount = 0;
        allocArmed = true;
        proc.processBlock (buffer, midi);
        allocArmed = false;
        CHECK (allocCount == 0, "%d Speicherreservierung(en) im Audio-Thread (sr=%.0f, block=%d, %s)",
               allocCount, sr, n, signalName (sig));

        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < n; ++i)
            {
                const float v = buffer.getSample (ch, i);
                if (! std::isfinite (v)) finite = false;
                peak = std::max (peak, std::abs (v));
            }
    }

    CHECK (finite, "NaN/Inf im Ausgang (sr=%.0f, block=%d, %s)", sr, maxBlock, signalName (sig));
    if (sig == Signal::silence)
        CHECK (peak < 1.0e-3f, "Stille erzeugt Ausgang %.6f (sr=%.0f)", peak, sr);
    if (! fuzzParams)
        CHECK (peak < 1000.0f, "Ausgang explodiert: Spitze %.1f (sr=%.0f, %s)", peak, sr, signalName (sig));
    proc.releaseResources();
}

static void testStateRoundTrip()
{
    MojoBoxAudioProcessor a;
    // jeden Parameter auf einen vom Standard abweichenden Wert setzen
    for (auto* p : a.getParameters())
        p->setValueNotifyingHost (p->getDefaultValue() > 0.5f ? 0.0f : 0.73f);

    juce::MemoryBlock mb;
    a.getStateInformation (mb);

    MojoBoxAudioProcessor b;
    b.setStateInformation (mb.getData(), (int) mb.getSize());

    auto pa = a.getParameters();
    auto pb = b.getParameters();
    CHECK (pa.size() == pb.size(), "Parameteranzahl nach Laden verschieden");
    for (int i = 0; i < juce::jmin (pa.size(), pb.size()); ++i)
        CHECK (std::abs (pa[i]->getValue() - pb[i]->getValue()) < 1.0e-6f,
               "Parameter %d nach Laden falsch (%.3f statt %.3f)", i, pb[i]->getValue(), pa[i]->getValue());
}

// Werks-Presets: Namen, Werte, Speichern/Laden, Oversampling bleibt unberuehrt, Klang plausibel
static void testPresets();

// Verarbeitet 'seconds' Sekunden Sinus (Amplitude amp, Frequenz f) und liefert den Ausgang.
static std::vector<float> renderSine (MojoBoxAudioProcessor& proc, double sr, int block, double seconds,
                                      double f, float amp, const std::function<void (int blockIndex)>& perBlock = {},
                                      std::vector<float>* rightOut = nullptr)
{
    proc.setPlayConfigDetails (2, 2, sr, block);
    proc.prepareToPlay (sr, block);
    juce::AudioBuffer<float> buf (2, block);
    juce::MidiBuffer midi;
    std::vector<float> out;
    const int total = (int) (sr * seconds);
    for (int pos = 0, bi = 0; pos < total; pos += block, ++bi)
    {
        if (perBlock) perBlock (bi);
        for (int i = 0; i < block; ++i)
        {
            const float v = amp * (float) std::sin (2.0 * juce::MathConstants<double>::pi * f * (pos + i) / sr);
            buf.setSample (0, i, v);
            buf.setSample (1, i, v);
        }
        proc.processBlock (buf, midi);
        for (int i = 0; i < block; ++i)
        {
            out.push_back (buf.getSample (0, i));
            if (rightOut != nullptr) rightOut->push_back (buf.getSample (1, i));
        }
    }
    return out;
}

static float peakOfTail (const std::vector<float>& v, size_t tail)
{
    float p = 0.0f;
    for (size_t i = v.size() - tail; i < v.size(); ++i)
        p = std::max (p, std::abs (v[i]));
    return p;
}

static void testGain()
{
    {
        MojoBoxAudioProcessor p;
        for (auto* id : { ParamID::transistorOn, ParamID::pearOn, ParamID::woodenOn, ParamID::weaveOn, ParamID::tubeOn })
            setParam (p, id, 0.0f); // alle Module aus -> reine Gain-Kette
        setParam (p, ParamID::autoGain, 0.0f);
        setParam (p, ParamID::inputGain, 6.0f);
        setParam (p, ParamID::outputGain, 0.0f);
        auto out = renderSine (p, 48000.0, 512, 1.0, 1000.0, 0.25f);
        const float expected = 0.25f * juce::Decibels::decibelsToGain (6.0f);
        CHECK (std::abs (peakOfTail (out, 4800) - expected) < 0.002f,
               "Input-Gain +6 dB falsch: %.4f statt %.4f", peakOfTail (out, 4800), expected);
    }
    {
        MojoBoxAudioProcessor p;
        for (auto* id : { ParamID::transistorOn, ParamID::pearOn, ParamID::woodenOn, ParamID::weaveOn, ParamID::tubeOn })
            setParam (p, id, 0.0f);
        setParam (p, ParamID::autoGain, 0.0f);
        setParam (p, ParamID::inputGain, 12.0f);
        setParam (p, ParamID::outputGain, -12.0f);
        auto out = renderSine (p, 44100.0, 256, 1.0, 1000.0, 0.25f);
        CHECK (std::abs (peakOfTail (out, 4410) - 0.25f) < 0.002f,
               "Input +12 / Output -12 ergibt nicht Einheitsverstaerkung: %.4f", peakOfTail (out, 4410));
    }
}

// Schaltet alle Module waehrend der Wiedergabe staendig ein/aus und prueft auf Spruenge (Klicks).
static void testBypassClickFree()
{
    for (double sr : { 44100.0, 96000.0 })
    {
        MojoBoxAudioProcessor p;
        const char* ids[] = { ParamID::transistorOn, ParamID::pearOn, ParamID::woodenOn, ParamID::weaveOn, ParamID::tubeOn };
        auto out = renderSine (p, sr, 128, 3.0, 80.0, 0.5f, [&] (int bi)
        {
            if (bi % 37 == 0)
            {
                auto* id = ids[(bi / 37) % 5];
                auto* prm = p.apvts.getParameter (id);
                prm->setValueNotifyingHost (prm->getValue() > 0.5f ? 0.0f : 1.0f);
            }
            if (bi % 101 == 0)
                setParam (p, ParamID::inputGain, (bi % 202 == 0) ? 12.0f : -12.0f);
        });

        // Ein 80-Hz-Sinus mit Spitze 0.5 (max. +12 dB -> 2.0) aendert sich pro Sample hoechstens um ~2*pi*80/sr*2.0.
        const float allowed = (float) (2.0 * juce::MathConstants<double>::pi * 80.0 / sr * 2.0 * 3.0);
        float maxJump = 0.0f;
        for (size_t i = 1; i < out.size(); ++i)
            maxJump = std::max (maxJump, std::abs (out[i] - out[i - 1]));
        CHECK (maxJump < allowed, "Klick beim Umschalten (sr=%.0f): Sprung %.4f > %.4f", sr, maxJump, allowed);
    }
}

//==============================================================================
// Vergleich Portierung <-> unveraendertes Airwindows-Original, Sample fuer Sample.
// Unterschiede duerfen nur aus der Float-Rundung des Originals (Ausgang ist float)
// und dem zufaelligen Dither-/Rausch-Startwert stammen (~1e-7). Unter 0.1 wird absolut
// gemessen: das Airwindows-Grundrauschen (~ -160 dB) ist zufaellig und darf abweichen.
static void setPortParams (airwindows_Tube2::Tube2& p, const std::vector<float>& v) { p.A = v[0]; p.B = v[1]; }
static void setPortParams (airwindows_Weave::Weave& p, const std::vector<float>& v) { p.A = v[0]; p.B = v[1]; p.C = v[2]; }
static void setPortParams (airwindows_WoodenBox::WoodenBox& p, const std::vector<float>& v) { p.A = v[0]; p.B = v[1]; p.C = v[2]; }
static void setPortParams (airwindows_WoodenChest::WoodenChest& p, const std::vector<float>& v) { p.A = v[0]; p.B = v[1]; p.C = v[2]; }
static void setPortParams (airwindows_PearLiteEQ::PearLiteEQ& p, const std::vector<float>& v) { p.A = v[0]; p.B = v[1]; p.C = v[2]; p.D = v[3]; }

template <typename Port>
static void compareWithReference (const char* name, int numParams, const std::vector<std::vector<float>>& paramSets)
{
    std::mt19937 rng (777);
    std::uniform_real_distribution<float> uni (-1.0f, 1.0f);
    double worst = 0.0;

    for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
        for (const auto& params : paramSets)
            for (float level : { 0.05f, 0.7f, 4.0f })   // leise, normal, stark uebersteuert
            {
                auto ref = makeReference (name);
                Port port;
                ref->setSampleRate ((float) sr);
                port.setSampleRate ((double) (float) sr); // Original rechnet mit float-Samplerate
                for (int i = 0; i < numParams; ++i)
                    ref->setParameter (i, params[(size_t) i]);

                const int total = (int) (sr * 0.5);
                std::vector<float> inL (1024), inR (1024), outL (1024), outR (1024);
                std::vector<double> pL (1024), pR (1024);
                double phase = 0.0;

                for (int pos = 0; pos < total;)
                {
                    const int n = 1 + (int) (rng() % 1024u);
                    for (int i = 0; i < n; ++i)
                    {
                        phase += 2.0 * juce::MathConstants<double>::pi * 110.0 / sr;
                        // Sinus + Rauschen + gelegentliche Impulse, links/rechts verschieden
                        inL[(size_t) i] = level * (0.6f * (float) std::sin (phase) + 0.3f * uni (rng));
                        inR[(size_t) i] = level * (0.5f * (float) std::sin (phase * 1.5) + 0.3f * uni (rng));
                        if (rng() % 3000 == 0) inL[(size_t) i] = level;
                        pL[(size_t) i] = inL[(size_t) i];
                        pR[(size_t) i] = inR[(size_t) i];
                    }
                    float* ins[2]  = { inL.data(), inR.data() };
                    float* outs[2] = { outL.data(), outR.data() };
                    ref->process (ins, outs, n);

                    // Parameter wie im Original: Variablen A, B, ... direkt
                    setPortParams (port, params);
                    port.processReplacing (pL.data(), pR.data(), n);

                    for (int i = 0; i < n; ++i)
                    {
                        const double eL = std::abs ((double) outL[(size_t) i] - pL[(size_t) i]) / (0.1 + std::abs ((double) outL[(size_t) i]));
                        const double eR = std::abs ((double) outR[(size_t) i] - pR[(size_t) i]) / (0.1 + std::abs ((double) outR[(size_t) i]));
                        if (std::max (eL, eR) > worst && std::getenv ("MOJO_DEBUG"))
                            std::printf ("    sr=%.0f A=%.2f B=%.2f lvl=%.2f pos=%d ref=%.9g port=%.9g\n", sr, params[0], params.size() > 1 ? params[1] : 0.0f,
                                         level, pos + i, (double) outL[(size_t) i], pL[(size_t) i]);
                        worst = std::max (worst, std::max (eL, eR));
                        if (! std::isfinite (pL[(size_t) i]) || ! std::isfinite (pR[(size_t) i])) worst = 1.0e9;
                    }
                    pos += n;
                }
            }

    std::printf ("  %s: groesste Abweichung zum Original %.2e (relativ)\n", name, worst);
    CHECK (worst < 1.0e-5, "%s weicht vom Airwindows-Original ab: %.3e", name, worst);
}

static void testAirwindowsPorts()
{
    std::vector<std::vector<float>> tubeSets;
    for (float a : { 0.0f, 0.25f, 0.5f, 1.0f })
        for (float b : { 0.0f, 0.3f, 0.5f, 0.77f, 1.0f })
            tubeSets.push_back ({ a, b });
    compareWithReference<airwindows_Tube2::Tube2> ("Tube2", 2, tubeSets);

    std::vector<std::vector<float>> eqSets = { { 0.5f, 0.5f, 0.5f, 0.5f }, { 0.0f, 0.5f, 0.5f, 1.0f }, { 1.0f, 0.5f, 0.5f, 0.0f },
                                               { 1.0f, 1.0f, 1.0f, 1.0f }, { 0.0f, 0.0f, 0.0f, 0.0f }, { 0.2f, 0.9f, 0.1f, 0.7f } };
    compareWithReference<airwindows_PearLiteEQ::PearLiteEQ> ("PearLiteEQ", 4, eqSets);

    std::vector<std::vector<float>> weaveSets = { { 0.1f, 0.5f, 1.0f }, { 0.05f, 0.5f, 1.0f }, { 0.3f, 0.5f, 1.0f },
                                                  { 1.0f, 0.5f, 1.0f }, { 0.6f, 0.0f, 0.7f }, { 0.2f, 1.0f, 0.4f } };
    compareWithReference<airwindows_Weave::Weave> ("Weave", 3, weaveSets);

    // Wooden: alle 17 Raumvarianten, dazu verschiedene Reso/Depth
    std::vector<std::vector<float>> woodSets;
    for (int sel = 0; sel <= 16; ++sel)
        woodSets.push_back ({ ((float) sel + 0.5f) / 16.999f, 0.5f, 0.5f });
    woodSets.push_back ({ 0.0f, 0.0f, 1.0f });
    woodSets.push_back ({ 1.0f, 1.0f, 1.0f });
    woodSets.push_back ({ 0.3f, 0.8f, 0.2f });
    compareWithReference<airwindows_WoodenBox::WoodenBox> ("WoodenBox", 3, woodSets);
    compareWithReference<airwindows_WoodenChest::WoodenChest> ("WoodenChest", 3, woodSets);
}

// Pegel (dB) eines Sinus der Frequenz f nach dem Port, eingeschwungen.
template <typename Port>
static double measureGainDb (const std::vector<float>& params, double sr, double f, float amp = 0.1f)
{
    Port port;
    port.setSampleRate (sr);
    setPortParams (port, params);
    const int n = (int) sr;            // 1 s
    std::vector<double> L ((size_t) n), R ((size_t) n);
    for (int i = 0; i < n; ++i)
        L[(size_t) i] = R[(size_t) i] = amp * std::sin (2.0 * juce::MathConstants<double>::pi * f * i / sr);
    port.processReplacing (L.data(), R.data(), n);
    double sumOut = 0.0, sumIn = 0.0;
    for (int i = n / 2; i < n; ++i)
    {
        const double x = amp * std::sin (2.0 * juce::MathConstants<double>::pi * f * i / sr);
        sumOut += L[(size_t) i] * L[(size_t) i];
        sumIn  += x * x;
    }
    return 10.0 * std::log10 (sumOut / sumIn);
}

static void testPearLiteEQResponse()
{
    using P = airwindows_PearLiteEQ::PearLiteEQ;
    const double freqs[] = { 30, 60, 120, 250, 500, 1000, 2000, 4000, 8000, 12000, 16000 };
    struct Setting { const char* name; std::vector<float> p; };
    const Setting settings[] = { { "neutral   ", { 0.5f, 0.5f, 0.5f, 0.5f } },
                                 { "Bass 1.0  ", { 0.5f, 0.5f, 0.5f, 1.0f } },
                                 { "Bass 0.0  ", { 0.5f, 0.5f, 0.5f, 0.0f } },
                                 { "High 1.0  ", { 1.0f, 0.5f, 0.5f, 0.5f } },
                                 { "High 0.0  ", { 0.0f, 0.5f, 0.5f, 0.5f } } };
    for (double sr : { 44100.0, 96000.0 })
    {
        std::printf ("  PearLiteEQ Frequenzgang (dB) bei %.0f Hz:\n            ", sr);
        for (double f : freqs) std::printf ("%7.0f", f);
        std::printf ("\n");
        for (const auto& st : settings)
        {
            std::printf ("  %s", st.name);
            for (double f : freqs) std::printf ("%7.2f", measureGainDb<P> (st.p, sr, f));
            std::printf ("\n");
        }
    }
    CHECK (std::abs (measureGainDb<P> ({ 0.5f, 0.5f, 0.5f, 0.5f }, 44100.0, 1000.0)) < 0.05, "PearLiteEQ neutral ist nicht neutral");
    CHECK (measureGainDb<P> ({ 0.5f, 0.5f, 0.5f, 1.0f }, 44100.0, 60.0) > 1.0, "Bass hebt die Tiefen nicht an");
    CHECK (measureGainDb<P> ({ 1.0f, 0.5f, 0.5f, 0.5f }, 44100.0, 12000.0) > 1.0, "High hebt die Hoehen nicht an");
}

// Pegel der Harmonischen 1..5 (dB bezogen auf Eingangs-Grundton) per Goertzel.
struct Harmonics { double h[6] {}; };

static double goertzelDb (const std::vector<double>& x, size_t start, double f, double sr, double refAmp)
{
    const double w = 2.0 * juce::MathConstants<double>::pi * f / sr;
    double re = 0.0, im = 0.0;
    const size_t n = x.size() - start;
    for (size_t i = start; i < x.size(); ++i)
    {
        re += x[i] * std::cos (w * (double) (i - start));
        im += x[i] * std::sin (w * (double) (i - start));
    }
    const double amp = 2.0 * std::sqrt (re * re + im * im) / (double) n;
    return 20.0 * std::log10 (std::max (amp, 1.0e-12) / refAmp);
}

template <typename ProcessFn>
static Harmonics analyseHarmonics (ProcessFn&& process, double sr, double f, double amp)
{
    const int n = (int) sr;  // 1 s, f so gewaehlt, dass ganze Perioden passen
    std::vector<double> L ((size_t) n), R ((size_t) n);
    for (int i = 0; i < n; ++i)
        L[(size_t) i] = R[(size_t) i] = amp * std::sin (2.0 * juce::MathConstants<double>::pi * f * i / sr);
    process (L.data(), R.data(), n);
    Harmonics hm;
    for (int k = 1; k <= 5; ++k)
        hm.h[k] = goertzelDb (L, (size_t) (n / 2), f * k, sr, amp);
    return hm;
}

static void printHarmonics (const char* label, const Harmonics& hm)
{
    std::printf ("    %-24s H1 %+6.1f  H2 %6.1f  H3 %6.1f  H4 %6.1f  H5 %6.1f dB\n", label, hm.h[1],
                 hm.h[2] - hm.h[1], hm.h[3] - hm.h[1], hm.h[4] - hm.h[1], hm.h[5] - hm.h[1]);
}

static void testWeaveCharacter()
{
    std::printf ("  Weave (1 kHz; H1 = Pegelaenderung, H2..H5 relativ zum Grundton):\n");
    for (float a : { 0.05f, 0.1f, 0.2f, 0.5f, 1.0f })
        for (double amp : { 0.063, 0.5 })   // -24 dBFS und -6 dBFS
        {
            airwindows_Weave::Weave w;
            w.setSampleRate (44100.0);
            w.A = a; w.B = 0.5f; w.C = 1.0f;
            auto hm = analyseHarmonics ([&] (double* L, double* R, int n) { w.processReplacing (L, R, n); }, 44100.0, 1000.0, amp);
            char label[64];
            std::snprintf (label, sizeof (label), "Input %.2f, %s", a, amp < 0.1 ? "-24 dBFS" : " -6 dBFS");
            printHarmonics (label, hm);
        }
}

// Wooden: Typ und Select waehrend der Wiedergabe wild umschalten -> keine Klicks.
// Massstab: groesster Sample-zu-Sample-Sprung im ungestoerten Betrieb aller benutzten Einstellungen.
static float woodenMaxJump (const std::function<void (WoodenModule&, int blockIndex)>& perBlock, double sr)
{
    WoodenModule m;
    m.setParameters (0, 8, 0.7f);
    m.prepare (sr, 256);
    std::vector<double> L (256), R (256);
    float prev = 0.0f, maxJump = 0.0f;
    long long pos = 0;
    for (int bi = 0; bi < (int) (sr * 3.0 / 256); ++bi)
    {
        perBlock (m, bi);
        for (int i = 0; i < 256; ++i, ++pos)
            L[(size_t) i] = R[(size_t) i] = 0.5 * std::sin (2.0 * juce::MathConstants<double>::pi * 80.0 * (double) pos / sr);
        m.process (L.data(), R.data(), 256);
        for (int i = 0; i < 256; ++i)
        {
            if (bi > 40)  // Einschwingen nach Start ignorieren
                maxJump = std::max (maxJump, std::abs ((float) L[(size_t) i] - prev));
            prev = (float) L[(size_t) i];
        }
    }
    return maxJump;
}

static void testWoodenSwitching()
{
    for (double sr : { 44100.0, 96000.0 })
    {
        float baseline = 0.0f;
        for (int t = 0; t < 2; ++t)
            for (int sel : { 0, 3, 8, 12, 16 })
                baseline = std::max (baseline, woodenMaxJump ([=] (WoodenModule& m, int) { m.setParameters (t, sel, 0.7f); }, sr));

        const int sels[] = { 0, 3, 8, 12, 16 };
        const float switched = woodenMaxJump ([&] (WoodenModule& m, int bi)
        {
            const int k = bi / 23;  // alle ~130 ms (bei 44.1 kHz) etwas anderes
            m.setParameters (k % 2, sels[(k / 2) % 5], 0.7f);
        }, sr);

        std::printf ("  Wooden Umschalten (sr=%.0f): groesster Sprung %.4f, ohne Umschalten %.4f\n", sr, switched, baseline);
        CHECK (switched <= baseline * 1.25f, "Wooden klickt beim Umschalten (sr=%.0f): %.4f > %.4f", sr, switched, baseline * 1.25f);
    }
}

// Wooden ueber den Bypass ein-/ausschalten: kein groesserer Sprung als im Dauerbetrieb.
static void testWoodenBypass()
{
    for (double sr : { 44100.0, 96000.0 })
    {
        auto maxJumpOf = [] (const std::vector<float>& v)
        {
            float m = 0.0f;
            for (size_t i = (size_t) 20000; i < v.size(); ++i) m = std::max (m, std::abs (v[i] - v[i - 1]));
            return m;
        };
        const char* others[] = { ParamID::transistorOn, ParamID::pearOn, ParamID::weaveOn, ParamID::tubeOn };

        float baseline = 0.0f;
        for (int sel : { 0, 8, 16 })
            for (int t : { 0, 1 })
            {
                MojoBoxAudioProcessor p;
                for (auto* id : others) setParam (p, id, 0.0f);
                setParam (p, ParamID::woodSelect, (float) sel);
                setParam (p, ParamID::woodType, (float) t);
                baseline = std::max (baseline, maxJumpOf (renderSine (p, sr, 256, 3.0, 80.0, 0.5f)));
            }

        float toggled = 0.0f;
        for (int sel : { 0, 8, 16 })
            for (int t : { 0, 1 })
            {
                MojoBoxAudioProcessor p;
                for (auto* id : others) setParam (p, id, 0.0f);
                setParam (p, ParamID::woodSelect, (float) sel);
                setParam (p, ParamID::woodType, (float) t);
                toggled = std::max (toggled, maxJumpOf (renderSine (p, sr, 256, 3.0, 80.0, 0.5f, [&] (int bi)
                {
                    if (bi % 61 == 0)
                        setParam (p, ParamID::woodenOn, (bi / 61) % 2 == 0 ? 0.0f : 1.0f);
                })));
            }
        std::printf ("  Wooden Bypass (sr=%.0f): groesster Sprung %.4f, Dauerbetrieb %.4f\n", sr, toggled, baseline);
        CHECK (toggled <= baseline * 1.25f, "Wooden klickt beim Ein-/Ausschalten (sr=%.0f): %.4f > %.4f", sr, toggled, baseline * 1.25f);
    }
}

static void testTransistor()
{
    std::printf ("  Transistor (1 kHz; H1 = Pegelaenderung, H2..H5 relativ zum Grundton):\n");
    for (float drive : { 0.0f, 1.0f, 3.0f, 5.0f, 7.5f, 10.0f })
        for (double amp : { 0.126, 0.5 })   // -18 dBFS und -6 dBFS
        {
            TransistorModule t;
            t.setParameters (drive);
            t.prepare (44100.0, 44100);
            auto hm = analyseHarmonics ([&] (double* L, double* R, int n) { t.process (L, R, n); }, 44100.0, 1000.0, amp);
            char label[64];
            std::snprintf (label, sizeof (label), "Drive %4.1f, %s", drive, amp < 0.2 ? "-18 dBFS" : " -6 dBFS");
            printHarmonics (label, hm);
            if (drive < 0.001f)
                CHECK (hm.h[2] - hm.h[1] < -100.0 && hm.h[3] - hm.h[1] < -100.0 && std::abs (hm.h[1]) < 0.01,
                       "Transistor bei Drive 0 nicht neutral");
            if (drive >= 3.0f && amp > 0.2)
                CHECK (hm.h[2] - hm.h[1] > -40.0, "Transistor: 2. Harmonische fehlt (Drive %.1f)", drive);
        }

    // Frequenzgang (Kleinsignal) bei verschiedenen Drive-Werten
    std::printf ("  Transistor Frequenzgang (dB, -30 dBFS):\n            ");
    const double freqs[] = { 20, 40, 80, 160, 1000, 5000, 10000, 15000, 20000 };
    for (double f : freqs) std::printf ("%7.0f", f);
    std::printf ("\n");
    for (float drive : { 0.0f, 3.0f, 6.0f, 10.0f })
    {
        std::printf ("  Drive %4.1f", drive);
        for (double f : freqs)
        {
            TransistorModule t;
            t.setParameters (drive);
            t.prepare (44100.0, 44100);
            auto hm = analyseHarmonics ([&] (double* L, double* R, int n) { t.process (L, R, n); }, 44100.0, f, 0.0316);
            std::printf ("%7.2f", hm.h[1]);
            if (drive < 0.001f)
                CHECK (std::abs (hm.h[1]) < 0.15, "Transistor Drive 0 nicht neutral bei %.0f Hz: %.2f dB", f, hm.h[1]);
        }
        std::printf ("\n");
    }
}

//==============================================================================
static void allModulesOff (MojoBoxAudioProcessor& p)
{
    for (auto* id : { ParamID::transistorOn, ParamID::pearOn, ParamID::woodenOn, ParamID::weaveOn, ParamID::tubeOn })
        setParam (p, id, 0.0f);
}

// Latenz korrekt gemeldet und Dry/Wet zeitlich deckungsgleich?
static void testLatencyAndMix()
{
    for (int os = 0; os < 3; ++os)
        for (double sr : { 44100.0, 96000.0 })
        {
            // Impuls bei Mix 50 %: muss als EIN Impuls genau bei der gemeldeten Latenz erscheinen
            MojoBoxAudioProcessor p;
            allModulesOff (p);
            setParam (p, ParamID::autoGain, 0.0f);
            setParam (p, ParamID::oversampling, (float) os);
            setParam (p, ParamID::mix, 50.0f);
            p.setPlayConfigDetails (2, 2, sr, 512);
            p.prepareToPlay (sr, 512);
            const int latency = p.getLatencySamples();

            juce::AudioBuffer<float> buf (2, 512);
            juce::MidiBuffer midi;
            std::vector<float> out;
            for (int b = 0; b < 8; ++b)
            {
                buf.clear();
                if (b == 4) { buf.setSample (0, 0, 1.0f); buf.setSample (1, 0, 1.0f); }
                p.processBlock (buf, midi);
                for (int i = 0; i < 512; ++i) out.push_back (buf.getSample (0, i));
            }
            int peakPos = 0;
            for (int i = 0; i < (int) out.size(); ++i)
                if (std::abs (out[(size_t) i]) > std::abs (out[(size_t) peakPos])) peakPos = i;
            const int expected = 4 * 512 + latency;
            std::printf ("  Oversampling %dx @ %.0f Hz: gemeldete Latenz %d Samples, Impulsspitze bei +%d, Hoehe %.3f\n",
                         1 << os, sr, latency, peakPos - 4 * 512, out[(size_t) peakPos]);
            CHECK (peakPos == expected, "Latenz falsch: Spitze bei %d statt %d (OS %dx)", peakPos - 4 * 512, latency, 1 << os);

            // Mix 0 % gegen 100 %: Unterschied nur durch die (linearphasigen) Oversampling-Filter
            for (double f : { 100.0, 1000.0, 5000.0, 12000.0 })
            {
            auto render = [&] (float mixPercent)
            {
                MojoBoxAudioProcessor q;
                allModulesOff (q);
                setParam (q, ParamID::autoGain, 0.0f);
                setParam (q, ParamID::oversampling, (float) os);
                setParam (q, ParamID::mix, mixPercent);
                return renderSine (q, sr, 512, 0.5, f, 0.5f);
            };
            auto a = render (0.0f), b = render (100.0f);
            double diff = 0.0, ref = 0.0;
            for (size_t i = a.size() / 2; i < a.size(); ++i) { diff += (a[i] - b[i]) * (a[i] - b[i]); ref += a[i] * a[i]; }
            const double nullDb = 10.0 * std::log10 (diff / ref + 1.0e-30);
            CHECK (nullDb < -50.0, "Dry/Wet nicht deckungsgleich (OS %dx, %.0f Hz): Differenz %.1f dB", 1 << os, f, nullDb);
            if (f > 11000.0) std::printf ("    Dry-Wet-Differenz bei 12 kHz: %.1f dB\n", nullDb);
            }
        }
}

static double rmsDb (const std::vector<float>& v, size_t from)
{
    double s = 0.0;
    for (size_t i = from; i < v.size(); ++i) s += (double) v[i] * v[i];
    return 10.0 * std::log10 (s / (double) (v.size() - from) + 1.0e-30);
}

static void testAutoGain()
{
    // Weave Input 1.0 hebt leise Signale um ~20 dB an -> Pegelanpassung muss das ausgleichen
    for (bool on : { false, true })
    {
        MojoBoxAudioProcessor p;
        setParam (p, ParamID::weaveInput, 1.0f);
        setParam (p, ParamID::autoGain, on ? 1.0f : 0.0f);
        // Stereo messen: die Wooden-Raeume faerben einen Sinus links/rechts unterschiedlich
        std::vector<float> outR;
        auto out = renderSine (p, 48000.0, 256, 8.0, 440.0, 0.063f, {}, &outR);
        const double inDb = 20.0 * std::log10 (0.063 / std::sqrt (2.0));
        const double outDb = 10.0 * std::log10 (0.5 * (std::pow (10.0, rmsDb (out, out.size() - 48000) / 10.0)
                                                      + std::pow (10.0, rmsDb (outR, outR.size() - 48000) / 10.0)));
        const double diff = outDb - inDb;
        std::printf ("  Auto-Pegel %s: Ausgang - Eingang nach 8 s = %+.2f dB (Regelung %+.2f dB)\n", on ? "Ein" : "Aus", diff, p.getAutoGainDb());
        if (on)
            CHECK (std::abs (diff) < 1.0, "Pegelanpassung gleicht nicht aus: %+.2f dB", diff);
        else
            CHECK (diff > 6.0, "Testaufbau: ohne Anpassung sollte es deutlich lauter sein");
    }

    // Nach dem Signal folgt Stille mit leisem Rauschen: Verstaerkung darf nicht hochlaufen
    {
        MojoBoxAudioProcessor p;
        p.setPlayConfigDetails (2, 2, 48000.0, 256);
        p.prepareToPlay (48000.0, 256);
        juce::AudioBuffer<float> buf (2, 256);
        juce::MidiBuffer midi;
        std::mt19937 rng (5);
        std::uniform_real_distribution<float> uni (-1.0f, 1.0f);
        double gainAfterSignal = 0.0;
        for (int b = 0; b < 48000 * 12 / 256; ++b)
        {
            const bool signal = b < 48000 * 4 / 256;
            for (int i = 0; i < 256; ++i)
            {
                const float v = signal ? 0.3f * (float) std::sin (0.05 * (b * 256 + i)) : 1.0e-5f * uni (rng);  // -100 dBFS Rauschen
                buf.setSample (0, i, v);
                buf.setSample (1, i, v);
            }
            p.processBlock (buf, midi);
            if (b == 48000 * 4 / 256 - 1) gainAfterSignal = p.getAutoGainDb();
        }
        std::printf ("  Auto-Pegel in Stille: %.2f dB nach Signal, %.2f dB nach 8 s Stille\n", gainAfterSignal, p.getAutoGainDb());
        CHECK (std::abs (p.getAutoGainDb() - gainAfterSignal) < 0.5, "Pegelanpassung laeuft in der Stille weg");
    }
}

// Aliasing: Transistor Drive 10, 15-kHz-Sinus bei 44.1 kHz. Die 3. Harmonische (45 kHz)
// spiegelt sich ohne Oversampling auf 900 Hz.
static void testAliasing()
{
    for (int os = 0; os < 3; ++os)
    {
        MojoBoxAudioProcessor p;
        allModulesOff (p);
        setParam (p, ParamID::transistorOn, 1.0f);
        setParam (p, ParamID::trDrive, 10.0f);
        setParam (p, ParamID::autoGain, 0.0f);
        setParam (p, ParamID::oversampling, (float) os);
        auto out = renderSine (p, 44100.0, 441, 1.0, 15000.0, 0.5f);
        std::vector<double> d (out.begin(), out.end());
        const double alias = goertzelDb (d, d.size() / 2, 900.0, 44100.0, 0.5);
        std::printf ("  Aliasing (Spiegelfrequenz 900 Hz) bei %dx: %.1f dB\n", 1 << os, alias);
        if (os == 2)
            CHECK (alias < -60.0, "Oversampling 4x unterdrueckt Aliasing nicht ausreichend: %.1f dB", alias);
    }
}

// Rechenlast: Anteil der Echtzeit, den ein Stereo-Kanal mit allen Modulen braucht (nur Info)
static void reportCpuLoad()
{
    for (int os = 0; os < 3; ++os)
    {
        MojoBoxAudioProcessor p;
        setParam (p, ParamID::oversampling, (float) os);
        const double sr = 44100.0;
        p.setPlayConfigDetails (2, 2, sr, 512);
        p.prepareToPlay (sr, 512);
        juce::AudioBuffer<float> buf (2, 512);
        juce::MidiBuffer midi;
        const int blocks = (int) (sr * 10.0 / 512);
        const auto t0 = juce::Time::getHighResolutionTicks();
        for (int b = 0; b < blocks; ++b)
        {
            for (int i = 0; i < 512; ++i)
            {
                const float v = 0.3f * (float) std::sin (0.03 * (b * 512 + i));
                buf.setSample (0, i, v);
                buf.setSample (1, i, v);
            }
            p.processBlock (buf, midi);
        }
        const double secs = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0);
        std::printf ("  Rechenlast %dx Oversampling (alle Module, 44.1 kHz): %.1f %% eines Kerns (dieser Rechner)\n", 1 << os, secs / 10.0 * 100.0);
    }
}

static void testLayouts()
{
    MojoBoxAudioProcessor p;
    juce::AudioProcessor::BusesLayout stereo, mono;
    stereo.inputBuses.add (juce::AudioChannelSet::stereo());
    stereo.outputBuses.add (juce::AudioChannelSet::stereo());
    mono.inputBuses.add (juce::AudioChannelSet::mono());
    mono.outputBuses.add (juce::AudioChannelSet::mono());
    CHECK (p.checkBusesLayoutSupported (stereo), "Stereo wird nicht unterstuetzt");
    CHECK (! p.checkBusesLayoutSupported (mono), "Mono sollte abgelehnt werden");
}

static void testPresets()
{
    MojoBoxAudioProcessor p;
    std::printf ("Presets (%d):", p.getNumPrograms());
    CHECK (p.getNumPrograms() == 6, "Anzahl Presets %d", p.getNumPrograms());
    auto value = [&] (MojoBoxAudioProcessor& q, const char* id) { return q.apvts.getRawParameterValue (id)->load(); };
    auto* os = p.apvts.getParameter (ParamID::oversampling);
    os->setValueNotifyingHost (1.0f);   // 4x - darf durch Presets nicht veraendert werden

    for (int i = 0; i < p.getNumPrograms(); ++i)
    {
        p.setCurrentProgram (i);
        std::printf (" %s", p.getProgramName (i).toRawUTF8());
        CHECK (p.getCurrentProgram() == i, "Preset %d nicht aktiv", i);
        CHECK (os->getValue() > 0.99f, "Preset %d veraendert das Oversampling", i);

        juce::MemoryBlock mb;
        p.getStateInformation (mb);
        MojoBoxAudioProcessor q;
        q.setStateInformation (mb.getData(), (int) mb.getSize());
        CHECK (q.getCurrentProgram() == i, "Preset-Nummer %d nach Laden falsch", i);
        for (auto* id : { ParamID::trDrive, ParamID::eqBass, ParamID::woodSelect, ParamID::tubeTube, ParamID::mix, ParamID::inputGain })
            CHECK (std::abs (value (p, id) - value (q, id)) < 1.0e-4f, "Preset %d: %s nach Laden verschieden", i, id);

        // Klang: -12 dBFS Sinus, Auto-Pegel an -> Ausgang endlich und in vernuenftigem Bereich
        auto out = renderSine (p, 48000.0, 512, 3.0, 220.0, 0.25f);
        float peak = 0.0f; bool finite = true;
        for (size_t k = out.size() / 2; k < out.size(); ++k) { peak = juce::jmax (peak, std::abs (out[k])); finite &= std::isfinite (out[k]); }
        CHECK (finite && peak > 0.05f && peak < 1.0f, "Preset %d: Spitze %.3f", i, peak);
    }
    p.setCurrentProgram (0);
    CHECK (std::abs (value (p, ParamID::trDrive) - 3.0f) < 1.0e-4f, "Standard setzt Drive nicht zurueck");

    // Zustand laden muss auch "krumme" Schalterwerte des Hosts zuruecksetzen (wie pluginval prueft)
    {
        juce::MemoryBlock mb;
        p.getStateInformation (mb);
        for (auto* prm : p.getParameters())
        {
            const float orig = prm->getValue();
            prm->setValueNotifyingHost (0.898f);
            p.setStateInformation (mb.getData(), (int) mb.getSize());
            CHECK (std::abs (prm->getValue() - orig) < 1.0e-4f, "%s nach Laden %.3f statt %.3f",
                   prm->getName (64).toRawUTF8(), prm->getValue(), orig);
        }
    }
    std::printf ("\n");
}

// Bildschirmfoto der Oberflaeche (fuer die Entwicklung): MojoBoxTests --snapshot datei.png [Skalierung]
static int snapshot (const juce::String& file, float scale)
{
    MojoBoxAudioProcessor p;
    p.prepareToPlay (48000.0, 512);
    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer midi;
    int b = 0;
    auto feed = [&]
    {
        for (int i = 0; i < 512; ++i)
        {
            const float v = 0.12f * std::sin (0.05f * (float) (b * 512 + i));
            buf.setSample (0, i, v);
            buf.setSample (1, i, v);
        }
        p.processBlock (buf, midi);
        ++b;
    };
    for (int k = 0; k < 40; ++k) feed();
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    ed->setSize (juce::roundToInt (MojoBoxAudioProcessorEditor::baseW * scale), juce::roundToInt (MojoBoxAudioProcessorEditor::baseH * scale));
    // Zeiger einschwingen lassen
    for (int i = 0; i < 60; ++i)
    {
        feed(); feed(); feed();
        juce::MessageManager::getInstance()->runDispatchLoopUntil (30);
    }
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);

    // Zeichenaufwand: alle Knoepfe gleichzeitig drehen und komplett neu zeichnen
    {
        juce::Image frame (juce::Image::ARGB, ed->getWidth(), ed->getHeight(), true, juce::SoftwareImageType());
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        const int frames = 30;
        for (int f = 0; f < frames; ++f)
        {
            for (auto* prm : p.getParameters())
                if (dynamic_cast<juce::AudioParameterFloat*> (prm) != nullptr)
                    prm->setValueNotifyingHost ((float) ((f * 7) % 30) / 30.0f);
            juce::Graphics g (frame);
            ed->paintEntireComponent (g, true);
        }
        std::printf ("Oberflaeche: %.1f ms pro Bild (alle Knoepfe gedreht, Skalierung %.1f)\n",
                     (juce::Time::getMillisecondCounterHiRes() - t0) / frames, scale);
    }
    juce::File f (file);
    f.deleteFile();
    juce::FileOutputStream os (f);
    juce::PNGImageFormat png;
    return png.writeImageToStream (img, os) ? 0 : 1;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;

    if (argc >= 3 && juce::String (argv[1]) == "--snapshot")
        return snapshot (argv[2], argc >= 4 ? juce::String (argv[3]).getFloatValue() : 1.0f);

    std::printf ("Mojo Box Offline-Tests\n");
    testLayouts();
    testStateRoundTrip();
    testPresets();
    testGain();
    testBypassClickFree();
    testAirwindowsPorts();
    testPearLiteEQResponse();
    testWeaveCharacter();
    testTransistor();
    testWoodenSwitching();
    testWoodenBypass();
    testLatencyAndMix();
    testAutoGain();
    testAliasing();
    reportCpuLoad();

    const double rates[] = { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 };
    const int blocks[] = { 1, 17, 64, 512, 4096 };
    const Signal sigs[] = { Signal::silence, Signal::sine, Signal::loudSine, Signal::extremeNoise,
                            Signal::denormals, Signal::impulse, Signal::dcOffset };

    for (auto sr : rates)
    {
        std::printf ("Samplerate %.0f Hz ...\n", sr);
        for (auto b : blocks)
            for (auto s : sigs)
                runCase (sr, b, false, s);
        for (auto s : sigs)
            runCase (sr, 1024, true, s);
        for (auto s : sigs)
            runCase (sr, 512, true, s, true);   // mit wilder Parameter-Automation
    }

    if (failures == 0)
        std::printf ("ALLE TESTS BESTANDEN\n");
    else
        std::printf ("%d FEHLER\n", failures);

    return failures == 0 ? 0 : 1;
}
