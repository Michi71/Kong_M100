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
#include "m100/shaper.h"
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
    bool osc2 = false;       // the voice of OSC 2 (destination OSC 2 Level)
};

// OSC 2 as the modulator inside the voice of OSC 1 (X-Mod Ring and PM).
struct XmodStart {
    const PreparedSample* sample = nullptr;
    const Zone* zone = nullptr;
    double semitones = 0.0;  // octave, interval, detune and tune of OSC 2
    double gain = 1.0;       // OSC 2 level
    int delaySamples = 0;    // the modulation sets in later
};

// The steps of a wave sequence, resolved for one note: the engine looks up
// each step's sample and zone, steps without one are left out.
struct SeqStart {
    struct Step {
        const PreparedSample* sample = nullptr;
        const Zone* zone = nullptr;
        int index = 0;  // the step in Program::seq
        bool mute = false;  // this layer has no zone here: the step is silent
    };
    std::array<Step, WaveSeq::kSteps> step{};
    int count = 0;
};

// One read head on a prepared sample: mip level, position and step.
struct Reader {
    const PreparedSample* sample = nullptr;
    const MipLevel* lv = nullptr;
    bool loop = false;
    int level = 0;
    int cutoffIndex = 0;
    double baseStep = 1.0;  // level-0 frames per output sample at the note's pitch
    double step = 1.0;      // frames of the current level per output sample
    double pos = 0.0;
    float gain = 1.0f;      // wave sequence: the step's zone gain against the first step's
    double period0 = 0.0;   // level-0 frames in one period of the played note
    double pmFrames = 0.0;  // PM: frames of the current level at full phase swing

    void start(const PreparedSample& s, bool looped, double base) noexcept {
        sample = &s;
        loop = looped;
        baseStep = base;
        level = levelFor(base);
        lv = &s.level(level);
        pos = 0.0;
    }

    // A position past the loop end, folded back into the loop. One fmod, not
    // a subtraction per loop pass: a large step must not stall the audio thread.
    static double wrapped(double pos, const MipLevel& lv) noexcept {
        if (pos < lv.frames) return pos;
        return lv.loopStart + std::fmod(pos - lv.loopStart, static_cast<double>(lv.loopLength));
    }

    // The mip level at which a step lands in [1, 2) (or as close as there is).
    int levelFor(double absoluteStep) const noexcept {
        int l = 0;
        while (l + 1 < sample->levels() && absoluteStep / std::ldexp(1.0, l) >= 2.0) ++l;
        return l;
    }

    // Moves to another mip level, keeping the position in the sound.
    void switchLevel(int l) noexcept {
        if (l == level) return;
        pos = std::ldexp(pos, level - l);
        level = l;
        lv = &sample->level(level);
        if (loop) pos = wrapped(pos, *lv);
    }

    // absolute: level-0 frames per output sample. spread > 1 band-limits as
    // if the step were that much larger (for the side bands of X-Mod).
    void setStep(double absolute, double spread = 1.0) noexcept {
        switchLevel(levelFor(absolute * spread));
        step = absolute / std::ldexp(1.0, level);
        cutoffIndex = Sinc::indexFor(Sinc::cutoffForStep(step * spread));
    }

    bool ended() const noexcept { return !loop && pos >= lv->frames; }

    float read(const Sinc& sinc) const noexcept {
        const int ip = static_cast<int>(pos);
        return sinc.interpolate(lv->at(ip), pos - ip, cutoffIndex);
    }

    // Reads `offset` frames away from the position (phase modulation): inside
    // the loop it stays in the loop, elsewhere inside the sample.
    float readAt(const Sinc& sinc, double offset) const noexcept {
        if (!(std::fabs(offset) < 1e9)) offset = 0.0;
        double p = pos + offset;
        if (loop && pos >= lv->loopStart) {
            double r = std::fmod(p - lv->loopStart, static_cast<double>(lv->loopLength));
            if (r < 0.0) r += lv->loopLength;
            p = lv->loopStart + r;
        } else if (loop) {
            p = p < 0.0 ? 0.0 : wrapped(p, *lv);
        } else {
            p = std::clamp(p, 0.0, static_cast<double>(std::max(0, lv->frames - 1)));
        }
        const int ip = static_cast<int>(p);
        return sinc.interpolate(lv->at(ip), p - ip, cutoffIndex);
    }

    void advance() noexcept {
        pos += step;
        if (loop) pos = wrapped(pos, *lv);
    }

