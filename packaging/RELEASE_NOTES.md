# Kong M100 1.2.2

A ROM-free sample-and-synthesis workstation synthesizer in the spirit of the
late-80s classics, as VST3, AU (macOS), CLAP and a standalone app (macOS,
Linux; Windows standalone opt-in).

## New in 1.2.0
- X-Mod: in a Double program OSC 2 can modulate OSC 1 instead of sounding
  itself, as ring or phase modulation (two knobs in the OSC 2 group). Such a
  note takes one voice instead of two. PM gets gentler toward the top of the
  keyboard so it does not alias.
- Wave sequence: OSC 1 steps through up to eight multisounds with
  crossfades, forward, ping-pong or once, in free time or in sixteenth notes
  of the host tempo. It has its own section "Seq" on the Program page. A
  tempo-synced sequence starts with the note; it does not lock to the bar.
- Three modulation destinations: X-Mod Depth, OSC 2 Level and Seq Rate.
- 21 factory programs that use both (P101 to P121, filed under their
  categories).

## Fixed in 1.2.2
- Page and section buttons: after a click only that button is lit. Before,
  the button of the page or section left behind could stay lit as well.
- The timer that applies learned MIDI controllers only runs while a
  controller is armed or assigned. Before, it ran all the time and kept the
  plugin's event queue busy; on Linux, hosts built with a JUCE from before
  September 2026 could then crash when they unloaded the plugin.

1.2.1 was tagged but never published: its Linux build failed the plugin
validator with that crash.

Sessions and presets of 1.0.x, 1.1.0 and 1.2.0 load unchanged; those from
before 1.2 have X-Mod and the sequence off.

## Sound
- 64 voices; Single, Double and Drum programs; combinations of up to eight
  timbres (layer, split, velocity switch) with their own effects.
- Sources: 16 additive waves, a synthesized drum kit, 20 sampled
  multisounds (piano, choir, basses, acoustic kit, strings, brass, winds,
  mallets, guitars) and your own SFZ (WAV / AIFF / FLAC).
- X-Mod (ring, phase modulation) between the two oscillators; wave
  sequences of up to eight steps on OSC 1.
- Band-limited playback (32-tap sinc, octave mip levels), pitch EG, VDF
  (Classic 24 dB or LP24 / LP12 / band / high-pass with resonance), VDA,
  MG, velocity and keyboard tracking.
- Modulation matrix (8 slots), aftertouch, MPE (lower zone).
- Two effect processors with 33 types each (reverbs, early reflections,
  delays, chorus, flanger, phaser, rotary, tremolo, drive, EQ, combinations),
  serial or parallel, plus a master EQ.
- 121 factory programs, 50 combinations; save your own (JSON in
  ~/Music/Kong M100/Presets), usable in combinations.

## Provenance
No ROM data and no firmware code: every curve is a documented formula
(docs/PROVENANCE.md); the samples come from MuseScore_General.sf2 (MIT), the
notices are in SAMPLES_LICENSE.md next to the binaries.

Kong M100 is not affiliated with or endorsed by Korg Inc.

## Download and install
| Platform | File | Formats |
|---|---|---|
| macOS (Apple silicon + Intel) | KongM100-1.2.2-macOS.zip | VST3, AU, CLAP, Standalone |
| Windows | KongM100-1.2.2-Windows.zip | VST3, CLAP |
| Linux | KongM100-1.2.2-Linux.zip | VST3, CLAP, Standalone |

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
