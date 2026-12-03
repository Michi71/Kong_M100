# Kong M100 – Konzept

Kong M100 ist ein ROM-freier Sample-and-Synthesis-Synthesizer (Plugin und
Standalone), inspiriert vom Korg M1 und darüber hinaus erweitert. Er ist das
Schwesterprojekt zu [Donald D500](../Donald_D500): gleiche Werkzeuge, gleiche
Herkunftsregeln, aber eine eigene Engine.

Kong M100 ist ein unabhängiges Projekt und steht in keiner Verbindung zur
Korg Inc. „M1“ wird nur genannt, um die Inspiration zu beschreiben.

---

## 1. Ziele und Nicht-Ziele

**Ziele**
- Die Signalkette des M1 klanglich nachbilden: Multisample → Filter →
  Verstärker → zwei Effektprozessoren, Program/Combination-Struktur.
- Null ROM-Daten, null portierter Firmware-Code. Jede Tabelle wird aus
  einer Formel berechnet, jedes Sample ist frei lizenziert und belegt.
- Den M1 deutlich erweitern (Abschnitt 6), ohne den typischen Charakter zu
  verlieren.
- JUCE, VST3/AU/CLAP/Standalone, macOS, Linux, Windows – wie D500.

**Nicht-Ziele**
- Keine bit-genaue Emulation. Der M1 dient als Vorbild, nicht als Vorlage,
  die exakt kopiert wird.
- Kein Import von M1-SysEx-Bänken in der ersten Version. Das ist später
  optional als *Parameter-Konverter* möglich, aber nie mit Klangdaten.
- Kein Bezug zu Daten aus PicoFaceM1: weder `m1_rom_tables.h` noch
  `m1_pcm.bin` noch die Adressen und Konstanten aus `doc/ENGINE.md`.

## 2. Clean-Room-Regeln

PicoFaceM1 wurde aus OS-Disassembly und ROM-Tabellen abgeleitet. Für Kong
M100 gilt deshalb:

| erlaubt | nicht erlaubt |
|---|---|
| Owner's Manual, öffentlich dokumentierte Parameterbereiche (z. B. EG-Level 0–99, 33 Effekttypen und ihre Namen) | Code oder Kommentare aus `PicoFaceM1/src` kopieren oder umschreiben |
| Hörvergleiche und Messungen am eigenen Gerät bzw. an PicoFaceM1 als Black Box (Aufnahme rein, Kurve fitten) | Tabellenwerte, Adressen und Koeffizienten aus `ENGINE.md` oder `m1_fx_tables.py` übernehmen |
| allgemeines DSP-Wissen (Sinc-Interpolation, ZDF-SVF, Schroeder/FDN-Hall) | Samples aus M1-ROMs oder Sample-CDs ohne passende Lizenz |

Jede Kurve bekommt in `docs/PROVENANCE.md` einen Eintrag: Formel, Quelle der
Zielform (Manual-Seite oder Messung) und Datum. `tools/check_provenance.sh`
aus D500 wird übernommen und um eine Prüfung erweitert: Jedes Sample braucht
ein `manifest.json` mit Lizenz, Autor und URL.

## 3. Architektur

```
Combination (bis 8 Timbres: Layer / Split / Velocity-Switch)
 └─ Program
     ├─ OSC 1 ─┐   Multisound (PCM) oder Wave (additiv/DWGS-artig)
     ├─ OSC 2 ─┤   Modi: Single / Double / Drum, OSC2-Delay, Detune, Interval
     │         ▼
     │   Pitch-EG, Pitch-MG
     │   VDF  (Filter + Filter-EG, Keyboard-Tracking, Velocity)
     │   VDA  (Amp-EG, Velocity, Keyboard-Tracking)
     │   Pan → Busse A/B/C/D
     └─ Effekt 1 ─┐ seriell / parallel
        Effekt 2 ─┘ → Master-EQ → Out
```

### Repository-Layout (wie D500)

| Ordner | Inhalt |
|---|---|
| `engine/` | `namespace m100`, reines C++20 ohne JUCE: Voice, Sampler, Filter, EG, MG, Effekte, Program und Combi |
| `plugin/` | JUCE-Prozessor, Parameter, Preset- und Sample-Laden, Editor |
| `tests/` | Catch2: Engine-, Kurven-, Effekt-, Preset- und Provenance-Tests |
| `tools/extract/` | SoundFont/SFZ → Multisound-Manifest (übernommen aus D500) |
| `tools/waves/` | Generator für additive Single-Cycle-Wellen |
| `tools/presets/` | Preset-Generator (Python) |
| `tools/render/` | Offline-Render für Hörvergleiche und Regressionstests |
| `assets/samples/<quelle>/` | Samples, `manifest.json`, Lizenztext |
| `docs/` | `PROVENANCE.md`, `ENGINE.md` (eigene Herleitungen) |

