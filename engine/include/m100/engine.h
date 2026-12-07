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
#include "m100/combination.h"
#include "m100/program.h"
#include "m100/voice.h"

namespace m100 {

// What a display follows: the newest note that sounds. An envelope by its
// stage, how far that stage has run and its level; the filter by the cutoff
// it stands at after envelope, tracking and modulation.
struct EgFollow {
    Eg::Stage stage = Eg::Stage::Idle;
    float progress = 0.0f;  // 0..1 within the stage
    float value = 0.0f;     // -1..1
};
struct Follow {
    bool active = false;  // a voice of OSC 1 sounds
    EgFollow pitch, filter, amp;
    float cutoffHz = 0.0f;
    int seqStep = -1;  // the wave sequence's step, -1: none
    float seqProgress = 0.0f;
    bool osc2 = false;  // the same note has a voice of OSC 2
    EgFollow filter2, amp2;
    float cutoffHz2 = 0.0f;
};

class Engine {
public:
    static constexpr int kMaxVoices = 64;            // polyphony (oscillators)
    static constexpr int kSeqLayers = 4;  // zones of a key a wave sequence plays at once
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
        combi_.timbres[0].program.osc1.multisound = 0;
    }

    // Copied; EG shapes apply from the next note, everything else at once.
    // A program plays as a combination of one timbre with its own effects.
    void setProgram(const Program& p) noexcept { setCombination(Combination::single(p)); }

    void setCombination(const Combination& c) noexcept {
        combi_ = c;
        effects_.configure(c.fx);
        fxMod_ = {};
    }
    const Combination& combination() const noexcept { return combi_; }
    const Program& program() const noexcept { return combi_.timbres[0].program; }

    // channel 0..15: the per-note expression channel (MPE); 0 without MPE.
    void noteOn(int note, int velocity, int channel = 0) noexcept {
        if (note < 0 || note > 127) return;
        if (velocity <= 0) { noteOff(note, channel); return; }
        for (const Timbre& t : combi_.timbres) {
            if (!t.plays(note, velocity)) continue;
            const int n = note + t.transpose;
            if (n < 0 || n > 127) continue;
            const Program& p = t.program;
            // unison: the voices of a key spread in pitch and across the field
            const int stack = p.mode == OscMode::Drum ? 1 : std::clamp(p.unison, 1, 4);
            for (int u = 0; u < stack; ++u) {
            const double place = stack == 1 ? 0.0 : 2.0 * u / (stack - 1) - 1.0;  // -1..1
            const double tune = p.tuneCents / 100.0 + place * 0.25 * std::clamp(p.unisonDetune, 0, 99) / 99.0;
            const double level = stack == 1 ? curves::ampGain(t.level) : curves::ampGain(t.level) / std::sqrt(stack);
            const float pan = std::clamp(static_cast<float>(std::clamp(t.pan, -50, 50)) / 50.0f +
                                             static_cast<float>(place * std::clamp(p.unisonSpread, 0, 99) / 99.0),
                                         -1.0f, 1.0f);
            auto os = [&](double semis, int oscLevel, int delay, bool drum) {
                return OscStart{semis, curves::ampGain(oscLevel) * level, delay, drum, note,
                                std::clamp(channel, 0, 15), pan};
            };
            const WaveSeq* seq = p.seq.on ? &p.seq : nullptr;
            switch (p.mode) {
                case OscMode::Single:
                    startOsc(t, p.osc1, os(12.0 * p.osc1.octave + tune, p.osc1.level, 0, false), n, velocity, nullptr,
                             seq);
                    break;
                case OscMode::Double: {
                    const OscStart o1 = os(12.0 * p.osc1.octave + tune, p.osc1.level, 0, false);
                    const int delay = static_cast<int>(curves::egSeconds(p.osc2Delay) * sampleRate_);
                    OscStart o2 = os(12.0 * p.osc2.octave + p.osc2Interval + p.osc2Detune / 100.0 + tune,
                                     p.osc2.level, delay, false);
                    o2.osc2 = true;
                    if (p.xmodMode == XmodMode::Mix) {
                        startOsc(t, p.osc1, o1, n, velocity, nullptr, seq);
                        startOsc(t, p.osc2, o2, n, velocity);
                    } else {
                        // OSC 2 modulates inside the voices of OSC 1: its first
                        // matching zone, at its own level (not the timbre's)
                        XmodStart x = firstZone(p.osc2.multisound, n, velocity);
                        x.semitones = o2.semitones;
                        x.gain = curves::ampGain(p.osc2.level);
                        x.delaySamples = delay;
                        startOsc(t, p.osc1, o1, n, velocity, &x, seq);
                    }
                    break;
                }
                case OscMode::Drum:
                    startOsc(t, p.osc1, os(tune, p.osc1.level, 0, true), n, velocity);
                    break;
            }
            }
        }
    }

