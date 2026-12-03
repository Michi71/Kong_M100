// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// A program: one or two oscillators (Single / Double) or a drum kit (Drum),
// each oscillator reading a multisound from the engine's library, then the
// shared pitch EG, VDF with its EG, VDA with its EG and one MG.
//
// In Double mode both oscillators run through the same EGs, filter and MG
// settings (each voice has its own instance of them); OSC 2 adds an
// interval, a detune and a start delay, and each oscillator has a level. Values use the 0..99 / -99..99
// ranges of the panel; curves.h turns them into physical units.
#pragma once

#include <cstdint>

#include "m100/eg.h"
#include "m100/filter.h"
#include "m100/fx/effects.h"
#include "m100/mg.h"
#include "m100/modmatrix.h"

#include <array>

namespace m100 {

enum class OscMode : std::uint8_t { Single, Double, Drum };

// How the two oscillators of a Double program meet. Mix: side by side, each
// with its own filter and amplifier. Ring and PM: OSC 2 modulates OSC 1
// inside one voice (amplitude or read phase) and is not heard itself.
// Sync: OSC 2 only sets the period; OSC 1 starts over with each of its
// cycles, and the depth raises OSC 1's pitch (up to three octaves).
enum class XmodMode : std::uint8_t { Mix, Ring, PM, Sync };

// Wave sequence: OSC 1 steps through up to eight multisounds, fading from
// one into the next. A step lasts `duration` (free: the seqSeconds curve;
// tempo: so many sixteenth notes) and the fade into the next step takes the
// last `xfade` / 99 of it.
enum class SeqMode : std::uint8_t { Forward, PingPong, Once };

struct WaveSeqStep {
    int multisound = 0;  // index into the engine's library
    int duration = 50;   // 0..99
    int xfade = 30;      // 0..99
    int transpose = 0;   // -24..24 semitones against the note
    int level = 99;      // 0..99
};

struct WaveSeq {
    static constexpr int kSteps = 8;
    bool on = false;
    int steps = 4;  // 1..8
    SeqMode mode = SeqMode::Forward;
    bool sync = false;  // step times in sixteenth notes of the host tempo
    bool triplet = false;  // with sync: in triplet sixteenths (a sixth of a beat)
    bool lock = false;     // with sync, Forward: a note joins where the song is
    std::array<WaveSeqStep, kSteps> step{};
};

// OSC 2's own filter and amplifier envelope (Double, Mix). Off: OSC 2 shares
// OSC 1's. Keyboard tracking, velocity and the level stay common.
struct Osc2Tone {
    bool own = false;
    FilterMode filterMode = FilterMode::Classic;
    int cutoff = 99;
    int resonance = 0;
    int filterEgIntensity = 0;
    EgParams filterEg{0, 0, 99, 0, 99, 0, 99, 10, 0};
    EgParams ampEg{0, 0, 99, 0, 99, 0, 99, 20, 0};
};

// The "vintage" converter of a voice, in front of the filter: fewer bits, a
// lower sample rate (sample and hold) and converter noise. All 0: off.
struct Vintage {
    int bits = 0;   // 0: off, else 4..16
    int rate = 0;   // 0: off, 1..99 (curves::vintageHz)
    int noise = 0;  // 0..99
};

// Granular playback of OSC 1: two overlapping grains read the multisound at
// `position`, at the note's pitch. Not with a wave sequence, X-Mod or drums.
struct Grain {
    bool on = false;
    int position = 0;  // 0..99 through the sample (destination Grain Pos)
    int size = 50;     // 0..99 (curves::grainSeconds)
    int spray = 10;    // 0..99: random scatter around the position
};

// The shaper of a voice, in front of its filter (m100/shaper.h). All 0: off.
struct ShaperParams {
    int drive = 0;     // 0..99: saturation
    int comb = 0;      // -99..99: feedback of a comb tuned to the note
    int combTune = 0;  // -24..24 semitones against the note
    int formant = 0;   // 0..99: how much of the vowel filter
    int vowel = 0;     // 0..99: A E I O U
};

struct Osc {
    int multisound = 0;  // index into the engine's library
    int octave = 0;      // -1 (16'), 0 (8'), +1 (4')
    int level = 99;      // 0..99
};

struct Program {
    OscMode mode = OscMode::Single;
    Osc osc1;
    Osc osc2;
    Osc2Tone osc2Tone;
    Vintage vintage;
    ShaperParams shaper;
    Grain grain;
    MgParams mg2{MgWave::Triangle, 40, 0};  // a source of the matrix only
    int drift = 0;          // 0..99: slow random pitch wander, up to +-20 cents
    int unison = 1;         // 1..4 voices per oscillator and key
    int unisonDetune = 20;  // 0..99: the outer voices up to +-25 cents
    int unisonSpread = 50;  // 0..99: the voices across the stereo field
    int tuneCents = 0;        // -50..50, both oscillators
    int osc2Interval = 0;     // -12..12 semitones
    int osc2Detune = 0;       // -50..50 cents
    int osc2Delay = 0;        // 0..99 (EG time curve): OSC 2 starts later
    XmodMode xmodMode = XmodMode::Mix;
    int xmodDepth = 0;        // 0..99: ring dry..product, PM phase swing
    WaveSeq seq;              // replaces the multisound of OSC 1 when on

    // Pitch EG: intensity -99..99 (99 = one octave at a full EG level)
    EgParams pitchEg{0, 0, 0, 0, 0, 0, 0, 0, 0};
    int pitchEgIntensity = 0;

    // VDF
    FilterMode filterMode = FilterMode::Classic;
    int cutoff = 99;          // 0..99
    int resonance = 0;        // 0..99, ignored in Classic
    int filterKbdTrack = 0;   // -99..99 (99 = cutoff follows the key 1:1)
    int filterEgIntensity = 0;   // -99..99 (99 = eight octaves)
    int filterVelocity = 0;      // -99..99 (99 = four octaves between soft and hard)
    EgParams filterEg{0, 0, 99, 0, 99, 0, 99, 10, 0};

    // VDA
    int level = 99;               // 0..99
    int ampVelocity = 60;         // 0..99
    int ampKbdTrack = 0;          // -99..99 (99 = +6 dB per octave above C4)
    EgParams ampEg{0, 0, 99, 0, 99, 0, 99, 20, 0};

    // MG
    MgParams mg;
    int mgPitch = 0;      // 0..99 (99 = one octave)
    int mgFilter = 0;     // 0..99 (99 = four octaves)
    int modWheelPitch = 30;  // 0..99: how far the mod wheel adds MG to pitch

    // Modulation matrix (all slots empty by default)
    ModMatrix mod;

    // Effects (both processors off by default)
    fx::Settings fx;
};

}  // namespace m100
