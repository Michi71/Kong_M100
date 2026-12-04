#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Michi71
"""make_demo.py -- the audio demos: a multitrack song and short clips.

Every sound is Kong M100: the score is written here, the hidden test
"[.song]" (tests/song_render_test.cpp) plays each track through its own
instance of the plugin and writes one stem per track, and this script sets
the levels and the panorama, limits the sum and encodes MP3s. Nothing else is
added: no samples, no other instrument, no effect outside the plugin. The
programs are the factory ones; the song opens a few filters, sets the delays
to the tempo and uses the master EQ (the "sets" of a track).

  make_demo.py [song|clips|all] [--out clips] [--tests build-release/Tests]

writes OUT/KongM100-Demo-Song.mp3 and OUT/NN_<Name>.mp3 (the stems stay in
OUT/work). Needs numpy, scipy and ffmpeg. Built locally only: `clips/` is
ignored by git.
"""
from __future__ import annotations

import argparse
import os
import struct
import subprocess
import sys
from dataclasses import dataclass, field
from pathlib import Path

import numpy as np
from scipy.ndimage import maximum_filter1d, uniform_filter1d

RATE = 48000
BPM = 120.0   # a dotted eighth is 375 ms: the delay knob's value 49, an eighth is 40
TICKS = 480   # per beat
ROOT = Path(__file__).resolve().parents[2]


# --------------------------------------------------------------- the score
@dataclass
class Track:
    stem: str
    preset: str
    level: float                 # dBFS: the active RMS, or the peak with by_peak
    pan: float = 0.0             # -1 left .. 1 right
    by_peak: bool = False
    combi: bool = False
    sets: dict[str, float] = field(default_factory=dict)
    channel: int = 0             # 1..16, given by Song.track


class Song:
    def __init__(self) -> None:
        self.tracks: list[Track] = []
        self.events: list[tuple[float, int, bytes]] = []  # beat, order, message

    def track(self, t: Track) -> Track:
        t.channel = len(self.tracks) + 1
        assert t.channel <= 16
        self.tracks.append(t)
        return t

    def note(self, tr: Track, beat: float, dur: float, pitch: int, vel: float = 90) -> None:
        ch = tr.channel - 1
        self.events.append((beat, 2, bytes([0x90 | ch, pitch, max(1, min(127, round(vel)))])))
        self.events.append((beat + dur, 0, bytes([0x80 | ch, pitch, 0])))

    def chord(self, tr: Track, beat: float, dur: float, pitches: list[int], vel: float = 84, strum: float = 0.0) -> None:
        for k, p in enumerate(pitches):
            self.note(tr, beat + k * strum, dur - k * strum, p, vel)

    def cc(self, tr: Track, beat: float, number: int, value: int) -> None:
        self.events.append((beat, 1, bytes([0xB0 | (tr.channel - 1), number, max(0, min(127, value))])))

    def end(self) -> float:
        return max(e[0] for e in self.events)

    def write(self, folder: Path) -> None:
        folder.mkdir(parents=True, exist_ok=True)
        body = bytearray(b"\x00\xFF\x51\x03" + round(60e6 / BPM).to_bytes(3, "big"))
        now = 0
        for beat, _, msg in sorted(self.events, key=lambda e: (round(e[0] * TICKS), e[1])):
            tick = round(beat * TICKS)
            delta, now = tick - now, tick
            var = [delta & 0x7F]
            while delta > 0x7F:
                delta >>= 7
                var.insert(0, (delta & 0x7F) | 0x80)
            body += bytes(var) + msg
        body += b"\x00\xFF\x2F\x00"
        (folder / "score.mid").write_bytes(
            b"MThd" + struct.pack(">IHHH", 6, 0, 1, TICKS) + b"MTrk" + struct.pack(">I", len(body)) + bytes(body))
        lines = [f"tempo {BPM:g}"]
        for t in self.tracks:
            lines.append(f"track {t.channel} {t.stem} {'combi' if t.combi else 'program'} {t.preset}")
            lines += [f"set {t.stem} {pid} {value:g}" for pid, value in t.sets.items()]
        (folder / "tracks.txt").write_text("\n".join(lines) + "\n")


