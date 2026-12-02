// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// One voice: the sample read with the band-limited interpolator, then VDF
// and VDA, steered by three EGs and an MG. Control values (pitch, cutoff,
// gain) are recomputed every kControlBlock samples; the gain is ramped
// linearly across the block so it never steps.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

#include "m100/curves.h"
#include "m100/eg.h"
#include "m100/filter.h"
#include "m100/instrument.h"
#include "m100/mg.h"
#include "m100/modmatrix.h"
#include "m100/program.h"
#include "m100/sinc.h"

namespace m100 {

// How one oscillator of a note starts (set up by the engine from the program).
struct OscStart {
    double semitones = 0.0;  // octave, interval, detune and tune together
    double gain = 1.0;       // oscillator level
    int delaySamples = 0;    // silent wait before the voice starts
    bool drum = false;       // one-shot, ignores key release
    int key = -1;            // the key that started it (before transpose), for key-off
    int channel = 0;         // 0..15: the MPE channel whose expression it follows
    float pan = 0.0f;        // -1..1, added to the zone's pan
};

// Performance controls shared by all voices.
struct Controls {
    double bend = 1.0;        // pitch factor, all notes
    double modWheel = 0.0;    // 0..1
    double aftertouch = 0.0;  // 0..1, channel pressure without MPE

    // Per-note expression (MPE): a note started on channel n reads ch[n].
    // Without MPE every note is on channel 0, which stays neutral.
    struct Channel {
        double bend = 1.0;      // pitch factor
        double pressure = 0.0;  // 0..1
        double slide = 0.0;     // 0..1 (CC 74)
    };
    std::array<Channel, 16> ch{};
};

class Voice {
public:
    static constexpr int kControlBlock = 16;
    static constexpr double kStealFadeSeconds = 0.005;
    static constexpr double kMaxSemitones = 192.0;  // transposition of a zone, 16 octaves
    static constexpr double kMaxStep = 65536.0;     // source frames per output sample

    void start(const PreparedSample& s, const Zone& z, const Program& prog, const OscStart& osc, int note,
               int velocity, double outRate, std::uint64_t order) noexcept {
        sample_ = &s;
        prog_ = &prog;
        note_ = note;
        key_ = osc.key >= 0 ? osc.key : note;
        channel_ = std::clamp(osc.channel, 0, 15);
        random_ = static_cast<double>((order * 2654435761u) % 20001u) / 10000.0 - 1.0;
        velocity_ = velocity;
        order_ = order;
        rate_ = outRate;
        drum_ = osc.drum;
        loop_ = z.loop && s.looped() && !drum_;
        double semis = static_cast<double>(note) - static_cast<double>(z.rootKey) + z.tuneCents / 100.0 +
                       osc.semitones;
        // a zone from a broken file must not make the read position run away
        semis = std::isfinite(semis) ? std::clamp(semis, -kMaxSemitones, kMaxSemitones) : 0.0;
        sustained_ = false;
        baseStep_ = s.rate() / outRate * std::pow(2.0, semis / 12.0);
        level_ = levelFor(baseStep_);
        pos_ = 0.0;
        delay_ = std::max(0, osc.delaySamples);
        fading_ = false;
        fadeGain_ = 1.0f;
        fadeDec_ = static_cast<float>(1.0 / std::max(1.0, kStealFadeSeconds * outRate));

        const double p = (std::clamp(z.pan + osc.pan, -1.0f, 1.0f) + 1.0) * Sinc::kPi / 4.0;
        const double zoneGain = std::pow(10.0, z.gainDb / 20.0) * osc.gain;
        panL_ = static_cast<float>(zoneGain * std::cos(p));
        panR_ = static_cast<float>(zoneGain * std::sin(p));
        basePan_ = std::clamp(z.pan + osc.pan, -1.0f, 1.0f);
        zoneGain_ = zoneGain;
        velGain_ = curves::velocityGain(velocity, prog.ampVelocity);
        kbdGainDb_ = curves::depth(prog.ampKbdTrack) * 6.0 * (note - 60) / 12.0;

        pitchEg_.start(prog.pitchEg, outRate);
        filterEg_.start(prog.filterEg, outRate);
        ampEg_.start(prog.ampEg, outRate);
        mg_.start(prog.mg, outRate, static_cast<std::uint32_t>(order));
        vdf_.reset();
        gain_ = 0.0f;
        counter_ = 0;
        active_ = true;
    }

    void release() noexcept {
        sustained_ = false;
        if (drum_) return;
        if (delay_ > 0) { active_ = false; return; }  // released before it sounded
        pitchEg_.release();
        filterEg_.release();
        ampEg_.release();
    }

