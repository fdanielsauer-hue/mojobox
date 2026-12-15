#pragma once

#include <cmath>
#include <vector>

// Hochwertige Bruchteil-Verzoegerung (gefensterter Sinc, Kaiser-Fenster), um die nicht
// ganzzahlige Latenz des 4x-Oversamplings auf eine ganze Zahl aufzufuellen.
// (JUCE verwendet dafuer eine lineare Interpolation, die die Hoehen daempft -> gemessen.)
// Gesamtverzoegerung = (numTaps/2 - 1) + fraction Samples.
class FractionalDelay
{
public:
    static constexpr int numTaps = 48;

    // Nur ausserhalb des Audio-Threads aufrufen (reserviert Speicher).
    void prepare (double fraction)
    {
        coeffs.assign (numTaps, 0.0);
        const double centre = (double) (numTaps / 2 - 1) + fraction;
        const double beta = 8.0;
        double sum = 0.0;
        for (int k = 0; k < numTaps; ++k)
        {
            const double t = (double) k - centre;
            const double sinc = std::abs (t) < 1.0e-12 ? 1.0 : std::sin (3.141592653589793 * t) / (3.141592653589793 * t);
            const double r = t / ((double) numTaps / 2.0);
            const double w = std::abs (r) < 1.0 ? besselI0 (beta * std::sqrt (1.0 - r * r)) / besselI0 (beta) : 0.0;
            coeffs[(size_t) k] = sinc * w;
            sum += coeffs[(size_t) k];
        }
        for (auto& c : coeffs) c /= sum;   // Gleichanteil-Verstaerkung = 1
        histL.assign (2 * numTaps, 0.0);
        histR.assign (2 * numTaps, 0.0);
        pos = 0;
    }

    void reset()
    {
        std::fill (histL.begin(), histL.end(), 0.0);
        std::fill (histR.begin(), histR.end(), 0.0);
        pos = 0;
    }

    static int integerDelay() { return numTaps / 2 - 1; }

    void process (double* L, double* R, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            // doppelt gespeicherte Historie -> zusammenhaengender Lesebereich ohne Modulo
            histL[(size_t) pos] = histL[(size_t) (pos + numTaps)] = L[i];
            histR[(size_t) pos] = histR[(size_t) (pos + numTaps)] = R[i];
            double yl = 0.0, yr = 0.0;
            // hist[pos + k] ist das Sample von vor k Takten
            for (int k = 0; k < numTaps; ++k)
            {
                yl += coeffs[(size_t) k] * histL[(size_t) (pos + k)];
                yr += coeffs[(size_t) k] * histR[(size_t) (pos + k)];
            }
            L[i] = yl;
            R[i] = yr;
            pos = (pos == 0) ? numTaps - 1 : pos - 1;
        }
    }

private:
    static double besselI0 (double x)
    {
        double sum = 1.0, term = 1.0;
        for (int k = 1; k < 40; ++k)
        {
            term *= (x / (2.0 * k)) * (x / (2.0 * k));
            sum += term;
        }
        return sum;
    }

    std::vector<double> coeffs, histL, histR;
    int pos = 0;
};