### Aus Donald D500 übernehmen

- Build-Gerüst (Pamplejuce, CMake, CI, LTO-Schalter, CLAP-Wrapper)
- Sample-Laden, SoundFont-Extraktor, Manifest-Format, Provenance-Check
- ZDF-Filter als Grundlage für den VDF
- Envelope-Grundgerüst (wird für M1-artige 5-Stufen-EGs angepasst)
- Effekt-Bausteine (Delay-Line, Hall, Chorus, EQ)
- Editor-Komponenten, Test-Infrastruktur, Render-Tool

## 4. Engine im Detail

| Block | M1-Vorbild | Kong M100 |
|---|---|---|
| Sample-Wiedergabe | 16 Stimmen, 8-Tap-Interpolation | 64 Stimmen; Polyphase-Windowed-Sinc mit 8 oder 16 Taps (wählbar), Mip-Map-Samples gegen Aliasing beim Hochtransponieren |
| Multisound | Key-Splits, Root-Key, Loop | SFZ-artiges Mapping: Key- und Velocity-Zonen, Round-Robin, Loop-Crossfade, Stereo |
| Waves | DWGS-Wellen | additiv berechnete, bandbegrenzte Single-Cycle-Wellen (Harmonik selbst entworfen) |
| VDF | 24 dB/oct Tiefpass ohne Resonanz | ZDF-Kaskade, Modus „Classic“ (ohne Resonanz, M1-Charakter) plus „Extended“ (Resonanz, LP/BP/HP) |
| EGs | 5-Stufen, Level/Time 0–99 | gleiche Bedienlogik; Zeit- und Level-Kurven als Formeln (exponentiell), Zielform per Messung |
| MG (LFO) | Dreieck/Sägezahn/Rechteck/Sinus, Delay | gleiche Formen plus S&H, Fade-In, Tempo-Sync |
| Velocity und Keytracking | Tabellen | parametrische Kurven (Exponent und Offset) |
| Steuerrate | 20,8-ms-Updates (hörbares Stufen-Verhalten) | Sample-genau; optional „Vintage Steps“ als Charakter-Schalter |

## 5. Effekte

Es gibt zwei Effektprozessoren mit 33 Typen, die sich an der Liste des M1
orientieren (Hall, Room, Early Reflection, Delay, Chorus, Flanger, Exciter,
Phaser, Rotary, Distortion, EQ, Kombi-Typen). Alle Typen sind eigene
Algorithmen, als Hall dient ein FDN. Die Parameterbereiche richten sich nach
dem Manual, die klangliche Abstimmung erfolgt nach Gehör und Messung.
Zusätzlich gibt es den Modus „Clean“ mit höherer interner Auflösung und den
Modus „Vintage“ mit 16-Bit-Delay-RAM und Rate-Reduktion.

## 6. Erweiterungen gegenüber dem M1

1. 64 Stimmen, Stereo-Samples, Velocity-Layer, Round-Robin
2. Filter mit Resonanz und mehreren Typen; zweites Filter seriell oder parallel
3. Modulationsmatrix mit 8 Slots (Quellen: EGs, MGs, Velocity, Aftertouch,
   Mod-Wheel, MPE-Slide und -Pressure)
4. Combination mit 8 Timbres und eigenem Arpeggiator pro Timbre
5. User-Samples: eigene WAV- oder SFZ-Dateien als Multisound
6. MPE und Microtuning (Scala)
7. Drum-Kits mit eigenem Pan, Filter und Send pro Instrument
8. X-Mod: OSC 2 moduliert OSC 1 in einer Stimme (Ring, Phasenmodulation, Hard Sync)
   statt selbst zu klingen
9. Wave Sequencing: OSC 1 läuft mit Überblendungen durch bis zu acht
   Multisounds (vorwärts, hin und her, einmal; frei oder im Host-Tempo, auch
   triolisch und an den Takt gebunden); jeder Schritt mit eigener
   Transposition und eigenem Pegel
10. OSC 2 mit eigenem Filter und eigener Lautstärke-Hüllkurve
11. Vor dem Filter: „Vintage"-Wandler (Bits, Abtastrate, Rauschen) und Shaper
    (Drive, auf die Note gestimmter Kamm, Formantfilter A–U)
