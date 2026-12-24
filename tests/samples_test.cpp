// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// M4: the embedded sampled multisounds load and play over their key range.
#include <catch2/catch_test_macros.hpp>

#include <cmath>

#include <m100/engine.h>

#include "FactorySamples.h"
#include "test_signals.h"

using namespace testsig;

TEST_CASE("every factory multisound loads and sounds", "[samples]") {
    const auto& names = m100plug::factorySampleNames();
    const auto& lib = m100plug::factorySamples();
    REQUIRE(names.size() == 20);
    REQUIRE(lib.size() == names.size());
    for (std::size_t i = 0; i < lib.size(); ++i) {
        INFO(names[i]);
        REQUIRE(lib[i] != nullptr);
        CHECK(lib[i]->name == names[i]);
        CHECK(!lib[i]->zones.empty());
        int lo = 127, hi = 0;
        for (const auto& z : lib[i]->zones) { lo = std::min(lo, z.loKey); hi = std::max(hi, z.hiKey); }
        for (int key : {lo, (lo + hi) / 2, hi}) {
            INFO(key);
            m100::Engine e;
            e.prepare(48000.0, 256);
            e.setInstrument(lib[i]);
            e.noteOn(key, 100);
            const auto out = render(e, 4800);
            CHECK(rms(out) > 1e-4);
            float peak = 0;
            for (float v : out) peak = std::max(peak, std::fabs(v));
            CHECK(peak < 1.0f);
        }
    }
}

// The factory samples are mono: a melodic multisound with a pan of its own
// is one side of a stereo pair that the exporter failed to centre (#33).
TEST_CASE("factory multisounds sit in the centre", "[samples]") {
    const auto& names = m100plug::factorySampleNames();
    const auto& lib = m100plug::factorySamples();
    REQUIRE(lib.size() == names.size());
    for (std::size_t i = 0; i < lib.size(); ++i) {
        INFO(names[i]);
        REQUIRE(lib[i] != nullptr);
        bool drums = true;  // a kit has one key per zone and may place its drums
        for (const auto& z : lib[i]->zones) drums = drums && z.loKey == z.hiKey;
        if (drums) continue;
        for (const auto& z : lib[i]->zones) {
            INFO("key " << z.loKey);
            CHECK(z.pan == 0.0f);
        }
    }
}
