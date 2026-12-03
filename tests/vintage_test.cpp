// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// The "vintage" converter stage of a voice: fewer bits, a lower sample rate
// (sample and hold) and converter noise, in front of the filter.
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>

#include <m100/engine.h>

#include "test_signals.h"

using namespace testsig;

namespace {
constexpr double kRate = 48000.0;
constexpr double kC4 = 261.6255653;

double db(double x) { return 20.0 * std::log10(std::max(x, 1e-12)); }

m100::Engine engine(const m100::Program& p, double rate = kRate) {
    m100::SampleData s;
    s.rate = kRate;
    const int n = static_cast<int>(kRate / kC4 * 400 + 0.5);
    s.data = sine(kC4, kRate, n);
    s.loopStart = 0;
    s.loopEnd = n;
    m100::Engine e;
    e.prepare(rate, 256);
    e.setLibrary({single(std::move(s))});
    e.setProgram(p);
    return e;
}

std::vector<float> body(m100::Engine& e, int frames = 28800) {
    e.noteOn(60, 127);
    const auto out = render(e, frames);
    return {out.begin() + 4800, out.end()};
}

// The floor between the partials (probed at frequencies that are no multiple
// of the note), against the fundamental, in dB.
double residueDb(const std::vector<float>& x) {
    const double fund = toneLevel(x, kC4, kRate);
    double sum = 0;
    int n = 0;
    for (double f = 1000.0; f < 20000.0; f *= 1.13) {
        if (std::fabs(f - std::round(f / kC4) * kC4) < 40.0) continue;  // under a partial's skirt
        const double l = toneLevel(x, f, kRate);
        sum += l * l;
        ++n;
    }
    return db(std::sqrt(sum / n)) - db(fund);
}
}  // namespace

TEST_CASE("vintage off leaves the voice clean", "[vintage]") {
    auto e = engine(m100::Program{});
    CHECK(residueDb(body(e)) < -60);
}

TEST_CASE("fewer bits: more quantisation noise with every bit taken away", "[vintage]") {
    double last = -200;
    for (int bits : {12, 8, 6, 4}) {
        INFO(bits);
        m100::Program p;
        p.vintage.bits = bits;
        auto e = engine(p);
        const auto x = body(e);
        const double r = residueDb(x);
        CHECK(r > last + 6);
        last = r;
    }
    // four bits against a clean voice
    auto clean = engine(m100::Program{});
    CHECK(last > residueDb(body(clean)) + 40);
}

TEST_CASE("a lower converter rate holds the samples: images around its multiples", "[vintage]") {
    m100::Program p;
    p.vintage.rate = 60;
    const double hold = m100::curves::vintageHz(60);
    REQUIRE(hold > 4000);
    REQUIRE(hold < 8000);
    auto e = engine(p);
    const auto x = body(e);
    const double fund = toneLevel(x, kC4, kRate);
    CHECK(db(toneLevel(x, hold - kC4, kRate)) - db(fund) > -30);
    CHECK(db(toneLevel(x, hold + kC4, kRate)) - db(fund) > -30);

    // the same converter rate whatever the engine runs at
    auto f = engine(p, 96000.0);
    f.noteOn(60, 127);
    const auto all = render(f, 57600);
    const std::vector<float> y(all.begin() + 9600, all.end());
    const double fund2 = toneLevel(y, kC4, 96000.0);
    CHECK(db(toneLevel(y, hold - kC4, 96000.0)) - db(fund2) > -30);
}

TEST_CASE("the rate at 0 and at 99", "[vintage]") {
    CHECK(m100::curves::vintageHz(99) > 1000);
    CHECK(m100::curves::vintageHz(99) < 2000);
    CHECK(m100::curves::vintageHz(1) > 40000);
}

TEST_CASE("converter noise rises with its level and follows the voice", "[vintage]") {
    double last = -200;
    for (int noise : {20, 60, 99}) {
        INFO(noise);
        m100::Program p;
        p.vintage.noise = noise;
        auto e = engine(p);
        const auto x = body(e);
        const double r = residueDb(x);
        CHECK(r > last + 6);
        last = r;
    }
    auto clean = engine(m100::Program{});
    CHECK(last > residueDb(body(clean)) + 40);

    // no note, no noise: it passes through the voice's amplifier
    m100::Program p;
    p.vintage.noise = 99;
    p.ampEg.releaseTime = 10;
    auto e = engine(p);
    e.noteOn(60, 127);
    render(e, 4800);
    e.noteOff(60);
    render(e, 48000);
    CHECK(e.activeVoices() == 0);
    CHECK(rms(render(e, 4800)) == 0.0);
}

TEST_CASE("the filter comes after the converter and smooths it", "[vintage]") {
    m100::Program p;
    p.vintage.bits = 6;
    p.vintage.rate = 70;
    auto open = engine(p);
    const double harsh = residueDb(body(open));
    p.filterMode = m100::FilterMode::LP24;
    p.cutoff = 45;
    auto closed = engine(p);
    CHECK(residueDb(body(closed)) < harsh - 10);
}

TEST_CASE("vintage stays finite and bounded in every mode", "[vintage]") {
    for (auto mode : {m100::XmodMode::Mix, m100::XmodMode::Ring, m100::XmodMode::PM, m100::XmodMode::Sync}) {
        m100::Program p;
        p.mode = m100::OscMode::Double;
        p.xmodMode = mode;
        p.xmodDepth = 70;
        p.vintage = {4, 99, 99};
        auto e = engine(p);
        for (int note : {24, 60, 108}) e.noteOn(note, 127);
        const auto x = render(e, 24000);
        CHECK(std::all_of(x.begin(), x.end(), [](float v) { return std::isfinite(v); }));
        float peak = 0;
        for (float v : x) peak = std::max(peak, std::fabs(v));
        CHECK(peak < 4.0f);
        CHECK(rms(x, 4800) > 0.005);
    }
}