12. Granular: OSC 1 liest sein Sample in überlappenden Grains; die Position
    ist von der Tonhöhe getrennt einstellbar, streubar und modulierbar
13. Unisono (bis vier verstimmte Stimmen je Oszillator), Drift, zweiter MG,
    Hüllkurven-Loop; Mod-Ziele im Shaper und in den Effekten

## 7. Sample-Kanon (der eigentliche Engpass)

Geprüfte Kandidatenliste mit Lizenzen: [docs/M4_KANDIDATEN.md](docs/M4_KANDIDATEN.md).

Den M1-Charakter tragen vor allem wenige Klänge. Für diese Liste werden freie
Quellen gesucht und bewertet (Lizenz, Qualität, Größe):

| Priorität | Klang | Quellen-Kandidaten (zu prüfen) |
|---|---|---|
| A | Piano (der „M1-Piano“-House-Sound) | Salamander Grand (CC-BY), Upright-Pianos aus VSCO-2 CE (CC0) |
| A | Organ 2 (perkussive House-Orgel) | **selbst synthetisieren** (additiv mit Click) |
| A | Choir/Voices | VSCO-2 CE, Sonatina (CC-Sampling+), eigene Aufnahmen |
| A | Fretless und Slap Bass | Freesound (nur CC0/CC-BY), eigene Aufnahmen |
| A | Drums (Kick, Snare, Hats, Percussion) | eigene Synthese plus CC0-Sammlungen |
| B | Strings, Brass, Flute, Pan Flute, Bell, Marimba, Kalimba | VSCO-2 CE, Philharmonia (Lizenz prüfen), MuseScore General (bereits in D500) |
| C | Gitarren, Sitar, Spezialeffekte | nach Bedarf |

Danach werden die Samples bearbeitet, um sich dem Vorbild anzunähern:
gekürzte Loops, 16-Bit- oder Sample-Rate-Färbung als Option, EQ-Matching per
Hörvergleich. Die Eingriffe dokumentiert ein Skript in `tools/extract/`,
damit sie reproduzierbar bleiben.

## 8. Presets

Die Presets kommen aus dem Generator `tools/presets/make_presets.py`. Etwa
100 Programs und 50 Combinations, frei benannt, also keine M1-Preset-Namen.
Sie orientieren sich an typischen Klangkategorien, nicht an den
Factory-Programmen.

## 9. Meilensteine

| # | Ergebnis | Prüfung |
|---|---|---|
| M0 | Gerüst aus D500 übernommen, CI grün, leeres Plugin lädt | `ctest`, pluginval |
| M1 | Sampler-Voice: Multisound aus SFZ oder SF2, Sinc-Interpolation, Loops | Aliasing- und Loop-Tests, Render-Vergleich |
| M2 | VDF, VDA und EGs, MG, Velocity: ein spielbares Single-Program | Kurventests gegen Formeln |
| M3 | Double-Mode, Drum-Mode, Waves-Generator | Tests und Hörprobe |
| M4 | Sample-Kanon Priorität A beschafft, Lizenzen geprüft | `check_provenance.sh` |
| M5 | Effekte: zuerst Hall, Delay, Chorus, Rotary, dann die übrigen | Impulsantwort- und Stabilitätstests |
| M6 | Combinations, Editor-UI, 30 erste Presets | Editor-Tests, Demo-Render |
| M7 | Erweiterungen: Modulationsmatrix, Resonanzfilter, MPE, User-Samples | Tests |
| M8 | Kanon B und C, 100 + 50 Presets, Release 1.0 | Release-Checkliste aus D500 |

Optional nach 1.0: Pico-Port (RP2350) der Engine ohne JUCE, als ROM-freies
Gegenstück zu PicoFaceM1 in der Collection.

## 10. Offene Entscheidungen

1. **Lizenz des Projekts:** wie bei D500? Achtung: CC-BY-SA-Samples verlangen,
   dass die Sample-Pakete unter derselben Lizenz weitergegeben werden.
2. **Mitgelieferte Sample-Größe:** Download-Paket mit < 200 MB oder
   nachladbare Pakete?
3. **Eigene Aufnahmen:** Sollen Bass und Choir selbst aufgenommen werden?
   Das ergibt die sauberste Herkunft.
4. **SysEx-Konverter** für M1-Programme (nur Parameter, ohne Klangdaten):
   gewünscht oder bewusst weglassen?
5. **Name und Markenrecht:** „Kong M100“ vor dem Release prüfen.
