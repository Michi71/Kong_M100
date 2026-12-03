// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// More modulation: a second MG as a source, drift, unison, looping envelopes
// and the destinations in the shaper and the effects.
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

m100::Engine engine(const m100::Program& p) {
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

std::vector<float> play(m100::Engine& e, int frames) {
    e.noteOn(60, 127);
    return render(e, frames);
}

// The level in windows of 10 ms.
std::vector<double> envelope(const std::vector<float>& x) {
    std::vector<double> env;
    for (std::size_t i = 0; i + 480 <= x.size(); i += 480) {
        double sum = 0;
        for (std::size_t k = i; k < i + 480; ++k) sum += static_cast<double>(x[k]) * x[k];
        env.push_back(std::sqrt(sum / 480.0));
    }
    return env;
}

// How often the envelope crosses its mean, upward.
int swings(const std::vector<float>& x) {
    const auto env = envelope(x);
    double mean = 0;
    for (double v : env) mean += v;
    mean /= static_cast<double>(env.size());
    int n = 0;
    for (std::size_t i = 1; i < env.size(); ++i) n += env[i - 1] < mean && env[i] >= mean ? 1 : 0;
    return n;
}

// The mean frequency, from the upward zero crossings.
double pitch(const std::vector<float>& x) {
    int n = 0;
    std::size_t first = 0, last = 0;
    for (std::size_t i = 1; i < x.size(); ++i) {
        if (x[i - 1] < 0.0f && x[i] >= 0.0f) {
            if (n++ == 0) first = i;
            last = i;
        }
    }
    return (n - 1) * kRate / static_cast<double>(last - first);
}
}  // namespace

TEST_CASE("MG 2 is a source of its own, at its own rate", "[modulation]") {
    m100::Program p;
    p.mg2.wave = m100::MgWave::Square;
    p.mg2.frequency = 70;
    p.mod.slot[0] = {m100::ModSource::Mg2, m100::ModDest::Level, 99};
    auto e = engine(p);
    const auto x = play(e, 96000);
    const auto env = envelope({x.begin() + 4800, x.end()});
    const auto [lo, hi] = std::minmax_element(env.begin(), env.end());
    CHECK(*hi > 4 * *lo);
    const int slow = swings(x);
    CHECK(slow >= 2);

    p.mg2.frequency = 90;
    auto f = engine(p);
    const int fast = swings(play(f, 96000));
    CHECK(fast > slow + 2);

    // MG 1's rate is not MG 2's
    p.mg.frequency = 5;
    auto g = engine(p);
    CHECK(swings(play(g, 96000)) == fast);
}

TEST_CASE("drift lets the pitch wander a little, each voice its own way", "[modulation]") {
    auto clean = engine(m100::Program{});
    const auto a = play(clean, 4 * 48000);
    auto residue = [&](int drift, int notesBefore = 0) {
        m100::Program p;
        p.drift = drift;
        auto e = engine(p);
        for (int i = 0; i < notesBefore; ++i) {
            e.noteOn(72, 100);
            e.noteOff(72);
        }
        render(e, 48000);
        const auto x = play(e, 4 * 48000);
        std::vector<float> d(x.size());
        for (std::size_t i = 0; i < x.size(); ++i) d[i] = x[i] - a[i];
        // still the same note: on average within a few cents, as loud as before
        CHECK(std::fabs(pitch(x) - kC4) < 1.5);
        CHECK(std::fabs(db(rms(x, 48000)) - db(rms(a, 48000))) < 0.2);
        return rms(d, 48000);
    };
    CHECK(residue(0) < 1e-6);
    const double some = residue(40), much = residue(99);
    CHECK(some > 0.01);
    CHECK(much > some);
    CHECK(std::fabs(residue(99, 1) - much) > 1e-4);
}

