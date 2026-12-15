# Provenance

Kong M100 contains no ROM data and no code derived from Korg firmware. This
file lists where every table, curve and sample comes from. Policy and
clean-room rules: [CONCEPT.md, section 2](../CONCEPT.md#2-clean-room-rules).

`tools/check_provenance.sh` enforces the mechanical part (CI job "Repository
checks"):

1. no references to M1 ROM chips, OS addresses or the PicoFaceM1 extraction
   tools in `engine/`, `plugin/`, `tests/`, `tools/`, `assets/`;
2. no ROM-like or SysEx files in the tree;
3. every audio file under `assets/samples/<source>/` is listed in that
   folder's `manifest.json` with license and attribution.

## Tables and curves

| What | Formula / method | Target shape from | Added |
|---|---|---|---|
| Interpolation kernel (`engine/include/m100/sinc.h`) | Kaiser-windowed sinc, 32 taps, β = 8, 256 phases × 12 cutoffs (1.0 … 0.45), each phase normalised to unity DC gain | textbook design (Kaiser window), no target from an instrument | M1 |
| Cutoff per read step | `1.2 / step − 0.14` (stop band where an alias would land below 0.8 × output Nyquist) | own design rule, checked by `engine_test.cpp` | M1 |
| Mip-level decimator (`sample.h`) | 65-tap Kaiser-windowed sinc (β = 9), −6 dB at 0.205 of the old rate, decimation by 2; loops read periodically | textbook design | M1, revised M3 |
| Loop crossfade (`sample.h`) | equal-power (cos/sin), up to 20 ms, baked into the loop end | own design (same rule as Donald D500) | M1 |
| EG time (`curves.h`) | `0.001 s · 30000^((t − 1) / 98)`, 0 = instant (1 ms … 30 s) | musical range, own choice | M2 |
| VDF cutoff | `20 Hz · 2^(10 · c / 99)` (20 Hz … 20.5 kHz) | own choice | M2 |
| Resonance → Q | `0.5 · 50^(r / 99)` | own choice | M2 |
| MG frequency / delay | `0.03 Hz · 1000^(f / 99)`; delay `5 s · (d / 99)²`, fade-in over the same time | own choice | M2 |
| Intensities | `x·|x|` with `x = i / 99` (fine at low settings); pitch EG and MG: 1 octave at 99, VDF EG: 8 octaves, VDF velocity and MG→VDF: 4 octaves, VDA kbd: 6 dB / octave | own choice | M2 |
| VDA level | `(l / 99)²` | own choice | M2 |
| Velocity → gain | `(1 − s) + s · (v / 127)²` with `s = sens / 99` | own choice | M2 |
| VDF filter (`filter.h`) | zero-delay-feedback SVF (A. Simper's published trapezoidal design); Classic = two Butterworth sections (Q 0.5412, 1.3066) | textbook design, same code family as Donald D500 | M2 |
| Built-in waves (`waves.h`) | 16 additive recipes (saw, square, pulses, triangle, sine, three drawbar-style organs, formant-weighted vox/brass, hollow, sparse digital, bell harmonics), each at a 2048- and a 256-frame period, 44.1 kHz | own recipes, no instrument's wave as target | M1, M3 |
| Synth Kit (`waves.h`) | kick (sine with pitch sweep), snare (two sines + high-passed noise), clap (filtered noise bursts), hats and cymbal (six square partials + noise, high-passed), toms (sine with pitch drop); General MIDI keys | own synthesis recipes | M3 |
| OSC 2 delay | same curve as the EG times | own choice | M3 |
| Voice steal fade | linear, 5 ms | own choice | M3 |
| Reverb (`fx/reverb.h`) | 8-line FDN, Hadamard matrix, line lengths 29.7…73.1 ms × size, gains `10^(−3·len/(T60·fs))`, one-pole damping, 4 input allpasses, slow line modulation; type presets (size, diffusion, damping, modulation, low cut) chosen by ear | textbook FDN design (Jot / Stautner–Puckette family) | M5 |
| Early reflections | 24 taps from a fixed-seed generator per pattern (hall: quadratic spacing, room: linear, gated: flat, reverse: rising) | own design | M5 |
| Delay, chorus, flanger, phaser, tremolo, rotary | standard structures (Hermite-interpolated modulated delays, six first-order allpasses 200 Hz–4 kHz, rotor speeds 0.8/6.7 Hz horn and 0.67/5.8 Hz drum, crossover 800 Hz) | common textbook values, no instrument measured | M5 |
| Drive | tanh with first-order antiderivative anti-aliasing (log cosh) | published ADAA method (Parker et al.) | M5 |
| EQ | RBJ cookbook biquads; master shelves at 200 Hz / 6 kHz | textbook | M5 |
| Knob curves | reverb time `0.2 · 60^(k/99)` s, delay `0.01 + 1.49·(k/99)²` s, damping `1.5 · 12^((99−k)/99)` kHz | own choice | M5 |

## Presets

The factory programs and combinations (`assets/presets/`) are written by
`tools/presets/make_presets.py` from parameter values chosen for this
project; their names are its own. None is a transcription of another
instrument's factory sound.

## Samples

| Source folder | License | Origin |
|---|---|---|
| `assets/samples/musescore_general/` | MIT (see its LICENSE.md) | MuseScore_General.sf2 v0.2, SHA-256 `ee51d2c4…8b9bf3`, exported by `tools/extract/sf2_multisound.py`; 20 multisounds: piano, e.piano, choir, voice, fretless/slap/finger bass, acoustic kit, strings, brass, trumpet, flute, pan flute, marimba, vibraphone, tubular bell, kalimba, nylon guitar, orchestra hit, sitar |
| `examples/sfz/glass_tines/` (example, not built into the plugin) | AGPL-3.0-or-later, like the code | synthesized by `examples/sfz/make_glass_tines.py` (sines and seeded noise), no recording |
