#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Michi71
"""Writes the factory presets of Kong M100 as JSON into a folder.

    python3 -I tools/presets/make_presets.py assets/presets

Program presets list only the values that differ from the init program
(plugin/Parameters.cpp); a missing value means its default. Choice values
may be given by their label ("Soft Saw", "Hall"). Combinations name their
programs. All names are this project's own; no preset copies a factory
sound of any instrument. CI regenerates the folder and fails on a diff.
"""
import json
import pathlib
import sys

FORMAT = 1


def eg(prefix, at=0, al=99, dt=0, bl=99, st=0, sus=99, rt=20, sl=None, rl=None):
    d = {f"{prefix}_at": at, f"{prefix}_al": al, f"{prefix}_dt": dt, f"{prefix}_bl": bl,
         f"{prefix}_st": st, f"{prefix}_sus": sus, f"{prefix}_rt": rt}
    if sl is not None:
        d[f"{prefix}_sl"] = sl
    if rl is not None:
        d[f"{prefix}_rl"] = rl
    return d


def fx(slot, kind, a=50, b=30, c=40, bal=25):
    p = f"fx{slot}_"
    return {p + "type": kind, p + "a": a, p + "b": b, p + "c": c, p + "bal": bal}


NO_FX2 = {"fx2_type": "Off"}


def prog(name, category, **params):
    merged = {}
    for k, v in params.items():
        if isinstance(v, dict):
            merged.update(v)
        else:
            merged[k] = v
    return {"format": FORMAT, "type": "program", "name": name, "category": category, "params": merged}


PROGRAMS = [
    # --- keys and organs
    prog("Perc Organ", "Organ", osc1_ms="Organ Perc", vdf_cutoff=90,
         a=eg("vda_eg", at=0, al=99, dt=40, bl=80, st=0, sus=80, rt=12),
         f=fx(1, "Room", 30, 5, 50, 18), g=fx(2, "Rotary Speaker", 0, 40, 60, 60)),
    prog("Jazz Drawbars", "Organ", osc1_ms="Organ Jazz", vdf_cutoff=85,
         a=eg("vda_eg", rt=10), f=fx(1, "Rotary Speaker", 0, 40, 50, 70), g=fx(2, "Room", 25, 5, 50, 15)),
    prog("Full Drawbars", "Organ", osc1_ms="Organ Full", vdf_cutoff=80,
         a=eg("vda_eg", rt=10), f=fx(1, "Rotary Speaker", 99, 30, 50, 70), g=fx(2, "Hall", 40, 8, 50, 15)),
    prog("Tine Bell Keys", "Keys", osc_mode="Double", osc1_ms="Sine", osc2_ms="Bell Harm", osc2_level=60,
         osc2_octave="4'", vdf_cutoff=75, vdf_vel=40, vda_vel=80,
         a=eg("vda_eg", at=0, al=99, dt=60, bl=50, st=70, sus=0, rt=40),
         f=fx(1, "Stereo Chorus", 30, 40, 30, 35), g=fx(2, "Hall", 45, 8, 50, 20)),
    prog("Digital Keys", "Keys", osc1_ms="Digital", vdf_cutoff=55, vdf_eg_int=40, vda_vel=70,
         b=eg("vdf_eg", at=0, al=99, dt=55, bl=30, st=60, sus=10, rt=40, sl=0, rl=0),
         a=eg("vda_eg", dt=70, bl=60, st=75, sus=0, rt=40),
         f=fx(1, "Stereo Delay", 45, 25, 50, 20), g=fx(2, "Hall", 50, 10, 50, 20)),
    prog("Glass Bells", "Mallet", osc_mode="Double", osc1_ms="Bell Harm", osc2_ms="Sine", osc2_octave="4'",
         osc2_interval=7, osc2_level=50, vdf_cutoff=90,
         a=eg("vda_eg", dt=75, bl=40, st=80, sus=0, rt=70),
         f=fx(1, "Concert Hall", 70, 15, 30, 35), g=NO_FX2),
    prog("Wood Mallet", "Mallet", osc1_ms="Triangle", vdf_cutoff=60, vdf_kbd=60, vda_vel=90,
         a=eg("vda_eg", dt=45, bl=0, sus=0, rt=30), f=fx(1, "Room", 35, 5, 40, 20), g=NO_FX2),
    prog("Kalimba Pluck", "Mallet", osc1_ms="Bell Harm", vdf_cutoff=70, vdf_eg_int=30, vda_vel=80,
         b=eg("vdf_eg", dt=35, bl=0, sus=0, rt=30, sl=0, rl=0),
         a=eg("vda_eg", dt=50, bl=0, sus=0, rt=35), f=fx(1, "Large Room", 40, 10, 40, 25), g=NO_FX2),
    # --- pads and strings
    prog("Warm Pad", "Pad", osc_mode="Double", osc1_ms="Soft Saw", osc2_ms="Soft Saw", osc2_detune=8,
         vdf_cutoff=55, vdf_eg_int=20, b=eg("vdf_eg", at=70, al=99, dt=70, bl=60, sus=60, rt=70, sl=0, rl=0),
         a=eg("vda_eg", at=65, rt=70), f=fx(1, "Ensemble", 30, 50, 40, 40), g=fx(2, "Hall", 65, 10, 50, 30)),
    prog("Hollow Pad", "Pad", osc1_ms="Hollow", vdf_cutoff=60, mg_freq=40, mg_pitch=10,
         a=eg("vda_eg", at=60, rt=65), f=fx(1, "Stereo Chorus", 25, 60, 40, 40), g=fx(2, "Hall", 70, 15, 60, 30)),
    prog("Vox Pad", "Pad", osc_mode="Double", osc1_ms="Vox Ah", osc2_ms="Vox Oo", osc2_detune=-6,
         osc2_level=80, vdf_cutoff=70, a=eg("vda_eg", at=62, rt=68), mg_freq=45, mg_pitch=8, mg_delay=50,
         f=fx(1, "Ensemble", 25, 50, 40, 45), g=fx(2, "Ensemble Hall", 70, 15, 50, 30)),
    prog("Choir Oo", "Choir", osc1_ms="Vox Oo", vdf_cutoff=65, a=eg("vda_eg", at=55, rt=60),
         mg_freq=48, mg_pitch=10, mg_delay=55, f=fx(1, "Ensemble", 20, 40, 40, 35),
         g=fx(2, "Concert Hall", 70, 12, 40, 30)),
    prog("Sweep Pad", "Pad", osc_mode="Double", osc1_ms="Saw", osc2_ms="Pulse 25%", osc2_detune=10,
         vdf_mode="LP 24", vdf_cutoff=30, vdf_res=55, vdf_eg_int=55,
         b=eg("vdf_eg", at=85, al=99, dt=85, bl=20, sus=20, rt=80, sl=0, rl=0),
         a=eg("vda_eg", at=50, rt=75), f=fx(1, "Stereo Phaser", 15, 60, 50, 35), g=fx(2, "Hall", 75, 15, 50, 30)),
    prog("Ensemble Strings", "Strings", osc_mode="Double", osc1_ms="Soft Saw", osc2_ms="Saw", osc2_detune=6,
         osc2_level=70, vdf_cutoff=62, vdf_kbd=30, a=eg("vda_eg", at=48, rt=58),
         f=fx(1, "Ensemble", 30, 60, 40, 50), g=fx(2, "Concert Hall", 60, 10, 50, 25)),
    prog("Dark Strings", "Strings", osc1_ms="Soft Saw", vdf_cutoff=45, vdf_vel=30, a=eg("vda_eg", at=52, rt=62),
         f=fx(1, "Stereo Chorus", 20, 45, 40, 35), g=fx(2, "Hall", 65, 10, 70, 30)),
    # --- brass and leads
    prog("Synth Brass", "Brass", osc_mode="Double", osc1_ms="Saw", osc2_ms="Saw", osc2_detune=7,
         vdf_cutoff=35, vdf_eg_int=50, vdf_vel=40,
         b=eg("vdf_eg", at=35, al=99, dt=50, bl=60, sus=55, rt=35, sl=0, rl=0),
         a=eg("vda_eg", at=20, rt=30), f=fx(1, "Stereo Chorus", 30, 30, 40, 25), g=fx(2, "Hall", 45, 10, 50, 20)),
    prog("Soft Brass", "Brass", osc1_ms="Brassy", vdf_cutoff=45, vdf_eg_int=35,
         b=eg("vdf_eg", at=40, dt=55, bl=50, sus=45, rt=40, sl=0, rl=0), a=eg("vda_eg", at=30, rt=35),
         f=fx(1, "Hall", 50, 10, 50, 25), g=NO_FX2),
    prog("Saw Lead", "Lead", osc1_ms="Saw", vdf_mode="LP 24", vdf_cutoff=60, vdf_res=30, mg_freq=55,
         mg_wheel=40, a=eg("vda_eg", rt=25), f=fx(1, "Stereo Delay", 50, 35, 50, 22), g=fx(2, "Room", 40, 5, 50, 15)),
    prog("Square Lead", "Lead", osc1_ms="Square", vdf_cutoff=55, mg_freq=58, mg_delay=40, mg_pitch=12,
         a=eg("vda_eg", rt=22), f=fx(1, "Ping-Pong Delay", 45, 40, 50, 25), g=NO_FX2),
    prog("Pulse Lead", "Lead", osc1_ms="Pulse 10%", osc1_octave="4'", vdf_cutoff=65,
         a=eg("vda_eg", rt=20), f=fx(1, "Chorus-Delay", 40, 40, 50, 30), g=NO_FX2),
    prog("Sine Flute", "Lead", osc1_ms="Sine", osc1_octave="4'", mg_freq=52, mg_delay=45, mg_pitch=9,
         a=eg("vda_eg", at=25, rt=25), f=fx(1, "Hall", 50, 10, 50, 25), g=NO_FX2),
    # --- bass
    prog("Pluck Bass", "Bass", osc1_ms="Saw", osc1_octave="16'", vdf_cutoff=30, vdf_eg_int=45, vdf_vel=40,
         b=eg("vdf_eg", dt=40, bl=0, sus=0, rt=20, sl=0, rl=0), a=eg("vda_eg", dt=60, bl=60, sus=60, rt=15),
         fx1_type="Off", g=NO_FX2),
    prog("Sub Bass", "Bass", osc1_ms="Triangle", osc1_octave="16'", vdf_cutoff=50, a=eg("vda_eg", rt=15),
         fx1_type="Off", g=NO_FX2),
    prog("Resonant Bass", "Bass", osc1_ms="Square", osc1_octave="16'", vdf_mode="LP 24", vdf_cutoff=25,
         vdf_res=70, vdf_eg_int=50, b=eg("vdf_eg", dt=45, bl=10, sus=10, rt=20, sl=0, rl=0),
         a=eg("vda_eg", rt=12), f=fx(1, "Overdrive", 25, 60, 70, 40), g=NO_FX2),
    prog("Digital Bass", "Bass", osc1_ms="Digital", osc1_octave="16'", vdf_cutoff=40, vdf_eg_int=35,
         b=eg("vdf_eg", dt=50, bl=20, sus=20, rt=20, sl=0, rl=0), a=eg("vda_eg", rt=14), fx1_type="Off", g=NO_FX2),
    # --- plucks, drums, effects
    prog("Pluck Saw", "Pluck", osc1_ms="Soft Saw", vdf_cutoff=40, vdf_eg_int=45,
         b=eg("vdf_eg", dt=42, bl=0, sus=0, rt=35, sl=0, rl=0), a=eg("vda_eg", dt=55, bl=0, sus=0, rt=40),
         f=fx(1, "Ping-Pong Delay", 40, 35, 50, 25), g=fx(2, "Hall", 50, 10, 50, 20)),
    prog("Synth Kit", "Drums", osc_mode="Drum", osc1_ms="Synth Kit", a=eg("vda_eg", rt=99),
         f=fx(1, "Room", 30, 5, 40, 12), g=NO_FX2),
    prog("Gated Kit", "Drums", osc_mode="Drum", osc1_ms="Synth Kit", a=eg("vda_eg", rt=99),
         f=fx(1, "Gated Reverb", 45, 5, 40, 35), g=fx(2, "Parametric EQ", 70, 45, 65, 100)),
    prog("Rising Sweep", "FX", osc1_ms="Saw", vdf_mode="LP 24", vdf_cutoff=30, vdf_res=70, vdf_eg_int=70,
         pitch_eg_int=20, c=eg("pitch_eg", at=90, al=99, sus=99, rt=60, sl=-99, rl=0),
         b=eg("vdf_eg", at=80, al=99, sus=99, rt=70, sl=0, rl=0), a=eg("vda_eg", at=30, rt=70),
         f=fx(1, "Delay-Hall", 55, 50, 70, 40), g=NO_FX2),
    prog("Space Bells", "FX", osc1_ms="Bell Harm", osc1_octave="4'", vdf_cutoff=85, mg_wave="S&H",
         mg_freq=70, mg_vdf=0, mg_pitch=0, a=eg("vda_eg", dt=70, bl=30, st=80, sus=0, rt=75),
         f=fx(1, "Ping-Pong Delay", 55, 60, 60, 35), g=fx(2, "Ensemble Hall", 85, 20, 50, 40)),
]


