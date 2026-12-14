// Referenz: unveraendertes Airwindows WoodenBox (MIT), siehe third_party/airwindows/WoodenBox
#include "RefPlugin.h"
#include "WoodenBox.h"

namespace
{
struct Ref final : RefPlugin
{
    WoodenBox plugin { nullptr };
    void setSampleRate (float sr) override { plugin.setSampleRate (sr); }
    void setParameter (int i, float v) override { plugin.setParameter (i, v); }
    void process (float** in, float** out, int n) override { plugin.processReplacing (in, out, n); }
};
}

std::unique_ptr<RefPlugin> makeReference_WoodenBox() { return std::make_unique<Ref>(); }
