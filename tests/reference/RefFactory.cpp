#include "RefPlugin.h"
#include <cstring>

std::unique_ptr<RefPlugin> makeReference_PearLiteEQ();
std::unique_ptr<RefPlugin> makeReference_WoodenBox();
std::unique_ptr<RefPlugin> makeReference_WoodenChest();
std::unique_ptr<RefPlugin> makeReference_Weave();
std::unique_ptr<RefPlugin> makeReference_Tube2();

std::unique_ptr<RefPlugin> makeReference (const char* n)
{
    if (! std::strcmp (n, "PearLiteEQ"))  return makeReference_PearLiteEQ();
    if (! std::strcmp (n, "WoodenBox"))   return makeReference_WoodenBox();
    if (! std::strcmp (n, "WoodenChest")) return makeReference_WoodenChest();
    if (! std::strcmp (n, "Weave"))       return makeReference_Weave();
    if (! std::strcmp (n, "Tube2"))       return makeReference_Tube2();
    return nullptr;
}
