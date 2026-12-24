// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// M6: combinations in the engine, the factory presets, combi mode in the plugin.
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <set>

#include <juce_audio_processors/juce_audio_processors.h>

#include <m100/engine.h>

#include "PluginProcessor.h"
#include "PresetBank.h"
#include "test_signals.h"

using namespace testsig;
using Catch::Approx;

namespace {
constexpr double kRate = 48000.0;

m100::SampleData loopedSine(double freq) {
    m100::SampleData s;
    s.rate = kRate;
    const int n = static_cast<int>(kRate / freq * 200 + 0.5);
    s.data = sine(freq, kRate, n);
    s.loopStart = 0;
    s.loopEnd = n;
    return s;
}

std::set<int> soundingNotes(const m100::Engine& e) {
    std::set<int> s;
    for (int i = 0; i < m100::Engine::kPool; ++i)
        if (e.voice(i).active() && !e.voice(i).fading()) s.insert(e.voice(i).note());
    return s;
}
}  // namespace

TEST_CASE("combination: split, layer, velocity switch and transpose", "[combi]") {
    m100::Engine e;
    e.prepare(kRate, 256);
    e.setInstrument(single(loopedSine(480.0)));
    m100::Combination c;
    c.timbres[0].on = true;
    c.timbres[0].hiKey = 59;                        // lower split
    c.timbres[1].on = true;
    c.timbres[1].loKey = 60;                        // upper split ...
    c.timbres[2].on = true;
    c.timbres[2].loKey = 60;
    c.timbres[2].loVel = 100;                       // ... plus a layer for hard notes
    c.timbres[2].transpose = 12;
    e.setCombination(c);

    e.noteOn(48, 80);
    CHECK(soundingNotes(e) == std::set<int>{48});
    e.noteOn(64, 80);
    CHECK(e.activeVoices() == 2);
    e.noteOn(67, 110);
    CHECK(soundingNotes(e) == std::set<int>{48, 64, 67, 79});

    // key-off finds the transposed voice by its key
    e.noteOff(67);
    std::vector<float> l(4800), r(4800);
    e.render(l.data(), r.data(), 4800);
    CHECK(soundingNotes(e) == std::set<int>{48, 64});
}

TEST_CASE("combination: timbre level and pan", "[combi]") {
    auto level = [](int lvl, int pan) {
        m100::Engine e;
        e.prepare(kRate, 256);
        e.setInstrument(single(loopedSine(480.0)));
        m100::Combination c;
        c.timbres[0].on = true;
        c.timbres[0].level = lvl;
        c.timbres[0].pan = pan;
        e.setCombination(c);
        e.noteOn(60, 127);
        std::vector<float> l(9600, 0.0f), r(9600, 0.0f);
        e.render(l.data(), r.data(), 9600);
        return std::pair{rms(l, 960), rms(r, 960)};
    };
    const auto full = level(99, 0), half = level(50, 0), left = level(99, -50);
    CHECK(half.first / full.first == Approx(m100::curves::ampGain(50)).epsilon(0.01));
    CHECK(left.second < 1e-4);
    CHECK(left.first == Approx(full.first * std::sqrt(2.0)).epsilon(0.01));
}

TEST_CASE("factory presets: all load, names unique, combinations resolve", "[presets]") {
    const auto& bank = m100plug::PresetBank::factory();
    CHECK(bank.programs().size() == 145);
    CHECK(bank.combis().size() == 60);
    std::set<juce::String> names;
    for (const auto& p : bank.programs()) names.insert(p.name);
    CHECK(names.size() == bank.programs().size());
    for (const auto& c : bank.combis()) {
        int on = 0;
        for (const auto& t : c.timbres) on += t.on ? 1 : 0;
        CHECK(on >= 2);
    }
}

