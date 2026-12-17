// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// M5 effects: every type stable and bounded, tails end, bypass is exact,
// and the main algorithms do what their knobs say.
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>
#include <vector>

#include <m100/fx/effects.h>
#include <m100/fx/limiter.h>

#include "test_signals.h"

using namespace testsig;
using Catch::Approx;
using m100::fx::Effects;
using m100::fx::Settings;

namespace {
constexpr double kRate = 48000.0;
double db(double x) { return 20.0 * std::log10(std::max(x, 1e-12)); }

struct Stereo {
    std::vector<float> l, r;
};

Stereo run(Effects& fx, const std::vector<float>& in, int extra = 0) {
    Stereo s;
    s.l = in;
    s.l.resize(in.size() + static_cast<std::size_t>(extra), 0.0f);
    s.r = s.l;
    // odd block sizes on purpose
    for (std::size_t done = 0; done < s.l.size();) {
        const int n = static_cast<int>(std::min<std::size_t>(333, s.l.size() - done));
        fx.process(s.l.data() + done, s.r.data() + done, n);
        done += static_cast<std::size_t>(n);
    }
    return s;
}

Settings one(int type, int a = 50, int b = 30, int c = 40, int bal = 100) {
    Settings s;
    s.slot[0] = {type, a, b, c, bal};
    return s;
}

std::vector<float> impulse(int n) {
    std::vector<float> v(static_cast<std::size_t>(n), 0.0f);
    v[0] = 1.0f;
    return v;
}

double peakOf(const Stereo& s, std::size_t from = 0, std::size_t to = SIZE_MAX) {
    double p = 0;
    for (std::size_t i = from; i < std::min(to, s.l.size()); ++i) p = std::max({p, double(std::fabs(s.l[i])), double(std::fabs(s.r[i]))});
    return p;
}
}  // namespace

TEST_CASE("every effect type is stable, bounded and finite", "[fx]") {
    for (int t = 1; t < m100::fx::kTypeCount; ++t) {
        INFO(std::string(m100::fx::typeInfo(t).name));
        for (int knob : {0, 50, 99}) {
            INFO(knob);
            Effects fx;
            fx.prepare(kRate);
            fx.configure(one(t, knob, knob, knob, 100));
            // loud noise for 1 s, then silence for 2 s
            std::vector<float> in(48000);
            std::uint32_t z = 12345;
            for (auto& v : in) { z = z * 1664525u + 1013904223u; v = 0.5f * ((z >> 8) / float(1 << 24) * 2.0f - 1.0f); }
            const auto out = run(fx, in, 96000);
            bool finite = true;
            for (std::size_t i = 0; i < out.l.size(); ++i) finite &= std::isfinite(out.l[i]) && std::isfinite(out.r[i]);
            CHECK(finite);
            CHECK(peakOf(out) < 4.0);
        }
    }
}

TEST_CASE("tails end: reverbs and delays fade below -60 dB", "[fx]") {
    for (int t : {1, 3, 4, 7, 10, 12, 14, 15, 21, 33}) {
        INFO(std::string(m100::fx::typeInfo(t).name));
        Effects fx;
        fx.prepare(kRate);
        fx.configure(one(t, 50, 40, 40, 100));
        const auto out = run(fx, impulse(4800), static_cast<int>(kRate * 14));
        const double early = peakOf(out, 0, 48000);
        const double late = peakOf(out, out.l.size() - 4800);
        CHECK(early > 0.01);
        CHECK(db(late / early) < -60);
    }
}

TEST_CASE("Off and balance 0 pass the signal unchanged", "[fx]") {
    const auto in = sine(440, kRate, 9600);
    Effects off;
    off.prepare(kRate);
    off.configure(Settings{});
    const auto a = run(off, in);
    CHECK(a.l == in);
    CHECK(a.r == in);

    Effects dry;
    dry.prepare(kRate);
    dry.configure(one(1, 50, 30, 40, 0));
    const auto b = run(dry, in);
    double maxDiff = 0;
    for (std::size_t i = 0; i < in.size(); ++i) maxDiff = std::max(maxDiff, double(std::fabs(b.l[i] - in[i])));
    CHECK(maxDiff < 1e-6);
}