TEST_CASE("unison stacks detuned voices on a key", "[modulation]") {
    auto one = engine(m100::Program{});
    const auto a = play(one, 48000);
    CHECK(one.activeVoices() == 1);

    m100::Program p;
    p.unison = 3;
    p.unisonDetune = 99;
    auto e = engine(p);
    const auto x = play(e, 96000);
    CHECK(e.activeVoices() == 3);
    // the outer voices half a semitone apart, the middle one on the pitch
    const double up = kC4 * std::pow(2.0, 0.25 / 12.0), down = kC4 * std::pow(2.0, -0.25 / 12.0);
    const std::vector<float> w(x.begin() + 4800, x.end());
    const std::vector<float> v(a.begin() + 4800, a.end());
    CHECK(toneLevel(w, up, kRate) > 0.05);
    CHECK(toneLevel(w, down, kRate) > 0.05);
    // about as loud as one voice
    CHECK(std::fabs(db(rms(w)) - db(rms(v))) < 4.0);
    e.noteOff(60);
    render(e, 48000);
    CHECK(e.activeVoices() == 0);

    // no detune: the voices in step, still levelled
    p.unisonDetune = 0;
    auto f = engine(p);
    const auto y = play(f, 48000);
    CHECK(db(rms(y, 4800)) - db(rms(a, 4800)) < 6.0);

    // two oscillators, four voices each
    p.mode = m100::OscMode::Double;
    p.unison = 4;
    auto g = engine(p);
    play(g, 4800);
    CHECK(g.activeVoices() == 8);
}

TEST_CASE("a looping envelope starts again while the key is held", "[modulation]") {
    m100::Program p;
    p.ampEg = {0, 30, 99, 30, 0, 0, 0, 20, 0};
    auto once = engine(p);
    const auto a = play(once, 3 * 48000);
    CHECK(rms(a, 2 * 48000) < 1e-4);

    p.ampEg.loop = true;
    auto e = engine(p);
    const auto x = play(e, 3 * 48000);
    CHECK(rms(x, 2 * 48000) > 0.02);
    CHECK(swings({x.begin() + 48000, x.end()}) >= 3);
    e.noteOff(60);
    render(e, 48000);
    CHECK(e.activeVoices() == 0);

    // nothing to loop through: the envelope stays on its sustain level
    m100::Program q;
    q.ampEg = {0, 0, 99, 0, 99, 0, 80, 10, 0};
    q.ampEg.loop = true;
    q.filterEg.loop = true;
    q.pitchEg.loop = true;
    auto f = engine(q);
    const auto y = play(f, 24000);
    CHECK(rms(y, 4800) > 0.05);
    const auto env = envelope({y.begin() + 4800, y.end()});
    const auto [lo, hi] = std::minmax_element(env.begin(), env.end());
    CHECK(*hi < 1.1 * *lo);  // (the windows are not whole periods)
}

TEST_CASE("destinations Drive and Vowel reach the shaper", "[modulation]") {
    m100::Program p;
    p.mod.slot[0] = {m100::ModSource::ModWheel, m100::ModDest::Drive, 99};
    auto e = engine(p);
    const auto a = play(e, 28800);
    CHECK(db(toneLevel(a, 3 * kC4, kRate)) - db(toneLevel(a, kC4, kRate)) < -60);
    auto f = engine(p);
    f.modWheel(1.0);
    const auto b = play(f, 28800);
    CHECK(db(toneLevel(b, 3 * kC4, kRate)) - db(toneLevel(b, kC4, kRate)) > -25);

    // Vowel: the wheel moves the formants from A (800 Hz) toward U (325 Hz)
    m100::Program q;
    q.shaper.formant = 99;
    q.mod.slot[0] = {m100::ModSource::ModWheel, m100::ModDest::Vowel, 99};
    auto level = [&](double wheel) {
        auto g = engine(q);
        g.modWheel(wheel);
        g.noteOn(79, 127);  // G5, 784 Hz: on A's first formant
        const auto x = render(g, 28800);
        return rms(x, 4800);
    };
    CHECK(level(0.0) > 1.5 * level(1.0));
}

