// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// Granular playback of OSC 1: short windowed grains read the multisound at a
// position that is set, sprayed and modulated apart from the pitch.
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>

#include <m100/engine.h>
#include <m100/waves.h>

#include "test_signals.h"

using namespace testsig;

namespace {
constexpr double kRate = 48000.0;
constexpr double kLow = 300.0, kHigh = 450.0;

double db(double x) { return 20.0 * std::log10(std::max(x, 1e-12)); }

// The level around f: grains that start again at the same place put their
// energy on multiples of the grain rate, next to f rather than on it.
double near(const std::vector<float>& x, double f) {
    double sum = 0;
    for (double d = -40.0; d <= 40.0; d += 2.0) sum += std::pow(toneLevel(x, f + d, kRate), 2.0);
    return std::sqrt(sum);
}

// A one-shot of two seconds, root key 60: the first half a sine at 300 Hz,
// the second half at 450 Hz. Which one sounds tells where the grains read.
m100::Engine engine(const m100::Program& p) {
    m100::SampleData s;
    s.rate = kRate;
    const auto a = sine(kLow, kRate, 48000), b = sine(kHigh, kRate, 48000);
    s.data = a;
    s.data.insert(s.data.end(), b.begin(), b.end());
    m100::Engine e;
    e.prepare(kRate, 256);
    e.setLibrary({single(std::move(s), false)});
    e.setProgram(p);
    return e;
}

m100::Program grains(int position, int size = 50, int spray = 0) {
    m100::Program p;
    p.grain = {true, position, size, spray};
    return p;
}

std::vector<float> body(m100::Engine& e, int note = 60, int frames = 96000) {
    e.noteOn(note, 127);
    const auto out = render(e, frames);
    return {out.begin() + 9600, out.end()};
}
}  // namespace

TEST_CASE("grains read where the position points, for as long as the note is held", "[grain]") {
    // the plain one-shot is over after two seconds
    auto plain = engine(m100::Program{});
    plain.noteOn(60, 127);
    render(plain, 3 * 48000);
    CHECK(plain.activeVoices() == 0);

    for (int position : {15, 85}) {
        INFO(position);
        auto e = engine(grains(position));
        e.noteOn(60, 127);
        const auto all = render(e, 4 * 48000);  // twice the sample's length
        CHECK(e.activeVoices() == 1);
        const std::vector<float> x(all.begin() + 3 * 48000, all.end());
        const double low = near(x, kLow), high = near(x, kHigh);
        if (position < 50) CHECK(db(low) - db(high) > 20);
        else CHECK(db(high) - db(low) > 20);
        CHECK(std::max(low, high) > 0.05);
    }
}

TEST_CASE("the key sets the pitch of the grains, not where they read", "[grain]") {
    auto e = engine(grains(15));
    const auto x = body(e, 72);
    CHECK(db(near(x, 2 * kLow)) - db(near(x, 2 * kHigh)) > 20);
    CHECK(db(near(x, 2 * kLow)) - db(near(x, kLow)) > 20);
}

TEST_CASE("spray scatters the grains around the position", "[grain]") {
    auto tight = engine(grains(50, 30, 0));
    const auto a = body(tight);
    auto wide = engine(grains(50, 30, 99));
    const auto b = body(wide);
    // right on the seam: without spray one side, with it both
    const auto both = [](const std::vector<float>& x) {
        return std::min(near(x, kLow), near(x, kHigh));
    };
    CHECK(both(b) > 4 * both(a));
    CHECK(both(b) > 0.01);
}

TEST_CASE("destination Grain Pos: the mod wheel scans through the sample", "[grain]") {
    auto p = grains(15);
    p.modWheelPitch = 0;
    p.mod.slot[0] = {m100::ModSource::ModWheel, m100::ModDest::GrainPos, 70};
    auto e = engine(p);
    const auto x = body(e);
    CHECK(near(x, kLow) > 10 * near(x, kHigh));
    auto f = engine(p);
    f.modWheel(1.0);
    const auto y = body(f);
    CHECK(near(y, kHigh) > 10 * near(y, kLow));
}