# Programs on the sampled multisounds (assets/samples/musescore_general).
PROGRAMS += [
    prog("Grand Piano", "Piano", osc1_ms="Grand Piano", vdf_cutoff=99, vdf_vel=30, vda_vel=75,
         a=eg("vda_eg", rt=35), f=fx(1, "Large Room", 40, 8, 40, 18), g=NO_FX2),
    prog("House Piano", "Piano", osc1_ms="Grand Piano", vdf_cutoff=99, vda_vel=50,
         a=eg("vda_eg", dt=70, bl=70, st=75, sus=40, rt=30),
         f=fx(1, "Parametric EQ", 60, 55, 80, 100), g=fx(2, "Hall", 45, 10, 40, 20)),
    prog("Piano Pad", "Piano", osc_mode="Double", osc1_ms="Grand Piano", osc2_ms="Strings", osc2_level=60,
         vda_vel=60, a=eg("vda_eg", rt=55), f=fx(1, "Stereo Chorus", 25, 30, 40, 25), g=fx(2, "Hall", 60, 10, 50, 28)),
    prog("E.Piano", "Keys", osc1_ms="E.Piano", vda_vel=80, a=eg("vda_eg", rt=35),
         f=fx(1, "Stereo Chorus", 30, 40, 40, 35), g=fx(2, "Room", 35, 5, 40, 18)),
    prog("Choir Aahs", "Choir", osc1_ms="Choir Aah", a=eg("vda_eg", at=35, rt=55),
         f=fx(1, "Ensemble", 20, 35, 40, 25), g=fx(2, "Concert Hall", 70, 12, 40, 30)),
    prog("Choir & Voices", "Choir", osc_mode="Double", osc1_ms="Choir Aah", osc2_ms="Voice Ooh", osc2_level=75,
         osc2_detune=5, a=eg("vda_eg", at=40, rt=60), f=fx(1, "Ensemble", 20, 40, 40, 30),
         g=fx(2, "Ensemble Hall", 75, 15, 40, 32)),
    prog("Fretless", "Bass", osc1_ms="Fretless Bass", vda_vel=60, a=eg("vda_eg", rt=18),
         f=fx(1, "Chorus", 20, 30, 30, 20), g=NO_FX2),
    prog("Slap Bass", "Bass", osc1_ms="Slap Bass", vda_vel=70, a=eg("vda_eg", rt=12), fx1_type="Off", g=NO_FX2),
    prog("Finger Bass", "Bass", osc1_ms="Finger Bass", vda_vel=65, a=eg("vda_eg", rt=14), fx1_type="Off", g=NO_FX2),
    prog("Acoustic Kit", "Drums", osc_mode="Drum", osc1_ms="Acoustic Kit", a=eg("vda_eg", rt=99),
         f=fx(1, "Room", 30, 5, 40, 14), g=NO_FX2),
    prog("String Section", "Strings", osc1_ms="Strings", a=eg("vda_eg", at=38, rt=55),
         f=fx(1, "Concert Hall", 60, 10, 40, 25), g=NO_FX2),
    prog("Brass Section", "Brass", osc1_ms="Brass", vdf_cutoff=80, vdf_vel=50, a=eg("vda_eg", at=10, rt=25),
         f=fx(1, "Hall", 45, 10, 50, 20), g=NO_FX2),
    prog("Trumpet", "Brass", osc1_ms="Trumpet", vda_vel=60, mg_freq=55, mg_delay=55, mg_pitch=8,
         a=eg("vda_eg", rt=20), f=fx(1, "Room", 35, 8, 40, 18), g=NO_FX2),
    prog("Flute", "Wind", osc1_ms="Flute", mg_freq=52, mg_delay=50, mg_pitch=7, a=eg("vda_eg", at=12, rt=22),
         f=fx(1, "Hall", 50, 10, 50, 22), g=NO_FX2),
    prog("Pan Flute", "Wind", osc1_ms="Pan Flute", a=eg("vda_eg", at=15, rt=28),
         f=fx(1, "Ensemble Hall", 60, 15, 50, 30), g=NO_FX2),
    prog("Marimba", "Mallet", osc1_ms="Marimba", vda_vel=75, a=eg("vda_eg", rt=30),
         f=fx(1, "Room", 35, 5, 40, 18), g=NO_FX2),
    prog("Vibraphone", "Mallet", osc1_ms="Vibraphone", vda_vel=70, a=eg("vda_eg", rt=45),
         f=fx(1, "Tremolo", 45, 35, 0, 100), g=fx(2, "Hall", 50, 10, 40, 22)),
    prog("Kalimba", "Mallet", osc1_ms="Kalimba", vda_vel=70, a=eg("vda_eg", rt=35),
         f=fx(1, "Large Room", 40, 8, 40, 22), g=NO_FX2),
    prog("Tubular Bells", "Mallet", osc1_ms="Tubular Bell", a=eg("vda_eg", rt=60),
         f=fx(1, "Concert Hall", 70, 15, 40, 30), g=NO_FX2),
    prog("Nylon Guitar", "Guitar", osc1_ms="Nylon Guitar", vda_vel=70, a=eg("vda_eg", rt=30),
         f=fx(1, "Room", 35, 5, 40, 18), g=NO_FX2),
    prog("Sitar", "Guitar", osc1_ms="Sitar", a=eg("vda_eg", rt=35), f=fx(1, "Hall", 45, 10, 40, 22), g=NO_FX2),
    prog("Orchestra Hit", "FX", osc1_ms="Orchestra Hit", a=eg("vda_eg", rt=30),
         f=fx(1, "Hall", 55, 10, 40, 30), g=NO_FX2),
]


def mod(n, src, dst, amt):
    return {f"mod{n}_src": src, f"mod{n}_dst": dst, f"mod{n}_amt": amt}


