// Referenz: unveraendertes Airwindows WoodenChest (MIT), siehe third_party/airwindows/WoodenChest
#include "RefPlugin.h"
#include "WoodenChest.h"

namespace
{
struct Ref final : RefPlugin
{
    WoodenChest plugin { nullptr };
    void setSampleRate (float sr) override { plugin.setSampleRate (sr); }
    void setParameter (int i, float v) override { plugin.setParameter (i, v); }
    void process (float** in, float** out, int n) override { plugin.processReplacing (in, out, n); }
};
}

std::unique_ptr<RefPlugin> makeReference_WoodenChest() { return std::make_unique<Ref>(); }