TEST_CASE("hall decay time follows the Time knob", "[fx][reverb]") {
    // energy decay: the time to fall by 30 dB, doubled, approximates T60
    for (int k : {30, 60, 80}) {
        INFO(k);
        Effects fx;
        fx.prepare(kRate);
        fx.configure(one(1, k, 0, 0, 100));
        const auto out = run(fx, impulse(1), static_cast<int>(kRate * 26));
        auto level = [&](double t) {
            const auto a = static_cast<std::size_t>(t * kRate);
            double e = 0;
            for (std::size_t i = a; i < a + 2400; ++i) e += out.l[i] * out.l[i] + out.r[i] * out.r[i];
            return 10 * std::log10(e + 1e-30);
        };
        const double t60 = m100::fx::reverbTime(k);
        const double start = 0.15, end = start + t60 / 2.0;  // should have fallen by 30 dB
        CHECK(level(start) - level(end) == Approx(30.0).margin(8.0));
    }
}

TEST_CASE("delay: the echo comes at the set time and repeats with the feedback", "[fx][delay]") {
    Effects fx;
    fx.prepare(kRate);
    fx.configure(one(14, 50, 50, 0, 100));
    const double t = m100::fx::delayTime(50);
    const auto out = run(fx, impulse(1), static_cast<int>(kRate * 3));
    const auto at = static_cast<std::size_t>(t * kRate);
    const double first = peakOf(out, at - 8, at + 8);
    CHECK(first > 0.5);
    CHECK(peakOf(out, 0, at - 50) < 1e-4);
    const double second = std::fabs(out.l[2 * at]) + std::fabs(out.l[2 * at + 1]) + std::fabs(out.l[2 * at - 1]);
    CHECK(second > 0.2);
    CHECK(second < first * 2.0);
    // right channel at 1.5 x
    const std::size_t atR = at * 3 / 2;
    CHECK(peakOf(Stereo{out.r, out.r}, atR - 8, atR + 8) > 0.5);
}

TEST_CASE("ping-pong alternates sides", "[fx][delay]") {
    Effects fx;
    fx.prepare(kRate);
    fx.configure(one(15, 40, 60, 0, 100));
    const auto at = static_cast<std::size_t>(m100::fx::delayTime(40) * kRate);
    const auto out = run(fx, impulse(1), static_cast<int>(kRate * 2));
    auto near = [&](const std::vector<float>& ch, std::size_t i) {
        double p = 0;
        for (std::size_t k = i - 6; k < i + 6; ++k) p = std::max(p, double(std::fabs(ch[k])));
        return p;
    };
    CHECK(near(out.l, at) > 10 * near(out.r, at));
    CHECK(near(out.r, 2 * at) > 10 * near(out.l, 2 * at));
}

TEST_CASE("chorus keeps the level and moves the pitch slightly", "[fx][mod]") {
    Effects fx;
    fx.prepare(kRate);
    fx.configure(one(19, 60, 60, 20, 100));
    const auto in = sine(1000, kRate, 96000);
    const auto out = run(fx, in);
    const std::vector<float> body(out.l.begin() + 9600, out.l.end());
    CHECK(db(rms(body) / rms(in)) == Approx(0.0).margin(1.5));
    CHECK(toneLevel(body, 1000, kRate) < 0.49);  // energy spread around 1 kHz
    CHECK(out.l != out.r);                        // stereo
}

TEST_CASE("rotary speeds up and slows down with inertia", "[fx][rotary]") {
    Effects fx;
    fx.prepare(kRate);
    fx.configure(one(25, 0, 50, 50, 100));
    run(fx, std::vector<float>(48000, 0.0f));
    CHECK(fx.slot(0).rotary().hornHz() == Approx(0.8).margin(0.05));
    fx.configure(one(25, 99, 50, 50, 100));
    run(fx, std::vector<float>(4800, 0.0f));
    const double mid = fx.slot(0).rotary().hornHz();
    CHECK(mid > 0.9);
    CHECK(mid < 6.0);
    run(fx, std::vector<float>(48000 * 10, 0.0f));
    CHECK(fx.slot(0).rotary().hornHz() == Approx(6.7).margin(0.05));
}