# ------------------------------------------------------------ the harmony
AM, F, C, G, E, DM = "Am", "F", "C", "G", "E", "Dm"
BASS = {AM: 45, F: 41, C: 48, G: 43, E: 40, DM: 50}   # the bass programs sound an octave lower
PAD = {AM: [57, 60, 64], F: [57, 60, 65], C: [55, 60, 64], G: [55, 59, 62], E: [56, 59, 64], DM: [57, 62, 65]}
VERSE = [AM, AM, F, F, C, C, G, G]
VERSE_B = [AM, AM, F, F, C, C, G, E]
CHORUS = [F, G, AM, AM, F, G, C, E]
BRIDGE = [DM, DM, G, G, C, C, E, E]

# the chorus melody, bar by bar: (beat in the bar, length, pitch)
MELODY = [
    [(0, 1.5, 72), (1.5, 0.5, 69), (2, 1, 72), (3, 1, 77)],
    [(0, 1.5, 76), (1.5, 0.5, 74), (2, 1, 71), (3, 1, 74)],
    [(0, 2, 76), (2, 1, 72), (3, 1, 69)],
    [(0, 2.5, 69), (3, 0.5, 67), (3.5, 0.5, 69)],
    [(0, 1.5, 72), (1.5, 0.5, 69), (2, 1, 72), (3, 1, 77)],
    [(0, 1.5, 79), (1.5, 0.5, 77), (2, 1, 74), (3, 1, 71)],
    [(0, 2, 76), (2, 1, 79), (3, 1, 84)],
    [(0, 2, 83), (2, 1, 80), (3, 1, 76)],
]
# the bell figure of the verses (the last bar over G or over E)
BELLS = [
    [(0, 1, 76), (1.5, 0.5, 81), (2, 2, 79)],
    [(0, 1.5, 76), (1.5, 0.5, 74), (2, 2, 76)],
    [(0, 1, 77), (1.5, 0.5, 81), (2, 2, 79)],
    [(0, 1.5, 77), (1.5, 0.5, 76), (2, 2, 72)],
    [(0, 1, 76), (1.5, 0.5, 79), (2, 2, 84)],
    [(0, 1.5, 79), (1.5, 0.5, 76), (2, 2, 72)],
    [(0, 1, 74), (1.5, 0.5, 79), (2, 2, 83)],
    [(0, 1.5, 79), (1.5, 0.5, 74), (2, 2, 71)],
]
BELLS_E = [(0, 1.5, 80), (1.5, 0.5, 76), (2, 2, 71)]
# the solo, 16 bars: (length, pitch) one after the other, pitch 0 is a rest
SOLO = [
    [(0.5, 0), (0.5, 69), (0.5, 72), (0.5, 74), (1.5, 76), (0.5, 79)],
    [(1, 81), (0.5, 79), (0.5, 76), (0.5, 74), (0.5, 72), (1, 69)],
    [(0.25, 69), (0.25, 72), (0.25, 74), (0.25, 76), (0.25, 77), (0.25, 76), (0.25, 74), (0.25, 72), (2, 81)],
    [(0.75, 79), (0.25, 77), (0.5, 76), (0.5, 72), (1, 74), (1, 72)],
    [(0.5, 76), (0.5, 79), (1.5, 84), (0.5, 83), (1, 79)],
    [(0.25, 84), (0.25, 83), (0.25, 79), (0.25, 76), (0.25, 74), (0.25, 76), (0.25, 79), (0.25, 83), (1, 84), (1, 88)],
    [(1.5, 86), (0.5, 83), (0.5, 79), (0.5, 81), (1, 83)],
    [(0.5, 80), (0.5, 83), (1, 88), (0.5, 86), (0.5, 83), (1, 80)],
    [(0.75, 81), (0.75, 84), (0.5, 89), (0.5, 88), (0.5, 84), (1, 81)],
    [(0.75, 83), (0.75, 86), (0.5, 91), (0.5, 89), (0.5, 86), (1, 83)],
    [(0.25, 69), (0.25, 72), (0.25, 76), (0.25, 81), (0.25, 84), (0.25, 88), (0.25, 93), (0.25, 88), (1, 84), (1, 81)],
    [(1.5, 88), (0.25, 86), (0.25, 84), (2, 81)],
    [(0.5, 77), (0.5, 81), (0.5, 84), (0.5, 89), (0.5, 88), (0.5, 84), (0.5, 81), (0.5, 77)],
    [(0.5, 79), (0.5, 83), (0.5, 86), (0.5, 91), (0.5, 89), (0.5, 86), (0.5, 83), (0.5, 79)],
    [(1, 84), (1, 88), (1.5, 91), (0.5, 88)],
    [(0.5, 88), (0.5, 92), (3, 95)],
]

