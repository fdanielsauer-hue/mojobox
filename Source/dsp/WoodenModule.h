#pragma once

#include "Module.h"
#include "airwindows/WoodenBox.h"
#include "airwindows/WoodenChest.h"

#include <algorithm>
#include <memory>
#include <vector>

// Wooden: EIN Modul, umschaltbar zwischen Airwindows WoodenBox und WoodenChest.
// Nach aussen: Typ (Box/Chest), Select (Raumvariante 0..16), Depth (C). Reso (B) fest 0.5.
//
// Klickfreies Umschalten: Das Original loescht bei einem Select-Wechsel seine Hallpuffer
// schlagartig. Hier gibt es zwei "Stimmen" (je eine Box und eine Chest). Bei jedem Wechsel
// von Typ oder Select wird die freie Stimme frisch zurueckgesetzt und mit der neuen
// Einstellung gestartet. Weil eine frisch gestartete Stimme mitten im Signal kleine
// Einsatz-Knackser erzeugt (die ersten Reflexionen setzen abrupt ein - gemessen), laeuft
// sie zuerst 150 ms unhoerbar mit ("Vorlauf") und wird erst dann ueber 50 ms
// uebergeblendet. Ausserhalb eines Wechsels rechnet nur EINE Stimme, und darin nur EINES
// der beiden Plugins.
class WoodenModule final : public MojoModule
{
public:
    enum Type { box = 0, chest = 1 };

    void setParameters (int type, int select, float depth)
    {
        wantType   = std::clamp (type, 0, 1);
        wantSelect = std::clamp (select, 0, 16);
        depthValue = depth;
    }

    void prepare (double sampleRate, int maxBlockSize) override
    {
        for (auto& v : voices)
        {
            v.box->setSampleRate (sampleRate);
            v.chest->setSampleRate (sampleRate);
        }
        tmpL.assign ((size_t) maxBlockSize, 0.0);
        tmpR.assign ((size_t) maxBlockSize, 0.0);
        fadeStep = 1.0 / std::max (1.0, 0.050 * sampleRate);
        switchPreroll = (int) (0.150 * sampleRate);
        reset();
    }

    void reset() override
    {
        // Sofort auf die gewuenschte Einstellung, ohne Ueberblendung
        active = 0;
        fading = false;
        fadePos = 0.0;
        prerollLeft = 0;
        voices[0].configure (wantType, wantSelect);
        voices[0].reset();
        voices[1].reset();
    }

    void process (double* L, double* R, int n) override
    {
        if (! fading && (voices[active].type != wantType || voices[active].select != wantSelect))
        {
            // neue Einstellung in der freien Stimme starten
            auto& next = voices[1 - active];
            next.configure (wantType, wantSelect);
            next.reset();
            fading = true;
            fadePos = 0.0;
            prerollLeft = switchPreroll;
        }

        if (! fading)
        {
            voices[active].process (L, R, n, depthValue);
            return;
        }

        // Ueberblendung: alte Stimme auf die Originaldaten, neue auf eine Kopie
        std::copy (L, L + n, tmpL.data());
        std::copy (R, R + n, tmpR.data());
        voices[active].process (L, R, n, depthValue);
        voices[1 - active].process (tmpL.data(), tmpR.data(), n, depthValue);

        for (int i = 0; i < n; ++i)
        {
            if (prerollLeft > 0) { --prerollLeft; continue; }   // neue Stimme laeuft noch stumm mit
            fadePos = std::min (1.0, fadePos + fadeStep);
            L[i] += fadePos * (tmpL[(size_t) i] - L[i]);
            R[i] += fadePos * (tmpR[(size_t) i] - R[i]);
        }

        if (fadePos >= 1.0)
        {
            active = 1 - active;
            fading = false;
        }
    }

    // Beim Einschalten ueber den Bypass ebenfalls erst stumm vorlaufen (siehe oben)
    int prerollSamples (double sampleRate) const override { return (int) (0.150 * sampleRate); }

    // fuer Tests
    bool isFading() const { return fading; }

private:
    struct Voice
    {
        // Gross (Hallpuffer), daher auf dem Heap; angelegt nur im Konstruktor
        std::unique_ptr<airwindows_WoodenBox::WoodenBox>     box   = std::make_unique<airwindows_WoodenBox::WoodenBox>();
        std::unique_ptr<airwindows_WoodenChest::WoodenChest> chest = std::make_unique<airwindows_WoodenChest::WoodenChest>();
        int type = WoodenModule::box, select = 8;

        void configure (int t, int s) { type = t; select = s; }
        void reset() { box->reset(); chest->reset(); }

        void process (double* L, double* R, int n, float depth)
        {
            // Select 0..16 -> A so, dass (int)(A*16.999) genau die Variante ergibt
            const float a = ((float) select + 0.5f) / 16.999f;
            if (type == WoodenModule::box)
            {
                box->A = a; box->B = 0.5f; box->C = depth;
                box->processReplacing (L, R, n);
            }
            else
            {
                chest->A = a; chest->B = 0.5f; chest->C = depth;
                chest->processReplacing (L, R, n);
            }
        }
    };

    Voice voices[2];
    int active = 0;
    bool fading = false;
    double fadePos = 0.0, fadeStep = 0.001;
    int switchPreroll = 6615, prerollLeft = 0;
    std::vector<double> tmpL, tmpR;

    int wantType = WoodenModule::box, wantSelect = 8;
    float depthValue = 0.5f;
};
