#!/usr/bin/env python3
"""Erzeugt aus den unveraenderten Airwindows-Quellen (third_party/airwindows/<Name>/)
eine JUCE-taugliche Klasse Source/dsp/airwindows/<Name>.h.

Uebernommen werden WORTGETREU:
  * alle globalen Konstanten des Headers (z. B. Verzoegerungslaengen d4A ...)
  * alle Membervariablen (interner Zustand)
  * der Konstruktor-Code (Startzustand)
  * der komplette Rumpf von processReplacing() (Audioverarbeitung)

Ersetzt wird nur die VST2-Huelle: statt float-Ein-/Ausgangspuffern wird in-place auf
double-Puffern gearbeitet, getSampleRate() liefert die vom Plugin gesetzte Rate.
Einzige inhaltliche Abweichung: das Ergebnis wird nicht auf float gerundet (die Kette
rechnet in double weiter); die Airwindows-eigene Float-Dither-Stufe bleibt erhalten.

Aufruf:  python3 ci/airwindows_port.py <Name> [<Name> ...]
"""
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
SRC = ROOT / "third_party" / "airwindows"
DST = ROOT / "Source" / "dsp" / "airwindows"


def read(p):
    return p.read_text(encoding="utf-8", errors="strict").replace("\r\n", "\n")


def extract_globals(h):
    # Alles zwischen dem Parameter-enum und "class": Konstanten wie d4A ...
    m = re.search(r"kNumParameters\s*=\s*\d+\s*\n\s*\};[^\n]*\n(.*?)\nclass ", h, re.S)
    if not m:
        raise SystemExit("Header-Struktur unbekannt (globals)")
    lines = [l for l in m.group(1).split("\n")
             if not re.search(r"kNumPrograms|kNumInputs|kNumOutputs|kUniqueId", l)]
    return "\n".join(lines).strip("\n")


def extract_members(h):
    m = re.search(r"\nprivate:\n(.*?)\n\};\s*\n\s*#endif", h, re.S)
    if not m:
        raise SystemExit("Header-Struktur unbekannt (members)")
    lines = [l for l in m.group(1).split("\n") if "_programName" not in l and "_canDo" not in l]
    return "\n".join(lines)


def extract_ctor(cpp, name):
    m = re.search(re.escape(name) + r"::" + re.escape(name)
                  + r"\(audioMasterCallback audioMaster\)\s*:\s*AudioEffectX\(audioMaster, kNumPrograms, kNumParameters\)\s*\{\n(.*?)\n[ \t]*_canDo\.insert",
                  cpp, re.S)
    if not m:
        raise SystemExit("Konstruktor nicht gefunden")
    return m.group(1)


def extract_process(proc, name):
    start = proc.index("void " + name + "::processReplacing(")
    end = proc.index("void " + name + "::processDoubleReplacing(")
    body = proc[start:end].rstrip()
    # Rumpf zwischen der ersten "{" und der letzten "}"
    body = body[body.index("{") + 1: body.rindex("}")]
    header = re.compile(r"\s*float\* in1\s*=\s*inputs\[0\];\s*float\* in2\s*=\s*inputs\[1\];\s*"
                        r"float\* out1\s*=\s*outputs\[0\];\s*float\* out2\s*=\s*outputs\[1\];")
    if not header.match(body):
        raise SystemExit("processReplacing-Kopf unbekannt")
    body = header.sub("\n    double* in1  = inputL;\n    double* in2  = inputR;\n"
                      "    double* out1 = inputL;\n    double* out2 = inputR;", body, count=1)
    return body


def generate(name):
    d = SRC / name
    h = read(d / f"{name}.h")
    cpp = read(d / f"{name}.cpp")
    proc = read(d / f"{name}Proc.cpp")

    glob = extract_globals(h)
    members = extract_members(h)
    ctor = extract_ctor(cpp, name)
    process = extract_process(proc, name)
    reset_lines = "\n".join(l for l in ctor.split("\n") if "fpd" not in l)

    out = f"""// AUTOMATISCH ERZEUGT von ci/airwindows_port.py - nicht von Hand aendern.
//
// Airwindows {name} - Copyright (c) Chris Johnson / airwindows, MIT-Lizenz
// (siehe LICENSES/Airwindows-MIT.txt). Original: third_party/airwindows/{name}/
// Audioverarbeitung, Konstanten, Zustand und Startwerte sind wortgetreu uebernommen.
#pragma once

#include <math.h>
#include <stdint.h>
#include <stdlib.h>

#if defined (__clang__)
 #pragma clang diagnostic push
 #pragma clang diagnostic ignored "-Weverything"
#elif defined (__GNUC__)
 #pragma GCC diagnostic push
 #pragma GCC diagnostic ignored "-Wall"
 #pragma GCC diagnostic ignored "-Wextra"
 #pragma GCC diagnostic ignored "-Wconversion"
 #pragma GCC diagnostic ignored "-Wsign-conversion"
 #pragma GCC diagnostic ignored "-Wshadow"
 #pragma GCC diagnostic ignored "-Wfloat-equal"
 #pragma GCC diagnostic ignored "-Wfloat-conversion"
 #pragma GCC diagnostic ignored "-Wdouble-promotion"
 #pragma GCC diagnostic ignored "-Wunused-variable"
 #pragma GCC diagnostic ignored "-Wunused-but-set-variable"
#elif defined (_MSC_VER)
 #pragma warning (push, 0)
#endif

namespace airwindows_{name}
{{
typedef int32_t VstInt32;

{glob}

class {name}
{{
public:
    {name}()
    {{
        // Startzustand aus dem Original-Konstruktor (inkl. Zufalls-Startwert fuer den Dither)
{ctor}
    }}

    // Zustand wie beim Laden des Plugins (ohne neuen Zufalls-Startwert: kein rand() im Audio-Thread)
    void reset()
    {{
{reset_lines}
    }}

    void setSampleRate (double newRate) {{ currentSampleRate = newRate; }}
    double getSampleRate() const {{ return currentSampleRate; }}

    // In-place: inputL/inputR werden ueberschrieben.
    void processReplacing (double* inputL, double* inputR, VstInt32 sampleFrames)
    {{{process}}}

    // ---- Zustand und Parameter (A, B, ... im Bereich 0..1, wie im Original) ----
{members}

private:
    double currentSampleRate = 44100.0;
}};
}} // namespace airwindows_{name}

#if defined (__clang__)
 #pragma clang diagnostic pop
#elif defined (__GNUC__)
 #pragma GCC diagnostic pop
#elif defined (_MSC_VER)
 #pragma warning (pop)
#endif
"""
    DST.mkdir(parents=True, exist_ok=True)
    (DST / f"{name}.h").write_text(out, encoding="utf-8")
    print("erzeugt:", DST / f"{name}.h")


if __name__ == "__main__":
    for n in sys.argv[1:]:
        generate(n)
