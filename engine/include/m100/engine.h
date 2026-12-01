// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// Kong M100 engine: a library of multisounds, one program (Single, Double
// or Drum) and the voice pool. Combinations and effects follow later.
//
// Threading: setLibrary() / setInstrument() must not run concurrently with
// render(); the plugin suspends processing while it swaps them. setProgram()
// is called from the audio thread before render().
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

#include "m100/curves.h"
#include "m100/instrument.h"
#include "m100/program.h"
#include "m100/voice.h"

namespace m100 {

class Engine {
public:
    static constexpr int kMaxVoices = 64;            // polyphony (oscillators)
    static constexpr int kPool = kMaxVoices + 16;    // room for stolen voices to fade

    void prepare(double sampleRate, int maxBlock) noexcept {
        sampleRate_ = sampleRate;
        maxBlock_ = maxBlock;
        effects_.prepare(sampleRate);
        reset();
    }

    void reset() noexcept {
        for (auto& v : voices_) v.kill();
        sustain_ = false;
        sustained_.fill(false);
        controls_ = Controls{};
        effects_.clear();
    }

    // The multisounds a program's oscillators choose from, by index.
    void setLibrary(std::vector<std::shared_ptr<const Instrument>> lib) noexcept {
        reset();
        library_ = std::move(lib);
    }
    const Instrument* multisound(int i) const noexcept {
        return i >= 0 && i < static_cast<int>(library_.size()) ? library_[static_cast<std::size_t>(i)].get() : nullptr;
    }

    // Shorthand for tests and simple hosts: a library of one, OSC 1 on it.
    void setInstrument(std::shared_ptr<const Instrument> inst) noexcept {
        setLibrary({std::move(inst)});
        program_.osc1.multisound = 0;
    }

    // Copied; EG shapes apply from the next note, everything else at once.
    void setProgram(const Program& p) noexcept {
        program_ = p;
        effects_.configure(p.fx);
    }
    const Program& program() const noexcept { return program_; }

    void noteOn(int note, int velocity) noexcept {
        if (note < 0 || note > 127) return;
        if (velocity <= 0) { noteOff(note); return; }
        sustained_[static_cast<std::size_t>(note)] = false;
        const Program& p = program_;
        const double tune = p.tuneCents / 100.0;
        switch (p.mode) {
            case OscMode::Single:
                startOsc(p.osc1, {12.0 * p.osc1.octave + tune, curves::ampGain(p.osc1.level), 0, false}, note, velocity);
                break;
            case OscMode::Double: {
                startOsc(p.osc1, {12.0 * p.osc1.octave + tune, curves::ampGain(p.osc1.level), 0, false}, note, velocity);
                const int delay = static_cast<int>(curves::egSeconds(p.osc2Delay) * sampleRate_);
                startOsc(p.osc2,
                         {12.0 * p.osc2.octave + p.osc2Interval + p.osc2Detune / 100.0 + tune,
                          curves::ampGain(p.osc2.level), delay, false},
                         note, velocity);
                break;
            }
            case OscMode::Drum:
                startOsc(p.osc1, {tune, curves::ampGain(p.osc1.level), 0, true}, note, velocity);
                break;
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

    // Adds the voices to left/right, then runs the effects over the result
    // (in place). The caller clears the buffers.
    void render(float* left, float* right, int frames) noexcept {
        for (auto& v : voices_) v.render(left, right, frames, controls_);
        effects_.process(left, right, frames);
    }

    const fx::Effects& effects() const noexcept { return effects_; }

    // Voices sounding, not counting those fading out after being stolen.
    int activeVoices() const noexcept {
        int n = 0;
        for (const auto& v : voices_) n += v.active() && !v.fading() ? 1 : 0;
        return n;
    }

    double sampleRate() const noexcept { return sampleRate_; }
    int maxBlock() const noexcept { return maxBlock_; }
    const Voice& voice(int i) const noexcept { return voices_[static_cast<std::size_t>(i)]; }

private:
    void startOsc(const Osc& o, const OscStart& os, int note, int velocity) noexcept {
        const Instrument* inst = multisound(o.multisound);
        if (!inst) return;
        for (const Zone& z : inst->zones) {
            if (!z.matches(note, velocity)) continue;
            if (z.sample < 0 || z.sample >= static_cast<int>(inst->samples.size())) continue;
            Voice& v = allocate();
            v.start(inst->samples[static_cast<std::size_t>(z.sample)], z, program_, os, note, velocity, sampleRate_,
                    ++order_);
        }
    }

    // Keeps the sounding voices at kMaxVoices: when full, the oldest
    // releasing voice (else the oldest) fades out over a few milliseconds
    // while the new note takes a free slot of the pool.
    Voice& allocate() noexcept {
        int sounding = 0;
        for (const auto& v : voices_) sounding += v.active() && !v.fading() ? 1 : 0;
        if (sounding >= kMaxVoices) {
            Voice* victim = nullptr;
            for (auto& v : voices_)
                if (v.active() && !v.fading() && v.releasing() && (!victim || v.order() < victim->order())) victim = &v;
            if (!victim)
                for (auto& v : voices_)
                    if (v.active() && !v.fading() && (!victim || v.order() < victim->order())) victim = &v;
            if (victim) victim->fadeOut();
        }
        for (auto& v : voices_)
            if (!v.active()) return v;
        // the pool is full of fading voices: take the quietest-to-be, the oldest
        Voice* oldest = &voices_[0];
        for (auto& v : voices_)
            if (v.order() < oldest->order()) oldest = &v;
        return *oldest;
    }

    double sampleRate_ = 48000.0;
    int maxBlock_ = 512;
    std::vector<std::shared_ptr<const Instrument>> library_;
    std::array<Voice, kPool> voices_{};
    std::uint64_t order_ = 0;
    Program program_;
    fx::Effects effects_;
    Controls controls_;
    bool sustain_ = false;
    std::array<bool, 128> sustained_{};
};

}  // namespace m100
