// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// X-Mod: OSC 2 modulates OSC 1 inside one voice (ring, phase modulation),
// and the modulation destinations that came with it.
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>

#include <m100/engine.h>
#include <m100/waves.h>

#include "test_signals.h"

using namespace testsig;

namespace {
constexpr double kRate = 48000.0;
constexpr double kC4 = 261.6255653;

double db(double x) { return 20.0 * std::log10(std::max(x, 1e-12)); }
double hz(double note) { return 440.0 * std::pow(2.0, (note - 69.0) / 12.0); }

// A library of one clean looped sine with root key 60.
m100::Engine sines(const m100::Program& p) {
    m100::SampleData s;
    s.rate = kRate;
    const int n = static_cast<int>(kRate / kC4 * 400 + 0.5);
    s.data = sine(kC4, kRate, n);
    s.loopStart = 0;
    s.loopEnd = n;
    m100::Engine e;
    e.prepare(kRate, 256);
    e.setLibrary({single(std::move(s))});
    e.setProgram(p);
    return e;
}

m100::Program xmod(m100::XmodMode mode, int depth, int interval = 0) {
    m100::Program p;
    p.mode = m100::OscMode::Double;
    p.xmodMode = mode;
    p.xmodDepth = depth;
    p.osc2Interval = interval;
    return p;
}

std::vector<float> body(m100::Engine& e, int note = 69, int frames = 28800) {
    e.noteOn(note, 127);
    const auto out = render(e, frames);
    return {out.begin() + 4800, out.end()};
}

float peak(const std::vector<float>& x) {
    float p = 0;
    for (float v : x) p = std::max(p, std::fabs(v));
    return p;
}

bool finite(const std::vector<float>& x) {
    return std::all_of(x.begin(), x.end(), [](float v) { return std::isfinite(v); });
}

// The strongest folded partial of a harmonic sound on f (multiples of f
// beyond the Nyquist frequency land between the harmonics), in dB below the
// strongest harmonic.
double aliasDb(const std::vector<float>& x, double f) {
    double harm = 0, alias = 0;
    for (int k = 1; k * f < 3 * kRate; ++k) {
        double fr = std::fmod(k * f, kRate);
        const bool folded = k * f > kRate / 2;
        if (fr > kRate / 2) fr = kRate - fr;
        if (!folded) { harm = std::max(harm, toneLevel(x, fr, kRate)); continue; }
        const double nearest = std::round(fr / f) * f;
        if (std::fabs(fr - nearest) < 60 || fr < 60) continue;  // hidden under a harmonic
        alias = std::max(alias, toneLevel(x, fr, kRate));
    }
    return db(alias) - db(harm);
}
}  // namespace

TEST_CASE("ring: two sines give the sum and the difference, not the carrier", "[xmod]") {
    auto e = sines(xmod(m100::XmodMode::Ring, 99, 7));
    const auto x = body(e);
    const double fc = hz(69), fm = hz(76);
    const double carrier = toneLevel(x, fc, kRate);
    CHECK(db(toneLevel(x, fm - fc, kRate)) > db(carrier) + 40);
    CHECK(db(toneLevel(x, fm + fc, kRate)) > db(carrier) + 40);
    CHECK(db(toneLevel(x, fm - fc, kRate)) > -30);
    CHECK(peak(x) < 1.0f);
}

TEST_CASE("X-Mod at depth 0 is OSC 1 alone", "[xmod]") {
    m100::Program single;
    auto ref = sines(single);
    const auto want = body(ref);
    for (auto mode : {m100::XmodMode::Ring, m100::XmodMode::PM}) {
        auto e = sines(xmod(mode, 0, 7));
        const auto got = body(e);
        REQUIRE(got.size() == want.size());
        float diff = 0;
        for (std::size_t i = 0; i < got.size(); ++i) diff = std::max(diff, std::fabs(got[i] - want[i]));
        CHECK(diff < 1e-5f);
    }
}

TEST_CASE("an X-Mod note takes one voice, a Mix note two", "[xmod]") {
    auto mix = sines(xmod(m100::XmodMode::Mix, 0));
    mix.noteOn(60, 100);
    CHECK(mix.activeVoices() == 2);
    for (auto mode : {m100::XmodMode::Ring, m100::XmodMode::PM}) {
        auto e = sines(xmod(mode, 50));
        e.noteOn(60, 100);
        CHECK(e.activeVoices() == 1);
        CHECK(e.voice(0).xmod() == mode);
    }
}

TEST_CASE("X-Mod without a sample for OSC 2 plays OSC 1 unmodulated", "[xmod]") {
    auto p = xmod(m100::XmodMode::PM, 99);
    p.osc2.multisound = 5;  // not in the library
    auto e = sines(p);
    const auto x = body(e);
    CHECK(e.voice(0).xmod() == m100::XmodMode::Mix);
    CHECK(db(toneLevel(x, hz(69), kRate)) > -20);
}

