// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// Sampler engine: interpolation quality, anti-aliasing, pitch, loops, voices.
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>

#include <m100/engine.h>
#include <m100/waves.h>

#include "test_signals.h"

using namespace testsig;
using Catch::Approx;

namespace {
constexpr double kRate = 44100.0;
const double kCentre = std::cos(kPi / 4);  // pan law at centre
double db(double x) { return 20.0 * std::log10(std::max(x, 1e-12)); }

m100::SampleData sineSample(double freq, int n, bool loop = false) {
    m100::SampleData s;
    s.id = "sine";
    s.rate = kRate;
    s.data = sine(freq, kRate, n);
    if (loop) { s.loopStart = 0; s.loopEnd = n; }
    return s;
}
}  // namespace

TEST_CASE("sinc table: unity at DC, passes samples through at frac 0", "[engine][sinc]") {
    const auto& t = m100::Sinc::table();
    for (int c : {0, 4, 8})
        for (int ph : {0, 100, 256, 511}) {
            double sum = 0;
            for (int k = 0; k < m100::Sinc::kTaps; ++k) sum += t.row(c, ph)[k];
            CHECK(sum == Approx(1.0).margin(1e-5));
        }
    const float* r = t.row(0, 0);
    CHECK(r[m100::Sinc::kBefore] == Approx(1.0).margin(1e-6));
    CHECK(std::fabs(r[m100::Sinc::kBefore + 1]) < 1e-6);
    CHECK(m100::Sinc::indexFor(1.2) == 0);
    CHECK(m100::Sinc::indexFor(m100::Sinc::kMinCutoff) == m100::Sinc::kCutoffs - 1);
    CHECK(m100::Sinc::indexFor(0.1) == m100::Sinc::kCutoffs - 1);
    CHECK(m100::Sinc::cutoffOf(m100::Sinc::indexFor(0.8)) <= 0.8);
}

TEST_CASE("pitch: an octave up doubles the frequency, level kept", "[engine]") {
    m100::Engine e;
    e.prepare(kRate, 256);
    e.setInstrument(single(sineSample(441.0, 44100 * 2)));
    e.noteOn(72, 127);
    const auto out = render(e, 16384);
    const std::vector<float> body(out.begin() + 1024, out.end());
    CHECK(toneLevel(body, 882.0, kRate) == Approx(0.5 * kCentre).epsilon(0.01));
    CHECK(db(toneLevel(body, 441.0, kRate) / (0.5 * kCentre)) < -80);
}

TEST_CASE("interpolation: fractional pitch is clean", "[engine][sinc]") {
    // a 1 kHz sine played 3.3 semitones up: everything but the tone is noise
    m100::Engine e;
    e.prepare(kRate, 256);
    e.setInstrument(single(sineSample(1000.0, 44100 * 2)));
    e.noteOn(63, 127);  // root 60 + 3 semitones
    const auto out = render(e, 32768);
    const std::vector<float> body(out.begin() + 2048, out.end());
    const double f = 1000.0 * std::pow(2.0, 3.0 / 12.0);
    const double tone = toneLevel(body, f, kRate);
    CHECK(tone == Approx(0.5 * kCentre).epsilon(0.01));
    const double total = rms(body) * std::sqrt(2.0);
    const double residue = std::sqrt(std::max(0.0, total * total - tone * tone));
    CHECK(db(residue / tone) < -60);
}

TEST_CASE("anti-aliasing: content above the new Nyquist is removed", "[engine][sinc]") {
    // 18 kHz played a fifth up is 26.97 kHz: it must not fold back to 17.13 kHz
    m100::Engine e;
    e.prepare(kRate, 256);
    e.setInstrument(single(sineSample(18000.0, 44100 * 2)));
    e.noteOn(67, 127);
    const auto out = render(e, 32768);
    const std::vector<float> body(out.begin() + 2048, out.end());
    const double alias = kRate - 18000.0 * std::pow(2.0, 7.0 / 12.0);
    CHECK(db(toneLevel(body, alias, kRate) / (0.5 * kCentre)) < -60);
    CHECK(db(rms(body) / (0.5 * kCentre)) < -55);
}

