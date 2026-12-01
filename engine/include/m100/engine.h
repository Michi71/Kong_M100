// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// Kong M100 engine: voice allocation over one multisound, played through
// one program (M2). Combinations and effects follow in later milestones.
//
// Threading: setInstrument() must not run concurrently with render(); the
// plugin suspends processing while it swaps the instrument. setProgram()
// is called from the audio thread before render().
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>

#include "m100/instrument.h"
#include "m100/program.h"
#include "m100/voice.h"

namespace m100 {

class Engine {
public:
    static constexpr int kMaxVoices = 64;

    void prepare(double sampleRate, int maxBlock) noexcept {
        sampleRate_ = sampleRate;
        maxBlock_ = maxBlock;
        reset();
    }

    void reset() noexcept {
        for (auto& v : voices_) v.kill();
        sustain_ = false;
        sustained_.fill(false);
        controls_ = Controls{};
    }

    void setInstrument(std::shared_ptr<const Instrument> inst) noexcept {
        reset();
        instrument_ = std::move(inst);
    }
    const Instrument* instrument() const noexcept { return instrument_.get(); }

    // Copied; EG shapes apply from the next note, everything else at once.
    void setProgram(const Program& p) noexcept { program_ = p; }
    const Program& program() const noexcept { return program_; }

    void noteOn(int note, int velocity) noexcept {
        if (note < 0 || note > 127) return;
        if (velocity <= 0) { noteOff(note); return; }
        if (!instrument_) return;
        sustained_[static_cast<std::size_t>(note)] = false;
        for (const Zone& z : instrument_->zones) {
            if (!z.matches(note, velocity)) continue;
            if (z.sample < 0 || z.sample >= static_cast<int>(instrument_->samples.size())) continue;
            Voice& v = allocate();
            v.start(instrument_->samples[static_cast<std::size_t>(z.sample)], z, program_, note, velocity, sampleRate_,
                    ++order_);
        }
    }

    void noteOff(int note) noexcept {
        if (note < 0 || note > 127) return;
        if (sustain_) { sustained_[static_cast<std::size_t>(note)] = true; return; }
        for (auto& v : voices_)
            if (v.active() && v.note() == note) v.release();
    }

    void sustain(bool on) noexcept {
        sustain_ = on;
        if (on) return;
        for (int n = 0; n < 128; ++n)
            if (sustained_[static_cast<std::size_t>(n)]) {
                sustained_[static_cast<std::size_t>(n)] = false;
                noteOff(n);
            }
    }

    // semitones, e.g. +-2 for a full bend
    void pitchBend(double semitones) noexcept { controls_.bend = std::pow(2.0, semitones / 12.0); }

    // 0..1
    void modWheel(double v) noexcept { controls_.modWheel = std::clamp(v, 0.0, 1.0); }

    void allNotesOff() noexcept {
        sustain_ = false;
        sustained_.fill(false);
        for (auto& v : voices_) v.release();
    }

    // Adds the engine's output to left/right (the caller clears the buffers).
    void render(float* left, float* right, int frames) noexcept {
        for (auto& v : voices_) v.render(left, right, frames, controls_);
    }

    int activeVoices() const noexcept {
        int n = 0;
        for (const auto& v : voices_) n += v.active() ? 1 : 0;
        return n;
    }

    double sampleRate() const noexcept { return sampleRate_; }
    int maxBlock() const noexcept { return maxBlock_; }
    const Voice& voice(int i) const noexcept { return voices_[static_cast<std::size_t>(i)]; }

private:
    // A free voice, else the oldest releasing one, else the oldest.
    Voice& allocate() noexcept {
        Voice* best = nullptr;
        for (auto& v : voices_)
            if (!v.active()) return v;
        for (auto& v : voices_)
            if (v.releasing() && (!best || v.order() < best->order())) best = &v;
        if (best) return *best;
        best = &voices_[0];
        for (auto& v : voices_)
            if (v.order() < best->order()) best = &v;
        return *best;
    }

    double sampleRate_ = 48000.0;
    int maxBlock_ = 512;
    std::shared_ptr<const Instrument> instrument_;
    std::array<Voice, kMaxVoices> voices_{};
    std::uint64_t order_ = 0;
    Program program_;
    Controls controls_;
    bool sustain_ = false;
    std::array<bool, 128> sustained_{};
};

}  // namespace m100
