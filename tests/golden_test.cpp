// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// A checksum over the engine's output for a spread of programs. Hidden
// ([.golden]): float results differ between compilers, so the number is not
// asserted. Run it before and after a refactoring of the voice and compare:
//   Tests "[.golden]"
#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <cstring>
#include <iostream>

#include <m100/engine.h>
#include <m100/waves.h>

#include "test_signals.h"

namespace {
std::uint64_t fnv(std::uint64_t h, const std::vector<float>& x) {
    for (float f : x) {
        std::uint32_t u;
        std::memcpy(&u, &f, sizeof u);
        for (int k = 0; k < 4; ++k) {
            h ^= (u >> (8 * k)) & 0xffu;
            h *= 1099511628211ull;
        }
    }
    return h;
}
}  // namespace

TEST_CASE("golden checksum of the engine output", "[.golden]") {
    const int waves = static_cast<int>(m100::waves::builtInNames().size());
    std::uint64_t h = 1469598103934665603ull;
    for (int w = 0; w < waves; ++w) {
        for (int variant = 0; variant < 4; ++variant) {
            m100::Program p;
            p.osc1.multisound = w;
            if (variant >= 1) {
                p.mode = m100::OscMode::Double;
                p.osc2.multisound = (w + 3) % waves;
                p.osc2Detune = 9;
                p.osc2Interval = variant == 3 ? 7 : 0;
                p.osc2Delay = variant == 2 ? 20 : 0;
            }
            if (variant >= 2) {
                p.filterMode = variant == 2 ? m100::FilterMode::LP24 : m100::FilterMode::BP;
                p.cutoff = 55;
                p.resonance = 60;
                p.filterEgIntensity = 40;
                p.filterEg = {0, 30, 99, 40, 20, 40, 30, 30, 0};
                p.pitchEgIntensity = 30;
                p.pitchEg = {50, 20, 0, 0, 0, 0, 0, 20, -30};
                p.mg.frequency = 70;
                p.mgPitch = 40;
                p.mgFilter = 30;
                p.mod.slot[0] = {m100::ModSource::Mg, m100::ModDest::Pan, 80};
                p.mod.slot[1] = {m100::ModSource::Velocity, m100::ModDest::Level, -40};
                p.mod.slot[2] = {m100::ModSource::Random, m100::ModDest::Pitch, 20};
            }
            m100::Engine e;
            e.prepare(48000.0, 256);
            e.setLibrary(m100::waves::builtIns());
            e.setProgram(p);
            for (int note : {28, 60, 67, 101}) e.noteOn(note, 40 + note / 2);
            h = fnv(h, testsig::render(e, 6000));
            e.noteOff(60);
            e.noteOff(101);
            e.noteOn(110, 127);
            h = fnv(h, testsig::render(e, 6000));
        }
    }
    std::cout << "golden " << std::hex << h << std::dec << "\n";
    SUCCEED();
}
