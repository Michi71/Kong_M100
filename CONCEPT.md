# Kong M100 – Concept

Kong M100 is a ROM-free sample-and-synthesis synthesizer (plugin and
standalone), inspired by the Korg M1 and extended beyond it. It is the
sister project of [Donald D500](../Donald_D500): the same tools, the same
provenance rules, but an engine of its own.

Kong M100 is an independent project and is not affiliated with Korg Inc.
"M1" is named only to describe the inspiration.

---

## 1. Goals and non-goals

**Goals**
- Reproduce the sound of the M1's signal chain: multisample → filter →
  amplifier → two effect processors, with the Program/Combination structure.
- Zero ROM data, zero ported firmware code. Every table is computed from a
  formula, every sample is freely licensed and documented.
- Extend the M1 considerably (section 6) without losing its typical
  character.
- JUCE, VST3/AU/CLAP/Standalone, macOS, Linux, Windows – as in D500.

**Non-goals**
- No bit-exact emulation. The M1 is a model, not a template to be copied
  exactly.
- No import of M1 SysEx banks in the first version. This is possible later
  as an optional *parameter converter*, but never with sound data.
- No use of data from PicoFaceM1: neither `m1_rom_tables.h` nor
  `m1_pcm.bin` nor the addresses and constants from `doc/ENGINE.md`.

## 2. Clean-room rules

PicoFaceM1 was derived from an OS disassembly and ROM tables. For Kong M100
the following therefore applies:

| allowed | not allowed |
|---|---|
| Owner's Manual, publicly documented parameter ranges (e.g. EG levels 0–99, 33 effect types and their names) | Copying or rewriting code or comments from `PicoFaceM1/src` |
| Listening comparisons and measurements on one's own unit or on PicoFaceM1 as a black box (record, fit a curve) | Taking table values, addresses and coefficients from `ENGINE.md` or `m1_fx_tables.py` |
| General DSP knowledge (sinc interpolation, ZDF SVF, Schroeder/FDN reverb) | Samples from M1 ROMs or sample CDs without a suitable licence |

Every curve gets an entry in `docs/PROVENANCE.md`: formula, source of the
target shape (manual page or measurement) and date. `tools/check_provenance.sh`
is taken over from D500 and extended by one check: every sample needs a
`manifest.json` with licence, author and URL.

## 3. Architecture

```
Combination (up to 8 timbres: layer / split / velocity switch)
 └─ Program
     ├─ OSC 1 ─┐   Multisound (PCM) or Wave (additive/DWGS-like)
     ├─ OSC 2 ─┤   Modes: Single / Double / Drum, OSC 2 delay, detune, interval
     │         ▼
     │   Pitch EG, Pitch MG
     │   VDF  (filter + filter EG, keyboard tracking, velocity)
     │   VDA  (amp EG, velocity, keyboard tracking)
     │   Pan → buses A/B/C/D
     └─ Effect 1 ─┐ serial / parallel
        Effect 2 ─┘ → master EQ → out
```

### Repository layout (as in D500)

| Folder | Contents |
|---|---|
| `engine/` | `namespace m100`, plain C++20 without JUCE: voice, sampler, filter, EG, MG, effects, program and combi |
| `plugin/` | JUCE processor, parameters, preset and sample loading, editor |
| `tests/` | Catch2: engine, curve, effect, preset and provenance tests |
| `tools/extract/` | SoundFont/SFZ → multisound manifest (taken over from D500) |
| `tools/waves/` | Generator for additive single-cycle waves |
| `tools/presets/` | Preset generator (Python) |
| `tools/render/` | Offline render for listening comparisons and regression tests |
| `assets/samples/<source>/` | Samples, `manifest.json`, licence text |
| `docs/` | `PROVENANCE.md`, `ENGINE.md` (own derivations) |

### Taken over from Donald D500

- Build scaffold (Pamplejuce, CMake, CI, LTO switch, CLAP wrapper)
- Sample loading, SoundFont extractor, manifest format, provenance check
- ZDF filter as the basis of the VDF
- Envelope scaffold (adapted to M1-style five-stage EGs)
- Effect building blocks (delay line, reverb, chorus, EQ)
- Editor components, test infrastructure, render tool

## 4. The engine in detail

| Block | M1 model | Kong M100 |
|---|---|---|
| Sample playback | 16 voices, 8-tap interpolation | 64 voices; polyphase windowed sinc with 8 or 16 taps (selectable), mip-mapped samples against aliasing when transposing up |
| Multisound | Key splits, root key, loop | SFZ-like mapping: key and velocity zones, round robin, loop crossfade, stereo |
| Waves | DWGS waves | Additively computed, band-limited single-cycle waves (harmonics designed from scratch) |
| VDF | 24 dB/oct low-pass without resonance | ZDF cascade, mode "Classic" (no resonance, M1 character) plus "Extended" (resonance, LP/BP/HP) |
| EGs | Five stages, level/time 0–99 | Same operating logic; time and level curves as formulas (exponential), target shape by measurement |
| MG (LFO) | Triangle/sawtooth/square/sine, delay | Same shapes plus S&H, fade-in, tempo sync |
| Velocity and key tracking | Tables | Parametric curves (exponent and offset) |
| Control rate | 20.8 ms updates (audible stepping) | Sample-accurate; optionally "Vintage Steps" as a character switch |

