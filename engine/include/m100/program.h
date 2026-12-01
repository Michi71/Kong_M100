// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// A single program: one oscillator over the loaded multisound, pitch EG,
// VDF with its EG, VDA with its EG, one MG. Values use the 0..99 / -99..99
// ranges of the panel; curves.h turns them into physical units.
#pragma once

#include "m100/eg.h"
#include "m100/filter.h"
#include "m100/mg.h"

namespace m100 {

struct Program {
    // Oscillator
    int octave = 0;           // -1 (16'), 0 (8'), +1 (4')
    int tuneCents = 0;        // -50..50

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
};

}  // namespace m100
