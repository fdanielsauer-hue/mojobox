#pragma once

#include "Module.h"

#include <algorithm>
#include <cmath>

// Transistor-Stufe (Eigenentwicklung) im Stil eines britischen Class-A-Transistor-Preamps
// mit Ein- und Ausgangsuebertrager.
//
//  1. Eingangsuebertrager: Bassanteil (< ~100 Hz) leicht angehoben und eigens weich
//     (bis +1.5 dB) gesaettigt (Kernsaettigung -> zusaetzliche Obertoene vor allem im Bass).
//  2. Class-A-Stufe: tanh-Kennlinie mit verschobenem Arbeitspunkt (Bias) -> leichte
//     Asymmetrie: vor allem 2. Harmonische, bei mehr Drive zunehmend 3.
//     Kleinsignal-Verstaerkung wird ausgeglichen (Drive aendert den Charakter, kaum den Pegel).
//  3. Hoehenabrundung: sanfter Tiefpass (22 kHz, max. 0.45 x Samplerate), mit dem Drive eingeblendet.
//  4. DC-Sperre (3 Hz) gegen den Gleichanteil der Asymmetrie.
//  Drive 0: alle Nichtlinearitaeten und Filter ausgeblendet -> neutral (bis auf die DC-Sperre).
//
// Alle Filter sind zeitkontinuierlich entworfen (TPT/bilinear), d. h. samplerate-unabhaengig.
class TransistorModule final : public MojoModule
{
public:
    // drive: 0..10 (Regler)
    void setParameters (float driveKnob) { targetDrive = std::clamp ((double) driveKnob / 10.0, 0.0, 1.0); }

    void prepare (double sampleRate, int) override
    {
        sr = sampleRate;
        lfCoef   = onePoleCoef (90.0);
        hfCoef   = onePoleCoef (std::min (22000.0, 0.45 * sr));
        dcCoef   = onePoleCoef (3.0);
        smoothStep = 1.0 / std::max (1.0, 0.05 * sr);   // Drive in 50 ms nachfuehren
        drive = targetDrive;
        updateCoefficients();
        reset();
    }

    void reset() override
    {
        for (auto& c : ch) c = Channel {};
        drive = targetDrive;
        updateCoefficients();
    }

    void process (double* L, double* R, int n) override
    {
        for (int i = 0; i < n; ++i)
        {
            if (std::abs (drive - targetDrive) > 1.0e-12)
            {
                drive = drive < targetDrive ? std::min (targetDrive, drive + smoothStep)
                                            : std::max (targetDrive, drive - smoothStep);
                updateCoefficients();
            }
            L[i] = processSample (ch[0], L[i]);
            R[i] = processSample (ch[1], R[i]);
        }
    }

private:
    struct Channel
    {
        double lfState = 0.0, hfState = 0.0, dcState = 0.0;
    };

    // Koeffizient eines TPT-Einpol-Tiefpasses (G = g / (1 + g))
    double onePoleCoef (double fc) const
    {
        const double g = std::tan (3.141592653589793 * fc / sr);
        return g / (1.0 + g);
    }

    static double onePoleLP (double x, double& s, double G)
    {
        const double v = (x - s) * G;
        const double y = v + s;
        s = y + v;
        return y;
    }

    void updateCoefficients()
    {
        const double d = drive;
        wet      = std::min (1.0, d * 3.0);                       // Einblendung der Nichtlinearitaet
        preGain  = std::pow (10.0, (-6.0 + 22.0 * d) / 20.0);     // wie hart die Stufe angefahren wird
        bias     = 0.35;                                          // Arbeitspunkt -> leichte Asymmetrie
        tBias    = std::tanh (bias);
        norm     = 1.0 / (preGain * (1.0 - tBias * tBias));       // Kleinsignal-Verstaerkung = 1
        lfBoost  = (std::pow (10.0, 1.5 / 20.0) - 1.0) * d;       // bis +1.5 dB im Bass
        lfDrive  = 1.0 + 3.0 * d;                                 // Kernsaettigung im Bass
        hfAmount = d;                                             // Hoehenabrundung
    }

    double processSample (Channel& c, double x)
    {
        // 1. Eingangsuebertrager: Bassanteil anheben und weich saettigen
        const double low = onePoleLP (x, c.lfState, lfCoef);
        const double lowSat = std::tanh (low * lfDrive) / lfDrive;
        const double xt = x + wet * (lowSat - low) + lfBoost * lowSat;

        // 2. Class-A-Stufe (asymmetrische Kennlinie), auf Kleinsignal-Verstaerkung 1 normiert
        const double shaped = (std::tanh (preGain * xt + bias) - tBias) * norm;
        double y = xt + wet * (shaped - xt);

        // 3. Hoehenabrundung (immer mitlaufen lassen, damit das Einblenden stetig ist)
        const double lp = onePoleLP (y, c.hfState, hfCoef);
        y += hfAmount * (lp - y);

        // 4. DC-Sperre (Hochpass = x - Tiefpass)
        const double dc = onePoleLP (y, c.dcState, dcCoef);
        return y - dc;
    }

    double sr = 44100.0;
    double lfCoef = 0.0, hfCoef = 0.0, dcCoef = 0.0, smoothStep = 0.001;
    double targetDrive = 0.3, drive = 0.3;
    double wet = 0.0, preGain = 1.0, bias = 0.2, tBias = 0.0, norm = 1.0, lfBoost = 0.0, lfDrive = 1.0, hfAmount = 0.0;
    Channel ch[2];
};