KICK, SNARE, CLAP, TOM_LO, HAT, TOM_MID, HAT_OPEN, TOM_HI, CYMBAL = 36, 38, 39, 41, 42, 45, 46, 48, 49


def line(s: Song, tr: Track, bar: float, phrase: list[tuple[float, int]], vel: int = 100, up: int = 0) -> None:
    at = bar
    for dur, pitch in phrase:
        if pitch:
            s.note(tr, at, dur * 0.94, pitch + up, vel if dur >= 0.5 else vel - 10)
        at += dur


def figure(s: Song, tr: Track, bar: float, notes: list[tuple[float, float, int]], vel: int = 96, up: int = 0) -> None:
    for off, dur, pitch in notes:
        s.note(tr, bar + off, dur * 0.95, pitch + up, vel)


def held(s: Song, tr: Track, start: float, chords: list[str], voicing, vel: int = 80) -> None:
    """Chords held as long as they stay (two bars in most places)."""
    k = 0
    while k < len(chords):
        n = 1
        while k + n < len(chords) and chords[k + n] == chords[k]:
            n += 1
        s.chord(tr, start + 4 * k, 4 * n - 0.15, voicing(chords[k]), vel)
        k += n


def drums(s: Song, tr: Track, bar: float, kind: str, fill: bool = False, crash: bool = False, pickup: bool = False) -> None:
    """One bar: 'hats', 'four' (kick and hats), 'verse', 'chorus', 'half', 'break'."""
    if crash:
        s.note(tr, bar, 0.5, CYMBAL, 104)
    for i in range(8 if fill else 16):  # a fill takes the second half of the bar
        if kind == "break" and i % 2:
            continue
        if kind == "chorus" and i % 4 == 2:
            s.note(tr, bar + i / 4, 0.2, HAT_OPEN, 94)
        else:
            s.note(tr, bar + i / 4, 0.1, HAT, (98, 62, 82, 62)[i % 4])
    if kind in ("four", "verse", "chorus"):
        for q in range(4):
            s.note(tr, bar + q, 0.2, KICK, 114)
        if pickup and not fill:
            s.note(tr, bar + 3.75, 0.2, KICK, 84)
    elif kind in ("half", "break"):
        s.note(tr, bar, 0.2, KICK, 114)
        if kind == "half" and not fill:
            s.note(tr, bar + 2.5, 0.2, KICK, 96)
    if kind in ("verse", "chorus"):
        for q in ((1,) if fill else (1, 3)):
            s.note(tr, bar + q, 0.2, SNARE, 108)
            if kind == "chorus":
                s.note(tr, bar + q, 0.2, CLAP, 92)
    elif kind == "half" and not fill:
        s.note(tr, bar + 2, 0.2, SNARE, 110)
        s.note(tr, bar + 2, 0.2, CLAP, 88)
    if fill:
        for i, p in enumerate((TOM_HI, TOM_HI, TOM_MID, TOM_MID, TOM_LO, TOM_LO, SNARE, SNARE)):
            s.note(tr, bar + 2 + i / 4, 0.2, p, 84 + 4 * i)


def bass_bar(s: Song, tr: Track, bar: float, chord: str, eighths: bool = False) -> None:
    root = BASS[chord]
    if eighths:
        for i in range(8):
            s.note(tr, bar + i / 2, 0.4, root, 104 if i % 2 == 0 else 88)
        return
    for i, up in enumerate((0, 0, 12, 0, 0, 0, 12, 0, 0, 0, 12, 0, 0, 12, 0, 12)):
        s.note(tr, bar + i / 4, 0.2, root + up, (108, 82, 98, 82)[i % 4])


def arp_bar(s: Song, tr: Track, bar: float, chord: str, scale: float = 1.0) -> None:
    tones = PAD[chord] + [PAD[chord][0] + 12]
    for i, k in enumerate((0, 1, 2, 3, 2, 1, 0, 1, 2, 3, 2, 1, 0, 1, 2, 3)):
        s.note(tr, bar + i / 4, 0.22, tones[k] + 12, scale * (92 if i % 4 == 0 else 70))


def stabs(s: Song, tr: Track, bar: float, chord: str, odd: bool) -> None:
    notes = PAD[chord] + [PAD[chord][0] + 12]
    for off, dur in ([(0, 0.45), (1.5, 0.3), (3, 0.3), (3.5, 0.3)] if odd else [(0, 0.45), (1.5, 0.3), (2.5, 0.9)]):
        s.chord(tr, bar + off, dur, notes, 104)