TEST_CASE("anti-aliasing keeps the pass band", "[engine][sinc]") {
    // 8 kHz a fifth up (11.99 kHz) stays at full level
    m100::Engine e;
    e.prepare(kRate, 256);
    e.setInstrument(single(sineSample(8000.0, 44100 * 2)));
    e.noteOn(67, 127);
    const auto out = render(e, 32768);
    const std::vector<float> body(out.begin() + 2048, out.end());
    CHECK(std::fabs(db(toneLevel(body, 8000.0 * std::pow(2.0, 7.0 / 12.0), kRate) / (0.5 * kCentre))) < 0.5);
}

TEST_CASE("anti-aliasing: far up the keyboard via the mip levels", "[engine][sinc]") {
    // 5 kHz played 2.5 octaves up (37.4 kHz) is above Nyquist: silence, not an alias
    m100::Engine e;
    e.prepare(kRate, 256);
    e.setInstrument(single(sineSample(5000.0, 44100 * 2)));
    e.noteOn(90, 127);
    CHECK(e.voice(0).mipLevel() >= 2);
    const auto out = render(e, 16384);
    const std::vector<float> body(out.begin() + 1024, out.end());
    CHECK(db(rms(body) / (0.5 * kCentre)) < -40);
    // while 1 kHz at the same transposition (5.66 kHz) passes
    m100::Engine e2;
    e2.prepare(kRate, 256);
    e2.setInstrument(single(sineSample(1000.0, 44100 * 2)));
    e2.noteOn(90, 127);
    const auto o2 = render(e2, 16384);
    const std::vector<float> b2(o2.begin() + 1024, o2.end());
    CHECK(toneLevel(b2, 1000.0 * std::pow(2.0, 30.0 / 12.0), kRate) == Approx(0.5 * kCentre).epsilon(0.03));
}

TEST_CASE("one-shot ends, loop keeps playing without a click", "[engine][loop]") {
    m100::Engine e;
    e.prepare(kRate, 256);
    e.setInstrument(single(sineSample(441.0, 4410), false));
    e.noteOn(60, 127);
    render(e, 4410 + 512);
    CHECK(e.activeVoices() == 0);

    // 100 cycles of 441 Hz loop exactly; played for 10x the sample length
    m100::Engine l;
    l.prepare(kRate, 256);
    l.setInstrument(single(sineSample(441.0, 10000, true)));
    l.noteOn(60, 127);
    const auto out = render(l, 100000);
    CHECK(l.activeVoices() == 1);
    float maxStep = 0;
    for (std::size_t i = 200; i + 1 < out.size(); ++i) maxStep = std::max(maxStep, std::fabs(out[i + 1] - out[i]));
    const double ideal = 0.5 * kCentre * 2 * kPi * 441.0 / kRate;
    CHECK(maxStep < ideal * 1.05);
}

TEST_CASE("loop crossfade hides a mismatched seam", "[engine][loop]") {
    // the loop end is not a whole number of cycles: the raw seam would jump
    m100::Engine e;
    e.prepare(kRate, 256);
    m100::SampleData s = sineSample(441.0, 20000);
    s.loopStart = 5000;
    s.loopEnd = 15050;  // 100.5 cycles
    e.setInstrument(single(s));
    e.noteOn(60, 127);
    const auto out = render(e, 60000);
    float maxStep = 0;
    for (std::size_t i = 200; i + 1 < out.size(); ++i) maxStep = std::max(maxStep, std::fabs(out[i + 1] - out[i]));
    const double ideal = 0.5 * kCentre * 2 * kPi * 441.0 / kRate;
    CHECK(maxStep < ideal * 1.5);  // a hard seam would step by ~2 * amplitude
}