    // channel -1 releases the key on every channel. With the pedal down the
    // voices are only marked: each voice remembers that its own key is up, so
    // the same key on another channel (MPE) or struck again stays held.
    void noteOff(int note, int channel = -1) noexcept {
        if (note < 0 || note > 127) return;
        for (auto& v : voices_) {
            if (!v.active() || v.key() != note || (channel >= 0 && v.channel() != channel)) continue;
            if (sustain_) v.holdForPedal();
            else v.release();
        }
    }

    // 0..1, channel pressure for all notes
    void aftertouch(double v) noexcept { controls_.aftertouch = std::clamp(v, 0.0, 1.0); }

    // Per-note expression of an MPE member channel (1..15; 0 is unused).
    void channelBend(int ch, double semitones) noexcept {
        if (ch >= 0 && ch < 16) controls_.ch[static_cast<std::size_t>(ch)].bend = std::pow(2.0, semitones / 12.0);
    }
    void channelPressure(int ch, double v) noexcept {
        if (ch >= 0 && ch < 16) controls_.ch[static_cast<std::size_t>(ch)].pressure = std::clamp(v, 0.0, 1.0);
    }
    void channelSlide(int ch, double v) noexcept {
        if (ch >= 0 && ch < 16) controls_.ch[static_cast<std::size_t>(ch)].slide = std::clamp(v, 0.0, 1.0);
    }

    void sustain(bool on) noexcept {
        sustain_ = on;
        if (on) return;
        for (auto& v : voices_)
            if (v.active()) v.pedalUp();
    }

    // semitones, e.g. +-2 for a full bend
    void pitchBend(double semitones) noexcept { controls_.bend = std::pow(2.0, semitones / 12.0); }

    // 0..1
    void tempo(double bpm) noexcept { controls_.bpm = std::isfinite(bpm) && bpm > 0.0 ? bpm : 120.0; }
    // The song position in quarter notes at the next render (bar lock of the
    // wave sequence); negative when the transport is stopped. It runs on
    // with the tempo until it is set again.
    void transport(double beat) noexcept { controls_.beat = std::isfinite(beat) ? beat : -1.0; }
    void modWheel(double v) noexcept { controls_.modWheel = std::clamp(v, 0.0, 1.0); }

    // MIDI Reset All Controllers: wheel, bend and pressure back to rest and
    // the pedal up. Per-note expression (MPE) is its channel's own business.
    void resetControllers() noexcept {
        controls_.modWheel = 0.0;
        controls_.aftertouch = 0.0;
        controls_.bend = 1.0;
        sustain(false);
    }

    void allNotesOff() noexcept {
        sustain_ = false;
        for (auto& v : voices_) v.release();
    }

    // Adds the voices to left/right, then runs the effects over the result
    // (in place). The caller clears the buffers.
    void render(float* left, float* right, int frames) noexcept {
        for (auto& v : voices_) v.render(left, right, frames, controls_);
        modulateEffects();
        effects_.process(left, right, frames);
        if (controls_.beat >= 0.0) controls_.beat += frames * controls_.bpm / (60.0 * sampleRate_);
    }

    const fx::Effects& effects() const noexcept { return effects_; }

    // Voices sounding, not counting those fading out after being stolen.
    int activeVoices() const noexcept {
        int n = 0;
        for (const auto& v : voices_) n += v.active() && !v.fading() ? 1 : 0;
        return n;
    }

    // The state of the newest sounding note, for the editor's graphs. Voices
    // fading out after being stolen do not count.
    Follow follow() const noexcept {
        const Voice* v1 = nullptr;
        for (const auto& v : voices_)
            if (v.active() && !v.fading() && !v.osc2() && (!v1 || v.order() > v1->order())) v1 = &v;
        Follow f;
        if (!v1) return f;
        const auto eg = [](const Eg& e) {
            return EgFollow{e.stage(), static_cast<float>(e.progress()), static_cast<float>(e.value())};
        };
        f.active = true;
        f.pitch = eg(v1->pitchEg());
        f.filter = eg(v1->filterEg());
        f.amp = eg(v1->ampEg());
        f.cutoffHz = static_cast<float>(v1->cutoffHz());
        f.seqStep = v1->seqStep();
        f.seqProgress = static_cast<float>(v1->seqProgress());
        const Voice* v2 = nullptr;
        for (const auto& v : voices_)
            if (v.active() && !v.fading() && v.osc2() && v.key() == v1->key() && v.channel() == v1->channel() &&
                (!v2 || v.order() > v2->order()))
                v2 = &v;
        if (v2) {
            f.osc2 = true;
            f.filter2 = eg(v2->filterEg());
            f.amp2 = eg(v2->ampEg());
            f.cutoffHz2 = static_cast<float>(v2->cutoffHz());
        }
        return f;
    }