    // Taken for a new note: fades out within kStealFadeSeconds.
    void fadeOut() noexcept {
        fading_ = true;
        if (delay_ > 0) active_ = false;
    }

    void kill() noexcept { active_ = false; }

    // Key released while the sustain pedal is down: the voice is released
    // when the pedal comes up.
    void holdForPedal() noexcept { sustained_ = true; }
    bool heldByPedal() const noexcept { return sustained_; }
    void pedalUp() noexcept {
        if (!sustained_) return;
        sustained_ = false;
        release();
    }

    bool active() const noexcept { return active_; }
    bool fading() const noexcept { return fading_; }
    bool releasing() const noexcept { return ampEg_.released(); }
    int note() const noexcept { return note_; }
    int key() const noexcept { return key_; }
    int channel() const noexcept { return channel_; }
    std::uint64_t order() const noexcept { return order_; }
    int mipLevel() const noexcept { return level_; }
    double step() const noexcept { return step_; }
    double cutoffHz() const noexcept { return cutoffHz_; }

    // Adds n frames to left/right.
    void render(float* left, float* right, int n, const Controls& c) noexcept {
        if (!active_) return;
        int i = 0;
        if (delay_ > 0) {
            const int wait = std::min(delay_, n);
            delay_ -= wait;
            i = wait;
        }
        const Sinc& sinc = Sinc::table();
        const MipLevel* lv = &sample_->level(level_);
        for (; i < n; ++i) {
            if (counter_ == 0) {
                if (!control(c)) { active_ = false; return; }
                lv = &sample_->level(level_);  // control() may change the level
                counter_ = kControlBlock;
            }
            --counter_;
            if (!loop_ && pos_ >= lv->frames) { active_ = false; return; }

            const int ip = static_cast<int>(pos_);
            float x = sinc.interpolate(lv->at(ip), pos_ - ip, cutoffIndex_);
            x = vdf_.process(x) * gain_;
            gain_ += gainInc_;
            if (fading_) {
                fadeGain_ -= fadeDec_;
                if (fadeGain_ <= 0.0f) { active_ = false; return; }
                x *= fadeGain_;
            }
            left[i] += x * panL_;
            right[i] += x * panR_;

            pos_ += step_;
            if (loop_) pos_ = wrapped(pos_, *lv);
        }
    }

private:
    // A position past the loop end, folded back into the loop. One fmod, not
    // a subtraction per loop pass: a large step must not stall the audio thread.
    static double wrapped(double pos, const MipLevel& lv) noexcept {
        if (pos < lv.frames) return pos;
        return lv.loopStart + std::fmod(pos - lv.loopStart, static_cast<double>(lv.loopLength));
    }

    // The mip level at which a step lands in [1, 2) (or as close as there is).
    int levelFor(double absoluteStep) const noexcept {
        int l = 0;
        while (l + 1 < sample_->levels() && absoluteStep / std::ldexp(1.0, l) >= 2.0) ++l;
        return l;
    }

    // Moves to another mip level, keeping the position in the sound.
    void switchLevel(int l) noexcept {
        if (l == level_) return;
        pos_ = std::ldexp(pos_, level_ - l);
        level_ = l;
        const MipLevel& lv = sample_->level(level_);
        if (loop_) pos_ = wrapped(pos_, lv);
    }

