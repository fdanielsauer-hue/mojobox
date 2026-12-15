#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

// Parameter-IDs. NIEMALS umbenennen: Reaper-Projekte und Automationen
// verweisen auf diese Namen.
namespace ParamID
{
    inline constexpr const char* inputGain  = "inGain";
    inline constexpr const char* outputGain = "outGain";

    inline constexpr const char* mix          = "mix";
    inline constexpr const char* autoGain     = "autoGain";
    inline constexpr const char* oversampling = "oversampling";

    inline constexpr const char* transistorOn = "trOn";
    inline constexpr const char* pearOn       = "eqOn";
    inline constexpr const char* woodenOn     = "woodOn";
    inline constexpr const char* weaveOn      = "weaveOn";
    inline constexpr const char* tubeOn       = "tubeOn";

    inline constexpr const char* trDrive = "trDrive";

    inline constexpr const char* eqHigh = "eqHigh";
    inline constexpr const char* eqBass = "eqBass";

    inline constexpr const char* woodType   = "woodType";
    inline constexpr const char* woodSelect = "woodSelect";
    inline constexpr const char* woodDepth  = "woodDepth";

    inline constexpr const char* weaveInput = "weaveInput";

    inline constexpr const char* tubeInput = "tubeInput";
    inline constexpr const char* tubeTube  = "tubeTube";
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createMojoParameterLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto dbAttr = AudioParameterFloatAttributes()
                      .withLabel ("dB")
                      .withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " dB"; });

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::inputGain, 1 }, "Input",
                                                       NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f, dbAttr));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::outputGain, 1 }, "Output",
                                                       NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f, dbAttr));

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::mix, 1 }, "Mix",
                                                       NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f,
                                                       AudioParameterFloatAttributes().withLabel ("%")
                                                           .withStringFromValueFunction ([] (float v, int) { return String (v, 0) + " %"; })));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamID::autoGain, 1 }, "Auto-Pegel", true,
                                                      AudioParameterBoolAttributes().withStringFromValueFunction ([] (bool b, int) { return b ? String ("Ein") : String ("Aus"); })));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamID::oversampling, 1 }, "Oversampling",
                                                        StringArray { "1x", "2x", "4x" }, 1));

    auto onOff = AudioParameterBoolAttributes().withStringFromValueFunction ([] (bool b, int) { return b ? String ("Ein") : String ("Aus"); });

    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamID::transistorOn, 1 }, "Transistor", true, onOff));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamID::pearOn,       1 }, "PearLiteEQ", true, onOff));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamID::woodenOn,     1 }, "Wooden",     true, onOff));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamID::weaveOn,      1 }, "Weave",      true, onOff));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamID::tubeOn,       1 }, "Tube2",      true, onOff));

    // Airwindows-Regler: 0..1 wie im Original, Anzeige mit zwei Nachkommastellen
    auto awAttr = AudioParameterFloatAttributes()
                      .withStringFromValueFunction ([] (float v, int) { return String (v, 2); });

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::trDrive, 1 }, "Transistor Drive",
                                                       NormalisableRange<float> (0.0f, 10.0f, 0.01f), 3.0f,
                                                       AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1); })));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::eqBass, 1 }, "PearLiteEQ Bass",
                                                       NormalisableRange<float> (0.0f, 1.0f), 0.5f, awAttr));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::eqHigh, 1 }, "PearLiteEQ High",
                                                       NormalisableRange<float> (0.0f, 1.0f), 0.5f, awAttr));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamID::woodType, 1 }, "Wooden Typ",
                                                        StringArray { "Box", "Chest" }, 0));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { ParamID::woodSelect, 1 }, "Wooden Select", 0, 16, 8));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::woodDepth, 1 }, "Wooden Depth",
                                                       NormalisableRange<float> (0.0f, 1.0f), 0.5f, awAttr));

    // Weave Input: Original 0..1 (x10 intern, 0.1 = 0 dB). 0 waere Stille, daher ab 0.05 (-6 dB).
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::weaveInput, 1 }, "Weave Input",
                                                       NormalisableRange<float> (0.05f, 1.0f), 0.1f,
                                                       AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
                                                       { return String (v, 2) + " (" + String (20.0f * std::log10 (v * 10.0f), 1) + " dB)"; })));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::tubeInput, 1 }, "Tube2 Input",
                                                       NormalisableRange<float> (0.0f, 1.0f), 0.5f, awAttr));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::tubeTube, 1 }, "Tube2 Tube",
                                                       NormalisableRange<float> (0.0f, 1.0f), 0.5f, awAttr));

    return layout;
}