TEST_CASE("the mod wheel and aftertouch reach the effects", "[modulation]") {
    m100::Program p;
    p.ampEg.releaseTime = 0;
    p.fx.slot[0].type = 15;  // a delay
    p.fx.slot[0].a = 40;
    p.fx.slot[0].b = 60;
    p.fx.slot[0].balance = 0;
    p.mod.slot[0] = {m100::ModSource::ModWheel, m100::ModDest::Fx1Balance, 99};
    auto tail = [&](double wheel, double touch = 0.0) {
        auto e = engine(p);
        e.modWheel(wheel);
        e.aftertouch(touch);
        e.noteOn(60, 127);
        render(e, 9600);
        e.noteOff(60);
        render(e, 2400);
        return rms(render(e, 24000));
    };
    CHECK(tail(0.0) < 1e-5);
    CHECK(tail(1.0) > 0.01);
    CHECK(tail(0.5) < tail(1.0));

    p.mod.slot[0] = {m100::ModSource::Aftertouch, m100::ModDest::Fx1Balance, 99};
    CHECK(tail(0.0, 1.0) > 0.01);

    // parameter A (here the delay time) from the wheel: another echo
    p.fx.slot[0].balance = 50;
    p.mod.slot[0] = {m100::ModSource::ModWheel, m100::ModDest::Fx1A, 60};
    auto echo = [&](double wheel) {
        auto e = engine(p);
        e.modWheel(wheel);
        e.noteOn(60, 127);
        render(e, 2400);
        e.noteOff(60);
        return render(e, 48000);
    };
    CHECK(echo(0.0) != echo(1.0));

    // the second slot has its own destinations
    p.fx.slot[1] = p.fx.slot[0];
    p.fx.slot[0].type = 0;
    p.fx.slot[1].balance = 0;
    p.mod.slot[0] = {m100::ModSource::ModWheel, m100::ModDest::Fx2Balance, 99};
    CHECK(tail(0.0) < 1e-5);
    CHECK(tail(1.0) > 0.01);
}

TEST_CASE("all of it together stays finite and bounded", "[modulation]") {
    m100::Program p;
    p.mode = m100::OscMode::Double;
    p.unison = 4;
    p.unisonDetune = 99;
    p.unisonSpread = 99;
    p.drift = 99;
    p.mg2 = {m100::MgWave::SampleHold, 99, 0};
    p.pitchEg.loop = p.filterEg.loop = p.ampEg.loop = true;
    p.pitchEg = {-99, 5, 99, 5, -99, 5, 0, 10, 0, true};
    p.mod.slot[0] = {m100::ModSource::Mg2, m100::ModDest::Pitch, 99};
    p.mod.slot[1] = {m100::ModSource::Mg2, m100::ModDest::Drive, 99};
    p.mod.slot[2] = {m100::ModSource::Mg2, m100::ModDest::Vowel, -99};
    p.mod.slot[3] = {m100::ModSource::ModWheel, m100::ModDest::Fx1A, 99};
    p.mod.slot[4] = {m100::ModSource::Aftertouch, m100::ModDest::Fx2Balance, -99};
    p.shaper.formant = 80;
    p.fx.slot[0].type = 15;
    p.fx.slot[1].type = 10;
    auto e = engine(p);
    for (int note : {24, 60, 61, 100}) e.noteOn(note, 127);
    std::vector<float> all;
    for (int k = 0; k < 20; ++k) {
        e.modWheel(k % 2 ? 1.0 : 0.0);
        e.aftertouch(k % 3 ? 1.0 : 0.0);
        const auto x = render(e, 2400);
        all.insert(all.end(), x.begin(), x.end());
    }
    CHECK(std::all_of(all.begin(), all.end(), [](float v) { return std::isfinite(v); }));
    float peak = 0;
    for (float v : all) peak = std::max(peak, std::fabs(v));
    CHECK(peak < 8.0f);
    CHECK(rms(all) > 0.005);
}
