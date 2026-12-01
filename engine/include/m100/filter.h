// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// The VDF. A zero-delay-feedback state-variable filter (trapezoidal
// integration after A. Simper's published design, as in Donald D500) as the
// building block, in five modes:
//
//   Classic  24 dB/oct low-pass, no resonance (two Butterworth sections):
//            the closed, smooth filter of the late-80s workstations
//   LP24     24 dB/oct low-pass with resonance in the second section
//   LP12     12 dB/oct low-pass
//   BP       band-pass
//   HP       12 dB/oct high-pass
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace m100 {

enum class FilterMode : std::uint8_t { Classic, LP24, LP12, BP, HP };

class Svf {
public:
    struct Out { float low, band, high; };

    void reset() noexcept { ic1_ = ic2_ = 0.0f; }

    // g = tan(pi fc / fs), q > 0
    void set(float g, float q) noexcept {
        const float k = 1.0f / std::max(q, 0.05f);
        a1_ = 1.0f / (1.0f + g * (g + k));
        a2_ = g * a1_;
        a3_ = g * a2_;
        k_ = k;
    }

    Out process(float x) noexcept {
        const float v3 = x - ic2_;
        const float v1 = a1_ * ic1_ + a2_ * v3;
        const float v2 = ic2_ + a2_ * ic1_ + a3_ * v3;
        ic1_ = 2.0f * v1 - ic1_;
        ic2_ = 2.0f * v2 - ic2_;
        return {v2, v1, x - k_ * v1 - v2};
    }

private:
    float a1_ = 1.0f, a2_ = 0.0f, a3_ = 0.0f, k_ = 1.414f;
    float ic1_ = 0.0f, ic2_ = 0.0f;
};

class Vdf {
public:
    void reset() noexcept { a_.reset(); b_.reset(); }

    void set(FilterMode mode, double cutoffHz, double q, double sampleRate) noexcept {
        mode_ = mode;
        const double fc = std::clamp(cutoffHz, 10.0, 0.49 * sampleRate);
        const auto g = static_cast<float>(std::tan(3.14159265358979323846 * fc / sampleRate));
        switch (mode) {
            case FilterMode::Classic:
                a_.set(g, 0.5412f);  // 4th-order Butterworth
                b_.set(g, 1.3066f);
                break;
            case FilterMode::LP24:
                a_.set(g, 0.5412f);
                b_.set(g, static_cast<float>(std::max(1.3066, q)));
                break;
            case FilterMode::LP12:
            case FilterMode::BP:
            case FilterMode::HP:
                a_.set(g, static_cast<float>(std::max(0.5, q)));
                bandNorm_ = static_cast<float>(1.0 / std::max(0.5, q));  // unity gain at the band centre
                break;
        }
    }

    float process(float x) noexcept {
        switch (mode_) {
            case FilterMode::Classic:
            case FilterMode::LP24: return b_.process(a_.process(x).low).low;
            case FilterMode::LP12: return a_.process(x).low;
            case FilterMode::BP: return a_.process(x).band * bandNorm_;
            case FilterMode::HP: return a_.process(x).high;
        }
        return x;
    }

private:
    FilterMode mode_ = FilterMode::Classic;
    Svf a_, b_;
    float bandNorm_ = 1.0f;
};

}  // namespace m100
