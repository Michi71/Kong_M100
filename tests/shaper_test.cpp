// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// The shaper of a voice, in front of its filter: drive, a comb tuned to the
// note, a formant filter.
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

// The built-in waves, with OSC 1 on the one called `wave`.
m100::Engine waves(m100::Program p, const std::string& wave) {
    const auto names = m100::waves::builtInNames();
    const auto it = std::find(names.begin(), names.end(), wave);
    REQUIRE(it != names.end());
    p.osc1.multisound = static_cast<int>(it - names.begin());
    m100::Engine e;
    e.prepare(kRate, 256);
    e.setLibrary(m100::waves::builtIns());
    e.setProgram(p);
    return e;
}

std::vector<float> body(m100::Engine& e, int note = 60, int frames = 28800) {
    e.noteOn(note, 127);
    const auto out = render(e, frames);
    return {out.begin() + 4800, out.end()};
}

float peak(const std::vector<float>& x) {
    float p = 0;
    for (float v : x) p = std::max(p, std::fabs(v));
    return p;
}
}  // namespace

TEST_CASE("drive adds odd harmonics and keeps the level in bounds", "[shaper]") {
    double last = -200;
    // (a square wave's third harmonic is at -9.5 dB: the curve ends there)
    for (int drive : {0, 15, 30, 60}) {
        INFO(drive);
        m100::Program p;
        p.shaper.drive = drive;
        auto e = sines(p);
        const auto x = body(e);
        const double third = db(toneLevel(x, 3 * kC4, kRate)) - db(toneLevel(x, kC4, kRate));
        if (drive == 0) CHECK(third < -80);
        else CHECK(third > last + 1);
        last = third;
        // a symmetric curve: no even harmonics
        CHECK(db(toneLevel(x, 2 * kC4, kRate)) - db(toneLevel(x, kC4, kRate)) < -60);
        CHECK(peak(x) < 1.0f);
        CHECK(toneLevel(x, kC4, kRate) > 0.2);
    }
    CHECK(last > -20);
}

TEST_CASE("comb: positive feedback raises the note, negative puts a notch on it", "[shaper]") {
    auto level = [](int comb, int tune) {
        m100::Program p;
        p.shaper.comb = comb;
        p.shaper.combTune = tune;
        auto e = sines(p);
        return db(toneLevel(body(e), kC4, kRate));
    };
    const double plain = level(0, 0);
    CHECK(level(80, 0) > plain + 6);
    CHECK(level(-80, 0) < plain - 6);
    // tuned an octave up, the delay is half a period: the note sits on a tooth
    CHECK(level(-80, 12) > plain + 3);
}

TEST_CASE("comb follows the pitch bend", "[shaper]") {
    m100::Program p;
    p.shaper.comb = -85;
    auto e = sines(p);
    e.pitchBend(2.0);
    const auto x = body(e);
    m100::Program q;
    auto f = sines(q);
    f.pitchBend(2.0);
    const auto y = body(f);
    CHECK(db(toneLevel(x, hz(62), kRate)) < db(toneLevel(y, hz(62), kRate)) - 6);  // still on the notch
}

TEST_CASE("formant: the vowel moves the strong partials", "[shaper]") {
    // a saw on C2: partials every 65 Hz
    auto band = [](const std::vector<float>& x, double lo, double hi) {
        double sum = 0;
        for (int k = 1; k * hz(36) < hi; ++k)
            if (k * hz(36) >= lo) sum += std::pow(toneLevel(x, k * hz(36), kRate), 2.0);
        return db(std::sqrt(sum));
    };
    auto shaped = [&](int formant, int vowel) {
        m100::Program p;
        p.shaper.formant = formant;
        p.shaper.vowel = vowel;
        auto e = waves(p, "Saw");
        return body(e, 36);
    };
    const auto plain = shaped(0, 0), a = shaped(99, 0), i = shaped(99, 50), u = shaped(99, 99);
    // A: first formant at 800 Hz; I: at 270 Hz with the second above 2 kHz; U: both low
    const auto f1a = [&](const std::vector<float>& x) { return band(x, 650, 950) - band(x, 200, 400); };
    CHECK(f1a(a) > f1a(plain) + 6);
    CHECK(f1a(a) > f1a(i) + 12);
    const auto f2i = [&](const std::vector<float>& x) { return band(x, 1900, 2400) - band(x, 1000, 1500); };
    CHECK(f2i(i) > f2i(a) + 8);
    CHECK(f2i(i) > f2i(u) + 3);
    // half way in, the dry sound is still there
    const auto half = shaped(50, 0);
    CHECK(f1a(half) > f1a(plain) + 1);
    CHECK(f1a(half) < f1a(a) - 1);
}

TEST_CASE("the shaper stays finite and bounded, in every X-Mod mode and with the converter", "[shaper]") {
    for (auto mode : {m100::XmodMode::Mix, m100::XmodMode::Ring, m100::XmodMode::PM, m100::XmodMode::Sync}) {
        for (int comb : {-99, 99}) {
            m100::Program p;
            p.mode = m100::OscMode::Double;
            p.xmodMode = mode;
            p.xmodDepth = 70;
            p.shaper = {99, comb, 7, 99, 60};
            p.vintage = {6, 50, 50};
            m100::Engine e;
            e.prepare(kRate, 256);
            e.setLibrary(m100::waves::builtIns());
            e.setProgram(p);
            e.pitchBend(-12.0);
            for (int note : {12, 24, 60, 108, 127}) e.noteOn(note, 127);
            const auto x = render(e, 48000);
            CHECK(std::all_of(x.begin(), x.end(), [](float v) { return std::isfinite(v); }));
            CHECK(peak(x) < 8.0f);
            CHECK(rms(x, 4800) > 0.005);
        }
    }
}

TEST_CASE("a new note starts with an empty comb", "[shaper]") {
    m100::Program p;
    p.shaper.comb = 95;
    p.ampEg.releaseTime = 0;
    auto e = sines(p);
    e.noteOn(60, 127);
    render(e, 24000);
    e.noteOff(60);
    render(e, 24000);
    REQUIRE(e.activeVoices() == 0);
    // the same voice again: its first samples are those of a fresh engine
    e.noteOn(60, 127);
    const auto again = render(e, 2400);
    auto f = sines(p);
    f.noteOn(60, 127);
    const auto fresh = render(f, 2400);
    double diff = 0;
    for (std::size_t i = 0; i < fresh.size(); ++i) diff = std::max(diff, std::fabs(static_cast<double>(again[i]) - fresh[i]));
    CHECK(diff < 1e-4);
}
