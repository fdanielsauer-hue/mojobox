// Referenz: unveraendertes Airwindows Tube2 (MIT), siehe third_party/airwindows/Tube2
#include "RefPlugin.h"
#include "Tube2.h"

namespace
{
struct Ref final : RefPlugin
{
    Tube2 plugin { nullptr };
    void setSampleRate (float sr) override { plugin.setSampleRate (sr); }
    void setParameter (int i, float v) override { plugin.setParameter (i, v); }
    void process (float** in, float** out, int n) override { plugin.processReplacing (in, out, n); }
};
}

std::unique_ptr<RefPlugin> makeReference_Tube2() { return std::make_unique<Ref>(); }
