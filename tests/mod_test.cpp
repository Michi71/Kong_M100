// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// M7: modulation matrix, aftertouch, MPE; user presets.
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>

#include <m100/engine.h>

#include "PluginProcessor.h"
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

m100::Engine engineWith(const m100::Program& p) {
    m100::Engine e;
    e.prepare(kRate, 256);
    e.setInstrument(single(loopedSine(480.0)));
    e.setProgram(p);
    return e;
}

double absStep(const m100::Voice& v) { return v.step() * std::ldexp(1.0, v.mipLevel()); }

const m100::Voice* voiceFor(const m100::Engine& e, int key) {
    for (int i = 0; i < m100::Engine::kPool; ++i)
        if (e.voice(i).active() && e.voice(i).key() == key) return &e.voice(i);
    return nullptr;
}
}  // namespace

TEST_CASE("mod matrix: velocity to pitch, mod wheel to cutoff, key to level", "[mod]") {
    m100::Program p;
    p.cutoff = 50;
    p.mod.slot[0] = {m100::ModSource::Velocity, m100::ModDest::Pitch, 99};      // +12 at vel 127
    p.mod.slot[1] = {m100::ModSource::ModWheel, m100::ModDest::Cutoff, 99};     // +4 octaves
    auto e = engineWith(p);
    e.noteOn(60, 127);
    render(e, 64);
    const double base = 1.0;  // root 60 at the sample's rate: step 1 without modulation
    CHECK(absStep(e.voice(0)) == Approx(2.0 * base).epsilon(1e-6));
    const double c0 = e.voice(0).cutoffHz();
    e.modWheel(1.0);
    render(e, 64);
    CHECK(e.voice(0).cutoffHz() == Approx(16.0 * c0).epsilon(1e-6));
}

TEST_CASE("mod matrix: amounts add per destination, level and pan", "[mod]") {
    m100::Program p;
    p.mod.slot[0] = {m100::ModSource::Velocity, m100::ModDest::Level, -99};  // -24 dB at 127
    p.mod.slot[1] = {m100::ModSource::Velocity, m100::ModDest::Level, 50};   // partly back
    auto e = engineWith(p);
    e.noteOn(60, 127);
    const auto out = render(e, 9600);
    m100::Program q;
    auto f = engineWith(q);
    f.noteOn(60, 127);
    const auto ref = render(f, 9600);
    const double expectDb = -24.0 + 24.0 * m100::curves::depth(50);
    CHECK(20 * std::log10(rms(out, 960) / rms(ref, 960)) == Approx(expectDb).margin(0.2));

    m100::Program r;
    r.mod.slot[0] = {m100::ModSource::Velocity, m100::ModDest::Pan, -99};  // hard left at 127
    auto g = engineWith(r);
    g.noteOn(60, 127);
    std::vector<float> l(4800, 0.0f), rr(4800, 0.0f);
    g.render(l.data(), rr.data(), 4800);
    CHECK(rms(rr, 480) < 1e-3 * rms(l, 480));
}

TEST_CASE("aftertouch and random as sources", "[mod]") {
    m100::Program p;
    p.mod.slot[0] = {m100::ModSource::Aftertouch, m100::ModDest::Pitch, 99};
    p.mod.slot[1] = {m100::ModSource::Random, m100::ModDest::Cutoff, 50};
    auto e = engineWith(p);
    e.noteOn(60, 100);
    e.noteOn(64, 100);
    render(e, 64);
    const double s60 = absStep(*voiceFor(e, 60));
    e.aftertouch(1.0);
    render(e, 64);
    CHECK(absStep(*voiceFor(e, 60)) == Approx(2.0 * s60).epsilon(1e-6));
    CHECK(voiceFor(e, 60)->cutoffHz() != voiceFor(e, 64)->cutoffHz());  // different random per note
}

TEST_CASE("MPE: bend, pressure and slide stay with their note", "[mpe]") {
    m100::Program p;
    p.cutoff = 40;
    p.mod.slot[0] = {m100::ModSource::Pressure, m100::ModDest::Level, 99};
    p.mod.slot[1] = {m100::ModSource::Slide, m100::ModDest::Cutoff, 99};
    auto e = engineWith(p);
    e.noteOn(60, 100, 1);
    e.noteOn(60, 100, 2);  // the same key on another channel
    render(e, 64);
    const double s = absStep(*voiceFor(e, 60));
    e.channelBend(1, 12.0);
    e.channelSlide(2, 1.0);
    render(e, 64);
    const m100::Voice *a = nullptr, *b = nullptr;
    for (int i = 0; i < m100::Engine::kPool; ++i) {
        const auto& v = e.voice(i);
        if (!v.active()) continue;
        (v.channel() == 1 ? a : b) = &v;
    }
    REQUIRE(a != nullptr);
    REQUIRE(b != nullptr);
    CHECK(absStep(*a) == Approx(2.0 * s).epsilon(1e-6));
    CHECK(absStep(*b) == Approx(s).epsilon(1e-6));
    CHECK(b->cutoffHz() == Approx(16.0 * a->cutoffHz()).epsilon(1e-6));
    // key-off on channel 1 leaves channel 2 sounding
    e.noteOff(60, 1);
    render(e, 48000);
    CHECK(e.activeVoices() == 1);
}