TEST_CASE("the crossfade of a loop that already fits does not swell", "[engine][loop]") {
    // 100 whole cycles, the loop starting inside the sample: the two sides of
    // the crossfade are the same wave in phase, and their mix must not be
    // louder than either (a swell once per loop is heard as a tremolo)
    m100::Engine e;
    e.prepare(kRate, 256);
    m100::SampleData s = sineSample(441.0, 20000);
    s.loopStart = 5000;
    s.loopEnd = 15000;
    e.setInstrument(single(s));
    e.noteOn(60, 127);
    const auto out = render(e, 60000);
    float peak = 0;
    for (std::size_t i = 200; i < out.size(); ++i) peak = std::max(peak, std::fabs(out[i]));
    CHECK(peak < 0.5 * kCentre * 1.02);

    // half a cycle off, the two sides cancel in the middle: no louder either
    s.loopEnd = 15050;
    m100::Engine f;
    f.prepare(kRate, 256);
    f.setInstrument(single(s));
    f.noteOn(60, 127);
    const auto off = render(f, 60000);
    peak = 0;
    for (std::size_t i = 200; i < off.size(); ++i) peak = std::max(peak, std::fabs(off[i]));
    CHECK(peak < 0.5 * kCentre * 1.05);
}

TEST_CASE("release fades out, sustain pedal holds", "[engine]") {
    m100::Engine e;
    e.prepare(kRate, 256);
    e.setInstrument(single(sineSample(441.0, 10000, true)));
    e.noteOn(60, 100);
    render(e, 1000);
    e.sustain(true);
    e.noteOff(60);
    render(e, 5000);
    CHECK(e.activeVoices() == 1);
    e.sustain(false);
    render(e, static_cast<int>(kRate * 0.1));
    CHECK(e.activeVoices() == 0);
}

TEST_CASE("sustain pedal with one key on two channels: nothing hangs", "[engine][mpe]") {
    m100::Engine e;
    e.prepare(kRate, 256);
    e.setInstrument(single(sineSample(441.0, 10000, true)));
    const int tail = static_cast<int>(kRate * 0.1);

    // released under the pedal on one channel, then struck on another
    e.sustain(true);
    e.noteOn(60, 100, 1);
    e.noteOff(60, 1);
    e.noteOn(60, 100, 2);
    render(e, 1000);
    CHECK(e.activeVoices() == 2);
    e.sustain(false);  // only the note whose key is up ends
    render(e, tail);
    CHECK(e.activeVoices() == 1);
    e.noteOff(60, 2);
    render(e, tail);
    CHECK(e.activeVoices() == 0);

    // the pedal must not release a key that is still down on another channel
    e.sustain(true);
    e.noteOn(60, 100, 1);
    e.noteOn(60, 100, 2);
    e.noteOff(60, 1);
    e.sustain(false);
    render(e, tail);
    CHECK(e.activeVoices() == 1);
    e.noteOff(60, 2);
    render(e, tail);
    CHECK(e.activeVoices() == 0);
}

TEST_CASE("broken tuning and bend values: no stall, no read outside the sample", "[engine][robust]") {
    const auto finite = [](const std::vector<float>& v) {
        return std::all_of(v.begin(), v.end(), [](float x) { return std::isfinite(x); });
    };
    // a loop of 48 frames (one cycle): one mip level only, so a large step
    // wraps many times per output sample
    for (const float tune : {1.0e9f, -1.0e9f, std::numeric_limits<float>::quiet_NaN(),
                             std::numeric_limits<float>::infinity()}) {
        auto inst = single(sineSample(kRate / 48.0, 48, true));
        inst->zones[0].tuneCents = tune;
        m100::Engine e;
        e.prepare(kRate, 256);
        e.setInstrument(inst);
        e.noteOn(60, 100);
        const auto t0 = std::chrono::steady_clock::now();
        const auto out = render(e, 4096);
        const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        CHECK(finite(out));
        CHECK(seconds < 1.0);
    }
    m100::Engine e;
    e.prepare(kRate, 256);
    e.setInstrument(single(sineSample(441.0, 10000, true)));
    e.noteOn(60, 100);
    e.pitchBend(1.0e6);  // 2^(1e6/12) overflows to infinity
    CHECK(finite(render(e, 4096)));
    CHECK(e.activeVoices() == 1);
}

