# Kong M100 1.4.8

A ROM-free sample-and-synthesis workstation synthesizer in the spirit of the
late-80s classics, as VST3, AU (macOS), CLAP and a standalone app (macOS,
Linux).

## Fixed in 1.4.8
- **Strings and Choir Aah in the centre:** these two multisounds came out of
  the oscillator panned hard left. They now sit in the centre like all the
  others ([issue #33](https://github.com/Michi71/Kong_M100/issues/33)). The
  programs and combinations that use them move to the centre with them, also
  in existing sessions; if you had panned them right to compensate, undo that.
- Nothing else changed: the other sounds, the presets and the sessions are
  those of 1.4.7.

## Changed in 1.4.7
- **macOS, signed and notarized:** the plugins and the standalone app are now
  signed with a Developer ID and notarized by Apple. macOS opens them without a
  warning, and nothing has to be allowed under System Settings > Privacy &
  Security any more.
- Nothing else changed: the sound, the presets and the sessions are those of 1.4.6.

## Fixed in 1.4.6
- **macOS, "damaged" VST3:** macOS could refuse the downloaded VST3 as a
  damaged file. Its signature was made before the last file was added to the
  bundle, and so was not valid. All macOS bundles are now signed when they are
  complete, and every build checks the signatures. They are signed ad hoc, not
  notarized by Apple: macOS may still ask you to allow them once under System
  Settings > Privacy & Security.
- Nothing else changed: the sound, the presets and the sessions are those of 1.4.5.

## Fixed in 1.4.5
- **Distortion with chords:** the voices add up, so a chord played hard
  went over full scale in 28 of the 205 programs and combinations (Rising
  Sweep by up to 6 dB) and was clipped. A safety limiter at -1 dBFS after
  the volume now turns such peaks down smoothly; below it the sound passes
  untouched.
- A new parameter, **Safety Limiter** (on by default), switches it off. It
  belongs to the performance settings, not to a program; sessions of 1.4.4
  load with it on.
- The plug-in now reports a latency of 1.5 ms (the limiter's lookahead),
  which the host compensates. The sound and the presets are those of 1.4.4.

## Fixed in 1.4.4
- **Choosing a combi's programs:** a click on a program in a timbre's list
  on the Combi page sometimes did not choose it. The list held all programs
  in one column, taller than the window, and scrolled; near its ends a click
  scrolled it instead, and a click right after it scrolled could choose the
  program that was highlighted before. The list now opens the programs by
  category, like the preset menu, and every other choice list forms columns
  before it would scroll.
- Nothing else changed: the sound, the presets and the sessions are those of 1.4.3.

## Fixed in 1.4.3
- **macOS 10.15 Catalina:** the plugins are now built for macOS 10.15 and
  later. Until now they required macOS 11 Big Sur, and on Catalina they did
  not load reliably ([issue #1 of Donald SH1010](https://github.com/Michi71/Donald_SH1010/issues/1)).
- Nothing else changed: the sound, the presets and the sessions are those of 1.4.2.

## Changed in 1.4.2
- What Kong M100 reads from an SFZ file is documented, with a working
  example: [examples/sfz](https://github.com/Michi71/Kong_M100/tree/v1.4.2/examples/sfz)
  in the repository. It lists the supported headers and opcodes, what is
  ignored, and the limits, and has a small multisound (key zones, a velocity
  switch, loops from the file and from the SFZ, a layered one-shot) to load
  with "Load SFZ...".
- Nothing else changed: the sound, the presets and the sessions are those of
  1.4.1.

## Changed in 1.4.1
- The modulation generator is easier to find: the MG and MG 2 sections, their
  tooltips and the MG graph now read "MG (LFO)". The knob "Wheel > Pitch"
  says what it does: how much vibrato the mod wheel adds (0: none).
  If every preset has vibrato, a mod wheel (MIDI CC 1) is not at zero: almost
  every program lets the wheel add the MG to the pitch.
- MIDI "Reset All Controllers" (CC 121) is obeyed: mod wheel, pitch bend and
  aftertouch go back to rest and the sustain pedal is lifted; on an MPE note
  channel, that channel's bend and pressure.
- Nothing else changed: the sound, the presets and the sessions are those of
  1.4.0. Parameter names in the host stay "MG".

## New in 1.4.0
- The graphs follow the note that sounds (Program mode):
  - Envelopes (pitch, VDF, VDA and those of OSC 2): a dot runs along the
    curve, at the level the envelope really has. While the key is held it
    rests at the key-off line; let go, it runs down the release.
  - Filter curve: a dot at the cutoff the filter stands at, after envelope,
    keyboard tracking and modulation.
  - Step lane: the step that sounds is lit, and a play head runs through it.
- With several notes the newest is followed. In Combi mode the graphs are
  not what is heard, so nothing is shown there.
- Nothing else changed: the sound, the presets and the sessions are those of
  1.3.3.

## Fixed in 1.3.3
- GarageBand: a preset can be chosen from the list of the LCD. The list
  used to come up late or only on a second click, and no click on a preset
  name did anything; only the arrows changed the preset. All menus (the
  preset list, the lists of the choices, the MIDI learn menu) now open
  inside the plugin window instead of in windows of their own. A menu no
  longer reaches beyond the plugin window; a long list scrolls.

## Changed in 1.3.2
- Windows: the standalone app is left out again. 1.3.1 had it on trial, and
  Microsoft Defender takes the unsigned `Kong M100.exe` for an unwanted
  program (`Program:Win32/Wacapew.C!ml`, a machine-learning heuristic; no
  other scanner on VirusTotal objects). The VST3 and CLAP of the same build
  pass every scanner and are unchanged. If you kept the app from 1.3.1, it is
  the same program as the plugins; delete it if your scanner complains.
- Nothing else changed: macOS and Linux are 1.3.1 with a new number.

## New in 1.3.1
- The graphs are edited with the mouse:
  - Envelopes: drag a point up or down for its level, sideways for the time
    that leads to it.
  - Filter curve: sideways the cutoff, up and down the resonance.
  - Step lane: drag a block for its level (with shift: its transpose), its
    right edge for its time, the corner of its slope for its crossfade.
- The OSC 2 section shows its filter curve and both its envelopes (dimmed
  while OSC 2 goes "As OSC 1").
- The step lane is half as wide again; Time and Feel show shorter texts on
  the panel ("1/16", "Even", "Trip"). Presets and hosts keep the names.
- Modulation: the first parameter of an effect can be moved on every type.
  Early reflections, exciter, overdrive, distortion and EQ were left out
  in 1.3.0; they glide to a new value now.

## Fixed in 1.3.1
- The timer that applies learned MIDI controllers rests while the host has
  released the plugin. With a learned controller it used to run on, which on
  some Linux hosts could disturb unloading the plugin.

Sessions and presets of 1.3.0 load unchanged.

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
  two MGs (LFOs), velocity and keyboard tracking.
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
| macOS (Apple silicon + Intel) | KongM100-1.4.8-macOS.zip | VST3, AU, CLAP, Standalone |
| Windows | KongM100-1.4.8-Windows.zip | VST3, CLAP |
| Linux | KongM100-1.4.8-Linux.zip | VST3, CLAP, Standalone |

Unzip and copy the plugins into your plug-in folders:
- macOS: `~/Library/Audio/Plug-Ins/VST3`, `.../Components` (AU), `.../CLAP`;
  the app anywhere, e.g. `/Applications`.
- Windows: `C:\Program Files\Common Files\VST3` and `...\CLAP`.
- Linux: `~/.vst3` and `~/.clap`.

Then let the host rescan its plugins. The macOS binaries
are signed with a Developer ID and notarized by Apple; the Windows binaries
are not code-signed. There
is no standalone app for Windows; the VST3 and CLAP work in any host.

User presets are saved to `~/Music/Kong M100/Presets`.

## Verify a download
Compare the ZIP with `SHA256SUMS.txt` (every file inside: `SHA256SUMS-contents.txt`),
or check where it was built:
`gh attestation verify <file> -R Michi71/Kong_M100`