    // Hard sync: back to the start of the cycle (the loop start, or the
    // sample start of a one-shot), `since` output samples ago.
    void sync(double since) noexcept {
        pos = (loop ? lv->loopStart : 0.0) + since * step;
        if (loop) pos = wrapped(pos, *lv);
    }
};

// Performance controls shared by all voices.
struct Controls {
    double bend = 1.0;        // pitch factor, all notes
    double bpm = 120.0;       // host tempo, for tempo-synced wave sequences
    double beat = -1.0;  // the song position in quarter notes; negative: no transport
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
    static constexpr double kPmPeriods = 2.0;       // PM at depth 99: a full-scale modulator moves the phase this far
    static constexpr float kRingGain = 3.0f;        // makes up for the level a product loses
    static constexpr double kSyncOctaves = 3.0;     // Sync at depth 99: OSC 1 this far above its pitch
    static constexpr double kMinSeqFade = 0.003;    // seconds: a step change never clicks

    void start(const PreparedSample& s, const Zone& z, const Program& prog, const OscStart& osc, int note,
               int velocity, double outRate, std::uint64_t order, const XmodStart* x = nullptr,
               const SeqStart* q = nullptr) noexcept {
        prog_ = &prog;
        note_ = note;
        key_ = osc.key >= 0 ? osc.key : note;
        channel_ = std::clamp(osc.channel, 0, 15);
        random_ = static_cast<double>((order * 2654435761u) % 20001u) / 10000.0 - 1.0;
        velocity_ = velocity;
        order_ = order;
        rate_ = outRate;
        drum_ = osc.drum;
        osc2_ = osc.osc2;
        double semis = static_cast<double>(note) - static_cast<double>(z.rootKey) + z.tuneCents / 100.0 +
                       osc.semitones;
        // a zone from a broken file must not make the read position run away
        semis = std::isfinite(semis) ? std::clamp(semis, -kMaxSemitones, kMaxSemitones) : 0.0;
        sustained_ = false;
        a_.start(s, z.loop && s.looped() && !drum_, s.rate() / outRate * std::pow(2.0, semis / 12.0));
        hz_ = std::max(1.0, 440.0 * std::pow(2.0, (note - 69 + osc.semitones) / 12.0));
        a_.period0 = a_.baseStep * outRate / hz_;
        a_.gain = 1.0f;

        seqCount_ = 0;
        if (q && q->count > 0 && !drum_) {
            seqCount_ = std::min(q->count, WaveSeq::kSteps);
            const double first = std::pow(10.0, z.gainDb / 20.0);
            for (int k = 0; k < seqCount_; ++k) {
                const SeqStart::Step& st = q->step[static_cast<std::size_t>(k)];
                double ss = static_cast<double>(note) - static_cast<double>(st.zone->rootKey) +
                            st.zone->tuneCents / 100.0 + osc.semitones;
                // the step's own transpose and level
                const WaveSeqStep& sp = prog.seq.step[static_cast<std::size_t>(std::clamp(st.index, 0, WaveSeq::kSteps - 1))];
                const double up = std::clamp(sp.transpose, -24, 24);
                ss = std::isfinite(ss) ? std::clamp(ss + up, -kMaxSemitones, kMaxSemitones) : 0.0;
                const double base = st.sample->rate() / outRate * std::pow(2.0, ss / 12.0);
                slot_[static_cast<std::size_t>(k)] = {
                    st.sample, st.zone->loop && st.sample->looped(), base,
                    st.mute ? 0.0f
                            : static_cast<float>(std::pow(10.0, st.zone->gainDb / 20.0) / first * curves::ampGain(sp.level)),
                    st.index, base * outRate / (hz_ * std::pow(2.0, up / 12.0))};
            }
            // the first step sounds from the start, at its own pitch and level
            const SeqSlot& s0 = slot_[0];
            a_.start(*s0.sample, s0.loop, s0.baseStep);
            a_.gain = s0.gain;
            a_.period0 = s0.period0;
            seqIndex_ = 0;
            seqDir_ = 1;
            seqT_ = 0.0;
            seqLock_ = prog.seq.sync && prog.seq.lock && prog.seq.mode == SeqMode::Forward;
            xf_ = xfDone_ = false;
            gA_ = 1.0f;
            gB_ = gAInc_ = gBInc_ = 0.0f;
        }

        xmod_ = XmodMode::Mix;
        if (x && x->sample && x->zone && prog.xmodMode != XmodMode::Mix) {
            const Zone& mz = *x->zone;
            double ms = static_cast<double>(note) - static_cast<double>(mz.rootKey) + mz.tuneCents / 100.0 +
                        x->semitones;
            ms = std::isfinite(ms) ? std::clamp(ms, -kMaxSemitones, kMaxSemitones) : 0.0;
            xmod_ = prog.xmodMode;
            m_.start(*x->sample, mz.loop && x->sample->looped(), x->sample->rate() / outRate * std::pow(2.0, ms / 12.0));
            mDelay_ = std::max(0, x->delaySamples);
            mBaseGain_ = std::pow(10.0, mz.gainDb / 20.0) * x->gain;
            mGain_ = static_cast<float>(mBaseGain_);
            depth_ = static_cast<float>(std::clamp(curves::depth(prog.xmodDepth), 0.0, 1.0));
            mGainInc_ = depthInc_ = 0.0f;
            ratio_ = std::pow(2.0, std::clamp(x->semitones - osc.semitones, -48.0, 48.0) / 12.0);
            syncPhase_ = 0.0;
            syncInc_ = std::min(0.5, hz_ * ratio_ / outRate);
            syncHold_ = 0.0f;
        }
        delay_ = std::max(0, osc.delaySamples);
        vintage_ = false;
        shaper_.reset();
        // grains: OSC 1 alone, neither a wave sequence nor X-Mod nor a drum
        grain_ = prog.grain.on && !osc2_ && !drum_ && seqCount_ == 0 && xmod_ == XmodMode::Mix;
        if (grain_) {
            b_ = a_;
            grainFresh_ = true;
            grainPhase_[0] = 0.0;
            grainPhase_[1] = 0.5;
            grainSeed_ = static_cast<std::uint32_t>(order) * 2654435761u + 12345u;
        }
        holdPhase_ = 1.0;  // the first sample is taken at once
        held_ = 0.0f;
        noiseState_ = static_cast<std::uint32_t>(order * 2654435761u) | 1u;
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
        const bool own = osc2_ && prog.osc2Tone.own;  // OSC 2 with its own VDF and VDA EG
        filterEg_.start(own ? prog.osc2Tone.filterEg : prog.filterEg, outRate);
        ampEg_.start(own ? prog.osc2Tone.ampEg : prog.ampEg, outRate);
        mg_.start(prog.mg, outRate, static_cast<std::uint32_t>(order));
        mg2_.start(prog.mg2, outRate, static_cast<std::uint32_t>(order) + 77u);
        lastMg2_ = 0.0;
        driftSeed_ = static_cast<std::uint32_t>(order) * 747796405u + 2891336453u;
        drift_ = driftTarget_ = 0.0;
        driftWait_ = 0;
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
    int mipLevel() const noexcept { return a_.level; }
    double step() const noexcept { return a_.step; }
    XmodMode xmod() const noexcept { return xmod_; }
    double cutoffHz() const noexcept { return cutoffHz_; }
    // For a display that follows the voice.
    bool osc2() const noexcept { return osc2_; }
    const Eg& pitchEg() const noexcept { return pitchEg_; }
    const Eg& filterEg() const noexcept { return filterEg_; }
    const Eg& ampEg() const noexcept { return ampEg_; }
    // The step of the program's wave sequence that sounds (-1: no sequence)
    // and how far it has run, 0..1.
    int seqStep() const noexcept {
        return seqCount_ > 0 ? slot_[static_cast<std::size_t>(seqIndex_)].index : -1;
    }
    double seqProgress() const noexcept { return seqDur_ > 0.0 ? std::clamp(seqT_ / seqDur_, 0.0, 1.0) : 0.0; }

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
        for (; i < n; ++i) {
            if (counter_ == 0) {
                if (!control(c)) { active_ = false; return; }
                counter_ = kControlBlock;
            }
            --counter_;
            // Sync: OSC 2's cycle is over, OSC 1 starts again
            bool synced = false;
            float before = 0.0f, since = 0.0f;
            if (xmod_ == XmodMode::Sync) {
                syncPhase_ += syncInc_;
                if (syncPhase_ >= 1.0) {
                    syncPhase_ -= std::floor(syncPhase_);
                    since = static_cast<float>(std::clamp(syncPhase_ / syncInc_, 0.0, 1.0));
                    before = syncMix(sinc);
                    a_.sync(since);
                    if (seqCount_ > 0 && xf_) b_.sync(since);
                    synced = true;
                }
            }
            float x;
            if (grain_) {
                x = grains(sinc);
            } else if (seqCount_ == 0) {
                if (a_.ended()) {
                    // a one-shot shorter than OSC 2's cycle is silent until the restart
                    if (xmod_ != XmodMode::Sync) { active_ = false; return; }
                    x = 0.0f;
                } else {
                    x = xmod_ == XmodMode::Mix ? a_.read(sinc) : carrier(a_, sinc, modulator(sinc));
                }
            } else {
                // wave sequence: the step sounding and, in a fade, the next one
                const bool mix = xmod_ == XmodMode::Mix;
                const float m = mix ? 0.0f : modulator(sinc);
                x = a_.ended() ? 0.0f : (mix ? a_.read(sinc) : carrier(a_, sinc, m)) * a_.gain * gA_;
                if (xf_) {
                    if (!b_.ended()) x += (mix ? b_.read(sinc) : carrier(b_, sinc, m)) * b_.gain * gB_;
                    b_.advance();
                }
                gA_ += gAInc_;
                gB_ += gBInc_;
            }
            if (xmod_ == XmodMode::Sync) {
                // The jump at the restart is rounded off over the two samples
                // around it (polyBLEP), which costs one sample of delay.
                float out = syncHold_;
                if (synced) {
                    const float jump = x - before;
                    out += jump * 0.5f * since * since;
                    x -= jump * 0.5f * (1.0f - since) * (1.0f - since);
                }
                syncHold_ = x;
                x = out;
            }
            if (vintage_) x = vintage(x);
            if (shaper_.active()) x = shaper_.process(x);
            x = vdf_.process(x) * gain_;
            gain_ += gainInc_;
            if (fading_) {
                fadeGain_ -= fadeDec_;
                if (fadeGain_ <= 0.0f) { active_ = false; return; }
                x *= fadeGain_;
            }
            left[i] += x * panL_;
            right[i] += x * panR_;

            a_.advance();
        }
    }

private:
    // The next sample of OSC 2 as modulator (X-Mod).
    float modulator(const Sinc& sinc) noexcept {
        if (xmod_ == XmodMode::Sync) return 0.0f;  // OSC 2 only sets the period
        float m = 0.0f;
        if (mDelay_ > 0) --mDelay_;
        else if (!m_.ended()) {
            m = m_.read(sinc) * mGain_;
            m_.advance();
        }
        mGain_ += mGainInc_;
        depth_ += depthInc_;
        return m;
    }

