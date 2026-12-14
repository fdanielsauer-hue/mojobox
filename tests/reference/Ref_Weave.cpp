// Referenz: unveraendertes Airwindows Weave (MIT), siehe third_party/airwindows/Weave
#include "RefPlugin.h"
#include "Weave.h"

namespace
{
struct Ref final : RefPlugin
{
    Weave plugin { nullptr };
    void setSampleRate (float sr) override { plugin.setSampleRate (sr); }
    void setParameter (int i, float v) override { plugin.setParameter (i, v); }
    void process (float** in, float** out, int n) override { plugin.processReplacing (in, out, n); }
};
}

std::unique_ptr<RefPlugin> makeReference_Weave() { return std::make_unique<Ref>(); }
