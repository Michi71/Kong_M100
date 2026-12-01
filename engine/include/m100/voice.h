// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// One sampler voice: reads a prepared sample at a pitch-dependent rate with
// the band-limited interpolator. Milestone M1 has a fixed short attack and
// release ramp in place of the envelopes (M2).
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "m100/instrument.h"
#include "m100/sinc.h"

namespace m100 {

class Voice {
public:
    static constexpr double kAttackSeconds = 0.001;
    static constexpr double kReleaseSeconds = 0.03;

    void start(const PreparedSample& s, const Zone& z, int note, int velocity, double outRate,
               std::uint64_t order) noexcept {
        sample_ = &s;
        note_ = note;
        order_ = order;
        loop_ = z.loop && s.looped();
        const double semis = static_cast<double>(note) - static_cast<double>(z.rootKey) + z.tuneCents / 100.0;
        baseStep_ = s.rate() / outRate * std::pow(2.0, semis / 12.0);
        level_ = 0;
        while (level_ + 1 < s.levels() && baseStep_ / std::ldexp(1.0, level_) >= 2.0) ++level_;
        setPitchFactor(1.0);
        pos_ = 0.0;

        const double v = std::clamp(velocity, 1, 127) / 127.0;
        const double gain = std::pow(10.0, z.gainDb / 20.0) * v * v;
        const double p = (std::clamp(z.pan, -1.0f, 1.0f) + 1.0) * Sinc::kPi / 4.0;
        gainL_ = static_cast<float>(gain * std::cos(p));
        gainR_ = static_cast<float>(gain * std::sin(p));
        env_ = 0.0f;
        attackInc_ = static_cast<float>(1.0 / std::max(1.0, kAttackSeconds * outRate));
        releaseDec_ = static_cast<float>(1.0 / std::max(1.0, kReleaseSeconds * outRate));
        stage_ = Stage::Attack;
    }

    // Multiplies the pitch (pitch bend, later modulation); keeps the mip level.
    void setPitchFactor(double f) noexcept {
        step_ = baseStep_ * f / std::ldexp(1.0, level_);
        cutoffIndex_ = Sinc::indexFor(Sinc::cutoffForStep(step_));
    }

    void release() noexcept {
        if (stage_ == Stage::Attack || stage_ == Stage::Sustain) stage_ = Stage::Release;
    }

    void kill() noexcept { stage_ = Stage::Idle; }

    bool active() const noexcept { return stage_ != Stage::Idle; }
    bool releasing() const noexcept { return stage_ == Stage::Release; }
    int note() const noexcept { return note_; }
    std::uint64_t order() const noexcept { return order_; }
    int mipLevel() const noexcept { return level_; }
    double step() const noexcept { return step_; }

    // Adds n frames to left/right.
    void render(float* left, float* right, int n) noexcept {
        if (stage_ == Stage::Idle) return;
        const MipLevel& lv = sample_->level(level_);
        const Sinc& sinc = Sinc::table();
        const double end = lv.frames;
        const double loopLen = lv.loopLength;
        for (int i = 0; i < n; ++i) {
            if (!loop_ && pos_ >= end) {
                stage_ = Stage::Idle;
                return;
            }
            const int ip = static_cast<int>(pos_);
            const float x = sinc.interpolate(lv.at(ip), pos_ - ip, cutoffIndex_);

            switch (stage_) {
                case Stage::Attack:
                    env_ += attackInc_;
                    if (env_ >= 1.0f) { env_ = 1.0f; stage_ = Stage::Sustain; }
                    break;
                case Stage::Release:
                    env_ -= releaseDec_;
                    if (env_ <= 0.0f) { stage_ = Stage::Idle; return; }
                    break;
                case Stage::Idle:
                case Stage::Sustain: break;
            }
            const float y = x * env_;
            left[i] += y * gainL_;
            right[i] += y * gainR_;

            pos_ += step_;
            if (loop_) while (pos_ >= end) pos_ -= loopLen;
        }
    }

private:
    enum class Stage { Idle, Attack, Sustain, Release };

    const PreparedSample* sample_ = nullptr;
    Stage stage_ = Stage::Idle;
    int note_ = -1;
    std::uint64_t order_ = 0;
    bool loop_ = false;
    int level_ = 0;
    int cutoffIndex_ = 0;
    double baseStep_ = 1.0;
    double step_ = 1.0;
    double pos_ = 0.0;
    float gainL_ = 0.0f, gainR_ = 0.0f;
    float env_ = 0.0f, attackInc_ = 1.0f, releaseDec_ = 1.0f;
};

}  // namespace m100