TEST_CASE("grain size: short grains chop the sound at their rate", "[grain]") {
    CHECK(m100::curves::grainSeconds(0) < 0.012);
    CHECK(m100::curves::grainSeconds(99) > 0.3);
    // grains start half a length apart; with a fixed position the output
    // repeats with that period, so its partials lie on multiples of that rate
    auto e = engine(grains(15, 20));
    const auto x = body(e);
    const double rate = 2.0 / m100::curves::grainSeconds(20);
    const double on = toneLevel(x, std::round(kLow / rate) * rate, kRate);
    const double off = toneLevel(x, (std::round(kLow / rate) + 0.5) * rate, kRate);
    CHECK(on > 5 * off);
}

TEST_CASE("the note ends when it is released", "[grain]") {
    auto p = grains(40, 60, 50);
    p.ampEg.releaseTime = 10;
    auto e = engine(p);
    e.noteOn(60, 127);
    render(e, 24000);
    e.noteOff(60);
    render(e, 48000);
    CHECK(e.activeVoices() == 0);
}

TEST_CASE("grains stay finite and bounded on every built-in wave", "[grain]") {
    const int waves = static_cast<int>(m100::waves::builtInNames().size());
    for (int w = 0; w < waves; ++w) {
        INFO(w);
        auto p = grains(60, w % 2 ? 5 : 90, 99);
        p.osc1.multisound = w;
        p.mode = m100::OscMode::Double;
        p.osc2.multisound = (w + 3) % waves;
        p.mod.slot[0] = {m100::ModSource::Mg, m100::ModDest::GrainPos, 99};
        m100::Engine e;
        e.prepare(kRate, 256);
        e.setLibrary(m100::waves::builtIns());
        e.setProgram(p);
        e.pitchBend(12.0);
        for (int note : {12, 60, 127}) e.noteOn(note, 127);
        const auto x = render(e, 24000);
        CHECK(std::all_of(x.begin(), x.end(), [](float v) { return std::isfinite(v); }));
        float peak = 0;
        for (float v : x) peak = std::max(peak, std::fabs(v));
        CHECK(peak < 4.0f);
    }
}

TEST_CASE("X-Mod and the wave sequence take OSC 1 over: grains are off then", "[grain]") {
    for (int variant = 0; variant < 2; ++variant) {
        m100::Program p;
        p.mode = m100::OscMode::Double;
        if (variant == 0) {
            p.xmodMode = m100::XmodMode::Ring;
            p.xmodDepth = 70;
        } else {
            p.seq.on = true;
            p.seq.steps = 2;
            p.seq.step[0] = p.seq.step[1] = {0, 20, 30, 0, 99};
        }
        auto a = engine(p);
        a.noteOn(60, 127);
        const auto x = render(a, 24000);
        p.grain = {true, 80, 20, 99};
        auto b = engine(p);
        b.noteOn(60, 127);
        CHECK(render(b, 24000) == x);
    }
}

TEST_CASE("a grain that runs into a one-shot's end fades out instead of stopping", "[grain]") {
    // position at the very end, long grains, and the pitch bent up after they were placed
    auto e = engine(grains(99, 99, 0));
    e.noteOn(60, 127);
    std::vector<float> x = render(e, 4800);
    e.pitchBend(12.0);
    const auto y = render(e, 96000);
    x.insert(x.end(), y.begin(), y.end());
    float jump = 0;
    for (std::size_t i = 1; i < x.size(); ++i) jump = std::max(jump, std::fabs(x[i] - x[i - 1]));
    CHECK(jump < 0.06f);  // a 900 Hz sine at this level moves 0.04 a sample
    CHECK(rms(x, 9600) > 0.01);
}
