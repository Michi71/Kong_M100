// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// The effect section: two effect processors, serial or parallel, then a
// two-band master EQ. Each processor offers the same 33 types (plus Off),
// grouped the way late-80s workstations grouped theirs: reverbs, early
// reflections, delays, modulation, drive, EQ and two combinations. Every
// algorithm is this project's own (reverb.h, delay.h, ...).
//
// A type has three knobs A, B, C (0..99) whose meaning depends on the type
// (typeInfo() names them) and a balance: dry 0 .. 100 effect.
//
// All algorithms of both processors are allocated in prepare(); choosing a
// type on the audio thread only clears the chosen algorithm's state.
#pragma once

#include <array>
#include <string_view>

#include "m100/fx/common.h"
#include "m100/fx/delay.h"
#include "m100/fx/drive.h"
#include "m100/fx/modulation.h"
#include "m100/fx/reverb.h"
#include "m100/fx/rotary.h"

namespace m100::fx {

enum class Algo : std::uint8_t { None, Fdn, Early, Delay, Chorus, Phaser, Tremolo, Rotary, Drive, Eq, ChorusDelay, DelayHall };

struct TypeInfo {
    std::string_view name;
    Algo algo;
    std::array<std::string_view, 3> knobs;
};

inline constexpr std::array<TypeInfo, 34> kTypes{{
    {"Off", Algo::None, {"-", "-", "-"}},
    {"Hall", Algo::Fdn, {"Time", "Pre-Delay", "HF Damp"}},
    {"Ensemble Hall", Algo::Fdn, {"Time", "Pre-Delay", "HF Damp"}},
    {"Concert Hall", Algo::Fdn, {"Time", "Pre-Delay", "HF Damp"}},
    {"Room", Algo::Fdn, {"Time", "Pre-Delay", "HF Damp"}},
    {"Large Room", Algo::Fdn, {"Time", "Pre-Delay", "HF Damp"}},
    {"Live Stage", Algo::Fdn, {"Time", "Pre-Delay", "HF Damp"}},
    {"Wet Plate", Algo::Fdn, {"Time", "Pre-Delay", "HF Damp"}},
    {"Dry Plate", Algo::Fdn, {"Time", "Pre-Delay", "HF Damp"}},
    {"Bright Room", Algo::Fdn, {"Time", "Pre-Delay", "HF Damp"}},
    {"Early Ref Hall", Algo::Early, {"Length", "Pre-Delay", "HF Damp"}},
    {"Early Ref Room", Algo::Early, {"Length", "Pre-Delay", "HF Damp"}},
    {"Gated Reverb", Algo::Early, {"Length", "Pre-Delay", "HF Damp"}},
    {"Reverse Gate", Algo::Early, {"Length", "Pre-Delay", "HF Damp"}},
    {"Stereo Delay", Algo::Delay, {"Time", "Feedback", "HF Damp"}},
    {"Ping-Pong Delay", Algo::Delay, {"Time", "Feedback", "HF Damp"}},
    {"Dual Delay", Algo::Delay, {"Time", "Feedback", "HF Damp"}},
    {"Slapback", Algo::Delay, {"Time", "Feedback", "HF Damp"}},
    {"Chorus", Algo::Chorus, {"Rate", "Depth", "Delay"}},
    {"Stereo Chorus", Algo::Chorus, {"Rate", "Depth", "Delay"}},
    {"Ensemble", Algo::Chorus, {"Rate", "Depth", "Delay"}},
    {"Flanger", Algo::Chorus, {"Rate", "Depth", "Feedback"}},
    {"Jet Flanger", Algo::Chorus, {"Rate", "Depth", "Feedback"}},
    {"Phaser", Algo::Phaser, {"Rate", "Depth", "Feedback"}},
    {"Stereo Phaser", Algo::Phaser, {"Rate", "Depth", "Feedback"}},
    {"Rotary Speaker", Algo::Rotary, {"Slow/Fast", "Accel", "Horn/Drum"}},
    {"Tremolo", Algo::Tremolo, {"Rate", "Depth", "Shape"}},
    {"Auto Pan", Algo::Tremolo, {"Rate", "Depth", "Shape"}},
    {"Exciter", Algo::Drive, {"Amount", "Frequency", "-"}},
    {"Overdrive", Algo::Drive, {"Drive", "Tone", "Level"}},
    {"Distortion", Algo::Drive, {"Drive", "Tone", "Level"}},
    {"Parametric EQ", Algo::Eq, {"Low", "Mid", "High"}},
    {"Chorus-Delay", Algo::ChorusDelay, {"Chorus Rate", "Chorus Depth", "Delay Time"}},
    {"Delay-Hall", Algo::DelayHall, {"Delay Time", "Feedback", "Hall Time"}},
}};

constexpr int kTypeCount = static_cast<int>(kTypes.size());  // including Off
inline const TypeInfo& typeInfo(int t) { return kTypes[static_cast<std::size_t>(std::clamp(t, 0, kTypeCount - 1))]; }

struct SlotParams {
    int type = 0;
    int a = 50, b = 30, c = 40;
    int balance = 30;  // 0..100, dry .. effect
};

struct Settings {
    std::array<SlotParams, 2> slot;
    bool parallel = false;
    int eqLow = 0;   // -12..12 dB, shelf at 200 Hz
    int eqHigh = 0;  // -12..12 dB, shelf at 6 kHz
};

// Delay knob: 0..99 -> 10 ms .. 1.5 s, quadratic (fine at short times)
inline double delayTime(int k) {
    const double x = std::clamp(k, 0, 99) / 99.0;
    return 0.01 + 1.49 * x * x;
}
inline double reverbTime(int k) { return expo(k, 0.2, 12.0); }
inline double damping(int k) { return expo(99 - k, 1500.0, 18000.0); }  // more damping = lower cutoff

class Slot {
public:
    static constexpr int kChunk = 256;

