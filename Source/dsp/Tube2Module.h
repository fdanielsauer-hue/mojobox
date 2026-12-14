#pragma once

#include "AirwindowsModule.h"
#include "airwindows/Tube2.h"

// Tube2 (Airwindows). Nach aussen: Input (A) und Tube (B), 0..1 wie im Original (Standard 0.5).
class Tube2Module final : public AirwindowsModule<airwindows_Tube2::Tube2>
{
public:
    void setParameters (float input, float tube) { a = input; b = tube; }

    void process (double* L, double* R, int n) override
    {
        aw.A = a;   // das Original liest die Parameter ebenfalls einmal pro Block
        aw.B = b;
        aw.processReplacing (L, R, n);
    }

private:
    float a = 0.5f, b = 0.5f;
};