def low(c: str) -> list[int]:
    return PAD[c]


def high(c: str) -> list[int]:
    return [p + 12 for p in PAD[c]] + [PAD[c][0] + 24]


def wide(c: str) -> list[int]:
    return [BASS[c] + 12] + PAD[c] + [PAD[c][0] + 12]


def fifth(c: str) -> list[int]:
    return [BASS[c] + 12, BASS[c] + 19]


def build_song() -> Song:
    s = Song()
    kit = s.track(Track("drums", "Gated Kit", -5.0, by_peak=True, sets={"eq_high": 4}))
    bass = s.track(Track("bass", "Pluck Bass", -21.0, sets={"vdf_cutoff": 36}))
    arp = s.track(Track("arp", "Digital Pluck", -26.0, pan=-0.15, sets={"fx1_a": 49, "fx1_bal": 24, "vdf_cutoff": 42}))
    pad = s.track(Track("pad", "Warm Pad", -25.0))
    strings = s.track(Track("strings", "Synth Strings", -26.0, sets={"vdf_cutoff": 66}))
    brass = s.track(Track("brass", "Synth Brass", -23.0, pan=-0.25, sets={"vdf_cutoff": 45}))
    lead = s.track(Track("lead", "Saw Lead", -19.5, pan=0.1, sets={"fx1_a": 40, "vdf_cutoff": 72}))
    solo = s.track(Track("solo", "Hard Sync Lead", -20.0, sets={"fx1_a": 40}))
    bells = s.track(Track("bells", "Glass Bells", -27.0, pan=0.3))
    choir = s.track(Track("choir", "Choir Aahs", -24.0))
    pulse = s.track(Track("pulse", "Step Pulse", -28.0, pan=0.25, sets={"fx1_a": 49}))
    hit = s.track(Track("hit", "Orchestra Hit", -9.0, by_peak=True))
    sweep = s.track(Track("sweep", "Rising Sweep", -27.0))

    def section(n: int) -> float:
        return 32.0 * n

    def bars(n: int, chords: list[str]):
        return [(section(n) + 4 * k, k, chords[k]) for k in range(8)]

    def groove(n: int, chords: list[str], kind: str) -> None:
        for at, k, chord in bars(n, chords):
            drums(s, kit, at, kind, fill=k == 7, crash=k == 0, pickup=k % 2 == 1)
            bass_bar(s, bass, at, chord)

    def bell_figure(n: int, chords: list[str], vel: int = 92) -> None:
        for at, k, chord in bars(n, chords):
            figure(s, bells, at, BELLS_E if (k == 7 and chord == E) else BELLS[k], vel)

    def chorus(n: int, vel: int = 104, octave_bells: bool = False) -> None:
        groove(n, CHORUS, "chorus")
        held(s, pad, section(n), CHORUS, low, 78)
        held(s, strings, section(n), CHORUS, high, 84)
        for at, k, chord in bars(n, CHORUS):
            stabs(s, brass, at, chord, k % 2 == 1)
            arp_bar(s, arp, at, chord, 0.8)
            figure(s, lead, at, MELODY[k], vel)
            if octave_bells:
                figure(s, bells, at, MELODY[k], 88, up=12)
            if k in (0, 4):
                s.chord(hit, at, 0.9, [BASS[chord] + 12, BASS[chord] + 24], 112)

    def riser(n: int) -> None:  # two bars into the next section
        s.note(sweep, section(n) + 24, 8.0, 69, 96)

    # 0 intro: the pad alone, then the arpeggio and the hats
    held(s, pad, section(0), VERSE, low, 74)
    for at, k, chord in bars(0, VERSE):
        if k >= 4:
            arp_bar(s, arp, at, chord, 0.55 + 0.1 * (k - 4))
            drums(s, kit, at, "hats")
    # 1 intro: kick, the bass comes in half-way
    held(s, pad, section(1), VERSE_B, low, 78)
    for at, k, chord in bars(1, VERSE_B):
        arp_bar(s, arp, at, chord, 0.95)
        drums(s, kit, at, "four", fill=k == 7, crash=k == 0)
        if k >= 4:
            bass_bar(s, bass, at, chord)
    # 2, 3 verse 1
    for n, chords in ((2, VERSE), (3, VERSE_B)):
        groove(n, chords, "verse")
        held(s, pad, section(n), chords, low, 80)
        for at, k, chord in bars(n, chords):
            arp_bar(s, arp, at, chord)
    bell_figure(3, VERSE_B)
    riser(3)
    chorus(4)
    # 5, 6 verse 2 with the wave sequence in step with the tempo
    for n, chords in ((5, VERSE), (6, VERSE_B)):
        groove(n, chords, "verse")
        held(s, pad, section(n), chords, low, 80)
        held(s, pulse, section(n), chords, fifth, 88)
        for at, k, chord in bars(n, chords):
            arp_bar(s, arp, at, chord)
    bell_figure(6, VERSE_B)
    riser(6)
    chorus(7)
    # 8 break: pad, choir and bells; the kick comes back half-way
    held(s, pad, section(8), VERSE, low, 76)
    held(s, choir, section(8), VERSE, wide, 80)
    bell_figure(8, VERSE, 96)
    for at, k, chord in bars(8, VERSE):
        arp_bar(s, arp, at, chord, 0.7)
        if k >= 4:
            drums(s, kit, at, "break", fill=k == 7)
    riser(8)
    # 9 bridge: half time
    held(s, pad, section(9), BRIDGE, low, 80)
    held(s, choir, section(9), BRIDGE, wide, 90)
    held(s, strings, section(9), BRIDGE, high, 76)
    for at, k, chord in bars(9, BRIDGE):
        drums(s, kit, at, "half", fill=k == 7, crash=k == 0)
        bass_bar(s, bass, at, chord, eighths=True)
        arp_bar(s, arp, at, chord, 0.85)
    # 10, 11 solo
    groove(10, VERSE_B, "verse")
    held(s, pad, section(10), VERSE_B, low, 80)
    held(s, pulse, section(10), VERSE_B, fifth, 84)
    groove(11, CHORUS, "chorus")
    held(s, pad, section(11), CHORUS, low, 80)
    held(s, strings, section(11), CHORUS, high, 80)
    for k in range(16):
        at = section(10) + 4 * k
        chord = (VERSE_B + CHORUS)[k]
        arp_bar(s, arp, at, chord, 0.9)
        line(s, solo, at, SOLO[k], 104)
        if k >= 8:
            stabs(s, brass, at, chord, k % 2 == 1)
    for i in range(13):  # vibrato on the last note
        s.cc(solo, section(12) - 2.5 + i * 0.15, 1, min(127, 10 * i))
    s.cc(solo, section(12) + 0.5, 1, 0)
    riser(11)
    # 12, 13 the last choruses, the second one with bells an octave above
    chorus(12, 106)
    chorus(13, 110, octave_bells=True)
    # 14 outro: everything leaves, one last chord
    out = [AM] * 8
    held(s, pad, section(14), out[:7], low, 78)
    for at, k, chord in bars(14, out):
        if k < 4:
            drums(s, kit, at, "verse", crash=k == 0, pickup=k % 2 == 1)
            bass_bar(s, bass, at, chord)
        elif k < 7:
            drums(s, kit, at, "hats" if k < 6 else "break", fill=k == 6)
        if k < 7:
            arp_bar(s, arp, at, chord, 1.0 - 0.07 * k)
        if k < 6:
            figure(s, bells, at, BELLS[k % 2], 90)
    last = section(14) + 28
    s.note(kit, last, 0.3, KICK, 118)
    s.note(kit, last, 0.5, CYMBAL, 110)
    s.note(bass, last, 3.5, BASS[AM], 110)
    s.chord(pad, last, 4.0, low(AM), 84)
    s.chord(strings, last, 4.0, high(AM), 86)
    s.chord(hit, last, 0.9, [57, 69], 116)
    s.chord(bells, last, 3.0, [81, 88, 93], 92, strum=0.12)
    return s


