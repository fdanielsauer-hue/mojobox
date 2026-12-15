#pragma once

#include <algorithm>
#include <cmath>

// Automatische Pegelanpassung: gleicht langsam und unauffaellig den Lautheitsunterschied
// zwischen Plugin-Eingang (Referenz) und Signal nach der Kette aus.
//  * Detektor: gleitender Mittelwert der Leistung (Zeitkonstante 400 ms), Stereo summiert.
//  * Regelung: Verstaerkung in dB folgt dem Sollwert mit ~2 s Zeitkonstante (kein Pumpen).
//  * Begrenzung auf +-24 dB. Unter -60 dBFS Eingangspegel wird die Regelung eingefroren
//    (in Pausen/Ausklingen wird kein Rauschen hochgezogen).
class AutoGain
{
public:
    void prepare (double sampleRate)
    {
        detCoef  = 1.0 - std::exp (-1.0 / (0.400 * sampleRate));
        gainCoef = 1.0 - std::exp (-1.0 / (2.000 * sampleRate));
        offCoef  = 1.0 - std::exp (-1.0 / (0.050 * sampleRate));   // Ausschalten: zuegig, aber klickfrei
        reset();
    }

    void reset()
    {
        refPow = outPow = 0.0;
        gainDb = 0.0;
    }

    // ref: Eingang des Plugins, out: Signal nach der Kette; liefert die Verstaerkung (linear)
    double process (double refL, double refR, double outL, double outR, bool enabled)
    {
        refPow += detCoef * (0.5 * (refL * refL + refR * refR) - refPow);
        outPow += detCoef * (0.5 * (outL * outL + outR * outR) - outPow);

        double target = gainDb;
        if (! enabled)
            target = 0.0;
        else if (refPow > 1.0e-6 && outPow > 1.0e-12)    // -60 dBFS
            target = std::clamp (10.0 * std::log10 (refPow / outPow), -24.0, 24.0);

        gainDb += (enabled ? gainCoef : offCoef) * (target - gainDb);
        return std::pow (10.0, gainDb / 20.0);
    }

    double getGainDb() const { return gainDb; }
    double getRefPowDb() const { return 10.0 * std::log10 (refPow + 1.0e-30); }
    double getOutPowDb() const { return 10.0 * std::log10 (outPow + 1.0e-30); }

private:
    double detCoef = 0.0, gainCoef = 0.0, offCoef = 0.0;
    double refPow = 0.0, outPow = 0.0, gainDb = 0.0;
};