# Expansion toward 100 programs: more colours of the same building blocks,
# and programs that use the modulation matrix and aftertouch.
PROGRAMS += [
    # piano and keys
    prog("Bright Piano", "Piano", osc_mode="Double", osc1_ms="Grand Piano", osc2_ms="Grand Piano",
         osc2_octave="4'", osc2_level=45, vda_vel=60, a=eg("vda_eg", rt=35),
         f=fx(1, "Exciter", 40, 50, 0, 50), g=fx(2, "Room", 35, 5, 40, 18)),
    prog("Dark Ballad Piano", "Piano", osc1_ms="Grand Piano", vdf_mode="LP 12", vdf_cutoff=72, vdf_vel=45,
         vda_vel=85, a=eg("vda_eg", rt=45), f=fx(1, "Concert Hall", 65, 12, 60, 28), g=NO_FX2),
    prog("Honky Piano", "Piano", osc_mode="Double", osc1_ms="Grand Piano", osc2_ms="Grand Piano", osc2_detune=14,
         osc2_level=85, vda_vel=60, a=eg("vda_eg", rt=30), f=fx(1, "Room", 30, 5, 40, 15), g=NO_FX2),
    prog("Piano & Bell", "Piano", osc_mode="Double", osc1_ms="Grand Piano", osc2_ms="Bell Harm", osc2_octave="4'",
         osc2_level=55, a=eg("vda_eg", rt=45), f=fx(1, "Stereo Chorus", 20, 30, 40, 20), g=fx(2, "Hall", 55, 10, 40, 25)),
    prog("Stage E.Piano", "Keys", osc_mode="Double", osc1_ms="E.Piano", osc2_ms="Bell Harm", osc2_octave="4'",
         osc2_level=65, vda_vel=85, vdf_vel=40, vdf_cutoff=99,
         a=eg("vda_eg", rt=30), f=fx(1, "Auto Pan", 35, 40, 0, 100), g=fx(2, "Room", 30, 5, 40, 15)),
    prog("Phase E.Piano", "Keys", osc1_ms="E.Piano", vda_vel=75, a=eg("vda_eg", rt=35),
         f=fx(1, "Stereo Phaser", 25, 55, 45, 50), g=fx(2, "Hall", 45, 10, 40, 18)),
    prog("Drive Organ", "Organ", osc1_ms="Organ Full", vdf_cutoff=75, a=eg("vda_eg", rt=8),
         f=fx(1, "Overdrive", 35, 60, 65, 70), g=fx(2, "Rotary Speaker", 99, 30, 55, 80)),
    prog("Gospel Organ", "Organ", osc_mode="Double", osc1_ms="Organ Jazz", osc2_ms="Organ Perc", osc2_level=70,
         a=eg("vda_eg", rt=10), f=fx(1, "Rotary Speaker", 0, 50, 50, 75), g=fx(2, "Hall", 45, 8, 50, 18)),
    prog("Soft Organ", "Organ", osc1_ms="Sine", osc_mode="Double", osc2_ms="Sine", osc2_octave="4'", osc2_level=45,
         a=eg("vda_eg", at=8, rt=12), f=fx(1, "Stereo Chorus", 20, 30, 40, 30), g=fx(2, "Hall", 50, 8, 40, 20)),
    prog("Clavi Pulse", "Keys", osc1_ms="Pulse 25%", vdf_cutoff=70, vdf_eg_int=40, vdf_vel=50,
         b=eg("vdf_eg", dt=45, bl=0, sus=0, rt=20, sl=0, rl=0), a=eg("vda_eg", dt=60, bl=30, st=60, sus=0, rt=25),
         f=fx(1, "Phaser", 30, 40, 40, 30), g=NO_FX2),
    # mallets and plucks
    prog("Vibe Bells", "Mallet", osc_mode="Double", osc1_ms="Vibraphone", osc2_ms="Bell Harm", osc2_octave="4'",
         osc2_level=40, a=eg("vda_eg", rt=50), f=fx(1, "Tremolo", 50, 30, 0, 100), g=fx(2, "Hall", 55, 10, 40, 25)),
    prog("Marimba Echo", "Mallet", osc1_ms="Marimba", vda_vel=70, a=eg("vda_eg", rt=30),
         f=fx(1, "Ping-Pong Delay", 35, 45, 50, 30), g=fx(2, "Room", 35, 5, 40, 15)),
    prog("Steel Kalimba", "Mallet", osc_mode="Double", osc1_ms="Kalimba", osc2_ms="Digital", osc2_octave="4'",
         osc2_level=35, a=eg("vda_eg", rt=40), f=fx(1, "Stereo Delay", 30, 30, 40, 20), g=NO_FX2),
    prog("Harp Pluck", "Pluck", osc1_ms="Triangle", vdf_cutoff=55, vdf_eg_int=35, vdf_kbd=60,
         b=eg("vdf_eg", dt=50, bl=0, sus=0, rt=40, sl=0, rl=0), a=eg("vda_eg", dt=62, bl=0, sus=0, rt=55),
         f=fx(1, "Concert Hall", 60, 10, 40, 30), g=NO_FX2),
    prog("Nylon & Strings", "Guitar", osc_mode="Double", osc1_ms="Nylon Guitar", osc2_ms="Strings", osc2_level=45,
         a=eg("vda_eg", rt=45), f=fx(1, "Hall", 50, 10, 40, 22), g=NO_FX2),
    prog("Sitar Drone", "Guitar", osc_mode="Double", osc1_ms="Sitar", osc2_ms="Hollow", osc2_octave="16'",
         osc2_level=40, a=eg("vda_eg", rt=50), f=fx(1, "Ensemble Hall", 65, 15, 40, 30), g=NO_FX2),
    prog("Digital Pluck", "Pluck", osc1_ms="Digital", vdf_mode="LP 24", vdf_cutoff=35, vdf_res=45, vdf_eg_int=55,
         b=eg("vdf_eg", dt=38, bl=0, sus=0, rt=30, sl=0, rl=0), a=eg("vda_eg", dt=55, bl=0, sus=0, rt=40),
         f=fx(1, "Ping-Pong Delay", 45, 40, 50, 30), g=NO_FX2),
    # pads and strings
    prog("Glass Pad", "Pad", osc_mode="Double", osc1_ms="Bell Harm", osc2_ms="Soft Saw", osc2_level=60,
         osc2_detune=7, a=eg("vda_eg", at=55, rt=70), f=fx(1, "Ensemble", 25, 45, 40, 35),
         g=fx(2, "Ensemble Hall", 80, 15, 40, 35)),
    prog("Breath Pad", "Pad", osc1_ms="Vox Oo", vdf_cutoff=55, mg_wave="Triangle", mg_freq=30, mg_vdf=25,
         a=eg("vda_eg", at=60, rt=70), f=fx(1, "Stereo Chorus", 20, 40, 40, 35), g=fx(2, "Hall", 70, 15, 50, 30)),
    prog("Pressure Pad", "Pad", osc_mode="Double", osc1_ms="Soft Saw", osc2_ms="Square", osc2_detune=6,
         vdf_cutoff=40, a=eg("vda_eg", at=50, rt=65), m=mod(1, "Aftertouch", "Cutoff", 80),
         n=mod(2, "Aftertouch", "Level", 30), f=fx(1, "Ensemble", 25, 50, 40, 35), g=fx(2, "Hall", 65, 10, 50, 28)),
    prog("Slow Strings", "Strings", osc1_ms="Strings", a=eg("vda_eg", at=60, rt=65),
         f=fx(1, "Ensemble", 15, 30, 40, 25), g=fx(2, "Concert Hall", 70, 12, 40, 30)),
    prog("Pizzicato", "Strings", osc1_ms="Strings", vda_vel=60, a=eg("vda_eg", dt=58, bl=0, sus=0, rt=35),
         f=fx(1, "Concert Hall", 55, 10, 40, 25), g=NO_FX2),
    prog("Synth Strings", "Strings", osc_mode="Double", osc1_ms="Saw", osc2_ms="Saw", osc2_detune=12,
         vdf_cutoff=58, a=eg("vda_eg", at=45, rt=55), f=fx(1, "Ensemble", 35, 70, 40, 55), g=fx(2, "Hall", 55, 10, 50, 25)),
    prog("Orchestra Swell", "Strings", osc_mode="Double", osc1_ms="Strings", osc2_ms="Brass", osc2_level=55,
         a=eg("vda_eg", at=70, rt=60), f=fx(1, "Concert Hall", 75, 15, 40, 32), g=NO_FX2,
         m=mod(1, "Mod Wheel", "Level", 60)),
    prog("Wide Choir", "Choir", osc_mode="Double", osc1_ms="Choir Aah", osc2_ms="Choir Aah", osc2_detune=9,
         a=eg("vda_eg", at=45, rt=60), f=fx(1, "Ensemble", 25, 55, 40, 40), g=fx(2, "Concert Hall", 75, 15, 40, 32)),
    prog("Choir Octaves", "Choir", osc_mode="Double", osc1_ms="Voice Ooh", osc2_ms="Choir Aah", osc2_octave="4'",
         osc2_level=55, a=eg("vda_eg", at=40, rt=60), f=fx(1, "Ensemble Hall", 75, 15, 40, 35), g=NO_FX2),
    prog("Space Choir", "Choir", osc_mode="Double", osc1_ms="Vox Ah", osc2_ms="Choir Aah", osc2_level=70,
         mg_freq=35, mg_pitch=6, a=eg("vda_eg", at=60, rt=75), f=fx(1, "Delay-Hall", 50, 40, 80, 40), g=NO_FX2),
    # brass, winds, leads
    prog("Brass Stabs", "Brass", osc1_ms="Brass", vda_vel=60, a=eg("vda_eg", dt=58, bl=0, sus=0, rt=30),
         f=fx(1, "Room", 35, 5, 40, 20), g=NO_FX2),
    prog("Mellow Trumpet", "Brass", osc1_ms="Trumpet", vdf_cutoff=70, vdf_vel=55, mg_freq=55, mg_delay=55,
         mg_pitch=8, a=eg("vda_eg", at=8, rt=22), f=fx(1, "Hall", 50, 10, 50, 22), g=NO_FX2),
    prog("Brass Swell", "Brass", osc_mode="Double", osc1_ms="Brassy", osc2_ms="Saw", osc2_detune=5, osc2_level=70,
         vdf_cutoff=30, vdf_eg_int=55, b=eg("vdf_eg", at=65, dt=60, bl=70, sus=65, rt=40, sl=0, rl=0),
         a=eg("vda_eg", at=40, rt=35), f=fx(1, "Hall", 55, 10, 50, 25), g=NO_FX2),
    prog("Breathy Flute", "Wind", osc_mode="Double", osc1_ms="Flute", osc2_ms="Soft Saw", osc2_level=55,
         vdf_cutoff=58,
         mg_freq=50, mg_delay=55, mg_pitch=7, a=eg("vda_eg", at=15, rt=25), f=fx(1, "Hall", 50, 10, 50, 22), g=NO_FX2),
    prog("Touch Lead", "Lead", osc1_ms="Saw", vdf_mode="LP 24", vdf_cutoff=45, vdf_res=40, a=eg("vda_eg", rt=22),
         m=mod(1, "Aftertouch", "Cutoff", 85), n=mod(2, "Aftertouch", "Pitch", 15),
         f=fx(1, "Stereo Delay", 50, 35, 50, 22), g=NO_FX2),
    prog("Hollow Lead", "Lead", osc1_ms="Hollow", osc1_octave="4'", mg_freq=55, mg_delay=40, mg_pitch=10,
         a=eg("vda_eg", at=10, rt=25), f=fx(1, "Chorus-Delay", 35, 40, 50, 30), g=NO_FX2),
    prog("Vox Lead", "Lead", osc1_ms="Vox Ah", vdf_cutoff=75, mg_freq=58, mg_delay=45, mg_pitch=12,
         a=eg("vda_eg", at=8, rt=25), f=fx(1, "Hall", 50, 10, 50, 25), g=NO_FX2),
    prog("Sync-ish Lead", "Lead", osc_mode="Double", osc1_ms="Square", osc2_ms="Saw", osc2_interval=7,
         osc2_level=70, vdf_cutoff=70, a=eg("vda_eg", rt=20), f=fx(1, "Distortion", 20, 70, 50, 30),
         g=fx(2, "Stereo Delay", 45, 30, 50, 20)),
    # basses
    prog("Fretless Chorus", "Bass", osc_mode="Double", osc1_ms="Fretless Bass", osc2_ms="Sine",
         osc2_octave="16'", osc2_level=55, a=eg("vda_eg", rt=18),
         f=fx(1, "Stereo Chorus", 25, 45, 40, 45), g=NO_FX2),
    prog("Pick Bass", "Bass", osc1_ms="Finger Bass", vdf_cutoff=45, vdf_eg_int=50, vda_vel=60,
         b=eg("vdf_eg", dt=45, bl=10, sus=10, rt=20, sl=0, rl=0), a=eg("vda_eg", rt=12),
         f=fx(1, "Exciter", 35, 30, 0, 50), g=NO_FX2),
    prog("Velocity Bass", "Bass", osc1_ms="Saw", osc1_octave="16'", vdf_mode="LP 24", vdf_cutoff=25, vdf_res=40,
         vdf_vel=70, vdf_eg_int=40, b=eg("vdf_eg", dt=40, bl=10, sus=10, rt=20, sl=0, rl=0), a=eg("vda_eg", rt=12),
         fx1_type="Off", g=NO_FX2),
    prog("Wobble Bass", "Bass", osc1_ms="Square", osc1_octave="16'", vdf_mode="LP 24", vdf_cutoff=30, vdf_res=60,
         mg_freq=45, mg_vdf=60, m=mod(1, "Mod Wheel", "MG Rate", 70), a=eg("vda_eg", rt=12),
         f=fx(1, "Overdrive", 20, 50, 70, 30), g=NO_FX2),
    prog("Organ Bass", "Bass", osc1_ms="Organ Jazz", osc1_octave="16'", a=eg("vda_eg", rt=10),
         fx1_type="Off", g=NO_FX2),
    # drums and percussion
    prog("Big Room Kit", "Drums", osc_mode="Drum", osc1_ms="Acoustic Kit", a=eg("vda_eg", rt=99),
         f=fx(1, "Large Room", 45, 8, 40, 25), g=fx(2, "Parametric EQ", 65, 45, 60, 100)),
    prog("Dry Kit", "Drums", osc_mode="Drum", osc1_ms="Acoustic Kit", a=eg("vda_eg", rt=99), fx1_type="Off", g=NO_FX2),
    prog("Lo-Fi Synth Kit", "Drums", osc_mode="Drum", osc1_ms="Synth Kit", vdf_cutoff=70, a=eg("vda_eg", rt=99),
         f=fx(1, "Distortion", 15, 40, 60, 35), g=fx(2, "Room", 30, 5, 40, 12)),
    # effects and textures
    prog("Hit & Delay", "FX", osc1_ms="Orchestra Hit", a=eg("vda_eg", rt=30),
         f=fx(1, "Ping-Pong Delay", 45, 45, 50, 35), g=fx(2, "Hall", 55, 10, 40, 25)),
    prog("Random Bleeps", "FX", osc1_ms="Sine", osc1_octave="4'", mg_wave="S&H", mg_freq=75, mg_pitch=60,
         a=eg("vda_eg", rt=30), f=fx(1, "Ping-Pong Delay", 40, 55, 50, 40), g=fx(2, "Hall", 60, 10, 40, 30)),
    prog("Random Filter", "FX", osc1_ms="Saw", vdf_mode="LP 24", vdf_cutoff=55, vdf_res=55,
         m=mod(1, "Random", "Cutoff", 60), a=eg("vda_eg", dt=62, bl=0, sus=0, rt=40),
         f=fx(1, "Stereo Delay", 40, 40, 50, 30), g=NO_FX2),
    prog("Wind Texture", "FX", osc_mode="Double", osc1_ms="Vox Oo", osc2_ms="Digital", osc2_octave="4'",
         osc2_level=30, vdf_mode="Band", vdf_cutoff=60, vdf_res=50, mg_freq=20, mg_vdf=70,
         a=eg("vda_eg", at=70, rt=80), f=fx(1, "Ensemble Hall", 85, 20, 40, 45), g=NO_FX2),
    prog("Tremolo Bells", "FX", osc_mode="Double", osc1_ms="Tubular Bell", osc2_ms="Bell Harm",
         osc2_octave="4'", osc2_level=50, a=eg("vda_eg", rt=60),
         f=fx(1, "Tremolo", 60, 60, 40, 100), g=fx(2, "Concert Hall", 70, 15, 40, 30)),
]