# -------------------------------------------------------------- the clips
def one(name: str, preset: str, combi: bool = False, **sets: float) -> tuple[Song, Track]:
    s = Song()
    return s, s.track(Track(name, preset, -18.0, combi=combi, sets=dict(sets)))


def build_clips() -> list[tuple[str, Song]]:
    clips: list[tuple[str, Song]] = []

    s, t = one("Grand_Piano", "Grand Piano")
    for k, (lo, arp) in enumerate([((48, 55), (60, 64, 67, 72, 74, 72, 67, 64)), ((45, 52), (57, 60, 64, 67, 72, 67, 64, 60)),
                                   ((41, 48), (57, 60, 65, 69, 72, 69, 65, 60)), ((43, 50), (59, 62, 67, 71, 74, 71, 67, 62))]):
        b = 4.0 * k
        s.cc(t, b + 0.05, 64, 127)
        s.chord(t, b, 3.8, list(lo), 72)
        for i, p in enumerate(arp):
            s.note(t, b + i / 2, 0.9, p, 94 if i in (0, 4) else 76)
        s.cc(t, b + 3.9, 64, 0)
    s.cc(t, 16.05, 64, 127)
    s.chord(t, 16, 6, [36, 48, 55, 64, 67, 72], 84, strum=0.04)
    s.cc(t, 22, 64, 0)
    clips.append(("Grand Piano", s))

    s, t = one("E_Piano", "E.Piano")
    for k, (voicing, top) in enumerate([([50, 57, 60, 64, 65], 77), ([43, 53, 59, 64], 76),
                                        ([48, 55, 59, 62, 64], 74), ([45, 55, 61, 65], 73)]):
        b = 4.0 * k
        s.chord(t, b, 1.3, voicing, 82, strum=0.02)
        s.chord(t, b + 1.5, 2.3, voicing, 70, strum=0.02)
        s.note(t, b + 2, 0.9, top, 92)
        s.note(t, b + 3, 0.9, top - 2, 84)
    s.chord(t, 16, 6, [50, 57, 60, 64, 65, 72], 80, strum=0.05)
    clips.append(("E.Piano", s))

    for name, preset, chords in (("Choir Aahs", "Choir Aahs", [AM, F, C, G]),
                                 ("String Section", "String Section", [AM, F, DM, E])):
        s, t = one(name.replace(" ", "_"), preset)
        for k, c in enumerate(chords):
            s.chord(t, 4.0 * k, 3.9, [BASS[c], BASS[c] + 12] + PAD[c] + [PAD[c][1] + 12], 86)
        s.chord(t, 16, 6, [45, 57, 60, 64, 69, 76], 90)
        clips.append((name, s))

    s, t = one("Synth_Brass", "Synth Brass")
    for k, c in enumerate([C, F, G, C]):
        notes = [BASS[c] + 12] + PAD[c] + [PAD[c][0] + 12]
        for off, dur in ((0, 0.45), (0.75, 0.2), (1.5, 0.9), (3, 0.4), (3.5, 0.4)):
            s.chord(t, 4.0 * k + off, dur, notes, 106)
    s.chord(t, 16, 5, [48, 60, 64, 67, 72, 76], 112)
    clips.append(("Synth Brass", s))

    s, t = one("Hard_Sync_Lead", "Hard Sync Lead", fx1_a=40)
    for k in (0, 1, 2, 3):
        line(s, t, 4.0 * k, SOLO[k], 104)
    line(s, t, 16, [(0.5, 76), (0.5, 79), (0.5, 81), (0.5, 84), (4, 88)], 106)
    clips.append(("Hard Sync Lead", s))

    s, t = one("Pluck_Bass", "Pluck Bass")
    for k, c in enumerate([AM, AM, F, G, AM, AM, F, E]):
        bass_bar(s, t, 4.0 * k, c)
    s.note(t, 32, 3, BASS[AM], 110)
    clips.append(("Pluck Bass", s))

    s, t = one("Octave_Steps", "Octave Steps", fx1_a=40)
    for k, p in enumerate((45, 41, 48, 43)):
        s.note(t, 8.0 * k, 7.8, p, 100)
    clips.append(("Octave Steps (wave sequence)", s))

    s, t = one("Grain_Choir", "Grain Choir")
    for k, c in enumerate([AM, F, C]):
        s.chord(t, 8.0 * k, 7.8, [BASS[c] + 12] + PAD[c] + [PAD[c][0] + 12], 88)
    clips.append(("Grain Choir (granular)", s))

    s, t = one("Glass_Bells", "Glass Bells")
    for k in range(4):
        figure(s, t, 4.0 * k, BELLS[k], 94)
    s.chord(t, 16, 6, [69, 76, 81, 88], 96, strum=0.15)
    clips.append(("Glass Bells", s))

    s, t = one("Super_Saw", "Super Saw")
    for k, c in enumerate([AM, F, C, G]):
        for i in range(8):
            s.chord(t, 4.0 * k + i / 2, 0.3 if i % 2 else 0.45, [BASS[c] + 12] + PAD[c], 100 if i % 2 == 0 else 84)
    s.chord(t, 16, 6, [45, 57, 60, 64, 69], 104)
    clips.append(("Super Saw", s))

    s, t = one("Gated_Kit", "Gated Kit")
    for k in range(8):
        drums(s, t, 4.0 * k, "chorus" if k >= 2 else "verse", fill=k in (3, 7), crash=k in (0, 4), pickup=k % 2 == 1)
    s.note(t, 32, 0.3, KICK, 118)
    s.note(t, 32, 0.5, CYMBAL, 110)
    clips.append(("Gated Kit", s))

    s, t = one("Orchestra", "Orchestra", combi=True)
    for k, c in enumerate([C, AM, F, G]):
        s.chord(t, 4.0 * k, 3.8, [BASS[c] - 12, BASS[c]] + PAD[c] + [p + 12 for p in PAD[c]], 96)
    s.chord(t, 16, 7, [36, 48, 55, 60, 64, 67, 72, 76, 84], 108)
    clips.append(("Orchestra (combination)", s))
    return clips