    void prepare(double rate) {
        rate_ = rate;
        fdn_.prepare(rate);
        early_.prepare(rate);
        delay_.prepare(rate);
        chorus_.prepare(rate);
        phaser_.prepare(rate);
        trem_.prepare(rate);
        rotary_.prepare(rate);
        drive_.prepare(rate);
        eq_.prepare(rate);
        mix_.setTime(0.02, rate);
        mix_.jump(0.0f);
        type_ = -1;
    }

    void configure(const SlotParams& p) noexcept {
        const TypeInfo& t = typeInfo(p.type);
        const float mix = t.algo == Algo::None ? 0.0f : static_cast<float>(std::clamp(p.balance, 0, 100) / 100.0);
        const bool fresh = p.type != type_;
        if (p.type != type_) {
            // a new type starts from cleared state at its balance; only
            // balance changes within a type glide
            type_ = p.type;
            clearAll();
            mix_.jump(mix);
        }
        mix_.target(mix);
        const int a = p.a, b = p.b, c = p.c;
        switch (type_) {
            // reverbs: size, diffusion, damping offset, modulation, low cut
            case 1: fdnSpec(a, b, c, 1.0, 0.70, 1.0, 0.0003, 100); break;
            case 2: fdnSpec(a, b, c, 1.0, 0.70, 1.0, 0.0018, 100); break;
            case 3: fdnSpec(a, b, c, 1.6, 0.75, 1.2, 0.0005, 60); break;
            case 4: fdnSpec(a, b, c, 0.40, 0.60, 0.8, 0.0002, 120); break;
            case 5: fdnSpec(a, b, c, 0.65, 0.65, 0.9, 0.0002, 100); break;
            case 6: fdnSpec(a, b, c, 0.80, 0.55, 1.3, 0.0004, 150); break;
            case 7: fdnSpec(a, b, c, 0.55, 0.78, 1.6, 0.0003, 200); break;
            case 8: fdnSpec(a, b, c, 0.45, 0.78, 1.3, 0.0002, 250); break;
            case 9: fdnSpec(a, b, c, 0.35, 0.62, 2.0, 0.0002, 200); break;
            case 10: case 11: case 12: case 13: {
                static constexpr EarlyRef::Pattern pat[4] = {EarlyRef::Pattern::Hall, EarlyRef::Pattern::Room,
                                                             EarlyRef::Pattern::Gated, EarlyRef::Pattern::Reverse};
                const double maxLen = type_ == 11 ? 0.12 : 0.4;
                early_.configure(pat[type_ - 10], lin(a, 0.03, maxLen), lin(b, 0.0, 0.15), damping(c));
                break;
            }
            case 14: delay_.configure(delayTime(a), delayTime(a) * 1.5, lin(b, 0, 0.9), damping(c), false, false); break;
            case 15: delay_.configure(delayTime(a), delayTime(a), lin(b, 0, 0.9), damping(c), true, true); break;
            case 16: delay_.configure(delayTime(a), delayTime(a) * 0.75, lin(b, 0, 0.9), damping(c), false, false); break;
            case 17: delay_.configure(lin(a, 0.04, 0.16), lin(a, 0.04, 0.16) * 1.1, lin(b, 0, 0.4), damping(c), false, false); break;
            case 18: chorus_.configure({expo(a, 0.05, 8), 0.007 + lin(c, 0, 0.015), lin(b, 0, 0.008), 0, 1, false}); break;
            case 19: chorus_.configure({expo(a, 0.05, 8), 0.007 + lin(c, 0, 0.015), lin(b, 0, 0.008), 0, 1, true}); break;
            case 20: chorus_.configure({expo(a, 0.05, 8), 0.010 + lin(c, 0, 0.015), lin(b, 0, 0.006), 0, 3, true}); break;
            case 21: chorus_.configure({expo(a, 0.03, 5), 0.0005, lin(b, 0, 0.004), lin(c, -0.9, 0.9), 1, true}); break;
            case 22: chorus_.configure({expo(a, 0.02, 2), 0.0003, lin(b, 0, 0.006), lin(c, 0.5, 0.95), 1, true}); break;
            case 23: phaser_.configure(expo(a, 0.03, 6), lin(b, 0, 1), lin(c, -0.85, 0.85), false); break;
            case 24: phaser_.configure(expo(a, 0.03, 6), lin(b, 0, 1), lin(c, -0.85, 0.85), true); break;
            case 25: rotary_.configure(a >= 50, lin(b, 0, 1), lin(c, 0, 1)); break;
            case 26: trem_.configure(expo(a, 0.1, 15), lin(b, 0, 1), lin(c, 0, 1), false); break;
            case 27: trem_.configure(expo(a, 0.05, 10), lin(b, 0, 1), lin(c, 0, 1), true); break;
            case 28: drive_.configure(Drive::Kind::Exciter, lin(a, 0, 1), lin(b, 0, 1), 1.0); break;
            case 29: drive_.configure(Drive::Kind::Overdrive, lin(a, 0, 1), lin(b, 0, 1), lin(c, 0, 1)); break;
            case 30: drive_.configure(Drive::Kind::Distortion, lin(a, 0, 1), lin(b, 0, 1), lin(c, 0, 1)); break;
            case 31: eq_.configure(lin(a, -12, 12), lin(b, -12, 12), lin(c, -12, 12)); break;
            case 32:
                chorus_.configure({expo(a, 0.05, 8), 0.008, lin(b, 0, 0.008), 0, 1, true});
                delay_.configure(delayTime(c), delayTime(c) * 1.5, 0.35, 6000, false, false);
                break;
            case 33:
                delay_.configure(delayTime(a), delayTime(a), lin(b, 0, 0.85), 7000, true, false);
                fdnSpec(c, 10, 40, 1.0, 0.7, 1.0, 0.0004, 100);
                break;
            default: break;
        }
        // a new type starts at its values; within a type they glide
        if (fresh) { early_.snap(); drive_.snap(); eq_.snap(); }
    }

