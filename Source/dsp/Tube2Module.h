#pragma once

#include "Module.h"
#include "airwindows/Tube2.h"
#include <atomic>

// Tube2 (Airwindows) als Modul der Kette.
// Nach aussen: Input (A) und Tube (B), Bereich 0..1 wie im Original (Standard je 0.5).
class Tube2Module final : public MojoModule
{
public:
    void setParameters (float input, float tube) { a = input; b = tube; }

    void prepare (double sampleRate, int) override { aw.setSampleRate (sampleRate); aw.reset(); }
    void reset() override { aw.reset(); }

    void process (double* L, double* R, int n) override
    {
        aw.A = a;   // Original liest die Parameter ebenfalls einmal pro Block
        aw.B = b;
        aw.processReplacing (L, R, n);
    }

private:
    airwindows_Tube2::Tube2 aw;
    float a = 0.5f, b = 0.5f;
};
