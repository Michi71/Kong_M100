#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Michi71
"""make_video_midi.py -- the score of the feature video, from one timeline.

Writes three files next to OUT.mid:
  OUT.mid              notes, the mod wheel and the sustain pedal
  OUT.automation.txt   presets, editor pages and control moves
                       ("seconds id value": the ids "program" and "combi"
                       take a preset's name, "page" and "section" a number,
                       "gain" the level in dB of what follows; every other
                       id is a parameter)
  OUT.cues.json        captions, the controls to mark, the end card

  make_video_midi.py video/score.mid
"""
from __future__ import annotations

import json
import struct
import sys
from pathlib import Path

FPS = 30
PROGRAM, EFFECTS, COMBI, MOD = 0, 1, 2, 3           # editor pages
OSC, FILTER, AMP, SEQ, OSC2, TONE = 0, 1, 2, 3, 4, 5  # sections of the Program page
TICKS = 960                                          # per second: 480 a quarter note at 120 bpm


class Score:
    def __init__(self) -> None:
        self.events: list[tuple[float, int, bytes]] = []  # seconds, order, message
        self.automation: list[tuple[float, str, str]] = []
        self.captions: list[dict] = []
        self.highlights: list[dict] = []

    # ---- MIDI
    def note(self, t: float, dur: float, pitch: int, vel: int = 90) -> None:
        self.events.append((t, 2, bytes([0x90, pitch, vel])))
        self.events.append((t + dur, 0, bytes([0x80, pitch, 0])))

    def chord(self, t: float, dur: float, pitches: list[int], vel: int = 84, strum: float = 0.0) -> None:
        for k, p in enumerate(pitches):
            self.note(t + k * strum, dur - k * strum, p, vel)

    def cc(self, t: float, number: int, value: int) -> None:
        self.events.append((t, 1, bytes([0xB0, number, max(0, min(127, value))])))

    def wheel(self, t0: float, t1: float, v0: int, v1: int) -> None:
        steps = max(1, round((t1 - t0) * 40))
        for k in range(steps + 1):
            self.cc(t0 + (t1 - t0) * k / steps, 1, round(v0 + (v1 - v0) * k / steps))

    # ---- the editor and the parameters
    def set(self, t: float, pid: str, value) -> None:
        self.automation.append((t, pid, value if isinstance(value, str) else f"{value:.4f}"))

    def program(self, t: float, name: str, section: int, gain: float = 0.0) -> None:
        self.cc(t, 1, 0)
        self.set(t, "gain", gain)
        self.set(t, "program", name)
        self.set(t, "section", section)

    def ramp(self, t0: float, t1: float, pid: str, v0: float, v1: float) -> None:
        steps = max(1, round((t1 - t0) * FPS))
        for k in range(steps + 1):
            self.set(t0 + (t1 - t0) * k / steps, pid, v0 + (v1 - v0) * k / steps)
        self.highlight(pid, t0 - 0.3, t1 + 0.6)

    def caption(self, t0: float, t1: float, title: str, text: str) -> None:
        self.captions.append({"start": t0 + 0.15, "end": t1 - 0.15, "title": title, "text": text})

    def highlight(self, pid: str, t0: float, t1: float) -> None:
        self.highlights.append({"id": pid, "start": t0, "end": t1})

    def write_smf(self, path: Path) -> None:
        track = bytearray()
        now = 0
        for t, _, msg in sorted(self.events, key=lambda e: (e[0], e[1])):
            tick = round(t * TICKS)
            delta, now = tick - now, tick
            var = [delta & 0x7F]
            while delta > 0x7F:
                delta >>= 7
                var.insert(0, (delta & 0x7F) | 0x80)
            track += bytes(var) + msg
        track += b"\x00\xFF\x2F\x00"
        tempo = b"\x00\xFF\x51\x03" + (500000).to_bytes(3, "big")  # 120 bpm
        body = tempo + bytes(track)
        path.write_bytes(b"MThd" + struct.pack(">IHHH", 6, 0, 1, 480) + b"MTrk" + struct.pack(">I", len(body)) + body)