TEST_CASE("preset parser rejects bad presets", "[presets]") {
    m100plug::PresetBank b;
    juce::String err;
    CHECK_FALSE(b.add("{\"format\":1,\"type\":\"program\",\"name\":\"X\",\"params\":{\"no_such\":1}}", err));
    CHECK_FALSE(b.add("{\"format\":1,\"type\":\"program\",\"name\":\"X\",\"params\":{\"osc1_ms\":\"Nope\"}}", err));
    CHECK_FALSE(b.add("{\"format\":1,\"type\":\"combi\",\"name\":\"C\",\"timbres\":[{\"program\":\"Missing\"}]}", err));
    CHECK_FALSE(b.add("{\"format\":2}", err));
    CHECK(b.add("{\"format\":1,\"type\":\"program\",\"name\":\"X\",\"params\":{\"osc1_ms\":\"Sine\",\"vdf_cutoff\":200}}", err));
    CHECK(b.programs().back().values[static_cast<std::size_t>(m100plug::indexOfSpec("vdf_cutoff"))] == 99);  // clamped
}

namespace {
// Plays one note through the whole plugin; returns {rms, peak} over 1.5 s,
// the rms of both channels' summed power, so that it does not depend on the pan.
std::pair<double, double> play(KongM100Processor& p, int note) {
    p.prepareToPlay(kRate, 512);
    juce::AudioBuffer<float> buf(2, 512);
    double sum = 0, peak = 0;
    long n = 0;
    for (int b = 0; b < 140; ++b) {
        juce::MidiBuffer midi;
        if (b == 0) midi.addEvent(juce::MidiMessage::noteOn(1, note, 0.8f), 0);
        if (b == 100) midi.addEvent(juce::MidiMessage::noteOff(1, note), 0);
        p.processBlock(buf, midi);
        for (int i = 0; i < 512; ++i, ++n) {
            const double l = buf.getSample(0, i), r = buf.getSample(1, i);
            sum += l * l + r * r;
            peak = std::max({peak, std::fabs(l), std::fabs(r)});
        }
    }
    return {std::sqrt(sum / static_cast<double>(n)), peak};
}
}  // namespace

TEST_CASE("every factory program sounds and stays below clipping", "[presets][plugin]") {
    const auto& bank = m100plug::PresetBank::factory();
    for (int i = 0; i < static_cast<int>(bank.programs().size()); ++i) {
        INFO(bank.programs()[static_cast<std::size_t>(i)].name);
        KongM100Processor p;
        p.loadProgram(i);
        CHECK(p.programIndex() == i);
        const bool drums = bank.programs()[static_cast<std::size_t>(i)].category == "Drums";
        const auto [rmsv, peak] = play(p, drums ? 36 : 60);
        CHECK(rmsv > 0.005);
        CHECK(peak < 1.0);
    }
}

TEST_CASE("every factory combination sounds in combi mode", "[presets][plugin][combi]") {
    const auto& bank = m100plug::PresetBank::factory();
    for (int i = 0; i < static_cast<int>(bank.combis().size()); ++i) {
        INFO(bank.combis()[static_cast<std::size_t>(i)].name);
        KongM100Processor p;
        p.setCombiMode(true);
        p.loadCombi(i);
        const auto [rmsv, peak] = play(p, 60);
        CHECK(rmsv > 0.005);
        CHECK(peak < 1.0);
    }
}

TEST_CASE("combi mode layers timbres; state keeps mode, timbres and program", "[plugin][combi]") {
    const auto& bank = m100plug::PresetBank::factory();
    const int combi = bank.combiIndex("Bass | Strings");
    REQUIRE(combi >= 0);
    KongM100Processor p;
    p.setCombiMode(true);
    p.loadCombi(combi);
    p.prepareToPlay(kRate, 512);
    juce::AudioBuffer<float> buf(2, 512);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, 40, 0.8f), 0);
    midi.addEvent(juce::MidiMessage::noteOn(1, 72, 0.8f), 0);
    p.processBlock(buf, midi);
    std::set<int> notes;
    for (int i = 0; i < m100::Engine::kPool; ++i)
        if (p.engine().voice(i).active()) notes.insert(p.engine().voice(i).key());
    CHECK(notes == std::set<int>{40, 72});

    auto t = p.timbres()[1];
    t.level = 42;
    p.setTimbre(1, t);
    p.loadProgram(bank.programIndex("Saw Lead"));
    juce::MemoryBlock state;
    p.getStateInformation(state);

    KongM100Processor q;
    q.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    CHECK(q.combiMode());
    CHECK(q.combiIndex() == combi);
    CHECK(q.timbres()[1].level == 42);
    CHECK(q.timbres()[0].program == p.timbres()[0].program);
    CHECK(q.programIndex() == bank.programIndex("Saw Lead"));
}
