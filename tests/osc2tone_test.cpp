// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// OSC 2's own filter and amplifier envelope (Double, Mix): switched on, OSC 2
// no longer shares OSC 1's VDF and VDA EG.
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

// One clean looped sine with root key 60; OSC 2 an octave up, so the two
// oscillators are the partials f and 2f of the output.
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

m100::Program twoOscs() {
    m100::Program p;
    p.mode = m100::OscMode::Double;
    p.osc2Interval = 12;
    return p;
}

struct Levels {
    double osc1, osc2;
};
Levels at(const std::vector<float>& x, double seconds) {
    const auto mid = static_cast<std::ptrdiff_t>(seconds * kRate);
    const std::vector<float> w(x.begin() + mid - 2048, x.begin() + mid + 2048);
    return {toneLevel(w, kC4, kRate), toneLevel(w, 2 * kC4, kRate)};
}
}  // namespace

TEST_CASE("OSC 2's own filter closes on OSC 2 alone", "[osc2tone]") {
    auto p = twoOscs();
    p.osc2Tone.filterMode = m100::FilterMode::LP24;
    p.osc2Tone.cutoff = 25;  // far below 2f

    auto shared = engine(p);  // own is off: the settings are ignored
    shared.noteOn(60, 100);
    const auto a = at(render(shared, 24000), 0.25);
    CHECK(std::fabs(db(a.osc2) - db(a.osc1)) < 1.0);

    p.osc2Tone.own = true;
    auto own = engine(p);
    own.noteOn(60, 100);
    const auto b = at(render(own, 24000), 0.25);
    CHECK(std::fabs(db(b.osc1) - db(a.osc1)) < 0.5);  // OSC 1 as before
    CHECK(db(b.osc2) - db(a.osc2) < -30);
}

TEST_CASE("OSC 1's filter no longer touches OSC 2", "[osc2tone]") {
    auto p = twoOscs();
    p.filterMode = m100::FilterMode::LP24;
    p.cutoff = 25;
    p.osc2Tone.own = true;  // OSC 2's filter is open (its defaults)
    auto e = engine(p);
    e.noteOn(60, 100);
    const auto l = at(render(e, 24000), 0.25);
    CHECK(db(l.osc2) - db(l.osc1) > 20);
}

TEST_CASE("OSC 2's own filter EG and resonance", "[osc2tone]") {
    auto p = twoOscs();
    p.osc2Tone.own = true;
    p.osc2Tone.filterMode = m100::FilterMode::LP24;
    p.osc2Tone.cutoff = 25;
    p.osc2Tone.filterEgIntensity = 99;
    p.osc2Tone.filterEg = {0, 0, 99, 40, 0, 0, 0, 20, 0};  // opens at once, closes
    auto e = engine(p);
    e.noteOn(60, 100);
    const auto x = render(e, 96000);
    const auto early = at(x, 0.06), late = at(x, 1.8);
    CHECK(db(early.osc2) - db(late.osc2) > 25);
    CHECK(std::fabs(db(early.osc1) - db(late.osc1)) < 0.5);
}

TEST_CASE("OSC 2's own amp EG: it fades while OSC 1 holds", "[osc2tone]") {
    auto p = twoOscs();
    p.osc2Tone.own = true;
    p.osc2Tone.ampEg = {0, 0, 99, 55, 0, 0, 0, 20, 0};  // a pluck
    auto e = engine(p);
    e.noteOn(60, 100);
    CHECK(e.activeVoices() == 2);
    const auto x = render(e, 96000);
    const auto early = at(x, 0.05), late = at(x, 1.8);
    CHECK(db(early.osc2) - db(early.osc1) > -20);
    CHECK(db(late.osc2) - db(early.osc2) < -40);
    CHECK(std::fabs(db(early.osc1) - db(late.osc1)) < 0.5);
    e.noteOff(60);
    render(e, 48000);
    CHECK(e.activeVoices() == 0);
}

TEST_CASE("with X-Mod there is no OSC 2 voice and the own settings do nothing", "[osc2tone]") {
    auto p = twoOscs();
    p.xmodMode = m100::XmodMode::Ring;
    p.xmodDepth = 60;
    auto a = engine(p);
    a.noteOn(60, 100);
    const auto x = render(a, 12000);
    p.osc2Tone.own = true;
    p.osc2Tone.filterMode = m100::FilterMode::LP24;
    p.osc2Tone.cutoff = 10;
    p.osc2Tone.ampEg = {0, 0, 99, 20, 0, 0, 0, 20, 0};
    auto b = engine(p);
    b.noteOn(60, 100);
    CHECK(render(b, 12000) == x);
}
