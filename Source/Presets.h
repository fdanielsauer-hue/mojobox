#pragma once

#include "Params.h"
#include <initializer_list>
#include <utility>

// Werks-Presets. Programm 0 "Standard" = alle Parameter auf Grundeinstellung.
// Oversampling wird von Presets nicht veraendert (Rechenlast bleibt deine Wahl).
struct MojoPreset
{
    const char* name;
    std::initializer_list<std::pair<const char*, float>> values;   // nicht genannte Parameter: Grundeinstellung
};

inline const MojoPreset* getMojoPresets (int& count)
{
    using namespace ParamID;
    static const MojoPreset presets[] = {
        { "Standard", {} },
        { "Subtil", { { trDrive, 1.5f }, { eqBass, 0.55f }, { eqHigh, 0.53f },
                      { woodType, 0.0f }, { woodSelect, 8.0f }, { woodDepth, 0.30f },
                      { weaveInput, 0.08f }, { tubeInput, 0.45f }, { tubeTube, 0.30f }, { mix, 70.0f } } },
        { "Warm",   { { trDrive, 3.5f }, { eqBass, 0.63f }, { eqHigh, 0.44f },
                      { woodType, 1.0f }, { woodSelect, 6.0f }, { woodDepth, 0.45f },
                      { weaveInput, 0.12f }, { tubeInput, 0.55f }, { tubeTube, 0.55f } } },
        { "Band",   { { inputGain, 2.0f }, { trDrive, 4.0f }, { eqBass, 0.58f }, { eqHigh, 0.42f },
                      { woodType, 0.0f }, { woodSelect, 11.0f }, { woodDepth, 0.55f },
                      { weaveInput, 0.25f }, { tubeInput, 0.60f }, { tubeTube, 0.50f }, { mix, 90.0f } } },
        { "Druck",  { { inputGain, 4.0f }, { trDrive, 6.0f }, { eqBass, 0.60f }, { eqHigh, 0.58f },
                      { woodType, 0.0f }, { woodSelect, 9.0f }, { woodDepth, 0.40f },
                      { weaveInput, 0.30f }, { tubeInput, 0.65f }, { tubeTube, 0.70f } } },
        { "Hei\xc3\x9f", { { inputGain, 8.0f }, { trDrive, 9.0f }, { eqBass, 0.55f }, { eqHigh, 0.60f },
                      { woodType, 1.0f }, { woodSelect, 12.0f }, { woodDepth, 0.50f },
                      { weaveInput, 0.50f }, { tubeInput, 0.80f }, { tubeTube, 0.85f } } },
    };
    count = (int) (sizeof (presets) / sizeof (presets[0]));
    return presets;
}
