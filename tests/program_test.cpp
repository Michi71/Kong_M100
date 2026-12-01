// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// M2: curves, EG, MG, VDF and the program as a voice plays it.
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>

#include <m100/curves.h>
#include <m100/eg.h>
#include <m100/engine.h>
#include <m100/filter.h>
#include <m100/mg.h>

#include "test_signals.h"

using namespace testsig;
using Catch::Approx;

namespace {
constexpr double kRate = 48000.0;
double db(double x) { return 20.0 * std::log10(std::max(x, 1e-12)); }

m100::SampleData loopedSine(double freq) {
    m100::SampleData s;
    s.id = "sine";
    s.rate = kRate;
    const int n = static_cast<int>(kRate / freq * 200 + 0.5);
    s.data = sine(freq, kRate, n);
    s.loopStart = 0;
    s.loopEnd = n;
    return s;
}

// 4800 Hz has a period of exactly 10 frames at 48 kHz, 480 Hz of 100
m100::Engine engineWith(const m100::Program& p, double freq = 480.0) {
    m100::Engine e;
    e.prepare(kRate, 256);
    e.setInstrument(single(loopedSine(freq)));
    e.setProgram(p);
    return e;
}

double sectionRms(const std::vector<float>& x, double from, double to) {
    const auto a = static_cast<std::size_t>(from * kRate), b = static_cast<std::size_t>(to * kRate);
    std::vector<float> v(x.begin() + static_cast<long>(a), x.begin() + static_cast<long>(b));
    return rms(v);
}
}  // namespace

TEST_CASE("curves: ranges and monotonicity", "[curves]") {
    CHECK(m100::curves::egSeconds(0) == 0.0);
    CHECK(m100::curves::egSeconds(1) == Approx(0.001));
    CHECK(m100::curves::egSeconds(99) == Approx(30.0));
    CHECK(m100::curves::cutoffHz(0) == Approx(20.0));
    CHECK(m100::curves::cutoffHz(99) == Approx(20480.0));
    CHECK(m100::curves::mgHz(0) == Approx(0.03));
    CHECK(m100::curves::mgHz(99) == Approx(30.0));
    CHECK(m100::curves::ampGain(99) == Approx(1.0));
    CHECK(m100::curves::ampGain(0) == 0.0);
    CHECK(m100::curves::velocityGain(1, 0) == 1.0);
    CHECK(m100::curves::velocityGain(127, 99) == Approx(1.0));
    CHECK(m100::curves::velocityGain(64, 99) == Approx(0.254).margin(0.01));
    for (int i = 1; i < 99; ++i) {
        CHECK(m100::curves::egSeconds(i + 1) > m100::curves::egSeconds(i));
        CHECK(m100::curves::cutoffHz(i + 1) > m100::curves::cutoffHz(i));
    }
}

TEST_CASE("EG runs its segments in time and releases", "[eg]") {
    m100::EgParams p{-99, 50, 99, 50, 40, 50, 20, 50, -50};
    const double t = m100::curves::egSeconds(50);
    m100::Eg eg;
    eg.start(p, kRate);
    CHECK(eg.value() == Approx(-1.0));
    CHECK(eg.advance(static_cast<int>(t * kRate / 2)) == Approx(0.0).margin(0.01));
    CHECK(eg.advance(static_cast<int>(t * kRate / 2) + 1) == Approx(1.0).margin(0.01));
    eg.advance(static_cast<int>(t * kRate) + 2);
    CHECK(eg.value() == Approx(40 / 99.0).margin(0.01));
    eg.advance(static_cast<int>(t * kRate) + 2);
    CHECK(eg.stage() == m100::Eg::Stage::Sustain);
    CHECK(eg.advance(100000) == Approx(20 / 99.0));
    eg.release();
    eg.advance(static_cast<int>(t * kRate) + 2);
    CHECK(eg.done());
    CHECK(eg.value() == Approx(-50 / 99.0));
}

