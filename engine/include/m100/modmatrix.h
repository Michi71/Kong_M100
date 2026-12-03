// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// The modulation matrix of a program: eight slots, each a source, a
// destination and an amount (-99..99, the same x|x| feel as the other
// intensities). Sources are per voice (EGs, MG, velocity, key, the note's
// MPE pressure and slide, a random value fixed at note-on) or shared (mod
// wheel, aftertouch). Full scale at amount 99:
//   Pitch +-12 semitones, Cutoff +-4 octaves, Resonance +-99 (panel units),
//   Level +-24 dB, Pan full left/right, MG Rate x/÷ 8, X-Mod Depth the
//   whole range, OSC 2 Level +-24 dB (the modulator's level with X-Mod),
//   Seq Rate x/÷ 8, Grain Pos the whole sample, Drive and Vowel the whole
//   range, FX balance and FX parameter A the whole range (A not on early
//   reflections, drive and EQ types, where it would step audibly).
#pragma once

#include <array>
#include <cstdint>

namespace m100 {

enum class ModSource : std::uint8_t {
    None, PitchEg, FilterEg, AmpEg, Mg, Velocity, Key, ModWheel, Aftertouch, Pressure, Slide, Random, Mg2
};
// new destinations go at the end: presets store the index
enum class ModDest : std::uint8_t { None, Pitch, Cutoff, Resonance, Level, Pan, MgRate, XmodDepth, Osc2Level, SeqRate, GrainPos,
    Drive, Vowel, Fx1Balance, Fx2Balance, Fx1A, Fx2A
};
// The effects are shared by all voices: their destinations take the mod wheel
// and aftertouch only.
inline constexpr bool isFxDest(ModDest d) { return d >= ModDest::Fx1Balance; }

inline constexpr int kModSources = 13;
inline constexpr int kModDests = 17;

struct ModSlot {
    ModSource source = ModSource::None;
    ModDest dest = ModDest::None;
    int amount = 0;  // -99..99
};

struct ModMatrix {
    static constexpr int kSlots = 8;
    std::array<ModSlot, kSlots> slot{};
};

}  // namespace m100
