// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// Wave sequence: OSC 1 steps through multisounds with crossfades.
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>

#include <m100/engine.h>

#include "test_signals.h"

using namespace testsig;

namespace {
constexpr double kRate = 48000.0;
constexpr double kC4 = 261.6255653;
constexpr int kWaves = 4;

double db(double x) { return 20.0 * std::log10(std::max(x, 1e-12)); }

m100::SampleData tone(double freq, bool loop) {
    m100::SampleData s;
    s.rate = kRate;
    const int n = static_cast<int>(kRate / freq * (loop ? 400 : 60) + 0.5);
    s.data = sine(freq, kRate, n);
    if (loop) {
        s.loopStart = 0;
        s.loopEnd = n;
    }
    return s;
}

// Multisound k at key 60: a sine on harmonic k + 1 of C4, so a spectrum
// tells which step sounds. Multisound 4 is a short one-shot (harmonic 5).
m100::Engine engine(const m100::Program& p) {
    std::vector<std::shared_ptr<const m100::Instrument>> lib;
    for (int k = 0; k < kWaves; ++k) lib.push_back(single(tone(kC4 * (k + 1), true)));
    lib.push_back(single(tone(kC4 * 5, false), false));
    m100::Engine e;
    e.prepare(kRate, 256);
    e.setLibrary(std::move(lib));
    e.setProgram(p);
    return e;
}

m100::Program seq(int steps, int duration, int xfade, m100::SeqMode mode = m100::SeqMode::Forward) {
    m100::Program p;
    p.seq.on = true;
    p.seq.steps = steps;
    p.seq.mode = mode;
    for (int k = 0; k < m100::WaveSeq::kSteps; ++k)
        p.seq.step[static_cast<std::size_t>(k)] = {k % kWaves, duration, xfade};
    return p;
}

// The multisound that sounds around `seconds` (strongest harmonic in a
// window of 2048 frames).
int waveAt(const std::vector<float>& x, double seconds) {
    const auto mid = static_cast<std::ptrdiff_t>(seconds * kRate);
    const std::vector<float> w(x.begin() + mid - 1024, x.begin() + mid + 1024);
    int best = 0;
    double level = 0;
    for (int k = 0; k < 5; ++k) {
        const double l = toneLevel(w, kC4 * (k + 1), kRate);
        if (l > level) { level = l; best = k; }
    }
    return best;
}

float maxJump(const std::vector<float>& x) {
    float j = 0;
    for (std::size_t i = 1; i < x.size(); ++i) j = std::max(j, std::fabs(x[i] - x[i - 1]));
    return j;
}

bool finite(const std::vector<float>& x) {
    return std::all_of(x.begin(), x.end(), [](float v) { return std::isfinite(v); });
}
}  // namespace

TEST_CASE("the steps follow one another at their times and start over", "[waveseq]") {
    auto p = seq(3, 30, 0);
    p.seq.step[1].duration = 40;
    const double d0 = m100::curves::seqSeconds(30), d1 = m100::curves::seqSeconds(40);
    auto e = engine(p);
    e.noteOn(60, 100);
    CHECK(e.activeVoices() == 1);
    const auto x = render(e, static_cast<int>((2 * d0 + d1 + d0) * kRate) + 4096);
    CHECK(waveAt(x, d0 / 2) == 0);
    CHECK(waveAt(x, d0 + d1 / 2) == 1);
    CHECK(waveAt(x, d0 + d1 + d0 / 2) == 2);
    CHECK(waveAt(x, 2 * d0 + d1 + d0 / 2) == 0);
    // close to the boundaries too: the times do not drift
    CHECK(waveAt(x, d0 + d1 - 0.03) == 1);
    CHECK(waveAt(x, d0 + d1 + 0.03) == 2);
    CHECK(waveAt(x, 2 * d0 + d1 - 0.03) == 2);
    CHECK(waveAt(x, 2 * d0 + d1 + 0.03) == 0);
}

TEST_CASE("a step change does not click, a full crossfade keeps the level", "[waveseq]") {
    m100::Program plain;
    plain.osc1.multisound = 3;  // the highest wave: the steepest steady signal
    auto ref = engine(plain);
    ref.noteOn(60, 100);
    const auto steady = render(ref, 24000);
    const float slope = maxJump({steady.begin() + 4800, steady.end()});
    const double level = rms(steady, 4800);

    for (int xfade : {0, 50, 99}) {
        INFO(xfade);
        auto e = engine(seq(4, 30, xfade));
        e.noteOn(60, 100);
        const auto x = render(e, 48000);
        CHECK(finite(x));
        CHECK(maxJump({x.begin() + 4800, x.end()}) < 1.6f * slope);
        if (xfade == 99) {
            // always in a fade between two different sines: equal power
            for (int w = 0; w < 16; ++w) {
                const std::vector<float> part(x.begin() + 4800 + w * 2400, x.begin() + 4800 + (w + 1) * 2400);
                CHECK(std::fabs(db(rms(part)) - db(level)) < 1.0);
            }
        }
    }
}

