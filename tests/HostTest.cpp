// Laedt die FERTIG GEBAUTE Mojo Box.vst3 wie eine DAW und prueft von aussen:
//  * gemeldete Latenz bei 1x/2x/4x Oversampling (auch nach Umschalten waehrend der Wiedergabe)
//  * ein Impuls erscheint genau bei der gemeldeten Latenz
//  * Zustand speichern/laden ueber die VST3-Schnittstelle
#include <juce_audio_processors/juce_audio_processors.h>
#include <cstdio>

static int failures = 0;
#define CHECK(cond, ...) do { if (! (cond)) { ++failures; std::printf ("  FEHLER: " __VA_ARGS__); std::printf ("\n"); } } while (0)

static juce::AudioProcessorParameter* findParam (juce::AudioPluginInstance& p, const juce::String& name)
{
    for (auto* prm : p.getParameters())
        if (prm->getName (64) == name)
            return prm;
    return nullptr;
}

static void pump() { juce::MessageManager::getInstance()->runDispatchLoopUntil (300); }

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 2) { std::printf ("Aufruf: MojoBoxHostTest <Pfad zu Mojo Box.vst3>\n"); return 2; }

    juce::VST3PluginFormat format;
    juce::OwnedArray<juce::PluginDescription> types;
    format.findAllTypesForFile (types, juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]).getFullPathName());
    if (types.isEmpty()) { std::printf ("FEHLER: Plugin nicht gefunden\n"); return 1; }

    juce::String error;
    auto plugin = format.createInstanceFromDescription (*types[0], 44100.0, 512, error);
    if (plugin == nullptr) { std::printf ("FEHLER: Plugin laedt nicht: %s\n", error.toRawUTF8()); return 1; }
    std::printf ("Geladen: %s (%d Parameter)\n", plugin->getName().toRawUTF8(), plugin->getParameters().size());

    auto* os = findParam (*plugin, "Oversampling");
    auto* autoGain = findParam (*plugin, "Auto-Pegel");
    CHECK (os != nullptr && autoGain != nullptr, "Parameter nicht gefunden");
    if (os == nullptr || autoGain == nullptr) return 1;
    autoGain->setValueNotifyingHost (0.0f);

    // Module aus, Mix 100 %: Signal laeuft nur durch Oversampling -> Impuls bleibt ein Impuls
    for (auto* name : { "Transistor", "PearLiteEQ", "Wooden", "Weave", "Tube2" })
        if (auto* prm = findParam (*plugin, name)) prm->setValueNotifyingHost (0.0f);

    plugin->setPlayConfigDetails (2, 2, 44100.0, 512);
    plugin->prepareToPlay (44100.0, 512);
    pump();

    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer midi;

    for (int idx : { 1, 0, 2, 1 })   // 2x (Standard), dann 1x, 4x, 2x - waehrend der Wiedergabe umschalten
    {
        os->setValueNotifyingHost ((float) idx / 2.0f);   // Auswahl 1x/2x/4x -> 0, 0.5, 1
        for (int b = 0; b < 20; ++b) { buf.clear(); plugin->processBlock (buf, midi); }  // Umschalten (Ausblenden) abwarten
        pump();
        const int latency = plugin->getLatencySamples();

        std::vector<float> out;
        for (int b = 0; b < 6; ++b)
        {
            buf.clear();
            if (b == 2) { buf.setSample (0, 0, 1.0f); buf.setSample (1, 0, 1.0f); }
            plugin->processBlock (buf, midi);
            for (int i = 0; i < 512; ++i) out.push_back (buf.getSample (0, i));
        }
        int peak = 0;
        for (int i = 0; i < (int) out.size(); ++i)
            if (std::abs (out[(size_t) i]) > std::abs (out[(size_t) peak])) peak = i;
        std::printf ("  %dx: Host sieht Latenz %d, Impuls kommt bei +%d\n", 1 << idx, latency, peak - 1024);
        CHECK (peak - 1024 == latency, "Gemeldete Latenz %d passt nicht zum Impuls (+%d) bei %dx", latency, peak - 1024, 1 << idx);
        if (idx > 0) CHECK (latency > 0, "Latenz bei %dx nicht gemeldet", 1 << idx);
    }

    // Zustand ueber die Plugin-Schnittstelle speichern und in eine neue Instanz laden
    juce::MemoryBlock state;
    os->setValueNotifyingHost (1.0f);   // 4x
    plugin->getStateInformation (state);
    auto second = format.createInstanceFromDescription (*types[0], 44100.0, 512, error);
    second->setStateInformation (state.getData(), (int) state.getSize());
    pump();
    auto* os2 = findParam (*second, "Oversampling");
    CHECK (os2 != nullptr && std::abs (os2->getValue() - os->getValue()) < 1.0e-6f, "Zustand nicht korrekt geladen");

    plugin->releaseResources();
    std::printf (failures == 0 ? "HOST-TEST BESTANDEN\n" : "%d FEHLER\n", failures);
    return failures == 0 ? 0 : 1;
}
