// Referenz: unveraendertes Airwindows PearLiteEQ (MIT), siehe third_party/airwindows/PearLiteEQ
#include "RefPlugin.h"
#include "PearLiteEQ.h"

namespace
{
struct Ref final : RefPlugin
{
    PearLiteEQ plugin { nullptr };
    void setSampleRate (float sr) override { plugin.setSampleRate (sr); }
    void setParameter (int i, float v) override { plugin.setParameter (i, v); }
    void process (float** in, float** out, int n) override { plugin.processReplacing (in, out, n); }
};
}

std::unique_ptr<RefPlugin> makeReference_PearLiteEQ() { return std::make_unique<Ref>(); }