TEST_CASE("ping-pong turns at the ends, once stays on the last step", "[waveseq]") {
    const double d = m100::curves::seqSeconds(25);
    {
        auto e = engine(seq(3, 25, 0, m100::SeqMode::PingPong));
        e.noteOn(60, 100);
        const auto x = render(e, static_cast<int>(7 * d * kRate) + 4096);
        const int want[7] = {0, 1, 2, 1, 0, 1, 2};
        for (int k = 0; k < 7; ++k) {
            INFO(k);
            CHECK(waveAt(x, (k + 0.5) * d) == want[k]);
        }
    }
    {
        auto e = engine(seq(3, 25, 0, m100::SeqMode::Once));
        e.noteOn(60, 100);
        const auto x = render(e, static_cast<int>(7 * d * kRate) + 4096);
        const int want[7] = {0, 1, 2, 2, 2, 2, 2};
        for (int k = 0; k < 7; ++k) {
            INFO(k);
            CHECK(waveAt(x, (k + 0.5) * d) == want[k]);
        }
        CHECK(e.activeVoices() == 1);
    }
}

TEST_CASE("tempo: a step lasts its number of sixteenth notes", "[waveseq]") {
    auto p = seq(2, 4, 0);  // a quarter note each
    p.seq.sync = true;
    for (double bpm : {120.0, 60.0}) {
        INFO(bpm);
        const double quarter = 60.0 / bpm;
        auto e = engine(p);
        e.tempo(bpm);
        e.noteOn(60, 100);
        const auto x = render(e, static_cast<int>(3 * quarter * kRate) + 4096);
        CHECK(waveAt(x, quarter - 0.04) == 0);
        CHECK(waveAt(x, quarter + 0.04) == 1);
        CHECK(waveAt(x, 2 * quarter - 0.04) == 1);
        CHECK(waveAt(x, 2 * quarter + 0.04) == 0);
    }
}

TEST_CASE("destination Seq Rate: the mod wheel speeds the sequence up", "[waveseq]") {
    auto p = seq(2, 50, 0);
    p.modWheelPitch = 0;
    p.mod.slot[0] = {m100::ModSource::ModWheel, m100::ModDest::SeqRate, 99};
    const double d = m100::curves::seqSeconds(50);
    auto e = engine(p);
    e.modWheel(1.0);  // eight times as fast
    e.noteOn(60, 100);
    const auto x = render(e, static_cast<int>(d * kRate));
    for (int k = 0; k < 6; ++k) {
        INFO(k);
        CHECK(waveAt(x, (k + 0.5) * d / 8) == k % 2);
    }
}

TEST_CASE("steps without a sample are left out; none at all plays nothing", "[waveseq]") {
    auto p = seq(3, 25, 0);
    p.seq.step[1].multisound = 77;  // not in the library
    const double d = m100::curves::seqSeconds(25);
    auto e = engine(p);
    e.noteOn(60, 100);
    const auto x = render(e, static_cast<int>(3 * d * kRate) + 4096);
    CHECK(waveAt(x, 0.5 * d) == 0);
    CHECK(waveAt(x, 1.5 * d) == 2);
    CHECK(waveAt(x, 2.5 * d) == 0);

    for (auto& s : p.seq.step) s.multisound = 77;
    auto none = engine(p);
    none.noteOn(60, 100);
    CHECK(none.activeVoices() == 0);
}

TEST_CASE("a sequence of one-shots played once ends the voice", "[waveseq]") {
    auto p = seq(2, 10, 0, m100::SeqMode::Once);
    p.seq.step[0].multisound = 4;
    p.seq.step[1].multisound = 4;
    auto e = engine(p);
    e.noteOn(60, 100);
    const auto x = render(e, 24000);
    CHECK(finite(x));
    CHECK(rms(x, 0) > 1e-3);
    CHECK(e.activeVoices() == 0);
}

TEST_CASE("release and voice stealing in the middle of a fade", "[waveseq]") {
    auto p = seq(4, 20, 99);
    p.ampEg.releaseTime = 30;
    auto e = engine(p);
    e.noteOn(60, 100);
    auto x = render(e, 6000);
    e.noteOff(60);
    const auto tail = render(e, 48000);
    x.insert(x.end(), tail.begin(), tail.end());
    CHECK(finite(x));
    CHECK(maxJump(x) < 0.2f);
    CHECK(e.activeVoices() == 0);

    // more notes than voices, all of them fading between steps
    auto many = engine(p);
    for (int n = 0; n < 127; ++n) {
        many.noteOn(n, 100);
        const auto part = render(many, 300);
        REQUIRE(finite(part));
    }
    CHECK(many.activeVoices() <= m100::Engine::kMaxVoices);
}

TEST_CASE("a sequence as the carrier of X-Mod, and beside OSC 2", "[waveseq]") {
    for (auto mode : {m100::XmodMode::Mix, m100::XmodMode::Ring, m100::XmodMode::PM}) {
        auto p = seq(4, 20, 50);
        p.mode = m100::OscMode::Double;
        p.xmodMode = mode;
        p.xmodDepth = 80;
        p.osc2Interval = 7;
        auto e = engine(p);
        e.pitchBend(7.0);
        for (int note : {24, 60, 100}) e.noteOn(note, 110);
        CHECK(e.activeVoices() == (mode == m100::XmodMode::Mix ? 6 : 3));
        const auto x = render(e, 48000);
        CHECK(finite(x));
        float peak = 0;
        for (float v : x) peak = std::max(peak, std::fabs(v));
        CHECK(peak < 4.0f);
        CHECK(rms(x, 4800) > 0.01);
    }
}

TEST_CASE("Drum programs ignore the sequence", "[waveseq]") {
    auto p = seq(3, 20, 0);
    p.mode = m100::OscMode::Drum;
    p.osc1.multisound = 4;
    const double d = m100::curves::seqSeconds(20);
    auto e = engine(p);
    e.noteOn(60, 100);
    const auto x = render(e, static_cast<int>(d * kRate));
    CHECK(waveAt(x, 0.03) == 4);
}
