# mojobox by froebl

Colorbox / Channelstrip fuer Farbe und Mojo (VST3, Stereo, Windows 64-Bit).
Entwickler: froeblAUDIO. Laeuft auf jeder x64-CPU mit SSE2 (kein SSE4/AVX noetig).

Signalkette: Input-Gain -> Transistor -> PearLiteEQ -> Wooden (Box/Chest) -> Weave
-> Tube2 -> Mix -> automatische Pegelanpassung -> Output-Gain

## Installation (Windows)
1. Den Ordner `Mojo Box.vst3` nach `C:\Program Files\Common Files\VST3\` kopieren.
2. In Reaper: Options > Preferences > Plug-ins > VST > "Re-scan".

## Bedienung
- Drehknoepfe: ziehen (hoch/runter oder seitlich) oder Mausrad; Shift = fein; Doppelklick = Grundeinstellung.
- Schiebeschalter ON/OFF: Modul klickfrei ein-/ausschalten. BOX/CHEST: Wooden-Typ.
- AUTO LEVEL: haelt den Ausgang langsam auf Eingangslautstaerke (+-24 dB, friert in Stille ein).
- OVERSAMPLING 1x/2x/4x: Latenz 0/49/83 Samples, wird an den Host gemeldet.
- METER: VU-Anzeige von Eingang (nach Input-Gain) oder Ausgang; 0 VU = -18 dBFS Sinusspitze.
- Fenstergroesse unten rechts ziehen (60-200 %).

## Presets
Standard, Subtil, Warm, Band, Druck, Heiss - in Reaper ueber die Preset-Liste des
FX-Fensters. Presets aendern das Oversampling nicht.

## Lizenzen
Die Module PearLiteEQ, WoodenBox, WoodenChest, Weave und Tube2 sind Portierungen
der Airwindows-Plugins von Chris Johnson (MIT-Lizenz, siehe `LICENSES/Airwindows-MIT.txt`).
Eingebettete Schriften der Oberflaeche: "Yellowtail" von Astigmatic (Apache-Lizenz 2.0,
siehe `LICENSES/Yellowtail-Apache-2.0.txt`) und "Barlow Semi Condensed" von Jeremy Tribby
(SIL Open Font License 1.1, siehe `LICENSES/Barlow-OFL-1.1.txt`).
Gebaut mit JUCE (https://juce.com).
