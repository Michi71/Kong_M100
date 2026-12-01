// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// Additive single-cycle waves, band-limited at the rate they are stored at.
// M1 uses one for the built-in init sound; the wave set follows in M3.
#pragma once

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <vector>

#include "m100/instrument.h"
#include "m100/sinc.h"

namespace m100::waves {

// One looped sample of `cycles` periods of `period` frames; harmonic h gets
// amplitude amp(h) (h = 1, 2, ... below Nyquist). Root key is returned via
// rootKey (the note whose frequency is rate / period).
inline SampleData additive(const std::string& id, int period, int cycles, double rate,
                           const std::function<double(int)>& amp, float& rootKey) {
    SampleData s;
    s.id = id;
    s.rate = rate;
    const int n = period * cycles;
    s.data.assign(static_cast<std::size_t>(n), 0.0f);
    double peak = 0.0;
    std::vector<double> acc(static_cast<std::size_t>(n), 0.0);
    for (int h = 1; 2 * h < period; ++h) {
        const double a = amp(h);
        if (a == 0.0) continue;
        for (int i = 0; i < n; ++i) acc[static_cast<std::size_t>(i)] += a * std::sin(2.0 * Sinc::kPi * h * i / period);
    }
    for (double v : acc) peak = std::max(peak, std::fabs(v));
    for (int i = 0; i < n; ++i) s.data[static_cast<std::size_t>(i)] = static_cast<float>(0.5 * acc[static_cast<std::size_t>(i)] / (peak > 0 ? peak : 1));
    s.loopStart = 0;
    s.loopEnd = n;
    rootKey = static_cast<float>(69.0 + 12.0 * std::log2(rate / period / 440.0));
    return s;
}

// A soft sawtooth over the whole keyboard: the sound the plugin starts with
// before a multisound is loaded.
inline std::shared_ptr<const Instrument> initInstrument() {
    auto inst = std::make_shared<Instrument>();
    inst->name = "Init Saw";
    float root = 60.0f;
    // 64-frame period at 44.1 kHz is 689 Hz; read slower below. A long buffer
    // keeps the loop length even down the mip levels.
    inst->samples.emplace_back(additive("init_saw", 256, 32, 44100.0,
                                        [](int h) { return 1.0 / h * std::exp(-h / 60.0); }, root));
    Zone z;
    z.rootKey = root;
    z.gainDb = -6.0f;
    inst->zones.push_back(z);
    return inst;
}

}  // namespace m100::waves