def main(argv: list[str]) -> int:
    out = Path(argv[0] if argv else "score.mid")
    out.parent.mkdir(parents=True, exist_ok=True)
    s = Score()

    # 1. The idea: sampled instruments beside synthesized waves (the editor flies in).
    t = 0.3
    s.program(t, "Grand Piano", OSC, 7.0)
    bar = 2.2
    for k, (bass, arp) in enumerate([((48, 55), (60, 64, 67, 72, 74, 72, 67, 64)),
                                     ((45, 52), (57, 60, 64, 67, 72, 67, 64, 60)),
                                     ((41, 48), (57, 60, 65, 69, 72, 69, 65, 60)),
                                     ((43, 50), (59, 62, 67, 71, 74, 71, 67, 62))]):
        b = t + 0.2 + k * bar
        s.cc(b, 64, 127)
        s.chord(b, bar - 0.1, list(bass), 70)
        for i, p in enumerate(arp):
            s.note(b + i * bar / 8, 0.5, p, 92 if i in (0, 4) else 74)
        s.cc(b + bar - 0.08, 64, 0)
    b = t + 0.2 + 4 * bar
    s.cc(b, 64, 127)
    s.chord(b, 1.2, [36, 48, 55, 60, 64, 67, 72], 80, 0.03)
    s.cc(b + 1.2, 64, 0)
    s.caption(3.3, 10.6, "Sample-and-synthesis, without ROMs",
              "20 sampled multisounds, 16 additive waves, a drum kit – or your own SFZ")
    s.highlight("osc1_ms", 4.0, 7.5)

    # 2. The filter curve, swept while a pad plays.
    t = 11.0
    s.program(t, "Super Saw", FILTER, 1.0)
    s.set(t + 0.05, "vdf_cutoff", 28)
    for k, notes in enumerate([[38, 50, 57, 60, 65, 69], [34, 46, 53, 58, 62, 65],
                               [41, 53, 57, 60, 65, 69], [36, 48, 55, 60, 64, 67]]):
        s.chord(t + 0.25 + k * 2.4, 2.3, notes, 82)
    s.ramp(t + 1.5, t + 6.5, "vdf_cutoff", 28, 96)
    s.ramp(t + 5.0, t + 8.5, "vdf_res", 10, 62)
    s.highlight("graph:VDF_response", t + 1.2, t + 9.1)
    s.caption(t + 0.3, t + 10.0, "Grab the curves",
              "Filter and envelopes are drawn as you set them – and follow the mouse")

    # 3. A wave sequence, in tempo.
    t = 21.5
    s.program(t, "Octave Steps", SEQ)
    for k, notes in enumerate([[45, 57, 60, 64], [41, 53, 57, 60], [36, 48, 55, 60], [43, 55, 59, 62]]):
        s.chord(t + 0.25 + k * 2.4, 2.35, notes, 88)
    s.highlight("graph:Step_lane", t + 1.0, t + 9.5)
    s.caption(t + 0.3, t + 10.0, "Wave sequences",
              "Up to eight steps, each with its wave, time, crossfade, transpose and level")

    # 4. Hard sync between the two oscillators.
    t = 32.0
    s.program(t, "Hard Sync Lead", OSC, 5.5)  # X-Mod is on the Osc section, beside OSC 2's pitch
    line = [62, 65, 69, 67, 65, 62, 60, 62, 69, 72, 74, 72, 69, 67, 65, 62]
    for i, p in enumerate(line):
        s.note(t + 0.25 + i * 0.56, 0.6 if i % 8 != 7 else 0.9, p, 96)
    s.ramp(t + 1.5, t + 5.5, "osc_xmod_depth", 30, 90)
    s.ramp(t + 5.5, t + 9.0, "osc_xmod_depth", 90, 35)
    s.caption(t + 0.3, t + 10.0, "X-Mod: ring, phase modulation, hard sync",
              "OSC 2 bends OSC 1 – and can have a filter and an amplifier of its own")

    # 5. Grains read a choir sample; the position is scanned.
    t = 42.5
    s.program(t, "Grain Choir", TONE, 2.0)
    s.chord(t + 0.25, 4.6, [48, 55, 60, 63, 67, 70], 84)
    s.chord(t + 4.9, 4.6, [44, 51, 56, 60, 63, 68], 84)
    s.ramp(t + 1.5, t + 8.0, "grain_pos", 8, 92)
    s.caption(t + 0.3, t + 10.0, "Granular, vintage, shaper",
              "Scan a sample grain by grain; fewer bits, drive, a comb and vowels per voice")

    # 6. The effects: the rotary speaker goes from slow to fast and back.
    t = 53.0
    s.program(t, "Wheel Rotor", OSC, 2.0)
    s.set(t, "page", EFFECTS)
    for k, notes in enumerate([[48, 55, 60, 64, 67], [41, 53, 57, 60, 65], [43, 55, 59, 62, 65], [48, 55, 60, 64, 72]]):
        s.chord(t + 0.25 + k * 2.4, 2.3, notes, 90)
    s.ramp(t + 2.6, t + 3.0, "fx1_a", 0, 99)   # slow to fast
    s.ramp(t + 7.2, t + 7.6, "fx1_a", 99, 0)
    s.highlight("fx1_a", t + 3.0, t + 7.2)
    s.highlight("fx1_type", t + 0.8, t + 2.2)
    s.caption(t + 0.3, t + 10.0, "Two effect processors, 33 types each",
              "Reverbs, delays, chorus, phaser, drive – and a rotary speaker that takes its time")

    # 7. A combination: four timbres at once.
    t = 63.5
    s.cc(t, 1, 0)
    s.set(t, "gain", -3.5)
    s.set(t, "combi", "Orchestra")
    s.set(t, "page", COMBI)
    for k, notes in enumerate([[36, 48, 55, 60, 63, 67, 72], [32, 44, 51, 56, 60, 63, 68],
                               [39, 51, 58, 63, 67, 70, 75], [31, 43, 50, 55, 59, 62, 67]]):
        s.chord(t + 0.25 + k * 2.3, 2.2, notes, 92)
    s.chord(t + 0.25 + 4 * 2.3, 1.6, [36, 48, 55, 60, 63, 67, 72, 79], 100)
    s.caption(t + 0.3, t + 10.8, "145 programs, 60 combinations",
              "Up to eight timbres at once: layers, splits and velocity switches")

    end = t + 11.2
    s.cc(end, 1, 0)
    s.write_smf(out)
    stem = out.with_suffix("")
    with open(f"{stem}.automation.txt", "w") as f:
        f.write("# seconds id value (written by tools/video/make_video_midi.py)\n")
        for sec, pid, value in sorted(s.automation, key=lambda a: a[0]):
            f.write(f"{sec:.4f} {pid} {value}\n")
    cues = {"fps": FPS, "length": end + 3.0, "end_card": end - 0.6,
            "captions": s.captions, "highlights": s.highlights}
    Path(f"{stem}.cues.json").write_text(json.dumps(cues, indent=1) + "\n")
    print(f"wrote {out}, {stem}.automation.txt, {stem}.cues.json: {end + 3.0:.1f} s")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
