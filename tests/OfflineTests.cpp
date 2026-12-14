// Offline-Tests fuer Mojo Box: laufen ohne DAW und ohne Audiogeraet.
// Prueft: Stille, normale Signale, extrem laute Signale, Denormals, NaN/Inf-Freiheit,
// alle ueblichen Samplerates und Blockgroessen (auch krumme und wechselnde),
// Speicherreservierungen im Audio-Thread, Speichern/Laden des Zustands.

#include "../Source/PluginProcessor.h"

#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <random>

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

static void runCase (double sr, int maxBlock, bool variableBlocks, Signal sig)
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
    CHECK (peak < 1000.0f, "Ausgang explodiert: Spitze %.1f (sr=%.0f, %s)", peak, sr, signalName (sig));
    proc.releaseResources();
}

static void testStateRoundTrip()
{
    MojoBoxAudioProcessor a;
    for (auto* p : a.getParameters())
        p->setValueNotifyingHost (0.37f);

    juce::MemoryBlock mb;
    a.getStateInformation (mb);

    MojoBoxAudioProcessor b;
    b.setStateInformation (mb.getData(), (int) mb.getSize());

    auto pa = a.getParameters();
    auto pb = b.getParameters();
    CHECK (pa.size() == pb.size(), "Parameteranzahl nach Laden verschieden");
    for (int i = 0; i < juce::jmin (pa.size(), pb.size()); ++i)
        CHECK (std::abs (pa[i]->getValue() - pb[i]->getValue()) < 1.0e-6f,
               "Parameter %d nach Laden falsch", i);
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

int main()
{
    juce::ScopedJuceInitialiser_GUI init;

    std::printf ("Mojo Box Offline-Tests\n");
    testLayouts();
    testStateRoundTrip();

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
    }

    if (failures == 0)
        std::printf ("ALLE TESTS BESTANDEN\n");
    else
        std::printf ("%d FEHLER\n", failures);

    return failures == 0 ? 0 : 1;
}