TEST_CASE("voice allocation: 64 voices, the oldest is stolen", "[engine]") {
    m100::Engine e;
    e.prepare(kRate, 256);
    e.setInstrument(single(sineSample(441.0, 10000, true)));
    for (int n = 0; n < 70; ++n) e.noteOn(20 + n, 100);
    CHECK(e.activeVoices() == m100::Engine::kMaxVoices);
    bool hasFirst = false, hasLast = false;
    for (int i = 0; i < m100::Engine::kPool; ++i) {
        const auto& v = e.voice(i);
        if (!v.active() || v.fading()) continue;
        hasFirst |= v.note() == 20;
        hasLast |= v.note() == 89;
    }
    CHECK_FALSE(hasFirst);
    CHECK(hasLast);
}

TEST_CASE("zones: key and velocity ranges, layers", "[engine]") {
    auto inst = std::make_shared<m100::Instrument>();
    inst->samples.emplace_back(sineSample(441.0, 10000, true));
    m100::Zone lo; lo.hiKey = 59;
    m100::Zone hi; hi.loKey = 60; hi.hiVel = 63;
    m100::Zone hiLoud; hiLoud.loKey = 60; hiLoud.loVel = 64;
    m100::Zone layer; layer.loKey = 60;
    inst->zones = {lo, hi, hiLoud, layer};
    m100::Engine e;
    e.prepare(kRate, 256);
    e.setInstrument(inst);
    e.noteOn(40, 100);
    CHECK(e.activeVoices() == 1);
    e.noteOn(70, 30);
    CHECK(e.activeVoices() == 3);  // hi + layer
    e.noteOn(71, 120);
    CHECK(e.activeVoices() == 5);  // hiLoud + layer
}

TEST_CASE("init sound plays across the keyboard", "[engine]") {
    m100::Engine e;
    e.prepare(48000.0, 256);
    e.setInstrument(m100::waves::initInstrument());
    for (int n : {24, 60, 108}) {
        e.noteOn(n, 100);
        const auto out = render(e, 4800);
        CHECK(rms(out, 480) > 0.01);
        float peak = 0;
        for (float v : out) peak = std::max(peak, std::fabs(v));
        CHECK(peak < 1.0f);
        e.allNotesOff();
        render(e, 4800);
    }
}

TEST_CASE("mip levels keep the loop periodic", "[engine][loop]") {
    m100::PreparedSample p(sineSample(441.0, 10000 * 4, true));
    REQUIRE(p.levels() >= 3);
    for (int L = 1; L < p.levels(); ++L) {
        const auto& lv = p.level(L);
        CHECK(lv.loopLength * (1 << L) == 40000);
        // across the seam the signal continues as a sine (no jump)
        const float a = lv.at(lv.frames - 1)[0], b = lv.at(lv.loopStart)[0];
        const double stepMax = 0.5 * 2 * kPi * 441.0 * (1 << L) / kRate;
        CHECK(std::fabs(b - a) < stepMax * 1.2);
    }
}

TEST_CASE("benchmark: 64 voices, one second", "[.bench]") {
    m100::Engine e;
    e.prepare(48000.0, 512);
    e.setInstrument(m100::waves::initInstrument());
    for (int n = 0; n < 64; ++n) e.noteOn(30 + n, 100);
    const auto t0 = std::chrono::steady_clock::now();
    render(e, 48000, 512);
    const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    WARN("64 voices: " << s * 100.0 << " % of one core");
}
