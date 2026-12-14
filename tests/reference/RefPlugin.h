#pragma once
// Einheitlicher Zugriff auf die unveraenderten Airwindows-Originale (nur Tests).
#include <memory>

struct RefPlugin
{
    virtual ~RefPlugin() = default;
    virtual void setSampleRate (float sr) = 0;
    virtual void setParameter (int index, float value) = 0;
    virtual void process (float** inputs, float** outputs, int numSamples) = 0;
};

std::unique_ptr<RefPlugin> makeReference (const char* name);
