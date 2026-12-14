#pragma once

#include "Module.h"
#include <algorithm>
#include <atomic>
#include <memory>
#include <vector>

// Ein Platz in der Signalkette: Modul + klickfreier Bypass.
// Beim Umschalten wird ueber ca. 30 ms zwischen trockenem und bearbeitetem Signal
// uebergeblendet. Ist das Modul ganz aus, wird es nicht berechnet (spart CPU).
class ModuleSlot
{
public:
    void setModule (std::unique_ptr<MojoModule> m) { module = std::move (m); }
    MojoModule* getModule() const { return module.get(); }

    void prepare (double sampleRate, int maxBlockSize)
    {
        module->prepare (sampleRate, maxBlockSize);
        dryL.assign ((size_t) maxBlockSize, 0.0);
        dryR.assign ((size_t) maxBlockSize, 0.0);
        step = 1.0 / std::max (1.0, 0.030 * sampleRate);
        rate = sampleRate;
        starting = false;
        prerollLeft = 0;
        gain = enabled ? 1.0 : 0.0;
        module->reset();
    }

    void reset()
    {
        module->reset();
        gain = enabled ? 1.0 : 0.0;
        starting = false;
        prerollLeft = 0;
    }

    void setEnabled (bool shouldBeOn) { enabled = shouldBeOn; }

    void process (double* L, double* R, int n)
    {
        const double target = enabled ? 1.0 : 0.0;

        if (gain <= 0.0 && target <= 0.0)
        {
            starting = false;
            return;                                   // komplett aus
        }

        if (gain >= 1.0 && target >= 1.0)
        {
            module->process (L, R, n);                // komplett an
            return;
        }

        if (gain <= 0.0 && target > 0.0 && ! starting)
        {
            // Einschalten: mit frischem Zustand beginnen, ggf. erst unhoerbar vorlaufen
            starting = true;
            if (module->resetOnEnable())
                module->reset();
            prerollLeft = module->prerollSamples (rate);
        }

        std::copy (L, L + n, dryL.data());
        std::copy (R, R + n, dryR.data());
        module->process (L, R, n);

        for (int i = 0; i < n; ++i)
        {
            if (prerollLeft > 0 && target > 0.0)
            {
                --prerollLeft;                        // Vorlauf: Ausgang bleibt trocken
                L[i] = dryL[(size_t) i];
                R[i] = dryR[(size_t) i];
                continue;
            }

            if (gain < target)      gain = std::min (target, gain + step);
            else if (gain > target) gain = std::max (target, gain - step);

            L[i] = dryL[(size_t) i] + gain * (L[i] - dryL[(size_t) i]);
            R[i] = dryR[(size_t) i] + gain * (R[i] - dryR[(size_t) i]);
        }

        if (gain > 0.0)
            starting = false;
    }

private:
    std::unique_ptr<MojoModule> module = std::make_unique<PassThroughModule>();
    std::vector<double> dryL, dryR;
    double gain = 1.0, step = 0.001, rate = 44100.0;
    bool enabled = true, starting = false;
    int prerollLeft = 0;
};