TEST_CASE("overdrive adds harmonics with the drive, aliasing stays low", "[fx][drive]") {
    auto thd = [](int drive) {
        Effects fx;
        fx.prepare(kRate);
        fx.configure(one(29, drive, 99, 70, 100));
        const auto in = sine(1000, kRate, 48000, 0.5);
        const auto out = run(fx, in);
        const std::vector<float> body(out.l.begin() + 4800, out.l.end());
        return toneLevel(body, 3000, kRate) / toneLevel(body, 1000, kRate);
    };
    CHECK(thd(10) < thd(60));
    CHECK(thd(60) < thd(99));
    // 5 kHz driven to the maximum: the 7th harmonic (35 kHz) would fold to
    // 13 kHz. First-order ADAA without oversampling keeps it near -29 dB at
    // this extreme setting; oversampling would be the next step if needed.
    Effects fx;
    fx.prepare(kRate);
    fx.configure(one(29, 99, 99, 70, 100));
    const auto out = run(fx, sine(5000, kRate, 48000, 0.5));
    const std::vector<float> body(out.l.begin() + 4800, out.l.end());
    CHECK(db(toneLevel(body, 13000, kRate) / toneLevel(body, 5000, kRate)) < -25);
}

TEST_CASE("parametric EQ and master EQ hit their gains", "[fx][eq]") {
    auto gainAt = [](const Settings& s, double f) {
        Effects fx;
        fx.prepare(kRate);
        fx.configure(s);
        const auto in = sine(f, kRate, 48000);
        const auto out = run(fx, in);
        const std::vector<float> body(out.l.begin() + 9600, out.l.end());
        return db(toneLevel(body, f, kRate) / 0.5);
    };
    const auto eq = one(31, 99, 0, 49, 100);  // low +12, mid -12, high ~0
    CHECK(gainAt(eq, 40) == Approx(12.0).margin(1.0));
    CHECK(gainAt(eq, 1500) == Approx(-12.0).margin(1.0));
    Settings m;
    m.eqHigh = 6;
    CHECK(gainAt(m, 16000) == Approx(6.0).margin(0.5));
    CHECK(gainAt(m, 100) == Approx(0.0).margin(0.2));
}

TEST_CASE("parallel routing with one side off equals that effect alone", "[fx]") {
    const auto in = sine(300, kRate, 24000);
    Settings ser = one(19, 40, 40, 40, 50);
    Effects a;
    a.prepare(kRate);
    a.configure(ser);
    const auto x = run(a, in);
    Settings par = ser;
    par.parallel = true;
    Effects b;
    b.prepare(kRate);
    b.configure(par);
    const auto y = run(b, in);
    double d = 0;
    for (std::size_t i = 0; i < in.size(); ++i) d = std::max(d, double(std::fabs(x.l[i] - y.l[i])));
    CHECK(d < 1e-6);
}

TEST_CASE("benchmark: hall + stereo chorus, one second", "[.bench]") {
    Effects fx;
    fx.prepare(48000.0);
    Settings s = one(1);
    s.slot[1] = {19, 50, 50, 50, 50};
    fx.configure(s);
    std::vector<float> l(512, 0.1f), r(512, 0.1f);
    const auto t0 = std::chrono::steady_clock::now();
    for (int b = 0; b < 94; ++b) fx.process(l.data(), r.data(), 512);
    const double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    WARN("hall + chorus: " << sec * 100.0 << " % of one core");
}

TEST_CASE("parameter A can be moved while a sound passes: no step in the output", "[fx]") {
    // the types whose first parameter used to jump: the early reflections'
    // length, the drive of exciter, overdrive and distortion, the EQ's low gain
    const auto in = sine(100.0, kRate, 3 * 48000, 0.3);
    auto jump = [](const std::vector<float>& x, std::size_t from, std::size_t to) {
        float j = 0;
        for (std::size_t i = from + 1; i < to; ++i) j = std::max(j, std::fabs(x[i] - x[i - 1]));
        return j;
    };
    for (int type : {10, 11, 12, 13, 28, 29, 30, 31}) {
        INFO(type);
        Effects fx;
        fx.prepare(kRate);
        fx.configure(one(type, 10));
        std::vector<float> l = in, r = in;
        // the move comes at the sine's crest, one second in
        const std::size_t at = 48000 + 120;
        fx.process(l.data(), r.data(), static_cast<int>(at));
        fx.configure(one(type, 90));
        for (std::size_t done = at; done < l.size(); done += 256)
            fx.process(l.data() + done, r.data() + done, static_cast<int>(std::min<std::size_t>(256, l.size() - done)));
        const float before = jump(l, 24000, at - 1), after = jump(l, 96000, l.size());
        const float during = jump(l, at - 1, at + 9600);
        CHECK(during < 1.3f * std::max(before, after) + 0.002f);
        // and it arrives: the sound after differs from the sound before
        CHECK(std::fabs(rms(std::vector<float>(l.begin() + 96000, l.end())) -
                        rms(std::vector<float>(l.begin() + 24000, l.begin() + 48000))) > 1e-4);
    }
}