    // in place
    void process(float* l, float* r, int n) noexcept {
        for (int done = 0; done < n; done += kChunk) {
            const int k = std::min(kChunk, n - done);
            run(l + done, r + done, k);
        }
    }

    int type() const noexcept { return type_; }
    const Rotary& rotary() const noexcept { return rotary_; }

private:
    void fdnSpec(int a, int b, int c, double size, double diffusion, double dampScale, double mod, double lowCut) noexcept {
        Fdn::Spec s;
        s.t60 = reverbTime(a);
        s.preDelay = lin(b, 0.0, 0.2);
        s.damping = std::min(18000.0, damping(c) * dampScale);
        s.size = size;
        s.diffusion = diffusion;
        s.modDepth = mod;
        s.lowCut = lowCut;
        fdn_.configure(s);
    }

    void clearAll() noexcept {
        fdn_.clear(); early_.clear(); delay_.clear(); chorus_.clear(); phaser_.clear();
        trem_.clear(); rotary_.clear(); drive_.clear(); eq_.clear();
    }

    void run(float* l, float* r, int n) noexcept {
        const Algo algo = typeInfo(type_).algo;
        if (algo == Algo::None && mix_.value() <= 1e-6f) return;
        float* wl = wl_.data();
        float* wr = wr_.data();
        switch (algo) {
            case Algo::None: std::copy(l, l + n, wl); std::copy(r, r + n, wr); break;
            case Algo::Fdn: fdn_.process(l, r, wl, wr, n); break;
            case Algo::Early: early_.process(l, r, wl, wr, n); break;
            case Algo::Delay: delay_.process(l, r, wl, wr, n); break;
            case Algo::Chorus: chorus_.process(l, r, wl, wr, n); break;
            case Algo::Phaser: phaser_.process(l, r, wl, wr, n); break;
            case Algo::Tremolo: trem_.process(l, r, wl, wr, n); break;
            case Algo::Rotary: rotary_.process(l, r, wl, wr, n); break;
            case Algo::Drive: drive_.process(l, r, wl, wr, n); break;
            case Algo::Eq: eq_.process(l, r, wl, wr, n); break;
            case Algo::ChorusDelay: {
                chorus_.process(l, r, wl, wr, n);
                delay_.process(wl, wr, tl_.data(), tr_.data(), n);
                for (int i = 0; i < n; ++i) { wl[i] += 0.6f * tl_[static_cast<std::size_t>(i)]; wr[i] += 0.6f * tr_[static_cast<std::size_t>(i)]; }
                break;
            }
            case Algo::DelayHall: {
                delay_.process(l, r, tl_.data(), tr_.data(), n);
                for (int i = 0; i < n; ++i) { tl_[static_cast<std::size_t>(i)] += l[i]; tr_[static_cast<std::size_t>(i)] += r[i]; }
                fdn_.process(tl_.data(), tr_.data(), wl, wr, n);
                for (int i = 0; i < n; ++i) { wl[i] += 0.7f * (tl_[static_cast<std::size_t>(i)] - l[i]); wr[i] += 0.7f * (tr_[static_cast<std::size_t>(i)] - r[i]); }
                break;
            }
        }
        for (int i = 0; i < n; ++i) {
            const float m = mix_.next();
            l[i] += m * (wl[i] - l[i]);
            r[i] += m * (wr[i] - r[i]);
        }
    }

