# SFZ in Kong M100

Kong M100 is not a general SFZ player. It reads an SFZ file as a
**multisound**: a set of samples mapped across keys and velocities. That
multisound then takes the place of a waveform in the synth. Everything after
the sample (pitch EG, filter and its EG, amp EG, MG, effects) comes from the
program, not from the SFZ file. Think of it like loading a new ROM
multisound into a workstation, not like loading an instrument into a sampler.

## Try the example

1. Click **Load SFZ...** (below the program name) and choose
   [`glass_tines.sfz`](glass_tines.sfz) in this folder.
2. Kong M100 puts it into the **User SFZ** slot and selects it for OSC 1.
   The label shows "User SFZ: glass_tines".
3. Play softly and then hard. At velocity 90 and above you hear the brighter
   samples. Every note also has a short click layered on top.

To use it in another program, pick "User SFZ" as the multisound of OSC 1 or
OSC 2, or as a step of the wave sequence.

The samples are synthesized by
[`make_glass_tines.py`](make_glass_tines.py) (Python standard library only),
which also writes the `.sfz`. Run it again to get the same files, or change it
to experiment.

### What the example shows

| Line in `glass_tines.sfz` | What it does |
|---|---|
| `<control> default_path=glass_tines/` | sample paths are relative to the `.sfz` file, with this folder in front |
| `<global> loop_mode=loop_continuous` | inherited by every region below, unless a group or region overrides it |
| `<group> lovel=1 hivel=89` / `lovel=90 hivel=127` | two velocity layers (a velocity switch) |
| `lokey=0 hikey=f3`, `lokey=f#3 hikey=f4`, ... | three key zones; keys as numbers or note names (`c4` = 60) |
| `pitch_keycenter=c4 tune=4` | the key at which the sample plays at its own pitch, plus a fine tuning in cents |
| soft samples: no loop opcodes | the loop comes from the WAV file's `smpl` chunk |
| hard samples: `loop_start=... loop_end=...` | the loop is given in the SFZ (in sample frames, end inclusive) |
| `<group> loop_mode=one_shot volume=-14` + `chiff.wav` on keys 0–127 | a second region on every key: **overlapping regions sound together** (layers) |

## What is supported

Headers: `<control>`, `<global>`, `<master>`, `<group>`, `<region>`, with
inheritance in that order (region overrides group, group overrides master,
master overrides global). A new `<group>` starts with nothing from the
previous group. Comments `//` and `/* */` work. Sample paths may contain
spaces, and `\` and `/` both work.

| Opcode | Meaning in Kong M100 |
|---|---|
| `sample` | WAV, AIFF or FLAC, relative to the `.sfz` (plus `default_path`) |
| `default_path` (in `<control>`) | folder put in front of every `sample` |
| `lokey`, `hikey`, `key` | key range; `key` sets low, high and the key center at once |
| `pitch_keycenter` | root key (default 60) |
| `lovel`, `hivel` | velocity range |
| `tune`, `transpose` | cents and semitones |
| `volume` | dB (−144 … +24) |
| `pan` | −100 … 100 |
| `loop_mode` | `no_loop`, `one_shot`, `loop_continuous`, `loop_sustain` |
| `loop_start`, `loop_end` | loop in frames; without them the WAV `smpl` / AIFF `inst` loop is used |

If no `loop_mode` is given, a sample loops when the file has loop points.

When a file contains anything else, it still loads. A message box then lists
what was ignored, e.g. `ignored opcode: ampeg_release` or
`ignored header: <curve>`.

## What is not supported

- **Envelopes, filters and LFOs from the file** (`ampeg_*`, `fil_type`,
  `cutoff`, `pitcheg_*`, `lfo*`, ...): these are set in the program
  (VDA / VDF / pitch EG / MG), the same for all regions.
- **Round robin and random selection** (`seq_length`, `seq_position`,
  `lorand`, `hirand`): every region that matches the key and velocity plays.
- **Key switches, CC-dependent regions, release triggers**
  (`sw_*`, `loccN`/`hiccN`, `trigger=release`).
- **Crossfades** (`xfin_*`, `xfout_*`), `amp_velcurve_*`, `offset`, `end`,
  `group` / `off_by` (choke groups), `polyphony`.
- `<curve>`, `<effect>`, `<midi>` (reported as ignored headers), and
  `#define` / `#include` (not read at all, and not reported: write the
  values out instead).
- `loop_sustain` loops like `loop_continuous` (the release keeps looping),
  and `one_shot` plays the whole file without looping, but the note still
  ends with the amp EG's release.

## Limits

- One user SFZ per plugin instance (the "User SFZ" slot). Every timbre and
  oscillator that selects "User SFZ" uses the same file.
- Stereo files are mixed to mono (the region's `pan` places it). Files longer
  than 60 seconds are skipped.
- The project (host session) stores the **path** of the `.sfz`, not the
  samples. If the file moves, the label reads "User SFZ: missing - ...".
  Saved user programs keep only the choice "User SFZ", not the file.
- Velocity response: the regions pick the sample, and the loudness by velocity
  comes from the program's VDA velocity setting.
