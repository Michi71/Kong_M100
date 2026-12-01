// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// Built-in sources, computed at start-up (no audio data in the repository):
//
//  - waves: additive single-cycle waves. Each is a multisound of two zones,
//    a 2048-frame period below C4 and a 256-frame period from C4 up, so a
//    note never lacks the harmonics up to its Nyquist and the mip levels
//    keep the transposition up within reach of the interpolator.
//  - a synthesized drum kit (kick, snare, clap, hats, toms, cymbal) on the
//    General MIDI keys, one-shot zones that play at their own pitch.
//
// The harmonic recipes are drawn up here for this project; none copies an
// instrument's wave.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "m100/instrument.h"
#include "m100/sinc.h"

namespace m100::waves {

constexpr double kRate = 44100.0;

// One looped sample of `cycles` periods of `period` frames; harmonic h gets
// amplitude amp(h) and phase phase(h). Normalised to a 0.5 peak.
inline SampleData additive(const std::string& id, int period, int cycles, const std::function<double(int)>& amp,
                           const std::function<double(int)>& phase = [](int) { return 0.0; }) {
    SampleData s;
    s.id = id;
    s.rate = kRate;
    const int n = period * cycles;
    std::vector<double> one(static_cast<std::size_t>(period), 0.0);
    for (int h = 1; 2 * h < period; ++h) {
        const double a = amp(h);
        if (a == 0.0) continue;
        const double ph = phase(h);
        for (int i = 0; i < period; ++i)
            one[static_cast<std::size_t>(i)] += a * std::sin(2.0 * Sinc::kPi * h * i / period + ph);
    }
    double peak = 0.0;
    for (double v : one) peak = std::max(peak, std::fabs(v));
    s.data.resize(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i)
        s.data[static_cast<std::size_t>(i)] = static_cast<float>(0.5 * one[static_cast<std::size_t>(i % period)] / (peak > 0 ? peak : 1));
    s.loopStart = 0;
    s.loopEnd = n;
    return s;
}

inline float rootOf(int period) { return static_cast<float>(69.0 + 12.0 * std::log2(kRate / period / 440.0)); }

struct WaveRecipe {
    const char* name;
    std::function<double(int)> amp;
    std::function<double(int)> phase;
};

inline const std::vector<WaveRecipe>& recipes() {
    static const std::vector<WaveRecipe> r = [] {
        auto zero = [](int) { return 0.0; };
        std::vector<WaveRecipe> v;
        v.push_back({"Saw", [](int h) { return 1.0 / h * std::exp(-h / 400.0); }, zero});
        v.push_back({"Soft Saw", [](int h) { return 1.0 / h * std::exp(-h / 24.0); }, zero});
        v.push_back({"Square", [](int h) { return h % 2 ? 1.0 / h * std::exp(-h / 400.0) : 0.0; }, zero});
        v.push_back({"Pulse 25%", [](int h) { return std::sin(Sinc::kPi * h * 0.25) / h * std::exp(-h / 400.0); }, zero});
        v.push_back({"Pulse 10%", [](int h) { return std::sin(Sinc::kPi * h * 0.1) / h * std::exp(-h / 400.0); }, zero});
        v.push_back({"Triangle", [](int h) { return h % 2 ? 1.0 / (h * h) * ((h / 2) % 2 ? -1.0 : 1.0) : 0.0; }, zero});
        v.push_back({"Sine", [](int h) { return h == 1 ? 1.0 : 0.0; }, zero});
        // drawbar-style organs: 16' 5 1/3' 8' 4' 2 2/3' 2' 1 3/5' 1 1/3' 1' -> harmonics of the 16'
        auto drawbars = [](std::array<int, 9> d) {
            return [d](int h) {
                static const int harm[9] = {1, 3, 2, 4, 6, 8, 10, 12, 16};
                double a = 0;
                for (int i = 0; i < 9; ++i)
                    if (harm[i] == h) a += d[static_cast<std::size_t>(i)] / 8.0;
                return a;
            };
        };
        v.push_back({"Organ Full", drawbars({8, 8, 8, 8, 8, 8, 8, 8, 8}), zero});
        v.push_back({"Organ Jazz", drawbars({8, 8, 8, 0, 0, 0, 0, 0, 0}), zero});
        v.push_back({"Organ Perc", drawbars({0, 0, 8, 8, 6, 0, 0, 0, 4}), zero});
        // formant-weighted series: vowel-like and brassy colours
        auto formants = [](std::vector<std::pair<double, double>> f, double tilt) {
            return [f, tilt](int h) {
                double a = std::pow(static_cast<double>(h), -tilt);
                double boost = 0;
                for (auto [centre, width] : f) boost += std::exp(-0.5 * std::pow((h - centre) / width, 2.0));
                return a * (0.15 + boost);
            };
        };
        v.push_back({"Vox Ah", formants({{3.5, 1.2}, {6.0, 1.5}, {13.0, 2.5}}, 0.6), zero});
        v.push_back({"Vox Oo", formants({{1.5, 0.8}, {4.0, 1.0}}, 1.2), zero});
        v.push_back({"Brassy", formants({{5.0, 3.0}, {10.0, 4.0}}, 0.8), zero});
        v.push_back({"Hollow", [](int h) { return (h % 2 ? 1.0 : 0.15) * std::exp(-h / 12.0); }, zero});
        v.push_back({"Digital", [](int h) {
                         const bool lit = h == 1 || h == 5 || h == 7 || h == 11 || h == 16 || h == 23 || h == 31;
                         return lit ? 1.0 / std::sqrt(static_cast<double>(h)) : 0.0;
                     }, zero});
        v.push_back({"Bell Harm", [](int h) {
                         return h == 1 ? 1.0 : h == 3 ? 0.6 : h == 5 ? 0.5 : h == 8 ? 0.4 : h == 12 ? 0.3 : 0.0;
                     }, zero});
        return v;
    }();
    return r;
}

inline std::shared_ptr<const Instrument> wave(std::size_t index) {
    const auto& r = recipes()[index];
    auto inst = std::make_shared<Instrument>();
    inst->name = r.name;
    inst->samples.emplace_back(additive(std::string(r.name) + " low", 2048, 4, r.amp, r.phase));
    inst->samples.emplace_back(additive(std::string(r.name) + " high", 256, 32, r.amp, r.phase));
    Zone lo;
    lo.sample = 0;
    lo.hiKey = 59;
    lo.rootKey = rootOf(2048);
    lo.gainDb = -6.0f;
    Zone hi = lo;
    hi.sample = 1;
    hi.loKey = 60;
    hi.hiKey = 127;
    hi.rootKey = rootOf(256);
    inst->zones = {lo, hi};
    return inst;
}

// The sound the plugin starts with.
inline std::shared_ptr<const Instrument> initInstrument() { return wave(1); }

// ---- drums -------------------------------------------------------------

namespace detail {

struct Noise {
    std::uint32_t s = 0x9E3779B9u;
    double next() {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        return (s & 0xFFFFFF) / static_cast<double>(0x7FFFFF) - 1.0;
    }
};

// One-pole low/high-pass helpers for shaping noise.
struct OnePole {
    double a = 0, z = 0;
    void lowpass(double hz) { a = std::exp(-2.0 * Sinc::kPi * hz / kRate); }
    double lp(double x) { z = (1 - a) * x + a * z; return z; }
    double hp(double x) { return x - lp(x); }
};

inline SampleData finish(const std::string& id, std::vector<double> d) {
    double peak = 0;
    for (double v : d) peak = std::max(peak, std::fabs(v));
    SampleData s;
    s.id = id;
    s.rate = kRate;
    s.data.resize(d.size());
    for (std::size_t i = 0; i < d.size(); ++i) s.data[i] = static_cast<float>(0.7 * d[i] / (peak > 0 ? peak : 1));
    return s;
}

inline SampleData kick() {
    const int n = static_cast<int>(0.5 * kRate);
    std::vector<double> d(static_cast<std::size_t>(n));
    double ph = 0;
    for (int i = 0; i < n; ++i) {
        const double t = i / kRate;
        const double f = 48.0 + 160.0 * std::exp(-t / 0.03);
        ph += 2 * Sinc::kPi * f / kRate;
        d[static_cast<std::size_t>(i)] = std::sin(ph) * std::exp(-t / 0.16) + 0.3 * std::exp(-t / 0.002) * std::sin(ph * 7);
    }
    return finish("kick", d);
}

inline SampleData snare() {
    const int n = static_cast<int>(0.35 * kRate);
    std::vector<double> d(static_cast<std::size_t>(n));
    Noise r;
    OnePole hp;
    hp.lowpass(1500);
    double ph1 = 0, ph2 = 0;
    for (int i = 0; i < n; ++i) {
        const double t = i / kRate;
        ph1 += 2 * Sinc::kPi * 185.0 / kRate;
        ph2 += 2 * Sinc::kPi * 330.0 / kRate;
        const double body = (std::sin(ph1) + 0.6 * std::sin(ph2)) * std::exp(-t / 0.05);
        const double rattle = hp.hp(r.next()) * std::exp(-t / 0.09);
        d[static_cast<std::size_t>(i)] = 0.7 * body + rattle;
    }
    return finish("snare", d);
}

inline SampleData clap() {
    const int n = static_cast<int>(0.3 * kRate);
    std::vector<double> d(static_cast<std::size_t>(n));
    Noise r;
    OnePole lp, hp;
    lp.lowpass(3500);
    hp.lowpass(700);
    for (int i = 0; i < n; ++i) {
        const double t = i / kRate;
        double env = std::exp(-t / 0.06);
        for (double burst : {0.0, 0.011, 0.022})
            if (t >= burst && t < burst + 0.01) env = std::max(env, std::exp(-(t - burst) / 0.003));
        d[static_cast<std::size_t>(i)] = hp.hp(lp.lp(r.next())) * env;
    }
    return finish("clap", d);
}

inline SampleData hat(double decay, const std::string& id) {
    const int n = static_cast<int>((decay * 6 + 0.02) * kRate);
    std::vector<double> d(static_cast<std::size_t>(n));
    // six detuned square partials (a metallic cluster) plus noise, high-passed
    static const double f[6] = {205.3, 304.4, 369.6, 522.7, 540.0, 800.0};
    Noise r;
    OnePole hp1, hp2;
    hp1.lowpass(6000);
    hp2.lowpass(6000);
    for (int i = 0; i < n; ++i) {
        const double t = i / kRate;
        double m = 0;
        for (double fk : f) m += std::sin(2 * Sinc::kPi * fk * 2.7 * t) > 0 ? 1.0 : -1.0;
        const double x = 0.5 * m / 6 + 0.5 * r.next();
        d[static_cast<std::size_t>(i)] = hp2.hp(hp1.hp(x)) * std::exp(-t / decay);
    }
    return finish(id, d);
}

inline SampleData tom(double freq, const std::string& id) {
    const int n = static_cast<int>(0.6 * kRate);
    std::vector<double> d(static_cast<std::size_t>(n));
    double ph = 0;
    for (int i = 0; i < n; ++i) {
        const double t = i / kRate;
        ph += 2 * Sinc::kPi * freq * (1.0 + 0.5 * std::exp(-t / 0.04)) / kRate;
        d[static_cast<std::size_t>(i)] = std::sin(ph) * std::exp(-t / 0.2);
    }
    return finish(id, d);
}

}  // namespace detail

inline std::shared_ptr<const Instrument> synthKit() {
    auto inst = std::make_shared<Instrument>();
    inst->name = "Synth Kit";
    auto add = [&](SampleData s, int key, float gainDb, float pan) {
        Zone z;
        z.sample = static_cast<int>(inst->samples.size());
        z.loKey = z.hiKey = key;
        z.rootKey = static_cast<float>(key);
        z.gainDb = gainDb;
        z.pan = pan;
        z.loop = false;
        inst->samples.emplace_back(std::move(s));
        inst->zones.push_back(z);
    };
    add(detail::kick(), 36, 0.0f, 0.0f);
    add(detail::snare(), 38, -2.0f, 0.05f);
    add(detail::clap(), 39, -4.0f, -0.1f);
    add(detail::snare(), 40, -4.0f, 0.05f);
    add(detail::tom(90.0, "tom low"), 41, -3.0f, -0.4f);
    add(detail::hat(0.035, "hat closed"), 42, -8.0f, 0.3f);
    add(detail::tom(130.0, "tom mid"), 45, -3.0f, 0.0f);
    add(detail::hat(0.3, "hat open"), 46, -8.0f, 0.3f);
    add(detail::tom(180.0, "tom high"), 48, -3.0f, 0.4f);
    add(detail::hat(0.9, "cymbal"), 49, -10.0f, -0.3f);
    return inst;
}

// The fixed order the program's multisound numbers refer to: the waves,
// then the kit. The plugin appends the user's SFZ slot.
inline std::vector<std::shared_ptr<const Instrument>> builtIns() {
    std::vector<std::shared_ptr<const Instrument>> v;
    for (std::size_t i = 0; i < recipes().size(); ++i) v.push_back(wave(i));
    v.push_back(synthKit());
    return v;
}

inline std::vector<std::string> builtInNames() {
    std::vector<std::string> v;
    for (const auto& r : recipes()) v.emplace_back(r.name);
    v.emplace_back("Synth Kit");
    return v;
}

}  // namespace m100::waves