TEST_CASE("plugin routes MPE member channels per note, master channel globally", "[mpe][plugin]") {
    KongM100Processor p;
    auto set = [&](const char* id, float plain) {
        auto* prm = p.parameters().getParameter(id);
        REQUIRE(prm != nullptr);
        prm->setValueNotifyingHost(prm->convertTo0to1(plain));
    };
    set("mpe", 1);
    set("mpe_bend", 48);
    p.prepareToPlay(kRate, 256);
    juce::AudioBuffer<float> buf(2, 256);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(2, 60, 0.8f), 0);
    midi.addEvent(juce::MidiMessage::noteOn(3, 64, 0.8f), 0);
    midi.addEvent(juce::MidiMessage::pitchWheel(2, 8192 + 2048), 1);  // +12 of 48 on channel 2
    p.processBlock(buf, midi);
    midi.clear();
    p.processBlock(buf, midi);
    const auto* a = voiceFor(p.engine(), 60);
    const auto* b = voiceFor(p.engine(), 64);
    REQUIRE(a != nullptr);
    REQUIRE(b != nullptr);
    // ratio of the two: 4 semitones apart, plus the +12 bend on 60
    CHECK(absStep(*a) / absStep(*b) == Approx(std::pow(2.0, 8.0 / 12.0)).epsilon(1e-3));
}

TEST_CASE("plugin: Reset All Controllers puts wheel, bend and pressure back to rest", "[plugin][midi]") {
    // what the controllers sent before the note; then 100 blocks of that note
    const auto render = [](const std::vector<juce::MidiMessage>& before) {
        KongM100Processor p;
        p.prepareToPlay(kRate, 256);
        juce::AudioBuffer<float> buf(2, 256);
        juce::MidiBuffer midi;
        for (const auto& m : before) midi.addEvent(m, 0);  // same sample: kept in this order
        midi.addEvent(juce::MidiMessage::noteOn(1, 60, 0.8f), 0);
        std::vector<float> out;
        for (int block = 0; block < 100; ++block) {
            buf.clear();
            p.processBlock(buf, midi);
            midi.clear();
            out.insert(out.end(), buf.getReadPointer(0), buf.getReadPointer(0) + buf.getNumSamples());
        }
        return out;
    };
    const auto wheel = juce::MidiMessage::controllerEvent(1, 1, 127);
    const auto bend = juce::MidiMessage::pitchWheel(1, 12000);
    const auto pressure = juce::MidiMessage::channelPressureChange(1, 100);
    const auto reset = juce::MidiMessage::controllerEvent(1, 121, 0);
    const auto plain = render({});
    CHECK((render({wheel}) != plain));  // the wheel left up is heard: vibrato on the default program
    CHECK((render({bend}) != plain));
    CHECK((render({}) == plain));  // the comparison is fair: a render repeats
    CHECK((render({wheel, bend, pressure, reset}) == plain));
}

TEST_CASE("user programs and combinations: save, reload, use in a combination", "[presets][plugin]") {
    const auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("kongm100_user_presets");
    dir.deleteRecursively();
    KongM100Processor p;
    p.setUserPresetFolder(dir);
    const auto factoryCount = p.bank().programs().size();

    p.loadProgram(p.bank().programIndex("Saw Lead"));
    auto* cutoff = p.parameters().getParameter("vdf_cutoff");
    cutoff->setValueNotifyingHost(cutoff->convertTo0to1(33.0f));
    CHECK(p.saveProgram("My Lead").isEmpty());
    CHECK(p.saveProgram("Saw Lead").isNotEmpty());  // factory names are protected
    REQUIRE(p.bank().programs().size() == factoryCount + 1);
    const int mine = p.bank().programIndex("My Lead");
    REQUIRE(mine >= 0);
    CHECK(p.bank().programs()[static_cast<std::size_t>(mine)].user);
    CHECK(p.programIndex() == mine);

    // overwrite keeps one file
    CHECK(p.saveProgram("My Lead").isEmpty());
    CHECK(dir.findChildFiles(juce::File::findFiles, false, "p_*.json").size() == 1);

    // use it in a combination and save that
    m100plug::TimbreSetting t;
    t.on = true;
    t.program = mine;
    p.setTimbre(2, t);
    CHECK(p.saveCombi("My Combi").isEmpty());

    KongM100Processor q;
    q.setUserPresetFolder(dir);
    const int qc = q.bank().combiIndex("My Combi");
    REQUIRE(qc >= 0);
    q.loadCombi(qc);
    const int qmine = q.bank().programIndex("My Lead");
    bool found = false;
    for (const auto& ts : q.timbres()) found |= ts.on && ts.program == qmine;
    CHECK(found);
    q.loadProgram(qmine);
    auto* qc2 = q.parameters().getParameter("vdf_cutoff");
    CHECK(juce::roundToInt(qc2->convertFrom0to1(qc2->getValue())) == 33);
    dir.deleteRecursively();
}
