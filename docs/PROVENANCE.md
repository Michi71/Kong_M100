# Provenance

Kong M100 contains no ROM data and no code derived from Korg firmware. This
file lists where every table, curve and sample comes from. Policy and
clean-room rules: [KONZEPT.md, section 2](../KONZEPT.md#2-clean-room-regeln).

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
| Mip-level decimator (`sample.h`) | 33-tap Blackman-windowed sinc at 0.45 of the new rate, decimation by 2 | textbook design | M1 |
| Loop crossfade (`sample.h`) | equal-power (cos/sin), up to 20 ms, baked into the loop end | own design (same rule as Donald D500) | M1 |
| Velocity → gain (`voice.h`) | `(v / 127)²`, placeholder until M2 | none | M1 |
| Init sound (`waves.h`) | additive sawtooth, harmonic h at `1/h · e^(−h/60)`, 256-frame period at 44.1 kHz | own design | M1 |

## Samples

| Source folder | License | Origin |
|---|---|---|
| *(none yet, M0)* | | |
