// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// Modulation generator (LFO), one per voice, restarted at note-on: a wave
// -1..+1 that stays silent for the delay time and then fades in over the
// same time again.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "m100/curves.h"

namespace m100 {

enum class MgWave : std::uint8_t { Triangle, SawUp, SawDown, Square, Sine, SampleHold };

struct MgParams {
    MgWave wave = MgWave::Triangle;
    int frequency = 60;  // 0..99 -> curves::mgHz
    int delay = 0;       // 0..99 -> curves::mgDelaySeconds
};

class Mg {
public:
    void start(const MgParams& p, double sampleRate, std::uint32_t seed) noexcept {
        p_ = p;
        rate_ = sampleRate;
        phase_ = 0.0;
        t_ = 0.0;
        delay_ = curves::mgDelaySeconds(p.delay);
        rng_ = seed * 2654435761u + 1u;
        hold_ = random();
    }

    // Live parameter changes keep the phase.
    void set(const MgParams& p) noexcept { p_.wave = p.wave; p_.frequency = p.frequency; }

    // Advances n samples; returns the faded wave value. rateFactor scales
    // the frequency (modulation).
    double advance(int n, double rateFactor = 1.0) noexcept {
        const double dt = n / rate_;
        t_ += dt;
        phase_ += curves::mgHz(p_.frequency) * rateFactor * dt;
        if (phase_ >= 1.0) {
            phase_ -= std::floor(phase_);
            hold_ = random();
        }
        double fade = 1.0;
        if (delay_ > 0.0) fade = std::clamp((t_ - delay_) / delay_, 0.0, 1.0);
        return fade * wave();
    }

private:
    double wave() const noexcept {
        switch (p_.wave) {
            case MgWave::Triangle: return phase_ < 0.5 ? 4.0 * phase_ - 1.0 : 3.0 - 4.0 * phase_;
            case MgWave::SawUp: return 2.0 * phase_ - 1.0;
            case MgWave::SawDown: return 1.0 - 2.0 * phase_;
            case MgWave::Square: return phase_ < 0.5 ? 1.0 : -1.0;
            case MgWave::Sine: return std::sin(2.0 * 3.14159265358979323846 * phase_);
            case MgWave::SampleHold: return hold_;
        }
        return 0.0;
    }

    double random() noexcept {
        rng_ ^= rng_ << 13;
        rng_ ^= rng_ >> 17;
        rng_ ^= rng_ << 5;
        return (rng_ & 0xFFFFFF) / static_cast<double>(0x7FFFFF) - 1.0;
    }

    MgParams p_;
    double rate_ = 48000.0, phase_ = 0.0, t_ = 0.0, delay_ = 0.0, hold_ = 0.0;
    std::uint32_t rng_ = 1;
};

}  // namespace m100