# ----------------------------------------------------------------- the mix
def db(x: float) -> float:
    return 20.0 * np.log10(max(float(x), 1e-12))


def read_wav(path: Path) -> np.ndarray:
    raw = path.read_bytes()
    assert raw[:4] == b"RIFF" and raw[8:12] == b"WAVE", path
    at, fmt, data = 12, None, None
    while at + 8 <= len(raw):
        tag, size = raw[at:at + 4], struct.unpack("<I", raw[at + 4:at + 8])[0]
        if tag == b"fmt ":
            fmt = struct.unpack("<HHIIHH", raw[at + 8:at + 24])
        elif tag == b"data":
            data = raw[at + 8:at + 8 + size]
        at += 8 + size + (size & 1)
    assert fmt is not None and data is not None, path
    assert fmt[1] == 2 and fmt[2] == RATE and fmt[5] == 32, fmt
    return np.frombuffer(data, dtype="<f4").reshape(-1, 2).astype(np.float64)


def active_rms(x: np.ndarray) -> float:
    """The RMS of the parts that sound (50 ms windows within 40 dB of the loudest)."""
    n = RATE // 20
    frames = x[: len(x) // n * n].reshape(-1, n * 2)
    power = (frames ** 2).mean(axis=1)
    loud = power[power > power.max() * 1e-4]
    return float(np.sqrt(loud.mean())) if len(loud) else 0.0


def place(x: np.ndarray, t: Track) -> tuple[np.ndarray, float]:
    now = np.abs(x).max() if t.by_peak else active_rms(x)
    if now <= 0.0:
        raise SystemExit(f"{t.stem}: silent")
    gain = 10.0 ** (t.level / 20.0) / now
    left, right = min(1.0, 1.0 - t.pan), min(1.0, 1.0 + t.pan)  # balance: the far side is turned down
    return x * gain * np.array([left, right]), db(gain)


def limit(x: np.ndarray, ceiling_db: float = -1.0) -> tuple[np.ndarray, float]:
    """A look-ahead limiter: 4 ms ahead, 120 ms release; returns the deepest reduction in dB."""
    ceiling = 10.0 ** (ceiling_db / 20.0)
    ahead = int(0.004 * RATE)
    peak = maximum_filter1d(np.abs(x).max(axis=1), size=2 * ahead + 1, mode="constant")
    want = np.minimum(1.0, ceiling / np.maximum(peak, 1e-9))
    gain = np.empty_like(want)
    rel = 1.0 - np.exp(-1.0 / (0.120 * RATE))
    g = 1.0
    for i, w in enumerate(want.tolist()):  # instant attack (the look-ahead rounds it), smooth release
        g = w if w < g else g + (w - g) * rel
        gain[i] = g
    gain = np.minimum(uniform_filter1d(gain, size=ahead, mode="nearest"), want)
    return x * gain[:, None], db(gain.min())


def fade_out(x: np.ndarray, seconds: float) -> np.ndarray:
    n = min(len(x), int(seconds * RATE))
    x = x.copy()
    x[-n:] *= np.cos(np.linspace(0.0, np.pi / 2, n))[:, None] ** 2
    return x


def encode(x: np.ndarray, out: Path, title: str, bitrate: str) -> None:
    out.parent.mkdir(parents=True, exist_ok=True)
    subprocess.run(
        ["ffmpeg", "-hide_banner", "-loglevel", "error", "-y", "-f", "f32le", "-ar", str(RATE), "-ac", "2", "-i", "-",
         "-codec:a", "libmp3lame", "-b:a", bitrate, "-metadata", f"title={title}", "-metadata", "artist=Kong M100",
         "-metadata", "comment=Every sound is Kong M100", str(out)],
        input=x.astype("<f4").tobytes(), check=True)


def loudness(path: Path) -> str:
    r = subprocess.run(["ffmpeg", "-hide_banner", "-nostats", "-i", str(path), "-af", "ebur128", "-f", "null", "-"],
                       capture_output=True, text=True)
    lines = [ln.strip() for ln in r.stderr.splitlines() if ln.strip().startswith(("I:", "LRA:"))]
    return " ".join(lines[-2:])


def render(song: Song, work: Path, tests: Path) -> dict[str, np.ndarray]:
    song.write(work)
    env = dict(os.environ, M100_SONG_MIDI=str(work / "score.mid"), M100_SONG_TRACKS=str(work / "tracks.txt"),
               M100_SONG_DIR=str(work))
    r = subprocess.run([str(tests), "[.song]"], env=env, cwd=ROOT, capture_output=True, text=True)
    if r.returncode != 0:
        raise SystemExit(r.stdout + r.stderr)
    return {t.stem: read_wav(work / f"{t.stem}.wav") for t in song.tracks}


def make_song(out: Path, tests: Path) -> None:
    song = build_song()
    seconds = song.end() * 60.0 / BPM
    print(f"song: {len(song.tracks)} tracks, {len(song.events) // 2} notes, {seconds:.1f} s of score")
    stems = render(song, out / "work" / "song", tests)
    mix = None
    for t in song.tracks:
        placed, gain = place(stems[t.stem], t)
        print(f"  {t.stem:8s} {t.preset:16s} gain {gain:+6.1f} dB  peak {db(np.abs(placed).max()):+6.1f}  "
              f"rms {db(active_rms(placed)):+6.1f}")
        mix = placed if mix is None else mix + placed
    mix = mix[: int((seconds + 3.5) * RATE)]
    mix = mix * 10.0 ** (-16.5 / 20.0) / active_rms(mix)
    print(f"  sum: peak {db(np.abs(mix).max()):+.1f} dBFS before the limiter")
    mix, reduction = limit(mix)
    mix = fade_out(mix, 1.0)
    target = out / "KongM100-Demo-Song.mp3"
    encode(mix, target, "Kong M100 demo song", "256k")
    print(f"  -> {target.name}: {len(mix) / RATE:.1f} s, peak {db(np.abs(mix).max()):+.1f} dBFS, "
          f"limiter {reduction:.1f} dB at most, {loudness(target)}")


def make_clips(out: Path, tests: Path) -> None:
    for number, (title, song) in enumerate(build_clips(), 1):
        t = song.tracks[0]
        seconds = song.end() * 60.0 / BPM
        x = render(song, out / "work" / f"{number:02d}_{t.stem}", tests)[t.stem]
        x, _ = place(x, t)
        x, reduction = limit(x[: int((seconds + 2.5) * RATE)])
        x = fade_out(x, 1.5)
        target = out / f"{number:02d}_{t.stem}.mp3"
        encode(x, target, f"Kong M100: {title}", "192k")
        print(f"  {target.name:28s} {len(x) / RATE:5.1f} s  peak {db(np.abs(x).max()):+5.1f} dBFS  "
              f"limiter {reduction:5.1f} dB  {loudness(target)}")


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("what", nargs="?", default="all", choices=("song", "clips", "all"))
    ap.add_argument("--out", default="clips")
    ap.add_argument("--tests", default=None, help="the Tests binary (default: build-release/Tests or Builds/Tests)")
    args = ap.parse_args()
    tests = Path(args.tests) if args.tests else next(
        (p for p in (ROOT / "build-release" / "Tests", ROOT / "Builds" / "Tests") if p.exists()), None)
    if tests is None or not tests.exists():
        raise SystemExit("build the tests first (cmake --build Builds), or pass --tests")
    out = (ROOT / args.out).resolve()
    if args.what in ("song", "all"):
        make_song(out, tests.resolve())
    if args.what in ("clips", "all"):
        make_clips(out, tests.resolve())
    return 0


if __name__ == "__main__":
    sys.exit(main())
