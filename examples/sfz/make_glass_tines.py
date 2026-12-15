#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Michi71
"""Writes the example multisound in this folder: glass_tines.sfz and the
WAV files under glass_tines/. Everything is synthesized here (Python standard
library only), so the example has no outside source.

    python3 examples/sfz/make_glass_tines.py

The output is deterministic; running it again rewrites the same files.
"""
import math
import pathlib
import random
import struct

RATE = 44100
LENGTH = int(0.6 * RATE)   # frames per tone sample
ATTACK = int(0.25 * RATE)  # the attack partials are silent from here on
HERE = pathlib.Path(__file__).resolve().parent
OUT = HERE / "glass_tines"

# Root notes of the three key zones and the keys each zone covers.
ZONES = [("c3", 48, "0", "f3"), ("c4", 60, "f#3", "f4"), ("c5", 72, "f#4", "127")]

# Harmonic amplitudes of the steady (looped) part.
SOFT = [1.0, 0.18, 0.05]
HARD = [1.0, 0.45, 0.30, 0.20, 0.12, 0.08]


def period_for(key):
    """A whole number of samples per cycle, so that any loop of whole cycles
    is seamless. The tone is then slightly off pitch; the SFZ corrects that
    with tune (whole cents, as the SFZ standard has it)."""
    f = 440.0 * 2.0 ** ((key - 69) / 12.0)
    p = round(RATE / f)
    cents = round(1200.0 * math.log2(f / (RATE / p)))
    return p, cents


def tone(period, harmonics, bright):
    """Steady harmonics plus a decaying inharmonic 'tine' partial and a bit
    of extra brightness at the start, both gone (exactly 0) at ATTACK."""
    f = RATE / period
    out = []
    for n in range(LENGTH):
        t = n / RATE
        s = sum(a * math.sin(2 * math.pi * (k + 1) * f * t) for k, a in enumerate(harmonics))
        if n < ATTACK:
            env = (1.0 - n / ATTACK) ** 3
            s += env * bright * math.sin(2 * math.pi * 2.76 * f * t)
            s += env * bright * 0.5 * math.sin(2 * math.pi * 5.40 * f * t)
        out.append(s)
    return out


def chiff():
    """60 ms of decaying noise, smoothed a little: the key click layer."""
    rng = random.Random(25)
    n = int(0.06 * RATE)
    out, y = [], 0.0
    for i in range(n):
        y += 0.35 * (rng.uniform(-1.0, 1.0) - y)
        out.append(y * (1.0 - i / n) ** 2)
    return out


def write_wav(path, samples, loop=None, peak=0.7):
    """16-bit mono WAV. loop=(start, end), end inclusive, adds a 'smpl'
    chunk (the loop points that SFZ players read from the file)."""
    g = peak / max(abs(v) for v in samples)
    data = b"".join(struct.pack("<h", max(-32768, min(32767, round(v * g * 32767)))) for v in samples)
    chunks = struct.pack("<4sIHHIIHH", b"fmt ", 16, 1, 1, RATE, RATE * 2, 2, 16)
    if loop:
        # smpl: manufacturer, product, sample period (ns), MIDI unity note,
        # pitch fraction, SMPTE format, SMPTE offset, loop count, sampler data;
        # then one loop: id, type 0 (forward), start, end, fraction, play count
        body = struct.pack("<9I", 0, 0, round(1e9 / RATE), 60, 0, 0, 0, 1, 0)
        body += struct.pack("<6I", 0, 0, loop[0], loop[1], 0, 0)
        chunks += struct.pack("<4sI", b"smpl", len(body)) + body
    chunks += struct.pack("<4sI", b"data", len(data)) + data
    path.write_bytes(struct.pack("<4sI4s", b"RIFF", 4 + len(chunks), b"WAVE") + chunks)


def loop_points(period):
    """Whole cycles from the first cycle boundary after the attack to the
    last one in the file (end inclusive, as in SFZ)."""
    start = -(-ATTACK // period) * period
    cycles = (LENGTH - start) // period
    return start, start + cycles * period - 1


def main():
    OUT.mkdir(exist_ok=True)
    soft, hard = [], []
    for name, key, lo, hi in ZONES:
        period, cents = period_for(key)
        loop = loop_points(period)
        # soft: loop points inside the WAV file (smpl chunk)
        write_wav(OUT / f"soft_{name}.wav", tone(period, SOFT, 0.25), loop=loop)
        # hard: no loop in the file, the SFZ names it with loop_start / loop_end
        write_wav(OUT / f"hard_{name}.wav", tone(period, HARD, 0.6))
        soft.append(f"<region> sample=soft_{name}.wav lokey={lo} hikey={hi} pitch_keycenter={name} tune={cents}")
        hard.append(f"<region> sample=hard_{name}.wav lokey={lo} hikey={hi} pitch_keycenter={name} tune={cents}"
                    f" loop_start={loop[0]} loop_end={loop[1]}")
    write_wav(OUT / "chiff.wav", chiff(), peak=0.5)

    sfz = f"""// Glass Tines -- an example multisound for Kong M100.
// Written by make_glass_tines.py (do not edit by hand, run the script).
// Every sample is synthesized by that script; see README.md for what each
// line shows and which SFZ opcodes Kong M100 reads.

<control>
// sample paths below are relative to this folder
default_path=glass_tines/

<global>
// all tone regions loop; the chiff group overrides it
loop_mode=loop_continuous

// ---- soft layer: velocity 1..89, loop points read from the WAV files
<group> lovel=1 hivel=89
{chr(10).join(soft)}

// ---- hard layer: velocity 90..127, loop points given here
<group> lovel=90 hivel=127 volume=-2
{chr(10).join(hard)}

// ---- a key click on every key and velocity, sounding together with
// whichever tone region matches (regions that overlap are layered)
<group> loop_mode=one_shot volume=-14
<region> sample=chiff.wav lokey=0 hikey=127 pitch_keycenter=60
"""
    (HERE / "glass_tines.sfz").write_text(sfz)


if __name__ == "__main__":
    main()