TEST_CASE("EG with zero times jumps straight to sustain", "[eg]") {
    m100::Eg eg;
    eg.start(m100::EgParams{0, 0, 99, 0, 70, 0, 50, 0, 0}, kRate);
    CHECK(eg.stage() == m100::Eg::Stage::Sustain);
    CHECK(eg.value() == Approx(50 / 99.0));
    eg.release();
    CHECK(eg.done());
}

TEST_CASE("MG: frequency, waves and delayed fade-in", "[mg]") {
    m100::Mg mg;
    m100::MgParams p;
    p.wave = m100::MgWave::Square;
    p.frequency = 99;  // 30 Hz
    mg.start(p, kRate, 1);
    int flips = 0;
    double last = mg.advance(1);
    for (int i = 0; i < 48000; ++i) {
        const double v = mg.advance(1);
        if (v != last) ++flips;
        last = v;
    }
    CHECK(flips == Approx(60).margin(2));

    p.wave = m100::MgWave::Sine;
    p.delay = 99;  // 5 s silent, fade-in over 5 s more
    mg.start(p, kRate, 1);
    double peakEarly = 0, peakLate = 0;
    for (int i = 0; i < 4 * 48000; ++i) peakEarly = std::max(peakEarly, std::fabs(mg.advance(1)));
    for (int i = 0; i < 8 * 48000; ++i) peakLate = std::max(peakLate, std::fabs(mg.advance(1)));
    CHECK(peakEarly == 0.0);
    CHECK(peakLate == Approx(1.0).margin(0.01));
}

TEST_CASE("VDF: classic is 24 dB/oct without resonance; LP24 resonates", "[vdf]") {
    auto response = [](m100::FilterMode mode, double fc, double q, double f) {
        m100::Vdf v;
        v.set(mode, fc, q, kRate);
        const auto x = sine(f, kRate, 48000);
        std::vector<float> y(x.size());
        for (std::size_t i = 0; i < x.size(); ++i) y[i] = v.process(x[i]);
        std::vector<float> tail(y.begin() + 24000, y.end());
        return db(toneLevel(tail, f, kRate) / 0.5);
    };
    CHECK(response(m100::FilterMode::Classic, 1000, 0.5, 100) == Approx(0.0).margin(0.1));
    CHECK(response(m100::FilterMode::Classic, 1000, 0.5, 1000) == Approx(-3.0).margin(0.2));
    CHECK(response(m100::FilterMode::Classic, 1000, 0.5, 4000) == Approx(-48.0).margin(1.5));
    CHECK(response(m100::FilterMode::Classic, 1000, 25.0, 1000) == Approx(-3.0).margin(0.2));  // ignores resonance
    CHECK(response(m100::FilterMode::LP24, 1000, 10.0, 1000) > 12.0);
    CHECK(response(m100::FilterMode::LP12, 1000, 0.7071, 4000) == Approx(-24.0).margin(1.0));
    CHECK(response(m100::FilterMode::HP, 1000, 0.7071, 250) == Approx(-24.0).margin(1.0));
    CHECK(response(m100::FilterMode::BP, 1000, 2.0, 1000) == Approx(0.0).margin(0.3));
}

TEST_CASE("velocity sensitivity scales the level", "[program]") {
    m100::Program p;
    p.ampVelocity = 99;
    auto e = engineWith(p);
    e.noteOn(60, 127);
    const double loud = rms(render(e, 4800), 480);
    e.allNotesOff();
    render(e, 48000);
    e.noteOn(60, 64);
    const double soft = rms(render(e, 4800), 480);
    CHECK(db(soft / loud) == Approx(db(m100::curves::velocityGain(64, 99))).margin(0.3));

    p.ampVelocity = 0;
    auto f = engineWith(p);
    f.noteOn(60, 20);
    CHECK(rms(render(f, 4800), 480) == Approx(loud).epsilon(0.02));
}

