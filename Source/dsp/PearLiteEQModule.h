#pragma once

#include "AirwindowsModule.h"
#include "airwindows/PearLiteEQ.h"

// PearLiteEQ (Airwindows). Nach aussen: High (A) und Bass (D).
// HMid (B) und LMid (C) fest auf 0.5 = neutral (Airwindows-Standard).
class PearLiteEQModule final : public AirwindowsModule<airwindows_PearLiteEQ::PearLiteEQ>
{
public:
    void setParameters (float high, float bass) { a = high; d = bass; }

    void process (double* L, double* R, int n) override
    {
        aw.A = a;
        aw.B = 0.5f;
        aw.C = 0.5f;
        aw.D = d;
        aw.processReplacing (L, R, n);
    }

private:
    float a = 0.5f, d = 0.5f;
};
