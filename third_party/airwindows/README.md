# Airwindows-Originalquellen (unveraendert)

Quelle: https://github.com/airwindows/airwindows, Verzeichnis `plugins/WinVST/<Plugin>/`,
Commit `6d87013e5091dbc907af7d62ab9451c0afb44b6e` (12.12.2026).
Copyright (c) Chris Johnson / airwindows, MIT-Lizenz (siehe `LICENSE`).

Verwendung in Mojo Box:
* `ci/airwindows_port.py` erzeugt daraus `Source/dsp/airwindows/*.h`: die Audioverarbeitung
  (`processReplacing`), der Konstruktor-Zustand und alle internen Variablen werden
  wortgetreu uebernommen, nur die VST2-Huelle wird ersetzt.
* Die Offline-Tests uebersetzen diese Originale zusaetzlich unveraendert (gegen eine
  kleine VST2-Attrappe in `tests/reference/`) und vergleichen Sample fuer Sample mit der
  Portierung.
