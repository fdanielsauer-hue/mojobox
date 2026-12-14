#pragma once

#include "AirwindowsModule.h"
#include "airwindows/Weave.h"

// Weave (Airwindows). Nach aussen: Input (A). Smooth (B) fest 0.5, Output (C) fest 1.0
// (Airwindows-Standardwerte). Smooth regelt im Original nur die Reglerglaettung.
class WeaveModule final : public AirwindowsModule<airwindows_Weave::Weave>
{
public:
    void setParameters (float input) { a = input; }

    void process (double* L, double* R, int n) override
    {
        aw.A = a;
        aw.B = 0.5f;
        aw.C = 1.0f;
        aw.processReplacing (L, R, n);
    }

    // Weave hat keinen Hallspeicher; ein Reset liesse es nur aus der Stille einblenden.
    bool resetOnEnable() const override { return false; }

private:
    float a = 0.1f;
};
