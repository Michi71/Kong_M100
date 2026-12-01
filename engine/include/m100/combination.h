// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// A combination: up to eight timbres, each a complete program with its own
// key range, velocity range, transpose, level and pan, layered or split
// across the keyboard. The combination has its own effects; the effects of
// the timbres' programs are not used.
#pragma once

#include <array>

#include "m100/program.h"

namespace m100 {

struct Timbre {
    bool on = false;
    Program program;
    int loKey = 0, hiKey = 127;
    int loVel = 1, hiVel = 127;
    int transpose = 0;  // -24..24 semitones
    int level = 99;     // 0..99
    int pan = 0;        // -50..50, added to the multisound's pan

    bool plays(int key, int vel) const { return on && key >= loKey && key <= hiKey && vel >= loVel && vel <= hiVel; }
};

struct Combination {
    static constexpr int kTimbres = 8;
    std::array<Timbre, kTimbres> timbres;
    fx::Settings fx;

    // A program on its own: one timbre over the whole keyboard, its effects.
    static Combination single(const Program& p) {
        Combination c;
        c.timbres[0].on = true;
        c.timbres[0].program = p;
        c.fx = p.fx;
        return c;
    }
};

}  // namespace m100
