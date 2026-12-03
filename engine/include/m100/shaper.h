// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// The shaper of a voice, in front of its filter: drive (saturation), a comb
// tuned to the note, and a formant filter (three band-passes on a vowel).
#pragma once

#include <algorithm>
#include <array>
#include <cmath>

#include "m100/program.h"

namespace m100 {

class Shaper {
public:
    void reset() noexcept {
        buf_.fill(0.0f);
        write_ = 0;
        for (auto& b : bp_) b = {};
        active_ = drive_ = comb_ = formant_ = false;
    }

    // Control rate. noteHz: the pitch the voice sounds at (with its bends).
    void set(const ShaperParams& p, double noteHz, double rate) noexcept {
        constexpr double kPi = 3.14159265358979323846;
        // drive: up to 24 dB into a tanh, levelled so that half scale stays half scale
        drive_ = p.drive > 0;
        if (drive_) {
            const double d = std::min(p.drive, 99) / 99.0;
            pre_ = static_cast<float>(1.0 + 15.0 * d * d);
            post_ = static_cast<float>(0.5 / std::tanh(0.5 * pre_));
        }
        // comb: a delay of one period of the note (moved by `combTune`
        // semitones), fed back. Positive feedback raises the multiples of
        // that pitch, negative the odd multiples of half of it.
        comb_ = p.comb != 0;
        if (comb_) {
            const double hz = noteHz * std::pow(2.0, std::clamp(p.combTune, -24, 24) / 12.0);
            delay_ = static_cast<float>(std::clamp(rate / std::max(1.0, hz), 2.0, static_cast<double>(kSize - 2)));
            fb_ = static_cast<float>(std::clamp(p.comb, -99, 99) / 99.0 * 0.92);
            combGain_ = 1.0f - 0.5f * std::fabs(fb_);
        }
        // formant: A E I O U along `vowel`
        formant_ = p.formant > 0;
        if (formant_) {
            static constexpr double kVowels[5][3] = {
                {800, 1150, 2900}, {350, 2000, 2800}, {270, 2140, 2950}, {450, 800, 2830}, {325, 700, 2700}};
            static constexpr float kGain[3] = {1.0f, 0.6f, 0.35f};
            const double v = std::clamp(p.vowel, 0, 99) / 99.0 * 4.0;
            const int i = std::min(3, static_cast<int>(v));
            const double t = v - i;
            for (int k = 0; k < 3; ++k) {
                const double f = kVowels[i][k] * std::pow(kVowels[i + 1][k] / kVowels[i][k], t);
                const double w = 2.0 * kPi * std::min(f, 0.45 * rate) / rate;
                const double alpha = std::sin(w) / (2.0 * 9.0);
                Bp& b = bp_[static_cast<std::size_t>(k)];
                b.b0 = static_cast<float>(alpha / (1.0 + alpha));
                b.a1 = static_cast<float>(-2.0 * std::cos(w) / (1.0 + alpha));
                b.a2 = static_cast<float>((1.0 - alpha) / (1.0 + alpha));
                b.gain = kGain[k];
            }
            wet_ = static_cast<float>(std::min(p.formant, 99) / 99.0);
        }
        active_ = drive_ || comb_ || formant_;
    }

    bool active() const noexcept { return active_; }

    float process(float x) noexcept {
        if (drive_) x = std::tanh(pre_ * x) * post_;
        if (comb_) {
            // the delayed sample, linear between its neighbours
            const float pos = static_cast<float>(write_) - delay_;
            const float fl = std::floor(pos);
            const int i0 = static_cast<int>(fl) & (kSize - 1);
            const float frac = pos - fl;
            const float d = buf_[static_cast<std::size_t>(i0)] * (1.0f - frac) +
                            buf_[static_cast<std::size_t>((i0 + 1) & (kSize - 1))] * frac;
            const float y = x + fb_ * d;
            buf_[static_cast<std::size_t>(write_)] = y;
            write_ = (write_ + 1) & (kSize - 1);
            x = y * combGain_;
        }
        if (formant_) {
            float sum = 0.0f;
            for (Bp& b : bp_) {
                // band-pass, direct form I: b0 (x - x2) - a1 y1 - a2 y2
                const float y = b.b0 * (x - b.x2) - b.a1 * b.y1 - b.a2 * b.y2;
                b.x2 = b.x1;
                b.x1 = x;
                b.y2 = b.y1;
                b.y1 = y;
                sum += y * b.gain;
            }
            x += wet_ * (2.0f * sum - x);
        }
        return x;
    }

private:
    static constexpr int kSize = 4096;  // a period down to 12 Hz at 48 kHz, 47 Hz at 192 kHz
    struct Bp {
        float b0 = 0, a1 = 0, a2 = 0, gain = 0;
        float x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    };
    std::array<float, kSize> buf_{};
    std::array<Bp, 3> bp_{};
    int write_ = 0;
    bool active_ = false, drive_ = false, comb_ = false, formant_ = false;
    float pre_ = 1.0f, post_ = 1.0f, delay_ = 100.0f, fb_ = 0.0f, combGain_ = 1.0f, wet_ = 0.0f;
};

}  // namespace m100