def seq(steps, mode="Forward", sync="Free"):
    """A wave sequence for OSC 1: steps are (wave, time, crossfade) and,
    optionally, the step's transpose in semitones and its level."""
    d = {"seq_on": "On", "seq_steps": len(steps), "seq_mode": mode, "seq_sync": sync}
    for k, (wave, dur, xf, *more) in enumerate(steps, 1):
        d.update({f"seq{k}_ms": wave, f"seq{k}_dur": dur, f"seq{k}_xf": xf})
        if len(more) > 0:
            d[f"seq{k}_tr"] = more[0]
        if len(more) > 1:
            d[f"seq{k}_lvl"] = more[1]
    return d


# 1.2: wave sequences (OSC 1 steps through waves) and X-Mod (OSC 2 as ring
# or phase modulator of OSC 1).
PROGRAMS += [
    # slow sequences: pads that change colour
    prog("Wave Drift", "Pad", s=seq([("Soft Saw", 70, 99), ("Vox Ah", 70, 99), ("Hollow", 70, 99), ("Vox Oo", 70, 99)]),
         vdf_cutoff=68, a=eg("vda_eg", at=60, rt=70),
         f=fx(1, "Ensemble", 25, 45, 40, 35), g=fx(2, "Concert Hall", 75, 15, 40, 35)),
    prog("Glass Cycle", "Pad", osc_mode="Double", osc2_ms="Soft Saw", osc2_level=45, osc2_detune=7,
         s=seq([("Bell Harm", 62, 90), ("Digital", 62, 90), ("Sine", 62, 90), ("Hollow", 62, 90)], mode="Ping-Pong"),
         vdf_cutoff=75, a=eg("vda_eg", at=50, rt=70), f=fx(1, "Stereo Chorus", 20, 40, 40, 30),
         g=fx(2, "Hall", 70, 12, 40, 35)),
    prog("Slow Tide", "Pad", s=seq([("Strings", 80, 99), ("Choir Aah", 80, 99), ("Voice Ooh", 80, 99)]),
         vdf_cutoff=70, a=eg("vda_eg", at=62, rt=72), f=fx(1, "Concert Hall", 80, 15, 40, 40), g=NO_FX2),
    prog("Vowel Loop", "Choir", s=seq([("Vox Ah", 55, 80), ("Vox Oo", 55, 80), ("Choir Aah", 55, 80),
                                       ("Voice Ooh", 55, 80)], mode="Ping-Pong"),
         a=eg("vda_eg", at=40, rt=60), mg_freq=45, mg_pitch=6, mg_delay=50,
         f=fx(1, "Ensemble", 20, 40, 40, 30), g=fx(2, "Hall", 65, 10, 40, 30)),
    prog("Organ Morph", "Organ", s=seq([("Organ Full", 65, 99), ("Organ Jazz", 65, 99), ("Organ Perc", 65, 99)],
                                       mode="Ping-Pong"),
         vdf_cutoff=85, a=eg("vda_eg", rt=12), f=fx(1, "Rotary Speaker", 0, 40, 50, 70), g=fx(2, "Room", 25, 5, 50, 15)),
    prog("Pressure Sweep", "Pad", s=seq([("Soft Saw", 60, 99), ("Brassy", 60, 99), ("Saw", 60, 99)], mode="Ping-Pong"),
         vdf_mode="LP 24", vdf_cutoff=55, vdf_res=25, a=eg("vda_eg", at=45, rt=60),
         m1=mod(1, "Aftertouch", "Seq Rate", 70), m2=mod(2, "Aftertouch", "Cutoff", 40),
         f=fx(1, "Ensemble Hall", 70, 20, 40, 35), g=NO_FX2),
    # once: an attack wave that gives way to a sustain wave
    prog("Strike & Bow", "Keys", s=seq([("Kalimba", 22, 70), ("Strings", 50, 0)], mode="Once"),
         vdf_cutoff=80, vda_vel=75, a=eg("vda_eg", rt=50), f=fx(1, "Hall", 60, 10, 40, 28), g=NO_FX2),
    prog("Bell to Choir", "Keys", s=seq([("Tubular Bell", 30, 80), ("Choir Aah", 50, 0)], mode="Once"),
         vda_vel=70, a=eg("vda_eg", rt=60), f=fx(1, "Concert Hall", 75, 15, 40, 35), g=NO_FX2),
    # in tempo: rhythmic sequences (times in sixteenth notes)
    prog("Step Pulse", "Lead", s=seq([("Saw", 1, 10), ("Square", 1, 10), ("Pulse 25%", 1, 10), ("Pulse 10%", 1, 10)],
                                     sync="Tempo 1/16"),
         vdf_mode="LP 24", vdf_cutoff=62, vdf_res=45, vdf_vel=30, a=eg("vda_eg", rt=18),
         f=fx(1, "Ping-Pong Delay", 50, 45, 60, 25), g=NO_FX2),
    prog("Sixteenth Run", "Bass", osc1_octave="16'",
         s=seq([("Saw", 2, 8), ("Digital", 1, 8), ("Square", 1, 8)], sync="Tempo 1/16"),
         vdf_mode="LP 24", vdf_cutoff=50, vdf_res=40, vdf_eg_int=35,
         e=eg("vdf_eg", at=0, al=99, dt=35, bl=0, st=0, sus=0, rt=20), a=eg("vda_eg", rt=14), g=NO_FX2,
         f=fx(1, "Off")),
    prog("Arp Glass", "Mallet", s=seq([("Vibraphone", 2, 5), ("Kalimba", 2, 5), ("Marimba", 2, 5), ("Tubular Bell", 2, 5)],
                                      sync="Tempo 1/16"),
         a=eg("vda_eg", rt=45), f=fx(1, "Stereo Delay", 40, 35, 40, 22), g=fx(2, "Hall", 60, 10, 40, 25)),
    prog("Tempo Voices", "Choir", s=seq([("Choir Aah", 4, 50), ("Voice Ooh", 4, 50)], sync="Tempo 1/16"),
         a=eg("vda_eg", at=30, rt=55), f=fx(1, "Ensemble Hall", 75, 20, 40, 35), g=NO_FX2),
    prog("Digital Rain", "FX", osc1_octave="4'",
         s=seq([("Digital", 20, 40), ("Bell Harm", 20, 40), ("Sine", 20, 40), ("Brassy", 20, 40), ("Hollow", 20, 40),
                ("Pulse 10%", 20, 40), ("Triangle", 20, 40), ("Organ Perc", 20, 40)]),
         m1=mod(1, "Mod Wheel", "Seq Rate", 80), m2=mod(2, "Random", "Pan", 70), a=eg("vda_eg", rt=55),
         f=fx(1, "Ping-Pong Delay", 55, 60, 60, 35), g=fx(2, "Hall", 70, 12, 40, 30)),
    # ring modulation
    prog("Ring Bell", "Mallet", osc_mode="Double", osc1_ms="Sine", osc2_ms="Sine", osc2_octave="4'", osc2_interval=7,
         osc_xmod="Ring", osc_xmod_depth=99, vda_vel=80,
         a=eg("vda_eg", at=0, al=99, dt=58, bl=55, st=72, sus=0, rt=55), f=fx(1, "Hall", 65, 10, 40, 30), g=NO_FX2),
    prog("Clang Tone", "FX", osc_mode="Double", osc1_ms="Bell Harm", osc2_ms="Triangle", osc2_interval=5,
         osc2_detune=20, osc_xmod="Ring", osc_xmod_depth=85,
         a=eg("vda_eg", at=0, al=99, dt=62, bl=60, st=75, sus=0, rt=60),
         f=fx(1, "Stereo Delay", 45, 40, 40, 25), g=fx(2, "Concert Hall", 75, 15, 40, 30)),
    prog("Robot Choir", "FX", osc_mode="Double", osc1_ms="Choir Aah", osc2_ms="Sine", osc2_octave="16'",
         osc2_interval=7, osc_xmod="Ring", osc_xmod_depth=70, m1=mod(1, "Mod Wheel", "X-Mod Depth", -80),
         a=eg("vda_eg", at=25, rt=50), f=fx(1, "Hall", 60, 10, 40, 28), g=NO_FX2),
    prog("Metal Sequence", "FX", osc_mode="Double", osc2_ms="Sine", osc2_interval=7, osc_xmod="Ring",
         osc_xmod_depth=75,
         s=seq([("Bell Harm", 2, 20), ("Digital", 2, 20), ("Hollow", 2, 20)], sync="Tempo 1/16"),
         a=eg("vda_eg", rt=45), f=fx(1, "Ping-Pong Delay", 50, 50, 60, 30), g=fx(2, "Hall", 65, 10, 40, 25)),
    # phase modulation
    prog("PM Bass", "Bass", osc_mode="Double", osc1_ms="Sine", osc2_ms="Sine", osc1_octave="16'", osc2_octave="16'",
         osc_xmod="PM", osc_xmod_depth=55, m1=mod(1, "Velocity", "X-Mod Depth", 50),
         m2=mod(2, "VDF EG", "X-Mod Depth", 40), e=eg("vdf_eg", at=0, al=99, dt=40, bl=0, st=0, sus=0, rt=20),
         vda_vel=75, a=eg("vda_eg", at=0, al=99, dt=50, bl=70, st=0, sus=70, rt=14), f=fx(1, "Off"), g=NO_FX2),
    prog("Tine PM", "Keys", osc_mode="Double", osc1_ms="Sine", osc2_ms="Sine", osc2_octave="4'",
         osc_xmod="PM", osc_xmod_depth=30, m1=mod(1, "Velocity", "X-Mod Depth", 45),
         m2=mod(2, "VDF EG", "X-Mod Depth", 35), e=eg("vdf_eg", at=0, al=99, dt=45, bl=0, st=0, sus=0, rt=30),
         vda_vel=85, a=eg("vda_eg", at=0, al=99, dt=60, bl=45, st=75, sus=0, rt=35),
         f=fx(1, "Stereo Chorus", 20, 30, 40, 22), g=fx(2, "Hall", 50, 8, 40, 20)),
    prog("Growl Lead", "Lead", osc_mode="Double", osc1_ms="Saw", osc2_ms="Sine", osc_xmod="PM", osc_xmod_depth=25,
         m1=mod(1, "Mod Wheel", "X-Mod Depth", 70), m2=mod(2, "Aftertouch", "X-Mod Depth", 50), mg_wheel=0,
         vdf_mode="LP 24", vdf_cutoff=70, vdf_res=20, a=eg("vda_eg", rt=18),
         f=fx(1, "Stereo Delay", 40, 35, 40, 20), g=NO_FX2),
    prog("PM Brass", "Brass", osc_mode="Double", osc1_ms="Soft Saw", osc2_ms="Sine", osc_xmod="PM", osc_xmod_depth=20,
         m1=mod(1, "VDF EG", "X-Mod Depth", 45), e=eg("vdf_eg", at=28, al=99, dt=45, bl=50, st=0, sus=50, rt=25),
         vdf_cutoff=75, vda_vel=70, a=eg("vda_eg", at=18, rt=22), f=fx(1, "Hall", 50, 8, 40, 22), g=NO_FX2),
    # Sync: OSC 2 sets the pitch, OSC 1 restarts with it; the depth is the sweep
    prog("Hard Sync Lead", "Lead", osc_mode="Double", osc1_ms="Saw", osc2_ms="Sine", osc_xmod="Sync",
         osc_xmod_depth=30, m1=mod(1, "Mod Wheel", "X-Mod Depth", 60), m2=mod(2, "VDF EG", "X-Mod Depth", 25),
         mg_wheel=0, e=eg("vdf_eg", at=0, al=99, dt=50, bl=30, st=40, sus=20, rt=30),
         vdf_mode="LP 24", vdf_cutoff=85, vdf_res=10, a=eg("vda_eg", rt=18),
         f=fx(1, "Stereo Delay", 40, 35, 40, 18), g=NO_FX2),
    prog("Sync Sweep", "FX", osc_mode="Double", osc1_ms="Square", osc2_ms="Sine", osc_xmod="Sync",
         osc_xmod_depth=10, m1=mod(1, "MG", "X-Mod Depth", 45), m2=mod(2, "Aftertouch", "X-Mod Depth", 40),
         mg_freq=12, vdf_cutoff=80, a=eg("vda_eg", at=30, rt=45),
         f=fx(1, "Stereo Chorus", 20, 30, 40, 25), g=fx(2, "Hall", 60, 8, 40, 28)),
    prog("Sync Bass", "Bass", osc_mode="Double", osc1_ms="Saw", osc2_ms="Sine", osc_xmod="Sync",
         osc_xmod_depth=22, m1=mod(1, "Velocity", "X-Mod Depth", 35), m2=mod(2, "VDF EG", "X-Mod Depth", 30),
         e=eg("vdf_eg", at=0, al=99, dt=35, bl=0, st=0, sus=0, rt=20),
         vdf_mode="LP 24", vdf_cutoff=70, vdf_res=15, vda_vel=60, a=eg("vda_eg", rt=15), f={"fx1_type": "Off"}, g=NO_FX2),
    # wave sequences whose steps have their own transpose and level
    prog("Octave Steps", "Bass", osc1_octave="16'",
         s=seq([("Saw", 2, 6, 0, 99), ("Saw", 1, 6, 12, 70), ("Square", 1, 6, 0, 85), ("Saw", 2, 6, 7, 75),
                ("Square", 1, 6, 12, 60), ("Saw", 1, 6, 0, 90)], sync="Tempo 1/16"),
         vdf_mode="LP 24", vdf_cutoff=55, vdf_res=35, vdf_eg_int=30,
         e=eg("vdf_eg", at=0, al=99, dt=40, bl=20, st=0, sus=20, rt=20), a=eg("vda_eg", rt=14),
         f=fx(1, "Stereo Delay", 40, 30, 40, 15), g=NO_FX2),
    prog("Fifth Cycle", "Pad",
         s=seq([("Soft Saw", 60, 80, 0, 99), ("Hollow", 60, 80, 7, 80), ("Vox Ah", 60, 80, 12, 70),
                ("Hollow", 60, 80, 7, 80)]),
         vdf_cutoff=65, a=eg("vda_eg", at=45, rt=55),
         f=fx(1, "Stereo Chorus", 20, 30, 40, 25), g=fx(2, "Hall", 60, 8, 40, 30)),
    prog("Accent Pulse", "Pluck",
         s=seq([("Digital", 1, 10, 0, 99), ("Digital", 1, 10, 0, 45), ("Digital", 1, 10, 12, 70),
                ("Digital", 1, 10, 0, 45)], sync="Tempo 1/16"),
         vdf_cutoff=70, a=eg("vda_eg", rt=18), f=fx(1, "Ping-Pong Delay", 50, 45, 60, 22), g=NO_FX2),
    # OSC 2 with its own filter and amp EG
    prog("Pluck & Pad", "Pad", osc_mode="Double", osc1_ms="Soft Saw", osc2_ms="Digital", osc2_interval=12,
         vdf_cutoff=60, a=eg("vda_eg", at=50, rt=55), osc2_own="Own", vdf2_mode="LP 24", vdf2_cutoff=45,
         vdf2_res=25, vdf2_eg_int=45, b=eg("vdf2_eg", at=0, al=99, dt=40, bl=0, st=0, sus=0, rt=25),
         c=eg("vda2_eg", at=0, al=99, dt=55, bl=0, st=0, sus=0, rt=30),
         f=fx(1, "Stereo Chorus", 20, 30, 40, 22), g=fx(2, "Hall", 60, 8, 40, 28)),
    prog("Bass & Click", "Bass", osc_mode="Double", osc1_ms="Sine", osc1_octave="16'", osc2_ms="Square",
         osc2_interval=12, osc2_level=70, a=eg("vda_eg", rt=18), osc2_own="Own", vdf2_mode="LP 24",
         vdf2_cutoff=75, c=eg("vda2_eg", at=0, al=99, dt=25, bl=0, st=0, sus=0, rt=15),
         f={"fx1_type": "Off"}, g=NO_FX2),
    # the vintage converter: fewer bits, a lower rate, noise
    prog("Lo-Fi Choir", "Choir", osc1_ms="Vox Ah", vint_bits="8", vint_rate=45, vint_noise=35,
         vdf_mode="LP 24", vdf_cutoff=70, a=eg("vda_eg", at=30, rt=45),
         f=fx(1, "Stereo Chorus", 20, 30, 40, 25), g=fx(2, "Hall", 60, 8, 40, 30)),
    prog("8-Bit Lead", "Lead", osc1_ms="Square", vint_bits="6", vint_rate=62, mg_freq=58, mg_delay=40,
         mg_pitch=10, a=eg("vda_eg", rt=15), f=fx(1, "Stereo Delay", 40, 35, 40, 18), g=NO_FX2),
    prog("Dusty Bass", "Bass", osc1_ms="Saw", osc1_octave="16'", vint_bits="10", vint_rate=50, vint_noise=45,
         vdf_mode="LP 24", vdf_cutoff=55, vdf_res=20, vdf_eg_int=30,
         e=eg("vdf_eg", at=0, al=99, dt=40, bl=20, st=0, sus=20, rt=20), a=eg("vda_eg", rt=15),
         f={"fx1_type": "Off"}, g=NO_FX2),
    # the shaper: drive, a comb on the note, a vowel filter
    prog("Vowel Pad", "Pad", osc1_ms="Saw", shp_formant=85, shp_vowel=20, vdf_cutoff=75,
         a=eg("vda_eg", at=45, rt=55), f=fx(1, "Stereo Chorus", 20, 30, 40, 25), g=fx(2, "Hall", 60, 8, 40, 30)),
    prog("Comb Pluck", "Pluck", osc1_ms="Digital", shp_comb=75, shp_comb_tune=12, vdf_mode="LP 24", vdf_cutoff=70,
         vdf_eg_int=30, e=eg("vdf_eg", at=0, al=99, dt=45, bl=30, st=60, sus=0, rt=25),
         a=eg("vda_eg", at=0, al=99, dt=55, bl=45, st=75, sus=0, rt=40),
         f=fx(1, "Stereo Delay", 40, 35, 40, 20), g=NO_FX2),
    prog("Overdrive Organ", "Organ", osc1_ms="Organ Full", shp_drive=70, vdf_cutoff=80, a=eg("vda_eg", rt=12),
         f=fx(1, "Stereo Chorus", 20, 30, 40, 15), g=NO_FX2),
    # granular: the position in the sample apart from the pitch
    prog("Piano Freeze", "Pad", osc1_ms="Grand Piano", grain_on="On", grain_pos=12, grain_size=70, grain_spray=14,
         vdf_cutoff=80, m1=mod(1, "Mod Wheel", "Grain Pos", 70), m2=mod(2, "Random", "Pan", 40),
         a=eg("vda_eg", at=45, rt=60), f=fx(1, "Stereo Chorus", 20, 30, 40, 25), g=fx(2, "Hall", 70, 10, 40, 35)),
    prog("Grain Choir", "Choir", osc1_ms="Choir Aah", grain_on="On", grain_pos=40, grain_size=45, grain_spray=60,
         vdf_mode="LP 24", vdf_cutoff=72, mg_freq=18, m1=mod(1, "MG", "Grain Pos", 25),
         a=eg("vda_eg", at=40, rt=55), f=fx(1, "Hall", 65, 10, 40, 35), g=NO_FX2),
    prog("Hit Scanner", "Synth", osc1_ms="Orchestra Hit", grain_on="On", grain_pos=0, grain_size=25, grain_spray=4,
         m1=mod(1, "VDF EG", "Grain Pos", 80),
         e=eg("vdf_eg", at=0, al=0, dt=70, bl=99, st=0, sus=99, rt=30), a=eg("vda_eg", rt=30),
         f=fx(1, "Stereo Delay", 40, 35, 40, 20), g=NO_FX2),
    # unison, drift, the second MG, looping envelopes, the wheel on the effects
    prog("Super Saw", "Synth", osc1_ms="Saw", uni_voices=4, uni_detune=55, uni_spread=80, drift=25,
         vdf_mode="LP 24", vdf_cutoff=78, vdf_res=10, a=eg("vda_eg", at=5, rt=35),
         f=fx(1, "Stereo Chorus", 20, 30, 40, 20), g=fx(2, "Hall", 55, 8, 40, 25)),
    prog("Analog Drift", "Lead", osc_mode="Double", osc1_ms="Saw", osc2_ms="Square", osc2_detune=6, drift=70,
         uni_voices=2, uni_detune=15, uni_spread=30, vdf_mode="LP 24", vdf_cutoff=62, vdf_res=25, vdf_eg_int=35,
         e=eg("vdf_eg", at=0, al=99, dt=50, bl=40, st=40, sus=30, rt=25), a=eg("vda_eg", rt=20),
         f=fx(1, "Stereo Delay", 40, 35, 40, 18), g=NO_FX2),
    prog("Twin Wobble", "Pad", osc1_ms="Soft Saw", vdf_mode="LP 24", vdf_cutoff=55, vdf_res=30, uni_voices=2,
         uni_detune=30, mg_freq=30, mg2_wave="Sine", mg2_freq=52, m1=mod(1, "MG", "Cutoff", 35),
         m2=mod(2, "MG 2", "Pan", 60), m3=mod(3, "MG 2", "Cutoff", -20), a=eg("vda_eg", at=40, rt=50),
         f=fx(1, "Hall", 60, 8, 40, 30), g=NO_FX2),
    prog("Loop Pulse", "Synth", osc1_ms="Pulse 25%", vdf_mode="LP 24", vdf_cutoff=35, vdf_res=35, vdf_eg_int=70,
         e=eg("vdf_eg", at=20, al=99, dt=35, bl=0, st=20, sus=0, rt=30) | {"vdf_eg_loop": "On"},
         a=eg("vda_eg", rt=30), f=fx(1, "Stereo Delay", 45, 40, 40, 25), g=NO_FX2),
    prog("Wheel Rotor", "Organ", osc1_ms="Organ Jazz", vdf_cutoff=85, shp_drive=25, a=eg("vda_eg", rt=10),
         m1=mod(1, "Mod Wheel", "FX 1 A", 99), m2=mod(2, "Aftertouch", "Drive", 50),
         f=fx(1, "Rotary Speaker", 0, 40, 50, 75), g=fx(2, "Room", 25, 5, 50, 15)),
    # sequences on the triplet clock and locked to the bar
    prog("Triplet Bells", "Bell",
         s=seq([("Bell Harm", 2, 15, 0, 99), ("Bell Harm", 2, 15, 7, 70), ("Bell Harm", 2, 15, 12, 80)],
               sync="Tempo 1/16") | {"seq_triplet": "Triplet"},
         vdf_cutoff=80, a=eg("vda_eg", rt=40), f=fx(1, "Ping-Pong Delay", 50, 45, 60, 25), g=fx(2, "Hall", 50, 8, 40, 20)),
    prog("Bar Lock Pulse", "Synth",
         s=seq([("Saw", 4, 20, 0, 99), ("Square", 2, 20, 0, 70), ("Saw", 2, 20, 12, 80), ("Pulse 25%", 4, 20, 0, 85),
                ("Square", 4, 20, 7, 75)], sync="Tempo 1/16") | {"seq_lock": "On"},
         vdf_mode="LP 24", vdf_cutoff=60, vdf_res=25, a=eg("vda_eg", rt=20),
         f=fx(1, "Stereo Delay", 40, 35, 40, 20), g=NO_FX2),
]