    double rate_ = 48000.0;
    int type_ = -1;
    Smooth mix_;
    Fdn fdn_;
    EarlyRef early_;
    StereoDelay delay_;
    Chorus chorus_;
    Phaser phaser_;
    Tremolo trem_;
    Rotary rotary_;
    Drive drive_;
    ThreeBandEq eq_;
    std::array<float, kChunk> wl_{}, wr_{}, tl_{}, tr_{};
};

class Effects {
public:
    void prepare(double rate) {
        rate_ = rate;
        for (auto& s : slot_) s.prepare(rate);
        prepared_ = true;
        configure(settings_);
        clear();
    }
    void clear() noexcept { eqL_[0].clear(); eqL_[1].clear(); eqR_[0].clear(); eqR_[1].clear(); }

    void configure(const Settings& s) noexcept {
        settings_ = s;
        if (!prepared_) return;
        slot_[0].configure(s.slot[0]);
        slot_[1].configure(s.slot[1]);
        eqOn_ = s.eqLow != 0 || s.eqHigh != 0;
        eqL_[0].set(Biquad::Type::LowShelf, 200.0, 0.7071, std::clamp(s.eqLow, -12, 12), rate_);
        eqL_[1].set(Biquad::Type::HighShelf, 6000.0, 0.7071, std::clamp(s.eqHigh, -12, 12), rate_);
        eqR_[0].copyCoefficients(eqL_[0]);
        eqR_[1].copyCoefficients(eqL_[1]);
    }

    // in place, stereo
    void process(float* l, float* r, int n) noexcept {
        if (!prepared_) return;
        if (!settings_.parallel) {
            slot_[0].process(l, r, n);
            slot_[1].process(l, r, n);
        } else {
            // out = in + (fx1(in) - in) + (fx2(in) - in)
            for (int done = 0; done < n; done += Slot::kChunk) {
                const int k = std::min(Slot::kChunk, n - done);
                float* pl = l + done;
                float* pr = r + done;
                std::copy(pl, pl + k, al_.begin());
                std::copy(pr, pr + k, ar_.begin());
                std::copy(pl, pl + k, inL_.begin());
                std::copy(pr, pr + k, inR_.begin());
                slot_[0].process(pl, pr, k);
                slot_[1].process(al_.data(), ar_.data(), k);
                for (int i = 0; i < k; ++i) {
                    // pl holds fx1(in), al holds fx2(in), inL the input
                    pl[i] += al_[static_cast<std::size_t>(i)] - inL_[static_cast<std::size_t>(i)];
                    pr[i] += ar_[static_cast<std::size_t>(i)] - inR_[static_cast<std::size_t>(i)];
                }
            }
        }
        if (eqOn_)
            for (int i = 0; i < n; ++i) {
                l[i] = eqL_[1].process(eqL_[0].process(l[i]));
                r[i] = eqR_[1].process(eqR_[0].process(r[i]));
            }
    }

    const Slot& slot(int i) const noexcept { return slot_[static_cast<std::size_t>(i)]; }

private:
    double rate_ = 48000.0;
    Settings settings_;
    std::array<Slot, 2> slot_;
    std::array<float, Slot::kChunk> al_{}, ar_{}, inL_{}, inR_{};
    std::array<Biquad, 2> eqL_, eqR_;
    bool eqOn_ = false;
    bool prepared_ = false;
};

}  // namespace m100::fx
