// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// Rotary speaker: a crossover at 800 Hz splits horn and drum. The horn
// circles with Doppler (modulated delay) and amplitude change, seen by two
// microphones 90 degrees apart; the drum only changes amplitude. Switching
// between slow and fast accelerates each rotor with its own inertia.
#pragma once

#include "m100/fx/common.h"

namespace m100::fx {

class Rotary {
public:
    void prepare(double rate) {
        rate_ = rate;
        horn_.prepare(static_cast<int>(0.01 * rate));
        clear();
    }
    void clear() noexcept {
        horn_.clear();
        lp_.clear();
        hp_.clear();
        hornPhase_ = drumPhase_ = 0.0;
    }
    // fast: target speed; accel 0..1 (0 = quick, 1 = slow spin-up);
    // balance 0..1 horn vs drum
    void configure(bool fast, double accel, double balance) noexcept {
        fast_ = fast;
        const double t = 0.3 + 4.0 * std::clamp(accel, 0.0, 1.0);
        hornK_ = 1.0 - std::exp(-1.0 / (t * 0.6 * rate_));
        drumK_ = 1.0 - std::exp(-1.0 / (t * 1.6 * rate_));
        balance_ = std::clamp(balance, 0.0, 1.0);
        lp_.set(Biquad::Type::Lowpass, 800.0, 0.7071, 0.0, rate_);
        hp_.set(Biquad::Type::Highpass, 800.0, 0.7071, 0.0, rate_);
        if (!started_) {
            hornHz_ = fast ? 6.7 : 0.8;
            drumHz_ = fast ? 5.8 : 0.67;
            started_ = true;
        }
    }
    double hornHz() const noexcept { return hornHz_; }

    void process(const float* inL, const float* inR, float* outL, float* outR, int n) noexcept {
        const double hornTarget = fast_ ? 6.7 : 0.8, drumTarget = fast_ ? 5.8 : 0.67;
        const double depth = 0.00025 * rate_;  // Doppler, samples
        const auto hb = static_cast<float>(0.5 + 0.5 * balance_), db = static_cast<float>(1.5 - hb);
        for (int i = 0; i < n; ++i) {
            hornHz_ += hornK_ * (hornTarget - hornHz_);
            drumHz_ += drumK_ * (drumTarget - drumHz_);
            hornPhase_ += hornHz_ / rate_;
            drumPhase_ += drumHz_ / rate_;
            if (hornPhase_ >= 1.0) hornPhase_ -= 1.0;
            if (drumPhase_ >= 1.0) drumPhase_ -= 1.0;

            const float x = 0.5f * (inL[i] + inR[i]);
            const float lo = lp_.process(x), hi = hp_.process(x);
            horn_.push(hi);
            const double s = std::sin(2 * kPi * hornPhase_), c = std::cos(2 * kPi * hornPhase_);
            // two mics: the horn's distance to each changes with sin / cos
            const float hl = horn_.read(depth * (1.5 + s)) * static_cast<float>(0.75 + 0.25 * s);
            const float hr = horn_.read(depth * (1.5 + c)) * static_cast<float>(0.75 + 0.25 * c);
            const double ds = std::sin(2 * kPi * drumPhase_), dc = std::cos(2 * kPi * drumPhase_);
            const float dl = lo * static_cast<float>(0.85 + 0.15 * ds);
            const float dr = lo * static_cast<float>(0.85 + 0.15 * dc);
            outL[i] = hb * hl + db * dl;
            outR[i] = hb * hr + db * dr;
        }
    }

private:
    double rate_ = 48000.0;
    DelayLine horn_;
    Biquad lp_, hp_;
    bool fast_ = false, started_ = false;
    double hornHz_ = 0.8, drumHz_ = 0.67, hornPhase_ = 0.0, drumPhase_ = 0.0;
    double hornK_ = 0.0, drumK_ = 0.0, balance_ = 0.5;
};

}  // namespace m100::fx
