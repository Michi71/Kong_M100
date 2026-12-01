// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// Samples as the voices read them. Preparation (not real-time safe):
//  - a looped sample has its loop mean removed and an equal-power crossfade
//    baked into the loop end, so the jump back to the loop start is smooth;
//  - guard samples around the data let the 16-tap interpolator read without
//    branches (zeros before the start and after a one-shot, the loop start
//    repeated after a loop);
//  - octave mip levels, each decimated by 2 with a windowed-sinc low-pass,
//    so a voice transposed up reads a level where it moves 1..2 frames per
//    output sample and the interpolator only has to remove the top octave.
#pragma once

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "m100/sinc.h"

namespace m100 {

// A sample as it comes from a file.
struct SampleData {
    std::string id;
    std::vector<float> data;  // mono
    double rate = 44100.0;
    int loopStart = -1;       // frames
    int loopEnd = -1;         // exclusive
    bool looped() const { return loopStart >= 0 && loopEnd > loopStart && loopEnd <= static_cast<int>(data.size()); }
};

struct MipLevel {
    static constexpr int kGuard = 16;
    std::vector<float> buf;  // kGuard frames, data, kGuard frames
    int frames = 0;          // playable frames (loop end for a looped sample)
    int loopStart = -1;
    int loopLength = 0;
    const float* at(int frame) const noexcept { return buf.data() + kGuard + frame; }
};

class PreparedSample {
public:
    static constexpr int kMaxLevels = 6;
    static constexpr double kMaxCrossfadeSeconds = 0.02;

    PreparedSample() = default;

    explicit PreparedSample(SampleData s) : id_(std::move(s.id)), rate_(s.rate) {
        const bool loop = s.looped();
        auto& d = s.data;
        if (loop) {
            d.resize(static_cast<std::size_t>(s.loopEnd));
            removeLoopMean(d, s.loopStart, s.loopEnd);
            bakeCrossfade(d, s.loopStart, s.loopEnd, s.rate);
        }
        levels_.push_back(makeLevel(d, loop ? s.loopStart : -1));
        while (static_cast<int>(levels_.size()) < kMaxLevels) {
            const MipLevel& prev = levels_.back();
            if (prev.frames < 128) break;
            if (prev.loopStart >= 0 && (prev.loopStart % 2 != 0 || prev.loopLength % 2 != 0 || prev.loopLength < 64)) break;
            levels_.push_back(decimate(prev));
        }
    }

    const std::string& id() const { return id_; }
    double rate() const { return rate_; }
    bool looped() const { return !levels_.empty() && levels_[0].loopStart >= 0; }
    int levels() const { return static_cast<int>(levels_.size()); }
    const MipLevel& level(int i) const { return levels_[static_cast<std::size_t>(i)]; }
    int frames() const { return levels_.empty() ? 0 : levels_[0].frames; }

private:
    static void removeLoopMean(std::vector<float>& d, int ls, int le) {
        double m = 0.0;
        for (int i = ls; i < le; ++i) m += d[static_cast<std::size_t>(i)];
        m /= (le - ls);
        for (auto& v : d) v -= static_cast<float>(m);
    }

    static void bakeCrossfade(std::vector<float>& d, int ls, int le, double rate) {
        const int xf = std::min({ls, (le - ls) / 2, static_cast<int>(rate * kMaxCrossfadeSeconds)});
        for (int j = 0; j < xf; ++j) {
            const double t = (j + 0.5) / xf;
            const auto a = static_cast<std::size_t>(le - xf + j);
            const auto b = static_cast<std::size_t>(ls - xf + j);
            d[a] = static_cast<float>(d[a] * std::cos(t * Sinc::kPi / 2) + d[b] * std::sin(t * Sinc::kPi / 2));
        }
    }

    static MipLevel makeLevel(const std::vector<float>& d, int loopStart) {
        MipLevel l;
        l.frames = static_cast<int>(d.size());
        l.loopStart = loopStart;
        l.loopLength = loopStart >= 0 ? l.frames - loopStart : 0;
        l.buf.assign(static_cast<std::size_t>(l.frames + 2 * MipLevel::kGuard), 0.0f);
        std::copy(d.begin(), d.end(), l.buf.begin() + MipLevel::kGuard);
        if (loopStart >= 0)
            for (int i = 0; i < MipLevel::kGuard; ++i)
                l.buf[static_cast<std::size_t>(MipLevel::kGuard + l.frames + i)] =
                    d[static_cast<std::size_t>(loopStart + i % l.loopLength)];
        return l;
    }

    static MipLevel decimate(const MipLevel& src) {
        constexpr int kHalf = 16;  // 33-tap half-band style low-pass at 0.45 of the new rate
        static const std::vector<double> h = [] {
            std::vector<double> w(2 * kHalf + 1);
            double sum = 0.0;
            for (int k = -kHalf; k <= kHalf; ++k) {
                const double r = static_cast<double>(k) / (kHalf + 1);
                const double x = 0.45 * k;
                const double s = k == 0 ? 1.0 : std::sin(Sinc::kPi * x) / (Sinc::kPi * x);
                const double win = 0.42 + 0.5 * std::cos(Sinc::kPi * r) + 0.08 * std::cos(2 * Sinc::kPi * r);  // Blackman
                w[static_cast<std::size_t>(k + kHalf)] = s * win;
                sum += s * win;
            }
            for (auto& v : w) v /= sum;
            return w;
        }();
        const bool loop = src.loopStart >= 0;
        auto read = [&](int i) -> float {  // with the loop repeating forever
            if (i < 0) return 0.0f;
            if (i >= src.frames) {
                if (!loop) return 0.0f;
                i = src.loopStart + (i - src.loopStart) % src.loopLength;
            }
            return src.buf[static_cast<std::size_t>(MipLevel::kGuard + i)];
        };
        std::vector<float> out(static_cast<std::size_t>(src.frames / 2));
        for (std::size_t m = 0; m < out.size(); ++m) {
            double acc = 0.0;
            const int c = static_cast<int>(2 * m);
            for (int k = -kHalf; k <= kHalf; ++k) {
                int i = c + k;
                // inside a loop, wrap backwards too so the loop stays periodic
                if (loop && i < src.loopStart && c >= src.loopStart + kHalf) i += src.loopLength;
                acc += h[static_cast<std::size_t>(k + kHalf)] * read(i);
            }
            out[m] = static_cast<float>(acc);
        }
        return makeLevel(out, loop ? src.loopStart / 2 : -1);
    }

    std::string id_;
    double rate_ = 44100.0;
    std::vector<MipLevel> levels_;
};

}  // namespace m100