TEST_CASE("PM: the spectrum widens with the depth", "[xmod]") {
    int last = 0;
    for (int depth : {0, 30, 60, 99}) {
        INFO(depth);
        auto e = sines(xmod(m100::XmodMode::PM, depth));
        const auto x = body(e);
        int partials = 0;
        for (int k = 1; k <= 30; ++k) partials += db(toneLevel(x, k * hz(69), kRate)) > -50 ? 1 : 0;
        CHECK(partials > last);
        CHECK(peak(x) < 1.0f);
        last = partials;
    }
    CHECK(last >= 8);
}

TEST_CASE("PM keeps the band limit: high notes get less index", "[xmod]") {
    for (int note : {60, 84, 96, 103, 108, 115}) {
        for (int depth : {40, 70, 99}) {
            INFO(note << " depth " << depth);
            auto e = sines(xmod(m100::XmodMode::PM, depth));
            const auto x = body(e, note);
            CHECK(aliasDb(x, hz(note)) < -50);
        }
    }
}

TEST_CASE("ring keeps the band limit at high notes", "[xmod]") {
    for (int note : {84, 96, 103, 108}) {
        INFO(note);
        auto e = sines(xmod(m100::XmodMode::Ring, 99, 12));
        const auto x = body(e, note);
        // carrier f, modulator 2f: everything lies on multiples of f
        CHECK(aliasDb(x, hz(note)) < -60);
    }
}

TEST_CASE("X-Mod stays finite and bounded on every built-in wave", "[xmod]") {
    const int waves = static_cast<int>(m100::waves::builtInNames().size());
    for (auto mode : {m100::XmodMode::Ring, m100::XmodMode::PM}) {
        for (int w = 0; w < waves; ++w) {
            auto p = xmod(mode, 99, 12);
            p.osc1.multisound = w;
            p.osc2.multisound = (w * 7 + waves - 1) % waves;  // the kit too, as carrier and as modulator
            p.osc2.octave = 1;
            p.mod.slot[0] = {m100::ModSource::Velocity, m100::ModDest::Osc2Level, 99};
            for (int note : {24, 60, 108, 127}) {
                INFO(w << " note " << note);
                m100::Engine e;
                e.prepare(kRate, 256);
                e.setLibrary(m100::waves::builtIns());
                e.setProgram(p);
                e.pitchBend(12.0);
                e.noteOn(note, 127);
                const auto x = render(e, 9600);
                CHECK(finite(x));
                CHECK(peak(x) < 4.0f);
            }
        }
    }
}

TEST_CASE("OSC 2 delay: the modulation sets in later", "[xmod]") {
    auto p = xmod(m100::XmodMode::Ring, 99, 7);
    p.osc2Delay = 50;
    const int delay = static_cast<int>(m100::curves::egSeconds(p.osc2Delay) * kRate);
    REQUIRE(delay > 2000);
    auto e = sines(p);
    e.noteOn(69, 127);
    const auto x = render(e, delay + 9600);
    // full ring depth: only the product sounds, so nothing before OSC 2
    CHECK(rms({x.begin(), x.begin() + delay - 64}) < 1e-4);
    CHECK(rms({x.begin() + delay + 2400, x.end()}) > 0.01);
}

TEST_CASE("destination X-Mod Depth: the mod wheel opens the ring", "[xmod]") {
    auto p = xmod(m100::XmodMode::Ring, 0, 7);
    p.modWheelPitch = 0;
    p.mod.slot[0] = {m100::ModSource::ModWheel, m100::ModDest::XmodDepth, 99};
    const double side = hz(76) - hz(69);
    auto closed = sines(p);
    const auto a = body(closed);
    auto open = sines(p);
    open.modWheel(1.0);
    const auto b = body(open);
    CHECK(db(toneLevel(a, side, kRate)) < -70);
    CHECK(db(toneLevel(b, side, kRate)) > -30);
    CHECK(db(toneLevel(b, hz(69), kRate)) < db(toneLevel(a, hz(69), kRate)) - 40);
}

TEST_CASE("destination OSC 2 Level: only OSC 2 in Mix, the modulator with X-Mod", "[xmod]") {
    auto mix = xmod(m100::XmodMode::Mix, 0, 12);
    auto ref = sines(mix);
    const auto a = body(ref);
    mix.mod.slot[0] = {m100::ModSource::Velocity, m100::ModDest::Osc2Level, -99};
    auto low = sines(mix);
    const auto b = body(low);
    CHECK(std::fabs(db(toneLevel(b, hz(69), kRate)) - db(toneLevel(a, hz(69), kRate))) < 0.2);
    CHECK(db(toneLevel(b, hz(81), kRate)) < db(toneLevel(a, hz(81), kRate)) - 20);

    auto pm = xmod(m100::XmodMode::PM, 60);
    auto pmRef = sines(pm);
    const auto c = body(pmRef);
    pm.mod.slot[0] = {m100::ModSource::Velocity, m100::ModDest::Osc2Level, -99};
    auto pmLow = sines(pm);
    const auto d = body(pmLow);
    CHECK(db(toneLevel(d, 2 * hz(69), kRate)) < db(toneLevel(c, 2 * hz(69), kRate)) - 15);
}
