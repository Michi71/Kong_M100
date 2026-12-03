# Kong M100 1.3.0

A ROM-free sample-and-synthesis workstation synthesizer in the spirit of the
late-80s classics, as VST3, AU (macOS), CLAP and a standalone app (macOS,
Linux; Windows standalone opt-in).

## New in 1.3.0
- X-Mod has a third mode, hard sync: OSC 2 sets the period and the depth
  raises OSC 1 up to three octaves above it.
- OSC 2 can have its own filter and amplifier envelope (section "OSC 2").
- A new section "Tone" on the Program page:
  - Vintage: fewer bits, a lower converter rate and converter noise, per
    voice in front of the filter.
  - Shaper: drive, a comb tuned to the note, a formant filter from A to U.
  - Grain: OSC 1 reads its sample in overlapping grains at a position that
    is set, sprayed and modulated apart from the pitch. Not with a wave
    sequence, X-Mod or drums.
  - Unison (up to four detuned voices per oscillator) and drift.
  - MG 2, a second modulation generator for the matrix.
- Every envelope can loop while the key is held.
- Wave sequence: each step has its own transpose and level; step times can
  be triplets; "Bar Lock" lets a note join the sequence where the song is
  (hosts that report the song position); a step lane draws the sequence.
  A step whose multisound has several zones on a key (stereo pairs, layers)
  now plays all of them, up to four, where it played only the first.
- Modulation: source MG 2; destinations Grain Pos, Drive, Vowel, and the
  balance and first parameter of both effects (from the mod wheel and
  aftertouch; the first parameter not on early reflections, drive and EQ
  types).
- 24 more factory programs (145) and 10 more combinations (60).

## Fixed in 1.3.0
- Looped samples no longer swell once per loop. The crossfade at the loop
  end made a loop that fits up to 3 dB louder in its middle, heard as a
  tremolo on the sampled instruments, the trumpet most of all. Your own
  looped SFZ samples are steadier too.

Sessions and presets of earlier versions load unchanged, with the new
features off. Host automation and MIDI learn recorded for a modulation
slot's source or destination point to other entries now, because both lists
grew; set those again.

## Sound
- 64 voices; Single, Double and Drum programs; combinations of up to eight
  timbres (layer, split, velocity switch) with their own effects.
- Sources: 16 additive waves, a synthesized drum kit, 20 sampled
  multisounds (piano, choir, basses, acoustic kit, strings, brass, winds,
  mallets, guitars) and your own SFZ (WAV / AIFF / FLAC).
- X-Mod (ring, phase modulation, hard sync) between the two oscillators;
  wave sequences of up to eight steps on OSC 1; granular playback.
- Per voice in front of the filter: a vintage converter and a shaper
  (drive, comb, formant). Unison, drift, looping envelopes.
- Band-limited playback (32-tap sinc, octave mip levels), pitch EG, VDF
  (Classic 24 dB or LP24 / LP12 / band / high-pass with resonance), VDA,
  two MGs, velocity and keyboard tracking.
- Modulation matrix (8 slots), aftertouch, MPE (lower zone).
- Two effect processors with 33 types each (reverbs, early reflections,
  delays, chorus, flanger, phaser, rotary, tremolo, drive, EQ, combinations),
  serial or parallel, plus a master EQ.
- 145 factory programs, 60 combinations; save your own (JSON in
  ~/Music/Kong M100/Presets), usable in combinations.

## Provenance
No ROM data and no firmware code: every curve is a documented formula
(docs/PROVENANCE.md); the samples come from MuseScore_General.sf2 (MIT), the
notices are in SAMPLES_LICENSE.md next to the binaries.

Kong M100 is not affiliated with or endorsed by Korg Inc.

## Download and install
| Platform | File | Formats |
|---|---|---|
| macOS (Apple silicon + Intel) | KongM100-1.3.0-macOS.zip | VST3, AU, CLAP, Standalone |
| Windows | KongM100-1.3.0-Windows.zip | VST3, CLAP |
| Linux | KongM100-1.3.0-Linux.zip | VST3, CLAP, Standalone |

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
