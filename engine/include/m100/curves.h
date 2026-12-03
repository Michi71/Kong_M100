// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// Control curves: how the 0..99 panel values become seconds, hertz, octaves
// and gains. Every curve is a formula chosen for a musical range; none is
// taken from an instrument. docs/PROVENANCE.md lists them.
#pragma once

#include <algorithm>
#include <cmath>

namespace m100::curves {

inline double clamp99(double v) { return std::clamp(v, 0.0, 99.0); }

// EG time 0..99 -> seconds: 0 is instant, 1 is ~1 ms, 99 is 30 s,
// exponential in between (50 is ~0.18 s).
inline double egSeconds(double t) {
    t = clamp99(t);
    return t <= 0.0 ? 0.0 : 0.001 * std::pow(30000.0, (t - 1.0) / 98.0);
}

// Wave sequence step time 0..99 -> seconds: 20 ms .. 10 s, exponential
// (50 is ~0.46 s).
inline double seqSeconds(double t) { return 0.02 * std::pow(500.0, clamp99(t) / 99.0); }

// Filter cutoff 0..99 -> Hz: 10 octaves from 20 Hz (99 is ~20.5 kHz).
inline double cutoffHz(double c) { return 20.0 * std::pow(2.0, clamp99(c) / 99.0 * 10.0); }

// Resonance 0..99 -> filter Q: 0.5 (none) .. 25 (self-oscillation edge).
inline double resonanceQ(double r) { return 0.5 * std::pow(50.0, clamp99(r) / 99.0); }

// MG frequency 0..99 -> Hz: 0.03 .. 30 Hz, exponential.
inline double mgHz(double f) { return 0.03 * std::pow(1000.0, clamp99(f) / 99.0); }

// MG delay 0..99 -> seconds (0 .. 5 s, quadratic for fine short delays).
inline double mgDelaySeconds(double d) {
    const double x = clamp99(d) / 99.0;
    return 5.0 * x * x;
}

// An intensity 0..99 with a quadratic feel: fine at low settings.
inline double depth(double i) {
    const double x = std::clamp(i, -99.0, 99.0) / 99.0;
    return x * std::fabs(x);
}

// VDA level 0..99 -> gain: 99 = 0 dB, 0 = silent, ~-40 dB at 10.
// Vintage converter rate 1..99: from the full 48 kHz down five octaves to
// 1.5 kHz (0 switches the stage off).
inline double vintageHz(double rate) { return 48000.0 * std::pow(2.0, -5.0 * clamp99(rate) / 99.0); }

// Grain length 0..99: 10 ms to 0.4 s.
inline double grainSeconds(double size) { return 0.01 * std::pow(40.0, clamp99(size) / 99.0); }

inline double ampGain(double level) {
    const double x = clamp99(level) / 99.0;
    return x * x;
}

// Velocity 1..127 with sensitivity 0..99: 0 ignores velocity, 99 follows
// (v/127)^2. Returns a factor 0..1.
inline double velocityGain(int velocity, double sens) {
    const double v = std::clamp(velocity, 1, 127) / 127.0;
    const double s = clamp99(sens) / 99.0;
    return (1.0 - s) + s * v * v;
}

// Velocity -1..+1 around a medium touch (64).
inline double velocityBipolar(int velocity) { return (std::clamp(velocity, 1, 127) - 64.0) / 63.0; }

}  // namespace m100::curves
