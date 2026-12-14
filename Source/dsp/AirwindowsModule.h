#pragma once

#include "Module.h"

// Gemeinsame Huelle fuer portierte Airwindows-Plugins.
template <typename Port>
class AirwindowsModule : public MojoModule
{
public:
    void prepare (double sampleRate, int) override { aw.setSampleRate (sampleRate); aw.reset(); }
    void reset() override { aw.reset(); }

protected:
    Port aw;
};
