// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// The envelope shared by pitch, filter and amplifier. Levels -99..99 (the
// amplifier uses 0..99), times 0..99 (curves::egSeconds):
//
//   start --attack--> attack level --decay--> break --slope--> sustain
//         ...key off... --release--> release level, then done
//
// Segments are linear in level; the curves that read the level (gain,
// octaves) give them their shape. Rate-independent: time is counted in
// samples of the host rate. Advanced in control blocks by the voice.
#pragma once

#include <algorithm>
#include <cstdint>

#include "m100/curves.h"

namespace m100 {

struct EgParams {
    int startLevel = 0;
    int attackTime = 0;
    int attackLevel = 99;
    int decayTime = 0;
    int breakLevel = 99;
    int slopeTime = 0;
    int sustainLevel = 99;
    int releaseTime = 10;
    int releaseLevel = 0;
    bool loop = false;  // from the sustain level back into the attack, while the key is held
};

class Eg {
public:
    enum class Stage : std::uint8_t { Idle, Attack, Decay, Slope, Sustain, Release, Done };

    // timeScale stretches all times (keyboard time tracking, later).
    void start(const EgParams& p, double sampleRate, double timeScale = 1.0) noexcept {
        p_ = p;
        rate_ = sampleRate;
        scale_ = timeScale;
        value_ = p.startLevel / 99.0;
        // a loop needs a way to go: at least a few milliseconds of segments
        loop_ = p.loop && (curves::egSeconds(p.attackTime) + curves::egSeconds(p.decayTime) +
                           curves::egSeconds(p.slopeTime)) * timeScale > 0.005;
        enter(Stage::Attack);
    }

    void release() noexcept {
        if (stage_ == Stage::Idle || stage_ == Stage::Release || stage_ == Stage::Done) return;
        enter(Stage::Release);
    }

    // Advances n samples; returns the level (-1..1) at the end.
    double advance(int n) noexcept {
        while (n > 0 && remaining_ > 0) {
            const int k = std::min(n, remaining_);
            value_ += inc_ * k;
            remaining_ -= k;
            n -= k;
            if (remaining_ == 0) {
                value_ = target_;
                next();
            }
        }
        return value_;
    }

    double value() const noexcept { return value_; }
    Stage stage() const noexcept { return stage_; }
    // How far the current segment has run, 0..1 (1 where nothing runs: at
    // the sustain level, idle, done). For a display that follows the envelope.
    double progress() const noexcept {
        return total_ > 0 ? 1.0 - static_cast<double>(remaining_) / total_ : 1.0;
    }
    bool done() const noexcept { return stage_ == Stage::Done; }
    bool released() const noexcept { return stage_ == Stage::Release || stage_ == Stage::Done; }

private:
    void next() noexcept {
        switch (stage_) {
            case Stage::Attack: enter(Stage::Decay); break;
            case Stage::Decay: enter(Stage::Slope); break;
            case Stage::Slope: enter(loop_ ? Stage::Attack : Stage::Sustain); break;
            case Stage::Release: enter(Stage::Done); break;
            case Stage::Idle:
            case Stage::Sustain:
            case Stage::Done: break;
        }
    }

    void enter(Stage s) noexcept {
        stage_ = s;
        int time = 0;
        int level = 0;
        switch (s) {
            case Stage::Attack: time = p_.attackTime; level = p_.attackLevel; break;
            case Stage::Decay: time = p_.decayTime; level = p_.breakLevel; break;
            case Stage::Slope: time = p_.slopeTime; level = p_.sustainLevel; break;
            case Stage::Release: time = p_.releaseTime; level = p_.releaseLevel; break;
            case Stage::Sustain: value_ = p_.sustainLevel / 99.0; remaining_ = total_ = 0; return;
            case Stage::Idle:
            case Stage::Done: remaining_ = total_ = 0; return;
        }
        target_ = level / 99.0;
        const int samples = static_cast<int>(curves::egSeconds(time) * scale_ * rate_ + 0.5);
        if (samples <= 0) {
            value_ = target_;
            remaining_ = total_ = 0;
            next();
            return;
        }
        remaining_ = total_ = samples;
        inc_ = (target_ - value_) / samples;
    }

    EgParams p_;
    Stage stage_ = Stage::Idle;
    double rate_ = 48000.0, scale_ = 1.0;
    double value_ = 0.0, target_ = 0.0, inc_ = 0.0;
    int remaining_ = 0, total_ = 0;
    bool loop_ = false;
};

}  // namespace m100