def combi(name, category, timbres, **fxparams):
    merged = {}
    for v in fxparams.values():
        merged.update(v)
    return {"format": FORMAT, "type": "combi", "name": name, "category": category, "timbres": timbres,
            "fx": merged}


def t(program, lokey=0, hikey=127, lovel=1, hivel=127, transpose=0, level=99, pan=0):
    return {"program": program, "lokey": lokey, "hikey": hikey, "lovel": lovel, "hivel": hivel,
            "transpose": transpose, "level": level, "pan": pan}


COMBIS = [
    combi("Pad & Bells", "Layer", [t("Warm Pad", level=90), t("Glass Bells", level=75)],
          f=fx(1, "Ensemble", 25, 45, 40, 30), g=fx(2, "Concert Hall", 70, 12, 40, 30)),
    combi("Bass | Strings", "Split", [t("Pluck Bass", hikey=54), t("Ensemble Strings", lokey=55)],
          f=fx(1, "Stereo Chorus", 25, 40, 40, 25), g=fx(2, "Hall", 60, 10, 50, 25)),
    combi("Organ & Choir", "Layer", [t("Perc Organ"), t("Choir Oo", level=70)],
          f=fx(1, "Rotary Speaker", 0, 40, 50, 55), g=fx(2, "Hall", 55, 10, 50, 25)),
    combi("Brass Over Pad", "Velocity", [t("Warm Pad", level=85), t("Synth Brass", lovel=90, level=90)],
          f=fx(1, "Stereo Chorus", 30, 30, 40, 20), g=fx(2, "Hall", 55, 10, 50, 25)),
    combi("Kit | Bass", "Split", [t("Synth Kit", hikey=59), t("Sub Bass", lokey=60, transpose=-24)],
          f=fx(1, "Room", 30, 5, 40, 12), g=NO_FX2),
    combi("Strings & Choir", "Layer", [t("Dark Strings"), t("Choir Oo", transpose=12, level=65, pan=-20),
                                       t("Vox Pad", level=60, pan=20)],
          f=fx(1, "Ensemble", 25, 50, 40, 35), g=fx(2, "Concert Hall", 75, 15, 40, 35)),
    combi("Piano & Strings", "Layer", [t("Grand Piano"), t("String Section", level=70)],
          f=fx(1, "Stereo Chorus", 20, 25, 40, 15), g=fx(2, "Concert Hall", 60, 10, 40, 25)),
    combi("Fretless | E.Piano", "Split", [t("Fretless", hikey=54), t("E.Piano", lokey=55)],
          f=fx(1, "Stereo Chorus", 30, 35, 40, 25), g=fx(2, "Hall", 50, 10, 40, 20)),
    combi("Kit | Slap", "Split", [t("Acoustic Kit", hikey=59), t("Slap Bass", lokey=60, transpose=-24)],
          f=fx(1, "Room", 30, 5, 40, 12), g=NO_FX2),
    combi("Choir & Bells", "Layer", [t("Choir Aahs"), t("Glass Bells", level=60, transpose=12)],
          f=fx(1, "Ensemble", 20, 35, 40, 25), g=fx(2, "Concert Hall", 75, 15, 40, 32)),
]


