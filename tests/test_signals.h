// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
// Helpers shared by the engine tests: test signals and simple measurements.
#pragma once

#include <cmath>
#include <complex>
#include <memory>
#include <vector>

#include <m100/engine.h>

namespace testsig {

constexpr double kPi = 3.14159265358979323846;

inline std::vector<float> sine(double freq, double rate, int n, double amp = 0.5) {
    std::vector<float> v(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i) v[static_cast<std::size_t>(i)] = static_cast<float>(amp * std::sin(2 * kPi * freq * i / rate));
    return v;
}

// Amplitude of the component at freq (single-bin DFT with a Hann window).
inline double toneLevel(const std::vector<float>& x, double freq, double rate) {
    std::complex<double> acc{0, 0};
    double wsum = 0;
    const auto n = x.size();
    for (std::size_t i = 0; i < n; ++i) {
        const double w = 0.5 - 0.5 * std::cos(2 * kPi * static_cast<double>(i) / static_cast<double>(n - 1));
        acc += w * static_cast<double>(x[i]) * std::polar(1.0, -2 * kPi * freq * static_cast<double>(i) / rate);
        wsum += w;
    }
    return 2.0 * std::abs(acc) / wsum;
}

inline double rms(const std::vector<float>& x, std::size_t from = 0) {
    double s = 0;
    for (std::size_t i = from; i < x.size(); ++i) s += static_cast<double>(x[i]) * x[i];
    return std::sqrt(s / static_cast<double>(x.size() - from));
}

// One zone over the whole keyboard; root 60, centred.
inline std::shared_ptr<m100::Instrument> single(m100::SampleData s, bool loop = true) {
    auto inst = std::make_shared<m100::Instrument>();
    inst->samples.emplace_back(std::move(s));
    m100::Zone z;
    z.loop = loop;
    inst->zones.push_back(z);
    return inst;
}

// Renders `frames` frames of the left channel (pan centre: gain cos(pi/4)).
inline std::vector<float> render(m100::Engine& e, int frames, int block = 256) {
    std::vector<float> out;
    out.reserve(static_cast<std::size_t>(frames));
    std::vector<float> l(static_cast<std::size_t>(block)), r(static_cast<std::size_t>(block));
    for (int done = 0; done < frames; done += block) {
        const int n = std::min(block, frames - done);
        std::fill(l.begin(), l.end(), 0.0f);
        std::fill(r.begin(), r.end(), 0.0f);
        e.render(l.data(), r.data(), n);
        out.insert(out.end(), l.begin(), l.begin() + n);
    }
    return out;
}

}  // namespace testsig