    // Puts a grain's read head at the grain position, scattered by the spray.
    void place(Reader& r) noexcept {
        grainSeed_ = grainSeed_ * 1664525u + 1013904223u;
        const double rnd = static_cast<double>(grainSeed_ >> 8) / 8388608.0 - 1.0;  // -1..1
        const double at = std::clamp(grainPos_ + 0.5 * grainSpray_ * rnd, 0.0, 1.0);
        const double frames = static_cast<double>(r.lv->frames);
        // a one-shot's grain starts early enough to fit in front of the end
        const double room = r.loop ? frames - 1.0 : frames - 1.0 - r.step / std::max(1e-9, grainInc_);
        r.pos = std::clamp(at * (frames - 1.0), 0.0, std::max(0.0, room));
    }

    // Two grains half a length apart under a raised-cosine window: their
    // windows add up to one. `a_` is advanced by render, `b_` here.
    float grains(const Sinc& sinc) noexcept {
        if (grainFresh_) {
            place(a_);
            place(b_);
            grainFresh_ = false;
        }
        Reader* const r[2] = {&a_, &b_};
        float x = 0.0f;
        for (int k = 0; k < 2; ++k) {
            if (grainPhase_[k] >= 1.0) {
                grainPhase_[k] -= std::floor(grainPhase_[k]);
                place(*r[k]);
            }
            if (!r[k]->ended()) {
                double w = std::sin(Sinc::kPi * grainPhase_[k]);
                w *= w;
                // a one-shot's end inside the window (the pitch rose, or the
                // sample is shorter than a grain): faded over its last frames
                if (!r[k]->loop)
                    w *= std::min(1.0, (static_cast<double>(r[k]->lv->frames) - r[k]->pos) / (64.0 * std::max(1e-9, r[k]->step)));
                x += r[k]->read(sinc) * static_cast<float>(w);
            }
            grainPhase_[k] += grainInc_;
        }
        b_.advance();
        return x;
    }