TEST_CASE("amp EG: attack, sustain, release and the voice ends", "[program]") {
    m100::Program p;
    p.ampEg = m100::EgParams{0, 60, 99, 0, 99, 0, 50, 60, 0};
    const double t = m100::curves::egSeconds(60);
    auto e = engineWith(p);
    e.noteOn(60, 127);
    const auto a = render(e, static_cast<int>((t + 0.2) * kRate));
    const double sus = sectionRms(a, t + 0.05, t + 0.2);
    CHECK(sectionRms(a, 0.0, t * 0.2) < sus * 0.5);
    CHECK(db(sus / (0.5 * std::sqrt(0.5) * std::cos(kPi / 4))) == Approx(db(m100::curves::ampGain(50))).margin(0.3));
    e.noteOff(60);
    render(e, static_cast<int>((t + 0.05) * kRate));
    CHECK(e.activeVoices() == 0);
}

TEST_CASE("filter EG and cutoff shape the tone", "[program]") {
    // a 4.8 kHz tone with the cutoff at 600 Hz is ~ -54 dB; a full filter EG opens it
    m100::Program p;
    p.cutoff = static_cast<int>(std::round(99.0 * std::log2(600.0 / 20.0) / 10.0));
    auto closed = engineWith(p, 4800.0);
    closed.noteOn(60, 127);
    const double c = rms(render(closed, 9600), 4800);

    p.filterEgIntensity = 99;  // +8 octaves at a full EG
    auto open = engineWith(p, 4800.0);
    open.noteOn(60, 127);
    const double o = rms(render(open, 9600), 4800);
    CHECK(db(c / o) < -40);
    CHECK(open.voice(0).cutoffHz() > 20000.0 * 0.49);
}

TEST_CASE("filter keyboard tracking follows the key", "[program]") {
    m100::Program p;
    p.cutoff = 50;
    p.filterKbdTrack = 99;
    auto e = engineWith(p);
    e.noteOn(72, 127);
    render(e, 64);
    CHECK(e.voice(0).cutoffHz() == Approx(2.0 * m100::curves::cutoffHz(50)).epsilon(1e-6));
}

TEST_CASE("pitch EG intensity shifts the pitch", "[program]") {
    // EG held at +99 with intensity 99: one octave up
    m100::Program p;
    p.pitchEg = m100::EgParams{99, 0, 99, 0, 99, 0, 99, 0, 99};
    p.pitchEgIntensity = 99;
    auto e = engineWith(p);
    e.noteOn(60, 127);
    const auto out = render(e, 16384);
    const std::vector<float> body(out.begin() + 1024, out.end());
    CHECK(toneLevel(body, 960.0, kRate) > 10 * toneLevel(body, 480.0, kRate));
}

TEST_CASE("MG vibrato and the mod wheel", "[program]") {
    m100::Program p;
    p.mg.wave = m100::MgWave::Square;
    p.mg.frequency = 20;  // slow: whole blocks at one pitch
    p.mgPitch = 0;
    p.modWheelPitch = 99;  // the wheel alone gives a full octave
    auto e = engineWith(p);
    e.noteOn(60, 127);
    render(e, 256);
    auto absStep = [&] { return e.voice(0).step() * std::ldexp(1.0, e.voice(0).mipLevel()); };
    const double still = absStep();
    e.modWheel(1.0);
    render(e, 256);
    const double moved = absStep();
    CHECK((moved / still == Approx(2.0).epsilon(1e-3) || moved / still == Approx(0.5).epsilon(1e-3)));
}

TEST_CASE("octave switch transposes", "[program]") {
    m100::Program p;
    p.osc1.octave = 1;
    auto e = engineWith(p);
    e.noteOn(60, 127);
    render(e, 64);
    m100::Program q;
    auto f = engineWith(q);
    f.noteOn(60, 127);
    render(f, 64);
    CHECK(e.voice(0).step() * std::ldexp(1.0, e.voice(0).mipLevel()) ==
          Approx(2.0 * f.voice(0).step() * std::ldexp(1.0, f.voice(0).mipLevel())));
}
