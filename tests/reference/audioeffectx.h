// Minimale Attrappe des alten Steinberg-VST2-SDK, nur fuer die Offline-Tests:
// Damit lassen sich die UNVERAENDERTEN Airwindows-Quellen uebersetzen und als
// Referenz mit der Portierung vergleichen. Wird nicht ins Plugin eingebaut.
#pragma once
#define __audioeffect__

#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

typedef int32_t VstInt32;
typedef intptr_t VstIntPtr;
typedef VstIntPtr (*audioMasterCallback) (void*, VstInt32, VstInt32, VstIntPtr, void*, float);

enum VstPlugCategory { kPlugCategUnknown = 0, kPlugCategEffect };

enum
{
    kVstMaxProgNameLen   = 24,
    kVstMaxParamStrLen   = 8,
    kVstMaxVendorStrLen  = 64,
    kVstMaxProductStrLen = 64,
    kVstMaxEffectNameLen = 32
};

inline char* vst_strncpy (char* dst, const char* src, size_t maxLen)
{
    strncpy (dst, src, maxLen);
    dst[maxLen] = 0;
    return dst;
}
inline void float2string (float v, char* text, VstInt32 maxLen) { snprintf (text, (size_t) maxLen + 1, "%f", v); }
inline void int2string (VstInt32 v, char* text, VstInt32 maxLen)  { snprintf (text, (size_t) maxLen + 1, "%d", (int) v); }
inline void dB2string (float v, char* text, VstInt32 maxLen)      { snprintf (text, (size_t) maxLen + 1, "%f", v); }

class AudioEffect
{
public:
    virtual ~AudioEffect() = default;
};

class AudioEffectX : public AudioEffect
{
public:
    AudioEffectX (audioMasterCallback, VstInt32, VstInt32) {}

    float getSampleRate() const { return sampleRate; }
    void setSampleRate (float sr) { sampleRate = sr; }

    void setNumInputs (VstInt32) {}
    void setNumOutputs (VstInt32) {}
    void setUniqueID (VstInt32) {}
    void canProcessReplacing (bool = true) {}
    void canDoubleReplacing (bool = true) {}
    void programsAreChunks (bool = true) {}

    virtual void setParameter (VstInt32, float) {}
    virtual void processReplacing (float**, float**, VstInt32) {}

protected:
    float sampleRate = 44100.0f;
};