    // Advances the EGs and the MG one control block; false when the voice ended.
    bool control(const Controls& c) noexcept {
        const Program& p = *prog_;
        const Controls::Channel& chn = c.ch[static_cast<std::size_t>(channel_)];
        const double pe = pitchEg_.advance(kControlBlock);
        const double fe = filterEg_.advance(kControlBlock);
        const double ae = ampEg_.advance(kControlBlock);

        // modulation matrix: sum the slots per destination
        std::array<double, kModDests> mod{};
        for (const ModSlot& s : p.mod.slot) {
            if (s.source == ModSource::None || s.dest == ModDest::None || s.amount == 0) continue;
            double x = 0.0;
            switch (s.source) {
                case ModSource::None: break;
                case ModSource::PitchEg: x = pe; break;
                case ModSource::FilterEg: x = fe; break;
                case ModSource::AmpEg: x = ae; break;
                case ModSource::Mg: x = lastMg_; break;
                case ModSource::Velocity: x = velocity_ / 127.0; break;
                case ModSource::Key: x = (note_ - 60) / 60.0; break;
                case ModSource::ModWheel: x = c.modWheel; break;
                case ModSource::Aftertouch: x = std::max(c.aftertouch, chn.pressure); break;
                case ModSource::Pressure: x = chn.pressure; break;
                case ModSource::Slide: x = chn.slide; break;
                case ModSource::Random: x = random_; break;
            }
            mod[static_cast<std::size_t>(s.dest)] += curves::depth(s.amount) * x;
        }
        auto md = [&](ModDest d) { return mod[static_cast<std::size_t>(d)]; };

        MgParams mgp = p.mg;
        mg_.set(mgp);
        const double m = mg_.advance(kControlBlock, std::pow(8.0, std::clamp(md(ModDest::MgRate), -1.0, 1.0)));
        lastMg_ = m;

        if (ampEg_.done() && gain_ <= 1e-6f) return false;

        // pitch
        const double mgPitch = curves::depth(p.mgPitch) + c.modWheel * curves::depth(p.modWheelPitch);
        const double semis = 12.0 * curves::depth(p.pitchEgIntensity) * pe + 12.0 * std::min(1.0, mgPitch) * m +
                             12.0 * md(ModDest::Pitch);
        const double wanted = baseStep_ * c.bend * chn.bend * std::pow(2.0, semis / 12.0);
        const double absolute = std::isfinite(wanted) ? std::clamp(wanted, 0.0, kMaxStep) : baseStep_;
        switchLevel(levelFor(absolute));
        step_ = absolute / std::ldexp(1.0, level_);
        cutoffIndex_ = Sinc::indexFor(Sinc::cutoffForStep(step_));

        // filter: octaves above the panel cutoff
        const double oct = curves::depth(p.filterKbdTrack) * (note_ - 60) / 12.0 +
                           8.0 * curves::depth(p.filterEgIntensity) * fe +
                           4.0 * curves::depth(p.filterVelocity) * curves::velocityBipolar(velocity_) / 2.0 +
                           4.0 * curves::depth(p.mgFilter) * m + 4.0 * md(ModDest::Cutoff);
        cutoffHz_ = curves::cutoffHz(p.cutoff) * std::pow(2.0, oct);
        const double res = std::clamp(p.resonance + 99.0 * md(ModDest::Resonance), 0.0, 99.0);
        vdf_.set(p.filterMode, cutoffHz_, curves::resonanceQ(res), rate_);

        // pan
        if (md(ModDest::Pan) != 0.0 || panMoved_) {
            const double pan = std::clamp(basePan_ + md(ModDest::Pan), -1.0, 1.0);
            const double a = (pan + 1.0) * Sinc::kPi / 4.0;
            panL_ = static_cast<float>(zoneGain_ * std::cos(a));
            panR_ = static_cast<float>(zoneGain_ * std::sin(a));
            panMoved_ = md(ModDest::Pan) != 0.0;
        }

        // amplifier
        // a finished amp EG always ends in silence, whatever its release level
        const double env = ampEg_.done() ? 0.0 : std::max(0.0, ae);
        const double target = curves::ampGain(p.level) * curves::ampGain(99.0 * env) * velGain_ *
                              std::pow(10.0, (kbdGainDb_ + 24.0 * md(ModDest::Level)) / 20.0);
        gainInc_ = (static_cast<float>(std::min(target, 4.0)) - gain_) / kControlBlock;
        return true;
    }

    const PreparedSample* sample_ = nullptr;
    const Program* prog_ = nullptr;
    bool active_ = false;
    int note_ = -1;
    int key_ = -1;
    int channel_ = 0;
    double random_ = 0.0;
    double lastMg_ = 0.0;
    bool panMoved_ = false;
    float basePan_ = 0.0f;
    double zoneGain_ = 1.0;
    int velocity_ = 0;
    std::uint64_t order_ = 0;
    double rate_ = 48000.0;
    bool loop_ = false;
    bool drum_ = false;
    bool fading_ = false;
    bool sustained_ = false;
    float fadeGain_ = 1.0f, fadeDec_ = 1.0f;
    int delay_ = 0;
    int level_ = 0;
    int cutoffIndex_ = 0;
    double baseStep_ = 1.0;
    double step_ = 1.0;
    double pos_ = 0.0;
    double velGain_ = 1.0, kbdGainDb_ = 0.0, cutoffHz_ = 20000.0;
    float panL_ = 0.0f, panR_ = 0.0f;
    float gain_ = 0.0f, gainInc_ = 0.0f;
    int counter_ = 0;
    Eg pitchEg_, filterEg_, ampEg_;
    Mg mg_;
    Vdf vdf_;
};

}  // namespace m100