    double sampleRate() const noexcept { return sampleRate_; }
    int maxBlock() const noexcept { return maxBlock_; }
    const Voice& voice(int i) const noexcept { return voices_[static_cast<std::size_t>(i)]; }

private:
    // The effects' destinations of the matrix (of the first timbre): balance
    // and parameter A of both slots, from the mod wheel and aftertouch.
    void modulateEffects() noexcept {
        std::array<double, 4> sum{};
        for (const ModSlot& s : combi_.timbres[0].program.mod.slot) {
            if (!isFxDest(s.dest) || s.amount == 0) continue;
            double x = 0.0;
            if (s.source == ModSource::ModWheel) x = controls_.modWheel;
            else if (s.source == ModSource::Aftertouch) x = controls_.aftertouch;
            else continue;
            sum[static_cast<std::size_t>(s.dest) - static_cast<std::size_t>(ModDest::Fx1Balance)] += curves::depth(s.amount) * x;
        }
        const std::array<int, 4> d{static_cast<int>(std::lround(100.0 * sum[0])), static_cast<int>(std::lround(100.0 * sum[1])),
                                   static_cast<int>(std::lround(99.0 * sum[2])), static_cast<int>(std::lround(99.0 * sum[3]))};
        if (d == fxMod_) return;
        fxMod_ = d;
        fx::Settings s = combi_.fx;
        for (std::size_t k = 0; k < 2; ++k) {
            s.slot[k].balance = std::clamp(s.slot[k].balance + d[k], 0, 100);
            s.slot[k].a = std::clamp(s.slot[k].a + d[k + 2], 0, 99);
        }
        effects_.configure(s);
    }

    // The first zone of a multisound that plays the note (sample and zone
    // null when there is none).
    XmodStart firstZone(int ms, int note, int velocity) const noexcept { return nthZone(ms, note, velocity, 0); }

    // The n-th zone (from 0) of a multisound that plays the note.
    XmodStart nthZone(int ms, int note, int velocity, int n) const noexcept {
        XmodStart x;
        const Instrument* inst = multisound(ms);
        if (!inst) return x;
        for (const Zone& z : inst->zones) {
            if (!z.matches(note, velocity)) continue;
            if (z.sample < 0 || z.sample >= static_cast<int>(inst->samples.size())) continue;
            if (n-- > 0) continue;
            x.sample = &inst->samples[static_cast<std::size_t>(z.sample)];
            x.zone = &z;
            break;
        }
        return x;
    }

    void startOsc(const Timbre& t, const Osc& o, const OscStart& os, int note, int velocity,
                  const XmodStart* x = nullptr, const WaveSeq* seq = nullptr) noexcept {
        if (seq) {
            // a wave sequence: one voice that reads the steps' samples in turn
            // A multisound with several zones on the key (layers) gets a
            // voice per layer; a step with fewer zones is silent in the rest.
            for (int layer = 0; layer < kSeqLayers; ++layer) {
                SeqStart q;
                bool any = false;
                for (int k = 0; k < std::clamp(seq->steps, 1, WaveSeq::kSteps); ++k) {
                    const int ms = seq->step[static_cast<std::size_t>(k)].multisound;
                    XmodStart z = nthZone(ms, note, velocity, layer);
                    const bool mute = !z.sample;
                    if (mute) z = firstZone(ms, note, velocity);
                    if (!z.sample) continue;  // nothing on this key: the step is left out
                    any = any || !mute;
                    q.step[static_cast<std::size_t>(q.count++)] = {z.sample, z.zone, k, mute};
                }
                if (!any) break;
                allocate().start(*q.step[0].sample, *q.step[0].zone, t.program, os, note, velocity, sampleRate_,
                                 ++order_, x, &q);
            }
            return;
        }
        const Instrument* inst = multisound(o.multisound);
        if (!inst) return;
        for (const Zone& z : inst->zones) {
            if (!z.matches(note, velocity)) continue;
            if (z.sample < 0 || z.sample >= static_cast<int>(inst->samples.size())) continue;
            Voice& v = allocate();
            v.start(inst->samples[static_cast<std::size_t>(z.sample)], z, t.program, os, note, velocity, sampleRate_,
                    ++order_, x);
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
    // on the heap, allocated once: a voice carries its comb's delay line, and
    // the pool would not fit on a small thread stack
    std::vector<Voice> voices_ = std::vector<Voice>(kPool);
    std::uint64_t order_ = 0;
    Combination combi_ = Combination::single(Program{});
    fx::Effects effects_;
    std::array<int, 4> fxMod_{};  // what the matrix adds to the effects now
    Controls controls_;
    bool sustain_ = false;
};

}  // namespace m100
