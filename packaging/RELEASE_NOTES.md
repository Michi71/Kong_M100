# Kong M100 1.0.1

## Fixed in 1.0.1
- The panel's accent colour came out transparent in the release builds of
  1.0.0: the knob value rings, LEDs, section names and the "M100" wordmark were
  invisible. (A static colour was read before it was initialised; only the
  link-time-optimised release builds were affected.)

## About 1.0.0

The first release: a ROM-free sample-and-synthesis workstation synthesizer
in the spirit of the late-80s classics, as VST3, AU (macOS), CLAP and a
standalone app (macOS, Linux; Windows standalone opt-in).

## Sound
- 64 voices; Single, Double and Drum programs; combinations of up to eight
  timbres (layer, split, velocity switch) with their own effects.
- Sources: 16 additive waves, a synthesized drum kit, 20 sampled
  multisounds (piano, choir, basses, acoustic kit, strings, brass, winds,
  mallets, guitars) and your own SFZ (WAV / AIFF / FLAC).
- Band-limited playback (32-tap sinc, octave mip levels), pitch EG, VDF
  (Classic 24 dB or LP24 / LP12 / band / high-pass with resonance), VDA,
  MG, velocity and keyboard tracking.
- Modulation matrix (8 slots), aftertouch, MPE (lower zone).
- Two effect processors with 33 types each (reverbs, early reflections,
  delays, chorus, flanger, phaser, rotary, tremolo, drive, EQ, combinations),
  serial or parallel, plus a master EQ.
- 100 factory programs, 50 combinations; save your own (JSON in
  ~/Music/Kong M100/Presets), usable in combinations.

## Provenance
No ROM data and no firmware code: every curve is a documented formula
(docs/PROVENANCE.md); the samples come from MuseScore_General.sf2 (MIT), the
notices are in SAMPLES_LICENSE.md next to the binaries.

Kong M100 is not affiliated with or endorsed by Korg Inc.

## Download and install
| Platform | File | Formats |
|---|---|---|
| macOS (Apple silicon + Intel) | KongM100-1.0.1-macOS.zip | VST3, AU, CLAP, Standalone |
| Windows | KongM100-1.0.1-Windows.zip | VST3, CLAP |
| Linux | KongM100-1.0.1-Linux.zip | VST3, CLAP, Standalone |

Unzip and copy the plugins into your plug-in folders:
- macOS: `~/Library/Audio/Plug-Ins/VST3`, `.../Components` (AU), `.../CLAP`;
  the app anywhere, e.g. `/Applications`.
- Windows: `C:\Program Files\Common Files\VST3` and `...\CLAP`.
- Linux: `~/.vst3` and `~/.clap`.

Then let the host rescan its plugins. The binaries are not code-signed: on
macOS, if Gatekeeper blocks them, allow them under System Settings → Privacy &
Security (or run `xattr -dr com.apple.quarantine` on the copied bundles). The
Windows standalone app is left out for now; the VST3 and CLAP work in any host.

User presets are saved to `~/Music/Kong M100/Presets`.

## Verify a download
Compare the ZIP with `SHA256SUMS.txt` (every file inside: `SHA256SUMS-contents.txt`),
or check where it was built:
`gh attestation verify <file> -R Michi71/Kong_M100`