    // A reader of OSC 1 with OSC 2 as its modulator: ring (the product, mixed
    // in by the depth) or phase modulation (OSC 2 moves the read position).
    float carrier(const Reader& r, const Sinc& sinc, float m) const noexcept {
        if (xmod_ == XmodMode::Sync) return r.read(sinc);
        if (xmod_ == XmodMode::Ring) return r.read(sinc) * (1.0f - depth_ + depth_ * kRingGain * m);
        return r.readAt(sinc, r.pmFrames * static_cast<double>(depth_ * m));
    }

    // The step after the current one, -1 when the sequence stays where it is.
    // The converter stage: noise, sample and hold, quantisation.
    float vintage(float x) noexcept {
        if (noiseGain_ > 0.0f) {
            noiseState_ = noiseState_ * 1664525u + 1013904223u;
            x += noiseGain_ * (static_cast<float>(noiseState_ >> 8) * (2.0f / 16777216.0f) - 1.0f);
        }
        if (holdInc_ < 1.0) {
            holdPhase_ += holdInc_;
            if (holdPhase_ >= 1.0) {
                holdPhase_ -= 1.0;
                held_ = x;
            }
            x = held_;
        }
        if (bitStep_ > 0.0f) x = std::round(x / bitStep_) * bitStep_;
        return x;
    }

