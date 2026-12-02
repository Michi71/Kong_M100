# Kong M100 1.1.0

A ROM-free sample-and-synthesis workstation synthesizer in the spirit of the
late-80s classics, as VST3, AU (macOS), CLAP and a standalone app (macOS,
Linux; Windows standalone opt-in).

## New in 1.1.0
- The panel is resizable: drag the corner, from 800 to 2120 px wide; the size
  is kept with the session.
- The Program page is split into three sections (Osc, Filter, Amp), each with
  larger, labelled graphs. The window is a good deal lower than before.
- MIDI learn: right click a knob or a choice box, choose "MIDI learn" and move
  a controller. The assignments are kept with the session. (Bank select, the
  sustain pedal and the channel mode messages cannot be assigned.)
- An about box: click the wordmark for version, licence, credits and links.
- Tooltips, and the same fonts as Donald D500 (Roboto Condensed, Roboto Mono).

## Fixed in 1.1.0
- An extreme tuning could stall the audio thread.
- SFZ: numbers that are not finite are ignored with a warning, extreme ones
  limited; regions with `loop_mode=one_shot` / `no_loop` play the whole file
  instead of stopping at the loop end.
- Sustain pedal with MPE: the same key on two channels no longer leaves a note
  hanging.
- A session whose SFZ file is missing keeps the path instead of dropping it on
  the next save; the panel shows "User SFZ: missing".
- Saving a user preset no longer overwrites the file of another preset whose
  name maps to the same file name.
- Closing the editor while the Save dialog is open is safe.

Sessions and presets of 1.0.x load unchanged.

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
| macOS (Apple silicon + Intel) | KongM100-1.1.0-macOS.zip | VST3, AU, CLAP, Standalone |
| Windows | KongM100-1.1.0-Windows.zip | VST3, CLAP |
| Linux | KongM100-1.1.0-Linux.zip | VST3, CLAP, Standalone |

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
