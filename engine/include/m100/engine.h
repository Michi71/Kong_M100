// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// Kong M100 engine, milestone M0: the public interface the plugin talks to.
// It tracks held notes and renders silence; the sampler voice arrives in M1.
#pragma once

#include <array>
#include <cstddef>

namespace m100 {

class Engine {
public:
    static constexpr int kMaxVoices = 64;

    void prepare(double sampleRate, int maxBlock) noexcept {
        sampleRate_ = sampleRate;
        maxBlock_ = maxBlock;
        reset();
    }

    void reset() noexcept { held_.fill(false); }

    void noteOn(int note, float velocity) noexcept {
        if (note >= 0 && note < 128) held_[static_cast<std::size_t>(note)] = velocity > 0.0f;
    }

    void noteOff(int note) noexcept {
        if (note >= 0 && note < 128) held_[static_cast<std::size_t>(note)] = false;
    }

    void allNotesOff() noexcept { reset(); }

    // Adds the engine's output to left/right (the caller clears the buffers).
    void render(float* left, float* right, int frames) noexcept {
        (void)left;
        (void)right;
        (void)frames;
    }

    int heldNotes() const noexcept {
        int n = 0;
        for (bool h : held_) n += h ? 1 : 0;
        return n;
    }

    double sampleRate() const noexcept { return sampleRate_; }
    int maxBlock() const noexcept { return maxBlock_; }

private:
    double sampleRate_ = 48000.0;
    int maxBlock_ = 512;
    std::array<bool, 128> held_{};
};

}  // namespace m100