    // Sync: what OSC 1 sounds like at this sample (as render() mixes it).
    float syncMix(const Sinc& sinc) const noexcept {
        if (seqCount_ == 0) return a_.ended() ? 0.0f : a_.read(sinc);
        float x = a_.ended() ? 0.0f : a_.read(sinc) * a_.gain * gA_;
        if (xf_ && !b_.ended()) x += b_.read(sinc) * b_.gain * gB_;
        return x;
    }

    int nextStep(SeqMode mode, int& dir) const noexcept {
        dir = seqDir_;
        if (seqCount_ < 2) return -1;
        switch (mode) {
            case SeqMode::Forward: return (seqIndex_ + 1) % seqCount_;
            case SeqMode::Once: return seqIndex_ + 1 < seqCount_ ? seqIndex_ + 1 : -1;
            case SeqMode::PingPong:
                if (seqIndex_ + dir < 0 || seqIndex_ + dir >= seqCount_) dir = -dir;
                return seqIndex_ + dir;
        }
        return -1;
    }

    // Moves the wave sequence one control block on: starts the fade into the
    // next step and makes it the current one when the fade is through.
    // False when the sequence has ended (its last sample played out).
    bool advanceSeq(const Controls& c, double rateMod) noexcept {
        const WaveSeq& w = prog_->seq;
        // seconds of one tempo unit: a sixteenth note, or a triplet sixteenth
        const double unit = (w.triplet ? 10.0 : 15.0) / std::clamp(c.bpm, 20.0, 999.0);
        if (seqLock_) {
            // bar lock, once at the start: the step the song is in, and how far
            seqLock_ = false;
            if (c.beat >= 0.0 && std::isfinite(c.beat)) {
                // counted over all the program's steps, so every key is in
                // the same place; a step this key has no sample for passes
                // to the next one that has
                const int steps = std::clamp(w.steps, 1, WaveSeq::kSteps);
                double total = 0.0;
                for (int i = 0; i < steps; ++i) total += std::max(1, w.step[static_cast<std::size_t>(i)].duration);
                double at = std::fmod(c.beat * (w.triplet ? 6.0 : 4.0), total);  // in units
                int step = 0;
                for (; step < steps - 1; ++step) {
                    const double d = std::max(1, w.step[static_cast<std::size_t>(step)].duration);
                    if (at < d) break;
                    at -= d;
                }
                int k = 0;
                while (k < seqCount_ && slot_[static_cast<std::size_t>(k)].index < step) ++k;
                if (k == seqCount_) k = 0;
                if (slot_[static_cast<std::size_t>(k)].index != step) at = 0.0;
                const SeqSlot& s = slot_[static_cast<std::size_t>(k)];
                a_.start(*s.sample, s.loop, s.baseStep);
                a_.gain = s.gain;
                a_.period0 = s.period0;
                seqIndex_ = k;
                seqT_ = at * unit;
            }
        }
        if (xfDone_) {
            a_ = b_;
            seqIndex_ = seqNext_;
            seqDir_ = seqNextDir_;
            seqT_ = std::max(0.0, seqT_ - seqDur_);
            xf_ = xfDone_ = false;
            gA_ = 1.0f;
            gB_ = gAInc_ = gBInc_ = 0.0f;
        }
        int dir = 1;
        const int next = nextStep(w.mode, dir);
        const WaveSeqStep& sp = w.step[static_cast<std::size_t>(slot_[static_cast<std::size_t>(seqIndex_)].index)];
        const double dur = w.sync ? std::max(1, sp.duration) * (w.triplet ? 10.0 : 15.0) / std::clamp(c.bpm, 20.0, 999.0)
                                  : curves::seqSeconds(sp.duration);
        const double fade = std::clamp(dur * std::clamp(sp.xfade, 0, 99) / 99.0, std::min(kMinSeqFade, dur), dur);
        seqDur_ = dur;
        seqT_ += kControlBlock / rate_ * std::pow(8.0, std::clamp(rateMod, -1.0, 1.0));
        if (next < 0) return xf_ || !a_.ended();
        if (!xf_ && seqT_ >= dur - fade) {
            const SeqSlot& n = slot_[static_cast<std::size_t>(next)];
            b_.start(*n.sample, n.loop, n.baseStep);
            b_.gain = n.gain;
            b_.period0 = n.period0;
            seqNext_ = next;
            seqNextDir_ = dir;
            xf_ = true;
        }
        if (xf_) {
            // equal power, ramped over the control block
            const double t = std::clamp((seqT_ - (dur - fade)) / fade, 0.0, 1.0);
            gAInc_ = (static_cast<float>(std::cos(t * Sinc::kPi / 2.0)) - gA_) / kControlBlock;
            gBInc_ = (static_cast<float>(std::sin(t * Sinc::kPi / 2.0)) - gB_) / kControlBlock;
            xfDone_ = t >= 1.0;
        }
        return true;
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
                case ModSource::Mg2: x = lastMg2_; break;
            }
            if (isFxDest(s.dest)) continue;  // the engine's
            mod[static_cast<std::size_t>(s.dest)] += curves::depth(s.amount) * x;
        }
        auto md = [&](ModDest d) { return mod[static_cast<std::size_t>(d)]; };

        MgParams mgp = p.mg;
        mg_.set(mgp);
        const double m = mg_.advance(kControlBlock, std::pow(8.0, std::clamp(md(ModDest::MgRate), -1.0, 1.0)));
        lastMg_ = m;
        mg2_.set(p.mg2);
        lastMg2_ = mg2_.advance(kControlBlock);
        // drift: a new random target a few times a second, approached slowly
        double drift = 0.0;
        if (p.drift > 0) {
            if (--driftWait_ <= 0) {
                driftSeed_ = driftSeed_ * 1664525u + 1013904223u;
                driftTarget_ = static_cast<double>(driftSeed_ >> 8) / 8388608.0 - 1.0;
                driftSeed_ = driftSeed_ * 1664525u + 1013904223u;
                driftWait_ = static_cast<int>(rate_ / kControlBlock * (0.15 + 0.35 * (driftSeed_ >> 8) / 16777216.0));
            }
            drift_ += (driftTarget_ - drift_) * std::min(1.0, kControlBlock * 6.0 / rate_);
            drift = 0.2 * std::min(p.drift, 99) / 99.0 * drift_;  // semitones
        }

        if (ampEg_.done() && gain_ <= 1e-6f) return false;
        if (seqCount_ > 0 && !advanceSeq(c, md(ModDest::SeqRate))) return false;

        // pitch
        const double mgPitch = curves::depth(p.mgPitch) + c.modWheel * curves::depth(p.modWheelPitch);
        const double semis = 12.0 * curves::depth(p.pitchEgIntensity) * pe + 12.0 * std::min(1.0, mgPitch) * m +
                             12.0 * md(ModDest::Pitch) + drift;
        const double bent = std::pow(2.0, semis / 12.0);
        const double wanted = a_.baseStep * c.bend * chn.bend * bent;
        const double absolute = std::isfinite(wanted) ? std::clamp(wanted, 0.0, kMaxStep) : a_.baseStep;
        double spread = 1.0;
        double up = 1.0;  // Sync: OSC 1 above its pitch
        if (xmod_ == XmodMode::Sync) {
            const double depth = std::clamp(curves::depth(p.xmodDepth) + md(ModDest::XmodDepth), 0.0, 1.0);
            up = std::pow(2.0, kSyncOctaves * depth);
            // OSC 2's frequency with the same bends as OSC 1
            syncInc_ = std::clamp(hz_ * ratio_ * absolute / std::max(1e-9, a_.baseStep) / rate_, 0.0, 0.5);
        } else if (xmod_ != XmodMode::Mix) {
            // X-Mod: the side bands reach beyond the carrier's own band, so
            // both readers are band-limited for a larger step (Carson's rule
            // for PM, the sum frequency for ring)
            double depth = std::clamp(curves::depth(p.xmodDepth) + md(ModDest::XmodDepth), 0.0, 1.0);
            const double mGain = std::min(4.0, mBaseGain_ * std::pow(10.0, 24.0 * md(ModDest::Osc2Level) / 20.0));
            // PM index in radians at depth 1, for a modulator at half scale
            // (as the waves and samples are)
            const double index = 2.0 * Sinc::kPi * kPmPeriods * mGain * 0.5;
            if (xmod_ == XmodMode::PM && index > 0.0) {
                // High notes get less index: side band n of the fundamental
                // lies at fc + n fm and is audible up to about n = 1.4 index + 3,
                // which has to stay below the Nyquist frequency.
                const double fc = hz_ * absolute / std::max(1e-9, a_.baseStep);
                const double room = (0.5 * rate_ - fc) / std::max(1.0, fc * ratio_);
                depth = std::min(depth, std::max(0.0, (room - 3.0) / 1.4) / index);
            }
            depthInc_ = (static_cast<float>(depth) - depth_) / kControlBlock;
            mGainInc_ = (static_cast<float>(mGain) - mGain_) / kControlBlock;
            const double mWanted = m_.baseStep * c.bend * chn.bend * bent;
            const double mAbsolute = std::isfinite(mWanted) ? std::clamp(mWanted, 0.0, kMaxStep) : m_.baseStep;
            spread = xmod_ == XmodMode::Ring ? 1.0 + depth : 1.0 + index * depth * ratio_;
            m_.setStep(mAbsolute, xmod_ == XmodMode::Ring ? spread : 1.0);
        }
        a_.setStep(up == 1.0 ? absolute : std::min(absolute * up, kMaxStep), spread);
        // the shaper's comb follows the pitch that is heard (in Sync, OSC 2's)
        ShaperParams shp = p.shaper;
        if (md(ModDest::Drive) != 0.0) shp.drive = std::clamp(shp.drive + static_cast<int>(99.0 * md(ModDest::Drive)), 0, 99);
        if (md(ModDest::Vowel) != 0.0) shp.vowel = std::clamp(shp.vowel + static_cast<int>(99.0 * md(ModDest::Vowel)), 0, 99);
        shaper_.set(shp, hz_ * (xmod_ == XmodMode::Sync ? ratio_ : 1.0) * absolute / std::max(1e-9, a_.baseStep),
                    rate_);
        a_.pmFrames = kPmPeriods * std::ldexp(a_.period0, -a_.level);
        if (grain_) {
            b_.setStep(up == 1.0 ? absolute : std::min(absolute * up, kMaxStep), spread);
            grainPos_ = std::clamp(std::clamp(p.grain.position, 0, 99) / 99.0 + md(ModDest::GrainPos), 0.0, 1.0);
            grainSpray_ = std::clamp(p.grain.spray, 0, 99) / 99.0;
            grainInc_ = 1.0 / std::max(8.0, curves::grainSeconds(p.grain.size) * rate_);
        }
        if (seqCount_ > 0 && xf_) {
            const double bWanted = b_.baseStep * c.bend * chn.bend * bent;
            b_.setStep(std::isfinite(bWanted) ? std::clamp(bWanted * up, 0.0, kMaxStep) : b_.baseStep, spread);
            b_.pmFrames = kPmPeriods * std::ldexp(b_.period0, -b_.level);
        }

        // filter: octaves above the panel cutoff
        // the converter stage
        const Vintage& vt = p.vintage;
        bitStep_ = vt.bits > 0 ? std::ldexp(1.0f, 1 - std::clamp(vt.bits, 4, 16)) : 0.0f;
        holdInc_ = vt.rate > 0 ? std::min(1.0, curves::vintageHz(vt.rate) / rate_) : 1.0;
        // -80 dB at 1, -30 dB at 99
        noiseGain_ = vt.noise > 0 ? static_cast<float>(std::pow(10.0, (-80.0 + 50.0 * std::min(vt.noise, 99) / 99.0) / 20.0)) : 0.0f;
        vintage_ = bitStep_ > 0.0f || holdInc_ < 1.0 || noiseGain_ > 0.0f;

        const bool own = osc2_ && p.osc2Tone.own;
        const double oct = curves::depth(p.filterKbdTrack) * (note_ - 60) / 12.0 +
                           8.0 * curves::depth(own ? p.osc2Tone.filterEgIntensity : p.filterEgIntensity) * fe +
                           4.0 * curves::depth(p.filterVelocity) * curves::velocityBipolar(velocity_) / 2.0 +
                           4.0 * curves::depth(p.mgFilter) * m + 4.0 * md(ModDest::Cutoff);
        cutoffHz_ = curves::cutoffHz(own ? p.osc2Tone.cutoff : p.cutoff) * std::pow(2.0, oct);
        const double res =
            std::clamp((own ? p.osc2Tone.resonance : p.resonance) + 99.0 * md(ModDest::Resonance), 0.0, 99.0);
        vdf_.set(own ? p.osc2Tone.filterMode : p.filterMode, cutoffHz_, curves::resonanceQ(res), rate_);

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
        double levelDb = kbdGainDb_ + 24.0 * md(ModDest::Level);
        if (osc2_) levelDb += 24.0 * md(ModDest::Osc2Level);
        const double target = curves::ampGain(p.level) * curves::ampGain(99.0 * env) * velGain_ *
                              std::pow(10.0, levelDb / 20.0);
        gainInc_ = (static_cast<float>(std::min(target, 4.0)) - gain_) / kControlBlock;
        return true;
    }

    const Program* prog_ = nullptr;
    Reader a_;  // OSC 1 (or the only oscillator of the voice)
    Reader b_;  // wave sequence: the step fading in
    Reader m_;  // OSC 2 as modulator (X-Mod)
    struct SeqSlot {
        const PreparedSample* sample = nullptr;
        bool loop = false;
        double baseStep = 1.0;
        float gain = 1.0f;
        int index = 0;
        double period0 = 0.0;  // level-0 frames in one period of the step's pitch
    };
    std::array<SeqSlot, WaveSeq::kSteps> slot_{};
    int seqCount_ = 0;  // 0: no wave sequence
    bool seqLock_ = false;
    int seqIndex_ = 0, seqNext_ = 0, seqDir_ = 1, seqNextDir_ = 1;
    double seqT_ = 0.0, seqDur_ = 0.0;  // seconds into the step, its length
    bool xf_ = false, xfDone_ = false;
    float gA_ = 1.0f, gB_ = 0.0f, gAInc_ = 0.0f, gBInc_ = 0.0f;
    XmodMode xmod_ = XmodMode::Mix;
    bool osc2_ = false;
    int mDelay_ = 0;
    double mBaseGain_ = 1.0, ratio_ = 1.0, hz_ = 440.0;
    float mGain_ = 0.0f, mGainInc_ = 0.0f, depth_ = 0.0f, depthInc_ = 0.0f;
    bool vintage_ = false;
    float bitStep_ = 0.0f, noiseGain_ = 0.0f, held_ = 0.0f;
    double holdPhase_ = 1.0, holdInc_ = 1.0;  // the converter's clock, in samples of its rate
    std::uint32_t noiseState_ = 1;
    double syncPhase_ = 0.0, syncInc_ = 0.0;  // OSC 2's cycle, in cycles
    float syncHold_ = 0.0f;                   // the sample held back for the polyBLEP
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
    bool drum_ = false;
    bool fading_ = false;
    bool sustained_ = false;
    float fadeGain_ = 1.0f, fadeDec_ = 1.0f;
    int delay_ = 0;
    double velGain_ = 1.0, kbdGainDb_ = 0.0, cutoffHz_ = 20000.0;
    float panL_ = 0.0f, panR_ = 0.0f;
    float gain_ = 0.0f, gainInc_ = 0.0f;
    int counter_ = 0;
    Eg pitchEg_, filterEg_, ampEg_;
    Mg mg_, mg2_;
    double lastMg2_ = 0.0;
    std::uint32_t driftSeed_ = 1;
    double drift_ = 0.0, driftTarget_ = 0.0;
    int driftWait_ = 0;
    Vdf vdf_;
    Shaper shaper_;
    bool grain_ = false, grainFresh_ = false;
    double grainPhase_[2] = {0.0, 0.5};
    double grainInc_ = 0.001, grainPos_ = 0.0, grainSpray_ = 0.0;
    std::uint32_t grainSeed_ = 1;
};

}  // namespace m100