COMBIS += [
    # layers
    combi("Grand & Pad", "Layer", [t("Grand Piano"), t("Warm Pad", level=65)],
          f=fx(1, "Stereo Chorus", 20, 25, 40, 15), g=fx(2, "Hall", 60, 10, 40, 25)),
    combi("E.Piano & Strings", "Layer", [t("E.Piano"), t("Slow Strings", level=60)],
          f=fx(1, "Stereo Chorus", 25, 35, 40, 25), g=fx(2, "Hall", 55, 10, 40, 22)),
    combi("Organ & Strings", "Layer", [t("Jazz Drawbars"), t("String Section", level=60)],
          f=fx(1, "Rotary Speaker", 0, 40, 50, 50), g=fx(2, "Hall", 55, 10, 50, 22)),
    combi("Bells & Choir", "Layer", [t("Tubular Bells", level=70), t("Wide Choir")],
          f=fx(1, "Ensemble", 20, 35, 40, 25), g=fx(2, "Concert Hall", 75, 15, 40, 32)),
    combi("Brass & Strings", "Layer", [t("Brass Section"), t("String Section", level=75)],
          f=fx(1, "Hall", 55, 10, 40, 25), g=NO_FX2),
    combi("Flute & Strings", "Layer", [t("Flute"), t("Slow Strings", level=55)],
          f=fx(1, "Concert Hall", 65, 12, 40, 28), g=NO_FX2),
    combi("Marimba & Vibes", "Layer", [t("Marimba"), t("Vibraphone", level=60, transpose=12)],
          f=fx(1, "Room", 35, 5, 40, 18), g=NO_FX2),
    combi("Synth Brass Stack", "Layer", [t("Synth Brass"), t("Brass Stabs", level=60)],
          f=fx(1, "Stereo Chorus", 30, 30, 40, 20), g=fx(2, "Hall", 50, 10, 50, 22)),
    combi("Glass & Vox", "Layer", [t("Glass Pad"), t("Vox Pad", level=60)],
          f=fx(1, "Ensemble", 25, 45, 40, 30), g=fx(2, "Ensemble Hall", 80, 15, 40, 35)),
    combi("Kalimba Cloud", "Layer", [t("Kalimba"), t("Space Bells", level=55, transpose=12)],
          f=fx(1, "Ping-Pong Delay", 45, 45, 50, 30), g=fx(2, "Hall", 65, 12, 40, 30)),
    combi("Octave Strings", "Layer", [t("String Section"), t("String Section", transpose=12, level=60)],
          f=fx(1, "Concert Hall", 65, 12, 40, 28), g=NO_FX2),
    combi("Piano Octaves", "Layer", [t("Grand Piano"), t("Grand Piano", transpose=12, level=55)],
          f=fx(1, "Large Room", 40, 8, 40, 18), g=NO_FX2),
    combi("Detuned Leads", "Layer", [t("Saw Lead", pan=-25), t("Square Lead", level=75, pan=25)],
          f=fx(1, "Stereo Delay", 45, 35, 50, 22), g=NO_FX2),
    combi("Choir & Organ", "Layer", [t("Soft Organ"), t("Choir Aahs", level=70)],
          f=fx(1, "Stereo Chorus", 20, 30, 40, 22), g=fx(2, "Concert Hall", 65, 12, 40, 28)),
    combi("Nylon & Flute", "Layer", [t("Nylon Guitar"), t("Breathy Flute", level=55, transpose=12)],
          f=fx(1, "Hall", 50, 10, 40, 22), g=NO_FX2),
    # splits
    combi("Bass | Piano", "Split", [t("Finger Bass", hikey=54), t("Grand Piano", lokey=55)],
          f=fx(1, "Large Room", 35, 8, 40, 15), g=NO_FX2),
    combi("Slap | Brass", "Split", [t("Slap Bass", hikey=54), t("Brass Stabs", lokey=55)],
          f=fx(1, "Room", 35, 5, 40, 18), g=NO_FX2),
    combi("Fretless | Pad", "Split", [t("Fretless Chorus", hikey=54), t("Warm Pad", lokey=55)],
          f=fx(1, "Ensemble", 25, 45, 40, 30), g=fx(2, "Hall", 60, 10, 50, 25)),
    combi("Organ Bass | Organ", "Split", [t("Organ Bass", hikey=52), t("Perc Organ", lokey=53)],
          f=fx(1, "Rotary Speaker", 0, 40, 50, 60), g=fx(2, "Room", 30, 5, 40, 15)),
    combi("Pluck Bass | Lead", "Split", [t("Pluck Bass", hikey=59), t("Saw Lead", lokey=60)],
          f=fx(1, "Stereo Delay", 45, 30, 50, 18), g=NO_FX2),
    combi("Strings | Flute", "Split", [t("String Section", hikey=66), t("Flute", lokey=67)],
          f=fx(1, "Concert Hall", 65, 12, 40, 28), g=NO_FX2),
    combi("Choir | Bells", "Split", [t("Choir Aahs", hikey=71), t("Glass Bells", lokey=72)],
          f=fx(1, "Concert Hall", 70, 12, 40, 30), g=NO_FX2),
    combi("Acoustic Kit | Fretless", "Split", [t("Acoustic Kit", hikey=59), t("Fretless", lokey=60, transpose=-24)],
          f=fx(1, "Room", 30, 5, 40, 12), g=NO_FX2),
    combi("Gated Kit | Synth Bass", "Split", [t("Gated Kit", hikey=59), t("Resonant Bass", lokey=60, transpose=-24)],
          f=fx(1, "Gated Reverb", 40, 5, 40, 25), g=NO_FX2),
    combi("Bass | Choir & Pad", "Split", [t("Sub Bass", hikey=54), t("Choir Oo", lokey=55),
                                          t("Hollow Pad", lokey=55, level=60)],
          f=fx(1, "Ensemble", 20, 40, 40, 30), g=fx(2, "Hall", 65, 12, 50, 28)),
    combi("Three Zones", "Split", [t("Finger Bass", hikey=47), t("E.Piano", lokey=48, hikey=71),
                                   t("Flute", lokey=72)],
          f=fx(1, "Stereo Chorus", 25, 30, 40, 20), g=fx(2, "Hall", 50, 10, 40, 20)),
    # velocity switches and crossfades
    combi("Soft Pad / Brass", "Velocity", [t("Hollow Pad", hivel=95), t("Brass Section", lovel=96)],
          f=fx(1, "Hall", 55, 10, 50, 25), g=NO_FX2),
    combi("Piano / Bright", "Velocity", [t("Dark Ballad Piano", hivel=100), t("Bright Piano", lovel=101)],
          f=fx(1, "Large Room", 40, 8, 40, 18), g=NO_FX2),
    combi("Pizz / Strings", "Velocity", [t("Pizzicato", lovel=90), t("Slow Strings", hivel=89)],
          f=fx(1, "Concert Hall", 60, 10, 40, 25), g=NO_FX2),
    combi("Voice / Choir", "Velocity", [t("Choir Oo", hivel=90), t("Choir Aahs", lovel=91)],
          f=fx(1, "Concert Hall", 70, 12, 40, 30), g=NO_FX2),
    combi("Mallet / Hit", "Velocity", [t("Wood Mallet", hivel=110), t("Orchestra Hit", lovel=111)],
          f=fx(1, "Hall", 50, 10, 40, 22), g=NO_FX2),
    combi("Clean / Drive Organ", "Velocity", [t("Jazz Drawbars", hivel=100), t("Drive Organ", lovel=101)],
          f=fx(1, "Room", 30, 5, 40, 15), g=NO_FX2),
    # ensembles and textures
    combi("Orchestra", "Ensemble", [t("String Section"), t("Brass Section", level=60),
                                    t("Flute", level=55, transpose=12), t("Tubular Bells", level=40)],
          f=fx(1, "Concert Hall", 70, 15, 40, 32), g=NO_FX2),
    combi("Pop Band", "Ensemble", [t("Finger Bass", hikey=47), t("Grand Piano", lokey=48),
                                   t("String Section", lokey=48, level=50)],
          f=fx(1, "Large Room", 40, 8, 40, 18), g=fx(2, "Hall", 50, 10, 40, 15)),
    combi("House Stack", "Ensemble", [t("House Piano"), t("Perc Organ", level=55), t("Choir Aahs", level=45)],
          f=fx(1, "Room", 30, 5, 40, 15), g=fx(2, "Hall", 45, 10, 40, 18)),
    combi("Dream Layers", "Ensemble", [t("Glass Pad"), t("Kalimba", level=55, transpose=12),
                                       t("Breath Pad", level=50)],
          f=fx(1, "Ensemble", 25, 45, 40, 30), g=fx(2, "Ensemble Hall", 85, 15, 40, 38)),
    combi("Space Station", "Ensemble", [t("Wind Texture"), t("Random Bleeps", level=40), t("Sweep Pad", level=55)],
          f=fx(1, "Delay-Hall", 55, 50, 85, 40), g=NO_FX2),
    combi("World Strings", "Ensemble", [t("Sitar Drone"), t("Nylon Guitar", level=60), t("Pan Flute", level=45)],
          f=fx(1, "Hall", 55, 10, 40, 25), g=NO_FX2),
    combi("Touch Ensemble", "Ensemble", [t("Pressure Pad"), t("Touch Lead", lokey=72)],
          f=fx(1, "Stereo Delay", 45, 30, 50, 18), g=fx(2, "Hall", 60, 10, 50, 25)),
    combi("Bass & Kit Groove", "Ensemble", [t("Synth Kit", hikey=59), t("Velocity Bass", lokey=60, transpose=-24),
                                           t("Pluck Saw", lokey=72, level=60)],
          f=fx(1, "Room", 30, 5, 40, 12), g=NO_FX2),
]


