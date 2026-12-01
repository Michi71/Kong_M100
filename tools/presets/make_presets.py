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


def slug(name):
    return "".join(c if c.isalnum() else "_" for c in name).strip("_").lower()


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
