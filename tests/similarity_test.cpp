// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// The factory programs must not sound alike: each is rendered (one note,
// 1.5 s) and described by log-band spectra at four moments (attack, body,
// sustain, release); no two descriptions may be nearly identical.
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <vector>

#include <juce_dsp/juce_dsp.h>

#include "PluginProcessor.h"

namespace {
constexpr double kRate = 48000.0;
constexpr int kOrder = 12, kN = 1 << kOrder, kBands = 24;

std::vector<double> describe(KongM100Processor& p, int note) {
    p.prepareToPlay(kRate, 512);
    std::vector<float> mono;
    juce::AudioBuffer<float> buf(2, 512);
    for (int b = 0; b < 141; ++b) {
        juce::MidiBuffer midi;
        if (b == 0) midi.addEvent(juce::MidiMessage::noteOn(1, note, 0.8f), 0);
        if (b == 110) midi.addEvent(juce::MidiMessage::noteOff(1, note), 0);
        p.processBlock(buf, midi);
        for (int i = 0; i < 512; ++i) mono.push_back(0.5f * (buf.getSample(0, i) + buf.getSample(1, i)));
    }
    juce::dsp::FFT fft(kOrder);
    std::vector<double> d;
    for (double t : {0.02, 0.3, 0.9, 1.25}) {
        std::vector<float> w(2 * kN, 0.0f);
        const auto at = static_cast<std::size_t>(t * kRate);
        for (int i = 0; i < kN; ++i)
            w[static_cast<std::size_t>(i)] = mono[at + static_cast<std::size_t>(i)] *
                                             static_cast<float>(0.5 - 0.5 * std::cos(2 * juce::MathConstants<double>::pi * i / kN));
        fft.performFrequencyOnlyForwardTransform(w.data());
        for (int b = 0; b < kBands; ++b) {
            // log-spaced bands from 40 Hz to 16 kHz
            const double f0 = 40.0 * std::pow(400.0, static_cast<double>(b) / kBands);
            const double f1 = 40.0 * std::pow(400.0, static_cast<double>(b + 1) / kBands);
            double e = 0;
            for (int k = static_cast<int>(f0 / kRate * kN); k <= static_cast<int>(f1 / kRate * kN); ++k)
                e += w[static_cast<std::size_t>(k)] * w[static_cast<std::size_t>(k)];
            d.push_back(10.0 * std::log10(e + 1e-9) + 90.0);  // dB, offset to stay positive
        }
    }
    return d;
}

double similarity(const std::vector<double>& a, const std::vector<double>& b) {
    double ab = 0, aa = 0, bb = 0;
    for (std::size_t i = 0; i < a.size(); ++i) { ab += a[i] * b[i]; aa += a[i] * a[i]; bb += b[i] * b[i]; }
    return ab / std::sqrt(aa * bb);
}
}  // namespace

TEST_CASE("no two factory programs sound nearly the same", "[presets][similarity]") {
    KongM100Processor probe;
    const auto& programs = probe.bank().programs();
    std::vector<std::vector<double>> desc;
    for (int i = 0; i < static_cast<int>(programs.size()); ++i) {
        KongM100Processor p;
        p.loadProgram(i);
        desc.push_back(describe(p, programs[static_cast<std::size_t>(i)].category == "Drums" ? 38 : 60));
    }
    int pairs = 0;
    for (std::size_t i = 0; i < desc.size(); ++i)
        for (std::size_t j = i + 1; j < desc.size(); ++j) {
            const double s = similarity(desc[i], desc[j]);
            if (s > 0.999) {
                ++pairs;
                UNSCOPED_INFO(programs[i].name << " ~ " << programs[j].name << " (" << s << ")");
            }
        }
    CHECK(pairs == 0);
}