def slug(name):
    return "".join(c if c.isalnum() else "_" for c in name).strip("_").lower()

# 1.3: combinations of the programs with hard sync, the shaper, the vintage
# converter, grains, unison and the sequence's clocks.
COMBIS += [
    combi("Frozen Grand", "Layer", [t("Grand Piano"), t("Piano Freeze", level=60)],
          f=fx(1, "Stereo Chorus", 20, 25, 40, 15), g=fx(2, "Concert Hall", 75, 12, 40, 30)),
    combi("Grain Cathedral", "Layer", [t("Grain Choir", pan=-25), t("Vowel Pad", level=70, pan=25),
                                       t("Triplet Bells", transpose=12, level=45)],
          f=fx(1, "Ensemble", 20, 40, 40, 25), g=fx(2, "Concert Hall", 80, 15, 40, 38)),
    combi("Super Stack", "Layer", [t("Super Saw"), t("Hard Sync Lead", transpose=12, level=55),
                                   t("Sub Bass", hikey=59, transpose=-12, level=80)],
          f=fx(1, "Stereo Chorus", 20, 30, 40, 18), g=fx(2, "Hall", 55, 8, 40, 22)),
    combi("Dust & Drift", "Split", [t("Dusty Bass", hikey=54), t("Analog Drift", lokey=55)],
          f=fx(1, "Stereo Delay", 40, 35, 40, 15), g=fx(2, "Room", 30, 5, 40, 15)),
    combi("Lo-Fi Chapel", "Layer", [t("Lo-Fi Choir"), t("Overdrive Organ", level=55, transpose=-12)],
          f=fx(1, "Rotary Speaker", 0, 40, 50, 35), g=fx(2, "Hall", 65, 10, 40, 30)),
    combi("Clockwork", "Layer", [t("Bar Lock Pulse", pan=-30), t("Accent Pulse", transpose=12, level=70, pan=30),
                                 t("Twin Wobble", level=60)],
          f=fx(1, "Ping-Pong Delay", 50, 45, 60, 22), g=fx(2, "Hall", 50, 8, 40, 20)),
    combi("Pulse | Scanner", "Split", [t("Loop Pulse", hikey=59), t("Hit Scanner", lokey=60)],
          f=fx(1, "Stereo Delay", 45, 40, 40, 20), g=fx(2, "Hall", 50, 8, 40, 18)),
    combi("Comb Vowels", "Velocity", [t("Vowel Pad", level=85), t("Comb Pluck", lovel=85, level=90)],
          f=fx(1, "Stereo Chorus", 25, 35, 40, 22), g=fx(2, "Hall", 60, 10, 40, 28)),
    combi("8-Bit Arcade", "Split", [t("Sync Bass", hikey=47), t("8-Bit Lead", lokey=48),
                                    t("Octave Steps", lokey=48, level=45, transpose=12)],
          f=fx(1, "Stereo Delay", 40, 35, 40, 18), g=NO_FX2),
    combi("Wheel Organ & Cycle", "Layer", [t("Wheel Rotor"), t("Fifth Cycle", level=55)],
          f=fx(1, "Rotary Speaker", 0, 40, 50, 65), g=fx(2, "Hall", 55, 10, 50, 22)),
]


def main(out):
    out = pathlib.Path(out)
    out.mkdir(parents=True, exist_ok=True)
    for old in out.glob("*.json"):
        old.unlink()
    names = [p["name"] for p in PROGRAMS]
    assert len(set(names)) == len(names), "duplicate program names"
    for c in COMBIS:
        for tim in c["timbres"]:
            assert tim["program"] in names, f"{c['name']}: unknown program {tim['program']}"
    for i, p in enumerate(PROGRAMS):
        (out / f"p{i:03d}_{slug(p['name'])}.json").write_text(json.dumps(p, indent=1, sort_keys=True) + "\n")
    for i, c in enumerate(COMBIS):
        (out / f"c{i:03d}_{slug(c['name'])}.json").write_text(json.dumps(c, indent=1, sort_keys=True) + "\n")
    print(f"{len(PROGRAMS)} programs, {len(COMBIS)} combinations -> {out}")


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "assets/presets")
