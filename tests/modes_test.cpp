// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// M3: built-in waves and kit, Double and Drum modes, voice stealing,
// mip-level changes under pitch modulation.
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>

#include <m100/engine.h>
#include <m100/waves.h>

#include "test_signals.h"

using namespace testsig;
using Catch::Approx;

namespace {
constexpr double kRate = 48000.0;
double db(double x) { return 20.0 * std::log10(std::max(x, 1e-12)); }

m100::Engine withBuiltIns(const m100::Program& p) {
    m100::Engine e;
    e.prepare(kRate, 256);
    e.setLibrary(m100::waves::builtIns());
    e.setProgram(p);
    return e;
}

int indexOf(const char* name) {
    const auto n = m100::waves::builtInNames();
    return static_cast<int>(std::find(n.begin(), n.end(), name) - n.begin());
}

m100::SampleData loopedSine(double freq) {
    m100::SampleData s;
    s.rate = kRate;
    const int n = static_cast<int>(kRate / freq * 200 + 0.5);
    s.data = sine(freq, kRate, n);
    s.loopStart = 0;
    s.loopEnd = n;
    return s;
}
}  // namespace

TEST_CASE("every built-in wave plays in tune, clean and below clipping", "[waves]") {
    const auto names = m100::waves::builtInNames();
    for (std::size_t w = 0; w + 1 < names.size(); ++w) {
        INFO(names[w]);
        m100::Program p;
        p.osc1.multisound = static_cast<int>(w);
        for (int note : {33, 59, 60, 69, 96}) {
            INFO(note);
            auto e = withBuiltIns(p);
            e.noteOn(note, 127);
            const auto out = render(e, 9600);
            const std::vector<float> body(out.begin() + 1200, out.end());
            float peak = 0;
            for (float v : body) peak = std::max(peak, std::fabs(v));
            CHECK(peak < 0.9f);
            CHECK(rms(body) > 0.01);
            // the fundamental is present for all but the drawbar organs that skip it
            const double f0 = 440.0 * std::pow(2.0, (note - 69) / 12.0);
            const bool hasFundamental = names[w].rfind("Organ Perc", 0) != 0;
            if (hasFundamental) CHECK(toneLevel(body, f0, kRate) > 0.01);
        }
    }
}

TEST_CASE("waves stay band-limited at the top of the keyboard", "[waves]") {
    // a 2 kHz saw note: nothing between the harmonics (aliases) above -50 dB
    m100::Program p;
    p.osc1.multisound = indexOf("Saw");
    auto e = withBuiltIns(p);
    const int note = 95;  // 1975.5 Hz
    e.noteOn(note, 127);
    const auto out = render(e, 32768);
    const std::vector<float> body(out.begin() + 4096, out.end());
    const double f0 = 440.0 * std::pow(2.0, (note - 69) / 12.0);
    const double fund = toneLevel(body, f0, kRate);
    double worst = 0;
    for (double f = 300; f < 20000; f += 97.3) {
        const double k = f / f0;
        if (std::fabs(k - std::round(k)) < 0.15) continue;  // skip the harmonics
        worst = std::max(worst, toneLevel(body, f, kRate));
    }
    CHECK(db(worst / fund) < -50);
}

TEST_CASE("synth kit: each key its own one-shot sound, ignoring key release", "[drum]") {
    m100::Program p;
    p.mode = m100::OscMode::Drum;
    p.osc1.multisound = indexOf("Synth Kit");
    auto e = withBuiltIns(p);
    for (int key : {36, 38, 39, 42, 46, 49}) {
        e.noteOn(key, 120);
        e.noteOff(key);
        const auto out = render(e, 2400);
        CHECK(rms(out) > 0.01);
        CHECK(e.activeVoices() == 1);
        render(e, static_cast<int>(kRate * 6));
        CHECK(e.activeVoices() == 0);
    }
    e.noteOn(37, 120);  // no drum there
    CHECK(e.activeVoices() == 0);
}