TEST_CASE("limiter: below the ceiling it is a pure delay", "[fx][limiter]") {
    m100::fx::Limiter lim;
    lim.prepare(kRate);
    const int d = lim.latency();
    CHECK(d == 72);  // 1.5 ms at 48 kHz
    auto l = sine(440.0, kRate, 4800, 0.8), r = sine(660.0, kRate, 4800, 0.8);  // -1.9 dBFS: under -1
    const auto il = l, ir = r;
    lim.process(l.data(), r.data(), 4800);
    for (int i = d; i < 4800; ++i) {
        REQUIRE(l[static_cast<std::size_t>(i)] == il[static_cast<std::size_t>(i - d)]);
        REQUIRE(r[static_cast<std::size_t>(i)] == ir[static_cast<std::size_t>(i - d)]);
    }
}

TEST_CASE("limiter: peaks above the ceiling are turned down, never past it, on both channels alike", "[fx][limiter]") {
    m100::fx::Limiter lim;
    lim.prepare(kRate);
    // A sine at +6 dBFS with a single +12 dBFS spike on the right.
    auto l = sine(220.0, kRate, 48000, 2.0), r = sine(330.0, kRate, 48000, 1.0);
    r[20000] = 4.0f;
    const auto il = l, ir = r;
    lim.process(l.data(), r.data(), 48000);
    float peak = 0.0f;
    for (std::size_t i = 0; i < l.size(); ++i) peak = std::max({peak, std::abs(l[i]), std::abs(r[i])});
    CHECK(peak <= m100::fx::Limiter::kCeiling * 1.0001f);
    CHECK(peak > 0.85f);  // and it does not pump far below
    // When the spike comes out, both channels get its gain.
    const std::size_t at = 20000 + 72;
    const float gr = r[at] / ir[20000];
    CHECK(gr == Approx(m100::fx::Limiter::kCeiling / 4.0f).margin(1e-3));
    if (std::abs(il[20000]) > 0.1f) CHECK(l[at] / il[20000] == Approx(gr).margin(1e-4));
}

TEST_CASE("limiter: switched off it still delays, so the latency never changes", "[fx][limiter]") {
    m100::fx::Limiter lim;
    lim.prepare(kRate);
    lim.setOn(false);
    auto l = sine(220.0, kRate, 4800, 2.0), r = l;
    const auto in = l;
    lim.process(l.data(), r.data(), 4800);
    for (int i = lim.latency(); i < 4800; ++i)
        REQUIRE(l[static_cast<std::size_t>(i)] == in[static_cast<std::size_t>(i - lim.latency())]);
}

TEST_CASE("limiter: recovers after a peak", "[fx][limiter]") {
    m100::fx::Limiter lim;
    lim.prepare(kRate);
    std::vector<float> l(48000, 0.5f), r = l;
    l[1000] = r[1000] = 4.0f;  // one huge spike
    lim.process(l.data(), r.data(), 48000);
    CHECK(std::abs(l[1072]) <= m100::fx::Limiter::kCeiling * 1.0001f);  // the spike was limited
    CHECK(l[1100] < 0.4f);                                               // the gain then recovers slowly ...
    CHECK(lim.gain() == Approx(1.0f).margin(1e-3));                      // ... back to unity a second later
    CHECK(l[47999] == Approx(0.5f).margin(1e-3));
}

TEST_CASE("limiter: safe before prepare, non-finite input becomes silence", "[fx][limiter]") {
    m100::fx::Limiter unprepared;
    std::vector<float> l(64, 2.0f), r = l;
    unprepared.process(l.data(), r.data(), 64);  // passes through
    CHECK(l[10] == 2.0f);

    m100::fx::Limiter lim;
    lim.prepare(kRate);
    std::vector<float> a(4800, 0.5f), b = a;
    a[100] = std::numeric_limits<float>::infinity();
    b[200] = std::numeric_limits<float>::quiet_NaN();
    lim.process(a.data(), b.data(), 4800);
    for (std::size_t i = 0; i < a.size(); ++i) {
        REQUIRE(std::isfinite(a[i]));
        REQUIRE(std::isfinite(b[i]));
    }
    CHECK(a[4799] == Approx(0.5f));
}