## 5. Effects

There are two effect processors with 33 types that follow the M1's list
(hall, room, early reflection, delay, chorus, flanger, exciter, phaser,
rotary, distortion, EQ, combined types). All types are algorithms of their
own; the reverb is an FDN. The parameter ranges follow the manual, the
sound is tuned by ear and by measurement. In addition there is the mode
"Clean" with a higher internal resolution and the mode "Vintage" with
16-bit delay RAM and rate reduction.

## 6. Extensions over the M1

1. 64 voices, stereo samples, velocity layers, round robin
2. Filter with resonance and several types; a second filter in series or in
   parallel
3. Modulation matrix with 8 slots (sources: EGs, MGs, velocity, aftertouch,
   mod wheel, MPE slide and pressure)
4. Combination with 8 timbres and an arpeggiator of its own per timbre
5. User samples: your own WAV or SFZ files as a multisound
6. MPE and microtuning (Scala)
7. Drum kits with their own pan, filter and send per instrument
8. X-Mod: OSC 2 modulates OSC 1 within a voice (ring, phase modulation,
   hard sync) instead of sounding itself
9. Wave sequencing: OSC 1 runs with crossfades through up to eight
   multisounds (forwards, back and forth, once; free or at the host tempo,
   also in triplets and locked to the bar); each step with its own
   transposition and its own level
10. OSC 2 with its own filter and its own amplitude envelope
11. In front of the filter: "Vintage" converter (bits, sample rate, noise)
    and shaper (drive, a comb tuned to the note, formant filter A–U)
12. Granular: OSC 1 reads its sample in overlapping grains; the position
    can be set independently of the pitch, scattered and modulated
13. Unison (up to four detuned voices per oscillator), drift, a second MG,
    envelope loop; modulation destinations in the shaper and in the effects

## 7. Sample canon (the actual bottleneck)

Checked list of candidates with licences: [docs/M4_CANDIDATES.md](docs/M4_CANDIDATES.md).

The M1 character is carried mainly by a few sounds. For this list, free
sources are sought and rated (licence, quality, size):

| Priority | Sound | Candidate sources (to be checked) |
|---|---|---|
| A | Piano (the "M1 Piano" house sound) | Salamander Grand (CC-BY), upright pianos from VSCO-2 CE (CC0) |
| A | Organ 2 (percussive house organ) | **synthesize it ourselves** (additive with click) |
| A | Choir/Voices | VSCO-2 CE, Sonatina (CC-Sampling+), own recordings |
| A | Fretless and slap bass | Freesound (CC0/CC-BY only), own recordings |
| A | Drums (kick, snare, hats, percussion) | Own synthesis plus CC0 collections |
| B | Strings, brass, flute, pan flute, bell, marimba, kalimba | VSCO-2 CE, Philharmonia (check the licence), MuseScore General (already in D500) |
| C | Guitars, sitar, special effects | As needed |

After that the samples are processed to approach the model: shortened
loops, 16-bit or sample-rate colouring as an option, EQ matching by
listening comparison. A script in `tools/extract/` documents these steps so
that they stay reproducible.

## 8. Presets

The presets come from the generator `tools/presets/make_presets.py`. About
100 programs and 50 combinations, freely named, so no M1 preset names. They
follow typical sound categories, not the factory programs.

## 9. Milestones

| # | Result | Check |
|---|---|---|
| M0 | Scaffold taken over from D500, CI green, empty plugin loads | `ctest`, pluginval |
| M1 | Sampler voice: multisound from SFZ or SF2, sinc interpolation, loops | Aliasing and loop tests, render comparison |
| M2 | VDF, VDA and EGs, MG, velocity: a playable Single program | Curve tests against formulas |
| M3 | Double mode, Drum mode, wave generator | Tests and listening |
| M4 | Sample canon priority A obtained, licences checked | `check_provenance.sh` |
| M5 | Effects: first reverb, delay, chorus, rotary, then the rest | Impulse-response and stability tests |
| M6 | Combinations, editor UI, 30 first presets | Editor tests, demo render |
| M7 | Extensions: modulation matrix, resonant filter, MPE, user samples | Tests |
| M8 | Canon B and C, 100 + 50 presets, release 1.0 | Release checklist from D500 |

Optional after 1.0: a Pico port (RP2350) of the engine without JUCE, as the
ROM-free counterpart of PicoFaceM1 in the collection.

## 10. Open decisions

1. **Licence of the project:** as for D500? Note: CC-BY-SA samples require
   the sample packages to be passed on under the same licence.
2. **Size of the bundled samples:** a download package of < 200 MB, or
   packages that can be loaded later?
3. **Own recordings:** should bass and choir be recorded ourselves? That
   gives the cleanest provenance.
4. **SysEx converter** for M1 programs (parameters only, no sound data):
   wanted, or deliberately left out?
5. **Name and trademark:** check "Kong M100" before the release.