TEST_CASE("double mode: OSC 2 interval, detune and level", "[double]") {
    m100::Program p;
    p.mode = m100::OscMode::Double;
    p.osc2Interval = 7;
    p.osc2.level = 70;
    m100::Engine e;
    e.prepare(kRate, 256);
    e.setInstrument(single(loopedSine(480.0)));
    e.setProgram(p);
    e.noteOn(60, 127);
    CHECK(e.activeVoices() == 2);
    const auto out = render(e, 32768);
    const std::vector<float> body(out.begin() + 2048, out.end());
    const double a = toneLevel(body, 480.0, kRate);
    const double b = toneLevel(body, 480.0 * std::pow(2.0, 7.0 / 12.0), kRate);
    CHECK(db(b / a) == Approx(db(m100::curves::ampGain(70))).margin(0.3));

    // detune: OSC 2 steps differ by the cents
    p.osc2Interval = 0;
    p.osc2Detune = 10;
    e.setProgram(p);
    e.allNotesOff();
    render(e, 9600);
    e.noteOn(60, 127);
    render(e, 64);
    double s1 = 0, s2 = 0;
    for (int i = 0; i < m100::Engine::kPool; ++i)
        if (e.voice(i).active()) (s1 == 0 ? s1 : s2) = e.voice(i).step() * std::ldexp(1.0, e.voice(i).mipLevel());
    CHECK(s2 / s1 == Approx(std::pow(2.0, 10.0 / 1200.0)).epsilon(1e-9));
}

TEST_CASE("double mode: OSC 2 delay starts it later; a short note never sounds it", "[double]") {
    m100::Program p;
    p.mode = m100::OscMode::Double;
    p.osc1.level = 0;  // only OSC 2 audible
    p.osc2Delay = 60;
    const double d = m100::curves::egSeconds(60);
    m100::Engine e;
    e.prepare(kRate, 256);
    e.setInstrument(single(loopedSine(480.0)));
    e.setProgram(p);
    e.noteOn(60, 127);
    const auto out = render(e, static_cast<int>((d + 0.1) * kRate));
    const auto at = static_cast<std::size_t>(d * kRate);
    CHECK(rms(std::vector<float>(out.begin(), out.begin() + static_cast<long>(at) - 64)) < 1e-6);
    CHECK(rms(std::vector<float>(out.begin() + static_cast<long>(at) + 480, out.end())) > 0.05);

    e.allNotesOff();
    render(e, 48000);
    e.noteOn(60, 127);
    render(e, 480);
    e.noteOff(60);
    const auto later = render(e, static_cast<int>((d + 0.1) * kRate));
    CHECK(rms(later) < 1e-6);
    CHECK(e.activeVoices() == 0);
}

TEST_CASE("stolen voices fade instead of clicking", "[engine]") {
    m100::Engine e;
    e.prepare(kRate, 256);
    e.setInstrument(single(loopedSine(480.0)));
    for (int n = 0; n < m100::Engine::kMaxVoices; ++n) e.noteOn(40 + n % 40, 100);
    render(e, 4800);
    // the next note steals: the output may not jump by more than the
    // steepest slope of the sum of all voices
    std::vector<float> before = render(e, 64);
    e.noteOn(100, 100);
    std::vector<float> after = render(e, 1024);
    CHECK(e.activeVoices() == m100::Engine::kMaxVoices);
    float jump = std::fabs(after[0] - before.back());
    float typical = 0;
    for (std::size_t i = 1; i < before.size(); ++i) typical = std::max(typical, std::fabs(before[i] - before[i - 1]));
    CHECK(jump <= typical * 1.5f + 1e-4f);
}

TEST_CASE("pitch modulation moves through the mip levels without aliasing", "[engine]") {
    // a pitch EG sweeping three octaves up keeps the output band-limited
    m100::Program p;
    p.pitchEg = m100::EgParams{0, 70, 99, 0, 99, 0, 99, 0, 0};
    p.pitchEgIntensity = 99;  // +1 octave ... use the bend for the rest
    m100::Engine e;
    e.prepare(kRate, 256);
    e.setInstrument(single(loopedSine(6000.0)));
    e.setProgram(p);
    e.pitchBend(24.0);  // +2 octaves from the start
    e.noteOn(60, 127);
    render(e, 64);
    const int startLevel = e.voice(0).mipLevel();
    render(e, static_cast<int>(kRate * (m100::curves::egSeconds(70) + 0.05)));
    CHECK(e.voice(0).mipLevel() > startLevel);
    // 6 kHz x 8 = 48 kHz: above Nyquist, must be (nearly) silent
    const auto out = render(e, 8192);
    CHECK(db(rms(out) / 0.35) < -40);
}

