// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// Plugin-level checks: the processor as a host would see it.
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <functional>
#include <unordered_map>

#include <juce_audio_processors/juce_audio_processors.h>

#include "PluginEditor.h"
#include "PanelComponents.h"
#include "PluginEditor.h"
#include "Theme.h"
#include "PluginProcessor.h"
#include "SfzLoader.h"

#include <m100/curves.h>

TEST_CASE("processor reports its name and stereo output", "[plugin]") {
    KongM100Processor p;
    CHECK(p.getName() == juce::String("Kong M100"));
    CHECK(p.getTotalNumOutputChannels() == 2);
    CHECK(p.acceptsMidi());
}

TEST_CASE("processor plays the init sound", "[plugin]") {
    KongM100Processor p;
    p.prepareToPlay(48000.0, 512);
    juce::AudioBuffer<float> buf(2, 512);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, 60, 0.9f), 0);
    p.processBlock(buf, midi);
    CHECK(p.engine().activeVoices() == 1);
    CHECK(buf.getMagnitude(0, 512) > 0.01f);  // the init sound
}

TEST_CASE("state round-trips", "[plugin]") {
    KongM100Processor a;
    auto* vol = a.parameters().getParameter("volume");
    REQUIRE(vol != nullptr);
    vol->setValueNotifyingHost(0.25f);
    juce::MemoryBlock state;
    a.getStateInformation(state);

    KongM100Processor b;
    b.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    CHECK(b.parameters().getParameter("volume")->getValue() == vol->getValue());
}

TEST_CASE("editor opens", "[plugin][editor]") {
    KongM100Processor p;
    std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());
    REQUIRE(ed != nullptr);
    CHECK(ed->getWidth() > 0);
}

TEST_CASE("the about box opens inside the editor and goes with it", "[plugin][editor]") {
    KongM100Processor p;
    std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());
    auto* k = dynamic_cast<KongM100Editor*>(ed.get());
    REQUIRE(k != nullptr);
    CHECK_FALSE(k->aboutShowing());
    k->showAbout();
    CHECK(k->aboutShowing());
    ed.reset();  // must not leave the box behind or crash
}

namespace {
// The first component of a type below `root`, at any depth.
template <typename T>
T* firstOfType(juce::Component& root) {
    for (auto* c : root.getChildren()) {
        if (auto* t = dynamic_cast<T*>(c)) return t;
        if (auto* t = firstOfType<T>(*c)) return t;
    }
    return nullptr;
}
}  // namespace

// A menu in a window of its own fails in GarageBand, which runs the plugin in
// another process: no click reaches the window of a submenu.
TEST_CASE("menus open inside the editor, not as windows of their own", "[plugin][editor]") {
    KongM100Processor p;
    std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());
    auto* k = dynamic_cast<KongM100Editor*>(ed.get());
    REQUIRE(k != nullptr);
    const int windows = juce::Desktop::getInstance().getNumComponents();
    const auto pump = [] { juce::MessageManager::getInstance()->runDispatchLoopUntil(20); };
    const auto checkAndClose = [&] {
        auto* menu = juce::Component::getCurrentlyModalComponent();
        REQUIRE(menu != nullptr);
        CHECK(menu->getParentComponent() == ed.get());
        CHECK(juce::Desktop::getInstance().getNumComponents() == windows);
        juce::PopupMenu::dismissAllActiveMenus();
        pump();
        REQUIRE(juce::Component::getCurrentlyModalComponent() == nullptr);
    };

    SECTION("the preset list of the LCD") {
        auto* lcd = firstOfType<m100plug::Lcd>(*ed);
        REQUIRE(lcd != nullptr);
        lcd->onClick();
        checkAndClose();
    }
    SECTION("the list of a choice") {
        auto* box = firstOfType<m100plug::Choice>(*ed);
        REQUIRE(box != nullptr);
        box->showPopup();
        checkAndClose();
    }
    SECTION("the MIDI learn menu") {
        k->showMidiMenu("volume", *ed);
        checkAndClose();
    }
}

TEST_CASE("the Program page shows one section at a time", "[plugin][editor]") {
    KongM100Processor p;
    std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());
    auto* k = dynamic_cast<KongM100Editor*>(ed.get());
    REQUIRE(k != nullptr);
    using Section = KongM100Editor::Section;
    // every program parameter is on exactly one section
    for (const auto& s : m100plug::paramSpecs()) {
        if (s.group.startsWith("FX") || s.group == "Master" || s.group.startsWith("Mod")) continue;
        int shown = 0;
        for (auto sec : {Section::Osc, Section::Filter, Section::Amp, Section::Seq, Section::Osc2, Section::Tone}) {
            k->showSection(sec);
            if (k->showsParameter(s.id)) ++shown;
        }
        INFO(s.id);
        CHECK(shown == 1);
    }
    k->showSection(Section::Filter);
    CHECK(k->section() == Section::Filter);
    // the other pages do not care about the section, and it is still there on the way back
    k->showPage(KongM100Editor::Page::Effects);
    for (const auto& s : m100plug::paramSpecs())
        if (s.group.startsWith("VDF")) CHECK_FALSE(k->showsParameter(s.id));
    k->showPage(KongM100Editor::Page::Program);
    CHECK(k->section() == Section::Filter);
}

TEST_CASE("the editor scales: any width at the design's proportions, kept with the session", "[plugin][editor]") {
    KongM100Processor p;
    int w = 0, h = 0;
    {
        std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());
        REQUIRE(ed != nullptr);
        w = ed->getWidth();
        h = ed->getHeight();
        CHECK(ed->isResizable());
        ed->setSize(w * 3 / 2, h * 3 / 2);
        // the plate keeps its design size and is scaled
        auto* plate = ed->getChildComponent(0);
        REQUIRE(plate != nullptr);
        CHECK(plate->getWidth() == w);
        CHECK(std::abs(plate->getTransform().mat00 - 1.5f) < 0.01f);
    }
    CHECK(p.editorWidth() == w * 3 / 2);

    juce::MemoryBlock state;
    p.getStateInformation(state);
    KongM100Processor q;
    q.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    std::unique_ptr<juce::AudioProcessorEditor> ed(q.createEditor());
    CHECK(ed->getWidth() == w * 3 / 2);
    CHECK(ed->getHeight() == h * 3 / 2);
}

TEST_CASE("MIDI learn: the next controller moves the armed parameter; kept with the session", "[plugin][midilearn]") {
    KongM100Processor p;
    p.prepareToPlay(44100.0, 256);
    auto& learn = p.midiLearn();
    const auto send = [&](int channel, int cc, int value) {
        juce::AudioBuffer<float> buf(2, 256);
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::controllerEvent(channel, cc, value), 0);
        p.processBlock(buf, midi);
        learn.apply();  // what the processor's timer does
    };
    auto* cutoff = p.parameters().getParameter("vdf_cutoff");
    REQUIRE(cutoff != nullptr);
    CHECK_FALSE(learn.any());

    // the sustain pedal cannot be learned; the next real controller is
    learn.learn("vdf_cutoff");
    CHECK(learn.learning() == "vdf_cutoff");
    send(1, 64, 127);
    CHECK(learn.learning() == "vdf_cutoff");
    send(1, 74, 127);
    CHECK(learn.learning().isEmpty());
    CHECK(learn.controllerOf("vdf_cutoff") == 74);
    CHECK(cutoff->getValue() == 1.0f);
    send(1, 74, 0);
    CHECK(cutoff->getValue() == 0.0f);

    // a parameter has one controller: learning again moves it
    learn.learn("vdf_cutoff");
    send(1, 21, 127);
    CHECK(learn.controllerOf("vdf_cutoff") == 21);
    send(1, 74, 0);
    CHECK(cutoff->getValue() == 1.0f);  // CC 74 is free again

    // with MPE the controllers of a member channel belong to a note
    auto* mpe = p.parameters().getParameter("mpe");
    REQUIRE(mpe != nullptr);
    mpe->setValueNotifyingHost(1.0f);
    send(2, 21, 0);
    CHECK(cutoff->getValue() == 1.0f);
    send(1, 21, 0);
    CHECK(cutoff->getValue() == 0.0f);

    // kept with the session
    juce::MemoryBlock state;
    p.getStateInformation(state);
    KongM100Processor q;
    q.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    CHECK(q.midiLearn().controllerOf("vdf_cutoff") == 21);

    // a state without controllers (as from 1.0.1) clears them
    learn.clear("vdf_cutoff");
    CHECK_FALSE(learn.any());
    juce::MemoryBlock plain;
    p.getStateInformation(plain);
    q.setStateInformation(plain.getData(), static_cast<int>(plain.getSize()));
    CHECK_FALSE(q.midiLearn().any());
}

// An idle timer in the processor keeps the plugin's event queue busy for the
// whole life of the instance. pluginval 1.0.4 on Linux (JUCE's VST3 host before
// 2026-09) then crashes now and then when it unloads the plugin: release run
// v1.2.1.
TEST_CASE("MIDI learn: the processor's timer rests while no controller is armed or assigned", "[plugin][midilearn]") {
    const auto pump = [] { juce::MessageManager::getInstance()->runDispatchLoopUntil(50); };
    // The timer stops itself in its next tick. On a busy machine that tick
    // can be late, so wait for it (up to two seconds) instead of a fixed time.
    const auto stopped = [](const KongM100Processor& proc) {
        for (int i = 0; i < 200 && proc.learnTimerRunning(); ++i)
            juce::MessageManager::getInstance()->runDispatchLoopUntil(10);
        return !proc.learnTimerRunning();
    };
    KongM100Processor p;
    p.prepareToPlay(44100.0, 256);
    auto& learn = p.midiLearn();
    CHECK_FALSE(p.learnTimerRunning());
    pump();
    CHECK_FALSE(p.learnTimerRunning());

    // armed: the timer runs, and stops again when the parameter is disarmed
    learn.learn("vdf_cutoff");
    CHECK(p.learnTimerRunning());
    pump();
    CHECK(p.learnTimerRunning());
    learn.learn({});
    CHECK(stopped(p));

    // learned: it keeps running and moves the parameter by itself
    learn.learn("vdf_cutoff");
    juce::AudioBuffer<float> buf(2, 256);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::controllerEvent(1, 74, 127), 0);
    p.processBlock(buf, midi);
    pump();
    CHECK(learn.controllerOf("vdf_cutoff") == 74);
    CHECK(p.parameters().getParameter("vdf_cutoff")->getValue() == 1.0f);
    CHECK(p.learnTimerRunning());

    // a session with a controller starts the timer, one without stops it
    juce::MemoryBlock state;
    p.getStateInformation(state);
    KongM100Processor q;
    CHECK_FALSE(q.learnTimerRunning());
    // not before it plays: no controller can arrive
    q.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    CHECK_FALSE(q.learnTimerRunning());
    q.prepareToPlay(44100.0, 256);
    CHECK(q.learnTimerRunning());
    // released, as a host does before it unloads the plugin: the timer rests,
    // learned controller or not, and runs again when it plays again
    q.releaseResources();
    CHECK_FALSE(q.learnTimerRunning());
    pump();
    CHECK_FALSE(q.learnTimerRunning());
    q.prepareToPlay(44100.0, 256);
    CHECK(q.learnTimerRunning());
    learn.clear("vdf_cutoff");
    CHECK(stopped(p));
    juce::MemoryBlock plain;
    p.getStateInformation(plain);
    q.setStateInformation(plain.getData(), static_cast<int>(plain.getSize()));
    CHECK(stopped(q));
}

namespace {
// Writes a looped sine WAV (smpl chunk) and an .sfz using it into dir.
juce::File writeTestSfz(const juce::File& dir) {
    dir.createDirectory();
    const juce::File wav = dir.getChildFile("tone A4.wav");
    std::unordered_map<juce::String, juce::String> meta;
    meta.emplace("NumSampleLoops", "1");
    meta.emplace("Loop0Start", "0");
    meta.emplace("Loop0End", "43999");  // 44000 frames = exactly 439 cycles of 441 Hz
    meta.emplace("Loop0Type", "0");
    meta.emplace("MidiUnityNote", "69");
    juce::AudioBuffer<float> b(1, 44000);
    for (int i = 0; i < 44000; ++i) b.setSample(0, i, 0.5f * std::sin(2.0f * juce::MathConstants<float>::pi * 441.0f * static_cast<float>(i) / 44100.0f));
    {
        wav.deleteFile();
        juce::WavAudioFormat fmt;
        std::unique_ptr<juce::OutputStream> os(wav.createOutputStream());
        auto writer = fmt.createWriterFor(os, juce::AudioFormatWriterOptions{}.withSampleRate(44100.0).withNumChannels(1).withBitsPerSample(24).withMetadataValues(meta));
        REQUIRE(writer != nullptr);
        writer->writeFromAudioSampleBuffer(b, 0, b.getNumSamples());
    }
    const juce::File sfz = dir.getChildFile("Test Tone.sfz");
    sfz.replaceWithText("<region> sample=tone A4.wav pitch_keycenter=69 lokey=0 hikey=127\n");
    return sfz;
}
}  // namespace

TEST_CASE("an SFZ multisound loads, plays, loops and survives a state round-trip", "[plugin][sfz]") {
    const auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("kongm100_sfz_test");
    const auto sfz = writeTestSfz(dir);

    KongM100Processor p;
    p.prepareToPlay(44100.0, 512);
    const auto res = p.loadMultisound(sfz);
    REQUIRE(res.instrument != nullptr);
    CHECK(p.multisoundName() == juce::String("Test Tone"));
    REQUIRE(res.instrument->samples.size() == 1);
    CHECK(res.instrument->samples[0].looped());

    juce::AudioBuffer<float> buf(2, 512);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, 69, 1.0f), 0);
    p.processBlock(buf, midi);
    midi.clear();
    for (int b = 0; b < 200; ++b) p.processBlock(buf, midi);  // ~2.3 s, longer than the sample
    CHECK(buf.getMagnitude(0, 512) > 0.1f);

    juce::MemoryBlock state;
    p.getStateInformation(state);
    KongM100Processor q;
    q.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    CHECK(q.multisoundName() == juce::String("Test Tone"));
    CHECK(q.multisoundFile() == sfz);

    dir.deleteRecursively();
}

TEST_CASE("the example SFZ in examples/sfz loads without warnings and plays", "[plugin][sfz]") {
    const juce::File sfz = juce::File(M100_EXAMPLES_DIR).getChildFile("sfz/glass_tines.sfz");
    REQUIRE(sfz.existsAsFile());
    const auto res = m100plug::loadSfz(sfz);
    INFO(res.messages.joinIntoString("\n"));
    REQUIRE(res.instrument != nullptr);
    CHECK(res.messages.isEmpty());  // every opcode in the example is one Kong M100 reads
    const auto& inst = *res.instrument;
    REQUIRE(inst.zones.size() == 7);
    REQUIRE(inst.samples.size() == 7);

    auto sampleOf = [&](int note, int vel, const std::string& prefix) -> const m100::PreparedSample* {
        for (const auto& z : inst.zones)
            if (z.matches(note, vel) && inst.samples[static_cast<std::size_t>(z.sample)].id().find(prefix) != std::string::npos)
                return &inst.samples[static_cast<std::size_t>(z.sample)];
        return nullptr;
    };
    auto layers = [&](int note, int vel) {
        int n = 0;
        for (const auto& z : inst.zones) n += z.matches(note, vel) ? 1 : 0;
        return n;
    };
    // a tone and the click on every key and velocity, the velocity switch at 90
    CHECK(layers(60, 64) == 2);
    CHECK(layers(60, 120) == 2);
    REQUIRE(sampleOf(60, 89, "soft_c4") != nullptr);
    REQUIRE(sampleOf(60, 90, "hard_c4") != nullptr);
    CHECK(sampleOf(53, 64, "soft_c3") != nullptr);  // f3, the top of the low zone
    CHECK(sampleOf(54, 64, "soft_c4") != nullptr);
    CHECK(sampleOf(127, 127, "hard_c5") != nullptr);
    // loops: from the WAV's smpl chunk (soft) and from loop_start / loop_end (hard)
    CHECK(sampleOf(60, 64, "soft_c4")->looped());
    CHECK(sampleOf(60, 64, "soft_c4")->frames() == 26364);
    CHECK(sampleOf(60, 120, "hard_c4")->looped());
    CHECK(sampleOf(60, 120, "hard_c4")->frames() == 26364);
    REQUIRE(sampleOf(60, 64, "chiff") != nullptr);
    CHECK_FALSE(sampleOf(60, 64, "chiff")->looped());
    for (const auto& z : inst.zones)
        if (inst.samples[static_cast<std::size_t>(z.sample)].id().find("chiff") != std::string::npos) CHECK_FALSE(z.loop);

    // held for 2 s (the samples are 0.6 s long): the loop keeps it sounding
    KongM100Processor p;
    p.prepareToPlay(44100.0, 512);
    REQUIRE(p.loadMultisound(sfz).instrument != nullptr);
    for (const float vel : {0.5f, 1.0f}) {
        juce::AudioBuffer<float> buf(2, 512);
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::noteOn(1, 60, vel), 0);
        p.processBlock(buf, midi);
        midi.clear();
        for (int b = 0; b < 172; ++b) p.processBlock(buf, midi);
        CHECK(buf.getMagnitude(0, 512) > 0.05f);
        midi.addEvent(juce::MidiMessage::noteOff(1, 60), 0);
        p.processBlock(buf, midi);
        midi.clear();
        for (int b = 0; b < 400; ++b) p.processBlock(buf, midi);
    }
}

TEST_CASE("a one-shot region plays the whole file, not up to the loop end", "[plugin][sfz]") {
    const auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("kongm100_oneshot_test");
    const auto sfz = writeTestSfz(dir);
    sfz.replaceWithText("<group> sample=tone A4.wav loop_start=0 loop_end=21999\n"
                        "<region> lokey=0 hikey=59 loop_mode=one_shot\n"
                        "<region> lokey=60 hikey=127\n");
    const auto res = m100plug::loadSfz(sfz);
    REQUIRE(res.instrument != nullptr);
    REQUIRE(res.instrument->samples.size() == 2);  // one file, prepared per loop setting
    CHECK_FALSE(res.instrument->samples[0].looped());
    CHECK(res.instrument->samples[0].frames() == 44000);
    CHECK(res.instrument->samples[1].looped());
    CHECK(res.instrument->samples[1].frames() == 22000);
    CHECK_FALSE(res.instrument->zones[0].loop);
    CHECK(res.instrument->zones[1].loop);
    dir.deleteRecursively();
}

TEST_CASE("a state whose SFZ is missing keeps the path for the next save", "[plugin][sfz]") {
    const auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("kongm100_missing_test");
    const auto sfz = writeTestSfz(dir);
    juce::MemoryBlock state;
    {
        KongM100Processor p;
        REQUIRE(p.loadMultisound(sfz).instrument != nullptr);
        CHECK_FALSE(p.multisoundMissing());
        p.getStateInformation(state);
    }
    dir.deleteRecursively();  // "another machine"

    juce::MemoryBlock saved;
    {
        KongM100Processor q;
        q.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
        CHECK(q.multisoundMissing());
        CHECK(q.multisoundName().isEmpty());  // an empty slot, no stale sound
        CHECK(q.multisoundFile() == sfz);
        q.getStateInformation(saved);
    }

    writeTestSfz(dir);  // back on the original machine
    KongM100Processor r;
    r.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    CHECK_FALSE(r.multisoundMissing());
    CHECK(r.multisoundName() == juce::String("Test Tone"));
    dir.deleteRecursively();
}

TEST_CASE("user presets whose names share a file name do not replace each other", "[plugin][presets]") {
    const auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("kongm100_clash_test");
    dir.deleteRecursively();
    KongM100Processor p;
    p.setUserPresetFolder(dir);
    CHECK(p.saveProgram("Pad!").isEmpty());
    CHECK(p.saveProgram("pad?").isNotEmpty());  // same file name: refused
    CHECK(p.bank().programIndex("Pad!") >= 0);
    CHECK(p.bank().programIndex("pad?") < 0);
    CHECK(p.saveProgram("Pad!").isEmpty());  // the same name still overwrites
    CHECK(p.saveCombi("Mix!").isEmpty());
    CHECK(p.saveCombi("mix?").isNotEmpty());
    CHECK(p.bank().combiIndex("Mix!") >= 0);
    dir.deleteRecursively();
}

TEST_CASE("a broken SFZ keeps the current sound", "[plugin][sfz]") {
    KongM100Processor p;
    const auto before = p.multisoundName();
    const auto res = p.loadMultisound(juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("does_not_exist.sfz"));
    CHECK(res.instrument == nullptr);
    CHECK_FALSE(res.messages.isEmpty());
    CHECK(p.multisoundName() == before);
}

TEST_CASE("host parameters reach the engine's program", "[plugin][program]") {
    KongM100Processor p;
    p.prepareToPlay(48000.0, 256);
    auto set = [&](const char* id, float plain) {
        auto* prm = p.parameters().getParameter(id);
        REQUIRE(prm != nullptr);
        prm->setValueNotifyingHost(prm->convertTo0to1(plain));
    };
    set("vdf_cutoff", 42);
    set("vdf_mode", 3);  // Band
    set("vda_eg_rt", 77);
    set("pitch_eg_sl", -20);
    set("mg_wave", 4);  // Sine
    set("osc1_octave", 2);  // index 2 = 4'
    juce::AudioBuffer<float> buf(2, 256);
    juce::MidiBuffer midi;
    p.processBlock(buf, midi);
    const auto& prog = p.engine().program();
    CHECK(prog.cutoff == 42);
    CHECK(prog.filterMode == m100::FilterMode::BP);
    CHECK(prog.ampEg.releaseTime == 77);
    CHECK(prog.pitchEg.startLevel == -20);
    CHECK(prog.mg.wave == m100::MgWave::Sine);
    CHECK(prog.osc1.octave == 1);
}

TEST_CASE("editor snapshot", "[.snapshot]") {
    KongM100Processor p;
    // M100_SNAPSHOT_PROGRAM=<name>: program mode with that factory program
    // (the README picture); otherwise combi mode with the first combination
    const auto program = juce::SystemStats::getEnvironmentVariable("M100_SNAPSHOT_PROGRAM", "");
    if (program.isNotEmpty()) p.loadProgram(p.bank().programIndex(program));
    else p.setCombiMode(true);
    p.midiLearn().learn(juce::SystemStats::getEnvironmentVariable("M100_SNAPSHOT_LEARN", {}));
    std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());
    auto* k = dynamic_cast<KongM100Editor*>(ed.get());
    REQUIRE(k != nullptr);
    const juce::File base(juce::SystemStats::getEnvironmentVariable("M100_SNAPSHOT", "/tmp/m100_editor.png"));
    // M100_SNAPSHOT_ABOUT set: the about box is open; M100_SNAPSHOT_LEARN=<id>
    // (above): that parameter is armed for MIDI learn
    if (juce::SystemStats::getEnvironmentVariable("M100_SNAPSHOT_ABOUT", {}).isNotEmpty()) k->showAbout();
    // M100_SNAPSHOT_NOTE=<blocks>: middle C held for that many blocks of 512
    // samples, so that the follower dots stand somewhere
    const int blocks = juce::SystemStats::getEnvironmentVariable("M100_SNAPSHOT_NOTE", "0").getIntValue();
    if (blocks > 0) {
        p.prepareToPlay(48000.0, 512);
        juce::AudioBuffer<float> buf(2, 512);
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::noteOn(1, 60, 0.8f), 0);
        for (int b = 0; b < blocks; ++b) {
            p.processBlock(buf, midi);
            midi.clear();
        }
        k->refreshNow();
    }
    // the Program page once per section, then the other pages
    const int sections = KongM100Editor::kSections;
    std::vector<juce::String> names{"program", "filter", "amp", "seq", "osc2", "tone"};
    for (const char* n : {"effects", "combi", "mod"}) names.push_back(n);
    REQUIRE(static_cast<int>(names.size()) == sections + 3);
    for (int i = 0; i < sections + 3; ++i) {
        k->showPage(static_cast<KongM100Editor::Page>(std::max(0, i - sections + 1)));
        if (i < sections) k->showSection(static_cast<KongM100Editor::Section>(i));
        const auto img = ed->createComponentSnapshot(ed->getLocalBounds());
        const auto out = base.getSiblingFile(base.getFileNameWithoutExtension() + "_" + names[static_cast<std::size_t>(i)] + ".png");
        out.deleteFile();
        juce::FileOutputStream os(out);
        juce::PNGImageFormat().writeImageToStream(img, os);
    }
}

TEST_CASE("a note-on in the middle of a block starts there", "[plugin]") {
    KongM100Processor p;
    p.prepareToPlay(48000.0, 512);
    juce::AudioBuffer<float> buf(2, 512);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, 60, 1.0f), 300);
    p.processBlock(buf, midi);
    CHECK(buf.getMagnitude(0, 0, 300) == 0.0f);
    CHECK(buf.getMagnitude(0, 300, 212) > 0.0f);
}

TEST_CASE("loading an SFZ points OSC 1 at the user slot; init resets", "[plugin][sfz]") {
    const auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("kongm100_slot_test");
    const auto sfz = writeTestSfz(dir);
    KongM100Processor p;
    REQUIRE(p.loadMultisound(sfz).instrument != nullptr);
    auto* ms = p.parameters().getParameter("osc1_ms");
    CHECK(juce::roundToInt(ms->convertFrom0to1(ms->getValue())) == KongM100Processor::userSlot());
    p.resetToInit();
    CHECK(juce::roundToInt(ms->convertFrom0to1(ms->getValue())) == 1);
    CHECK(p.multisoundName() == juce::String("Test Tone"));  // the slot keeps its sound
    dir.deleteRecursively();
}

// Renders assets/icon/kong_m100_icon.svg to the 1024 px PNG the build uses:
//   M100_ICON_SVG=... M100_ICON_PNG=... Builds/Tests "[.icon]"
TEST_CASE("render the icon", "[.icon]") {
    const juce::File svg(juce::SystemStats::getEnvironmentVariable("M100_ICON_SVG", ""));
    const juce::File png(juce::SystemStats::getEnvironmentVariable("M100_ICON_PNG", ""));
    REQUIRE(svg.existsAsFile());
    auto drawable = juce::Drawable::createFromSVGFile(svg);
    REQUIRE(drawable != nullptr);
    juce::Image img(juce::Image::ARGB, 1024, 1024, true);
    {
        juce::Graphics g(img);
        drawable->drawWithin(g, {0.0f, 0.0f, 1024.0f, 1024.0f}, juce::RectanglePlacement::centred, 1.0f);
    }
    png.deleteFile();
    juce::FileOutputStream os(png);
    REQUIRE(juce::PNGImageFormat().writeImageToStream(img, os));
}

TEST_CASE("the filter graph draws the response the VDF has", "[plugin][editor]") {
    using m100plug::FilterGraph;
    const double fc = m100::curves::cutoffHz(50);
    CHECK(std::abs(FilterGraph::responseDb(m100::FilterMode::Classic, 50, 0, fc) + 3.0) < 0.2);
    CHECK(FilterGraph::responseDb(m100::FilterMode::Classic, 50, 0, fc * 4) < -40.0);
    CHECK(std::abs(FilterGraph::responseDb(m100::FilterMode::BP, 50, 40, fc)) < 0.2);
    CHECK(FilterGraph::responseDb(m100::FilterMode::LP24, 50, 80, fc) > 10.0);
}

TEST_CASE("panel colours are initialised (no static-order surprise)", "[plugin][editor]") {
    // In the LTO release of 1.0.0 the accent was read before it was set and
    // came out transparent: the knob rings, LEDs and labels disappeared.
    CHECK(KongLook::kAccent.getARGB() == m100plug::theme::accent);
    CHECK(KongLook::kAccent.getAlpha() == 255);
    CHECK(KongLook::kBack.getAlpha() == 255);
}

TEST_CASE("X-Mod and the wave sequence reach the program from their parameters", "[plugin][params]") {
    auto v = m100plug::defaultValues();
    auto set = [&](const char* id, int value) {
        const int i = m100plug::indexOfSpec(id);
        REQUIRE(i >= 0);
        v[static_cast<std::size_t>(i)] = value;
    };
    // off by default: programs saved before keep their sound
    const auto d = m100plug::programFromValues(v);
    CHECK(d.xmodMode == m100::XmodMode::Mix);
    CHECK_FALSE(d.seq.on);

    set("osc_xmod", 2);
    set("osc_xmod_depth", 70);
    set("seq_on", 1);
    set("seq_steps", 6);
    set("seq_mode", 1);
    set("seq_sync", 1);
    set("seq1_ms", 3);
    set("seq8_dur", 12);
    set("seq8_xf", 99);
    set("mod8_dst", static_cast<int>(m100::ModDest::SeqRate));
    const auto p = m100plug::programFromValues(v);
    CHECK(p.xmodMode == m100::XmodMode::PM);
    CHECK(p.xmodDepth == 70);
    CHECK(p.seq.on);
    CHECK(p.seq.steps == 6);
    CHECK(p.seq.mode == m100::SeqMode::PingPong);
    CHECK(p.seq.sync);
    CHECK(p.seq.step[0].multisound == 3);
    CHECK(p.seq.step[7].duration == 12);
    CHECK(p.seq.step[7].xfade == 99);
    CHECK(p.mod.slot[7].dest == m100::ModDest::SeqRate);
    CHECK_FALSE(p.seq.triplet);
    CHECK_FALSE(p.seq.lock);

    // the triplet feel and the bar lock are switches of their own
    set("seq_triplet", 1);
    set("seq_lock", 1);
    const auto t = m100plug::programFromValues(v);
    CHECK(t.seq.sync);
    CHECK(t.seq.triplet);
    CHECK(t.seq.lock);
}

TEST_CASE("the tone page's parameters reach the program", "[plugin][params]") {
    auto v = m100plug::defaultValues();
    auto set = [&](const char* id, int value) {
        const int i = m100plug::indexOfSpec(id);
        REQUIRE(i >= 0);
        v[static_cast<std::size_t>(i)] = value;
    };
    const auto d = m100plug::programFromValues(v);
    CHECK_FALSE(d.grain.on);
    CHECK(d.unison == 1);
    CHECK(d.drift == 0);
    CHECK_FALSE(d.filterEg.loop);

    set("grain_on", 1);
    set("grain_pos", 33);
    set("grain_size", 44);
    set("grain_spray", 55);
    set("uni_voices", 3);
    set("uni_detune", 66);
    set("uni_spread", 77);
    set("drift", 88);
    set("mg2_wave", 4);
    set("mg2_freq", 12);
    set("mg2_delay", 34);
    set("vdf_eg_loop", 1);
    set("vda2_eg_loop", 1);
    set("mod1_src", static_cast<int>(m100::ModSource::Mg2));
    set("mod1_dst", static_cast<int>(m100::ModDest::Fx2A));
    const auto p = m100plug::programFromValues(v);
    CHECK(p.grain.on);
    CHECK(p.grain.position == 33);
    CHECK(p.grain.size == 44);
    CHECK(p.grain.spray == 55);
    CHECK(p.unison == 3);
    CHECK(p.unisonDetune == 66);
    CHECK(p.unisonSpread == 77);
    CHECK(p.drift == 88);
    CHECK(p.mg2.wave == m100::MgWave::Sine);
    CHECK(p.mg2.frequency == 12);
    CHECK(p.mg2.delay == 34);
    CHECK(p.filterEg.loop);
    CHECK_FALSE(p.ampEg.loop);
    CHECK(p.osc2Tone.ampEg.loop);
    CHECK(p.mod.slot[0].source == m100::ModSource::Mg2);
    CHECK(p.mod.slot[0].dest == m100::ModDest::Fx2A);
}

TEST_CASE("the step lane gives each step its share of the width", "[plugin][editor]") {
    m100::WaveSeq s;
    s.steps = 3;
    s.sync = true;
    s.step[0].duration = 4;
    s.step[1].duration = 2;
    s.step[2].duration = 2;
    const auto w = m100plug::SeqLane::widths(s);
    REQUIRE(w.size() == 3);
    CHECK(std::abs(w[0] - 0.5) < 1e-9);
    CHECK(std::abs(w[1] - 0.25) < 1e-9);
    // free time: longer steps are wider, and the widths fill the lane
    s.sync = false;
    s.step[0].duration = 90;
    s.step[1].duration = 10;
    const auto f = m100plug::SeqLane::widths(s);
    CHECK(f[0] > f[1]);
    CHECK(std::abs(f[0] + f[1] + f[2] - 1.0) < 1e-9);
}

TEST_CASE("loading a preset without X-Mod or a sequence switches both off", "[plugin][presets]") {
    KongM100Processor p;
    auto plain = [&](const char* id) {
        auto* par = p.parameters().getParameter(id);
        REQUIRE(par != nullptr);
        return juce::roundToInt(par->convertFrom0to1(par->getValue()));
    };
    auto set = [&](const char* id, float v) {
        auto* par = p.parameters().getParameter(id);
        REQUIRE(par != nullptr);
        par->setValueNotifyingHost(par->convertTo0to1(v));
    };
    const auto& bank = p.bank();
    const int old = bank.programIndex("Perc Organ");  // a preset from before 1.2: none of the new values in its file
    REQUIRE(old >= 0);
    for (int round = 0; round < 2; ++round) {
        // dial the new parameters in by hand, or by a preset that uses them
        if (round == 0) {
            set("osc_xmod", 2);
            set("osc_xmod_depth", 80);
            set("seq_on", 1);
            set("seq_steps", 8);
            set("seq_sync", 1);
            set("seq3_dur", 5);
        } else {
            p.loadProgram(bank.programIndex("Metal Sequence"));
        }
        REQUIRE(plain("seq_on") == 1);
        REQUIRE(plain("osc_xmod") != 0);
        p.loadProgram(old);
        CHECK(plain("osc_xmod") == 0);
        CHECK(plain("osc_xmod_depth") == 0);
        CHECK(plain("seq_on") == 0);
        CHECK(plain("seq_steps") == 4);
        CHECK(plain("seq_sync") == 0);
        CHECK(plain("seq3_dur") == 50);
    }
}

TEST_CASE("a session saved before 1.2 switches X-Mod and the sequence off", "[plugin][state]") {
    // the state of 1.1: no values for the parameters that came later
    juce::MemoryBlock old;
    {
        KongM100Processor a;
        juce::MemoryBlock full;
        a.getStateInformation(full);
        auto xml = juce::AudioProcessor::getXmlFromBinary(full.getData(), static_cast<int>(full.getSize()));
        REQUIRE(xml != nullptr);
        int removed = 0;
        for (int i = xml->getNumChildElements(); --i >= 0;) {
            auto* c = xml->getChildElement(i);
            const auto id = c->getStringAttribute("id");
            if (id.startsWith("osc_xmod") || id.startsWith("seq")) {
                xml->removeChildElement(c, true);
                ++removed;
            }
        }
        REQUIRE(removed == 48);  // X-Mod 2, sequence 6 + 8 steps of 5
        juce::AudioProcessor::copyXmlToBinary(*xml, old);
    }
    KongM100Processor p;
    auto par = [&](const char* id) { return p.parameters().getParameter(id); };
    auto plain = [&](const char* id) { return juce::roundToInt(par(id)->convertFrom0to1(par(id)->getValue())); };
    par("osc_xmod")->setValueNotifyingHost(1.0f);
    par("osc_xmod_depth")->setValueNotifyingHost(0.8f);
    par("seq_on")->setValueNotifyingHost(1.0f);
    par("seq_steps")->setValueNotifyingHost(1.0f);
    REQUIRE(plain("seq_on") == 1);
    p.setStateInformation(old.getData(), static_cast<int>(old.getSize()));
    CHECK(plain("osc_xmod") == 0);
    CHECK(plain("osc_xmod_depth") == 0);
    CHECK(plain("seq_on") == 0);
    CHECK(plain("seq_steps") == 4);
}

TEST_CASE("page and section buttons: exactly one of a row is lit after a click", "[plugin][editor]") {
    KongM100Processor p;
    std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());
    auto* k = dynamic_cast<KongM100Editor*>(ed.get());
    REQUIRE(k != nullptr);
    // the buttons of a radio group, in the order they were added
    auto group = [&](int id) {
        std::vector<juce::Button*> v;
        std::function<void(juce::Component*)> walk = [&](juce::Component* c) {
            if (auto* b = dynamic_cast<juce::Button*>(c))
                if (b->getRadioGroupId() == id) v.push_back(b);
            for (auto* child : c->getChildren()) walk(child);
        };
        walk(ed.get());
        return v;
    };
    // what a mouse click does to a radio button (Button::internalClickCallback)
    auto click = [](juce::Button* b) {
        if (!b->getToggleState()) b->setToggleState(true, juce::sendNotificationSync);
    };
    for (int id : {43, 42}) {  // sections first: they are on the Program page
        INFO("group " << id);
        const auto buttons = group(id);
        REQUIRE(buttons.size() == (id == 43 ? static_cast<std::size_t>(KongM100Editor::kSections) : 4u));
        for (int i : {3, 0, 3, 1, 3, 2, 3, 3, 0, static_cast<int>(buttons.size()) - 1, 0}) {
            INFO("click " << i);
            click(buttons[static_cast<std::size_t>(i)]);
            for (int j = 0; j < 4; ++j) CHECK(buttons[static_cast<std::size_t>(j)]->getToggleState() == (j == i));
            if (id == 43) CHECK(static_cast<int>(k->section()) == i);
        }
    }
}

// What a host's validation does to a plugin, in one loop: every parameter
// jumps to random values (and is asked for its texts) while notes and
// controllers play, at several sample rates and block sizes, with blocks
// shorter than announced and a state save and restore now and then. Run it
// under the address sanitizer to see what a crash touches.
TEST_CASE("fuzz: random parameter values while notes play", "[plugin][fuzz]") {
    const int seeds = juce::SystemStats::getEnvironmentVariable("M100_FUZZ_SEEDS", "6").getIntValue();
    const double rates[] = {44100.0, 48000.0, 96000.0, 22050.0};
    for (int seed = 1; seed <= seeds; ++seed) {
        INFO("seed " << seed);
        juce::Random r(seed * 7919 + 0x5f193);
        KongM100Processor p;
        bool finite = true;
        for (int setup = 0; setup < 3; ++setup) {
            const int block = 64 << r.nextInt(5);  // 64..1024
            const double rate = rates[r.nextInt(4)];
            p.setRateAndBufferSizeDetails(rate, block);
            p.prepareToPlay(rate, block);
            for (int round = 0; round < 50; ++round) {
                for (auto* par : p.getParameters()) {
                    if (r.nextFloat() > 0.25f) continue;
                    const float value = r.nextFloat();
                    par->setValueNotifyingHost(value);
                    const auto text = par->getText(value, 1024);
                    juce::ignoreUnused(par->getValue(), par->getCurrentValueAsText(), par->getValueForText(text));
                }
                if (r.nextInt(25) == 0) {
                    juce::MemoryBlock state;
                    p.getStateInformation(state);
                    p.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
                }
                for (int b = 0; b < 4; ++b) {
                    const int n = r.nextInt(4) == 0 ? 1 + r.nextInt(block) : block;
                    juce::AudioBuffer<float> buf(2, n);
                    juce::MidiBuffer midi;
                    for (int e = r.nextInt(6); --e >= 0;) {
                        const int ch = 1 + r.nextInt(16), at = r.nextInt(n);
                        switch (r.nextInt(6)) {
                            case 0: case 1: midi.addEvent(juce::MidiMessage::noteOn(ch, r.nextInt(128), r.nextFloat()), at); break;
                            case 2: midi.addEvent(juce::MidiMessage::noteOff(ch, r.nextInt(128)), at); break;
                            case 3: midi.addEvent(juce::MidiMessage::controllerEvent(ch, r.nextInt(128), r.nextInt(128)), at); break;
                            case 4: midi.addEvent(juce::MidiMessage::pitchWheel(ch, r.nextInt(16384)), at); break;
                            default: midi.addEvent(juce::MidiMessage::channelPressureChange(ch, r.nextInt(128)), at); break;
                        }
                    }
                    p.processBlock(buf, midi);
                    for (int c = 0; c < 2; ++c)
                        for (int i = 0; i < n; ++i) finite = finite && std::isfinite(buf.getSample(c, i));
                }
            }
            p.releaseResources();
        }
        CHECK(finite);
    }
}

// The same with the editor open: its timers run, every page and section is
// shown and painted while the parameters jump.
TEST_CASE("fuzz: the editor follows random parameter values", "[plugin][fuzz][editor]") {
    const int seeds = juce::SystemStats::getEnvironmentVariable("M100_FUZZ_SEEDS", "2").getIntValue();
    for (int seed = 1; seed <= seeds; ++seed) {
        juce::Random r(seed * 104729 + 0x5f193);
        KongM100Processor p;
        p.prepareToPlay(48000.0, 256);
        std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());
        auto* k = dynamic_cast<KongM100Editor*>(ed.get());
        REQUIRE(k != nullptr);
        juce::AudioBuffer<float> buf(2, 256);
        for (int round = 0; round < 40; ++round) {
            for (auto* par : p.getParameters())
                if (r.nextFloat() < 0.3f) par->setValueNotifyingHost(r.nextFloat());
            k->showPage(static_cast<KongM100Editor::Page>(r.nextInt(4)));
            k->showSection(static_cast<KongM100Editor::Section>(r.nextInt(4)));
            juce::MidiBuffer midi;
            midi.addEvent(juce::MidiMessage::noteOn(1, r.nextInt(128), r.nextFloat()), 0);
            p.processBlock(buf, midi);
            juce::MessageManager::getInstance()->runDispatchLoopUntil(15);
            const auto img = ed->createComponentSnapshot(ed->getLocalBounds());
            CHECK(img.isValid());
        }
    }
}

TEST_CASE("the step lane: where the mouse takes hold of a step", "[plugin][editor]") {
    using m100plug::SeqLane;
    m100::WaveSeq s;
    s.steps = 2;
    s.sync = true;
    s.step[0] = {0, 4, 0, 0, 99};
    s.step[1] = {1, 4, 50, 0, 50};
    const juce::Rectangle<float> a(0.0f, 0.0f, 400.0f, 60.0f);
    const auto b = SeqLane::blocks(s, a);
    REQUIRE(b.size() == 2);
    CHECK(std::abs(b[1].x - 200.0f) < 0.01f);
    CHECK(std::abs(b[1].width - 200.0f) < 0.01f);
    CHECK(std::abs(b[1].fade - 200.0f * 50.0f / 99.0f) < 0.01f);  // crossfade 50 of 99
    CHECK(b[0].top < b[1].top);  // the louder step is higher

    // the body, and the room above it: the level
    auto h = SeqLane::hit(s, a, {100.0f, 40.0f});
    CHECK(h.step == 0);
    CHECK(h.part == SeqLane::Part::Level);
    h = SeqLane::hit(s, a, {260.0f, 14.0f});
    CHECK(h.step == 1);
    CHECK(h.part == SeqLane::Part::Level);
    // the right edge: the time
    h = SeqLane::hit(s, a, {198.0f, 50.0f});
    CHECK(h.step == 0);
    CHECK(h.part == SeqLane::Part::Time);
    // the corner where the slope begins: the crossfade
    h = SeqLane::hit(s, a, {b[1].x + b[1].width - b[1].fade, b[1].top});
    CHECK(h.step == 1);
    CHECK(h.part == SeqLane::Part::Fade);
    // outside: nothing
    CHECK(SeqLane::hit(s, a, {500.0f, 30.0f}).step == -1);
}

TEST_CASE("the step lane: what a drag sets", "[plugin][editor]") {
    using m100plug::SeqLane;
    using Param = SeqLane::Param;
    m100::WaveSeq s;
    s.steps = 2;
    s.sync = true;
    s.step[0] = {0, 4, 0, 0, 99};
    s.step[1] = {1, 4, 50, 0, 50};
    const juce::Rectangle<float> a(0.0f, 0.0f, 400.0f, 60.0f);

    // level: where the mouse is, from the floor to the top of the lane's room
    const SeqLane::Hit body{0, SeqLane::Part::Level};
    auto e = SeqLane::drag(s, a, body, {100.0f, 40.0f}, {100.0f, 60.0f}, false);
    CHECK(e.param == Param::Level);
    CHECK(e.value == 0);
    CHECK(SeqLane::drag(s, a, body, {100.0f, 40.0f}, {100.0f, -20.0f}, false).value == 99);
    const int mid = SeqLane::drag(s, a, body, {100.0f, 40.0f}, {100.0f, 36.0f}, false).value;
    CHECK(mid > 40);
    CHECK(mid < 60);
    // with shift: the transpose, a semitone every four pixels, upward is up
    e = SeqLane::drag(s, a, body, {100.0f, 40.0f}, {100.0f, 12.0f}, true);
    CHECK(e.param == Param::Transpose);
    CHECK(e.value == 7);
    CHECK(SeqLane::drag(s, a, body, {100.0f, 40.0f}, {100.0f, 400.0f}, true).value == -24);

    // time: the edge follows the mouse (50 pixels a sixteenth here)
    const SeqLane::Hit edge{0, SeqLane::Part::Time};
    e = SeqLane::drag(s, a, edge, {198.0f, 50.0f}, {250.0f, 50.0f}, false);
    CHECK(e.param == Param::Time);
    CHECK(e.value == 5);
    CHECK(SeqLane::drag(s, a, edge, {198.0f, 50.0f}, {-500.0f, 50.0f}, false).value == 1);  // a tempo step has a unit at least
    // free time: any value down to 0
    m100::WaveSeq f = s;
    f.sync = false;
    CHECK(SeqLane::drag(f, a, edge, {198.0f, 50.0f}, {-500.0f, 50.0f}, false).value == 0);
    CHECK(SeqLane::drag(f, a, edge, {198.0f, 50.0f}, {218.0f, 50.0f}, false).value > 4);

    // crossfade: how much of the block lies right of the mouse
    const SeqLane::Hit corner{0, SeqLane::Part::Fade};
    e = SeqLane::drag(s, a, corner, {199.0f, 12.0f}, {150.0f, 12.0f}, false);
    CHECK(e.param == Param::Fade);
    CHECK(e.value == 25);
    CHECK(SeqLane::drag(s, a, corner, {199.0f, 12.0f}, {-50.0f, 12.0f}, false).value == 99);
    CHECK(SeqLane::drag(s, a, corner, {199.0f, 12.0f}, {900.0f, 12.0f}, false).value == 0);
}

TEST_CASE("the step lane's edits reach the parameters", "[plugin][editor]") {
    KongM100Processor p;
    std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());
    m100plug::SeqLane* lane = nullptr;
    std::function<void(juce::Component*)> walk = [&](juce::Component* c) {
        if (auto* l = dynamic_cast<m100plug::SeqLane*>(c)) lane = l;
        for (auto* child : c->getChildren()) walk(child);
    };
    walk(ed.get());
    REQUIRE(lane != nullptr);
    REQUIRE(lane->onEdit);
    auto plain = [&](const char* id) {
        auto* par = p.parameters().getParameter(id);
        REQUIRE(par != nullptr);
        return juce::roundToInt(par->convertFrom0to1(par->getValue()));
    };
    using Param = m100plug::SeqLane::Param;
    lane->onEdit(2, Param::Level, 40);
    lane->onEdit(2, Param::Time, 7);
    lane->onEdit(0, Param::Fade, 66);
    lane->onEdit(7, Param::Transpose, -12);
    CHECK(plain("seq3_lvl") == 40);
    CHECK(plain("seq3_dur") == 7);
    CHECK(plain("seq1_xf") == 66);
    CHECK(plain("seq8_tr") == -12);
    // out of range: nothing happens
    lane->onEdit(8, Param::Level, 1);
    lane->onEdit(-1, Param::Level, 1);
}

TEST_CASE("the envelope graph: its points take the mouse", "[plugin][editor]") {
    using m100plug::EgGraph;
    using Param = EgGraph::Param;
    const juce::Rectangle<float> a(0.0f, 0.0f, 400.0f, 100.0f);
    m100::EgParams p{0, 30, 99, 40, 50, 40, 20, 30, 0};

    // bipolar (pitch, filter): six points, the zero line in the middle
    const auto pts = EgGraph::points(p, true, a);
    REQUIRE(pts.size() == 6);
    CHECK(std::abs(pts[0].y - 50.0f) < 0.01f);  // start level 0
    CHECK(std::abs(pts[1].y - 0.0f) < 0.01f);   // attack level 99
    CHECK(pts[1].x < pts[2].x);
    CHECK(std::abs(pts[5].x - 400.0f) < 0.01f);
    CHECK(EgGraph::hit(p, true, a, pts[2] + juce::Point<float>(3.0f, -3.0f)) == 2);
    CHECK(EgGraph::hit(p, true, a, {200.0f, 95.0f}) == -1);

    // the break point: sideways its time (two pixels a step), up and down its level
    auto e = EgGraph::drag(p, true, a, 2, pts[2], {pts[2].x + 20.0f, 0.0f});
    REQUIRE(e.hasTime);
    REQUIRE(e.hasLevel);
    CHECK(e.time == Param::DecayTime);
    CHECK(e.timeValue == 50);
    CHECK(e.level == Param::BreakLevel);
    CHECK(e.levelValue == 99);
    CHECK(EgGraph::drag(p, true, a, 2, pts[2], {-900.0f, 100.0f}).timeValue == 0);
    CHECK(EgGraph::drag(p, true, a, 2, pts[2], {-900.0f, 100.0f}).levelValue == -99);
    // the points and their parameters
    CHECK(EgGraph::drag(p, true, a, 1, pts[1], pts[1]).time == Param::AttackTime);
    CHECK(EgGraph::drag(p, true, a, 1, pts[1], pts[1]).level == Param::AttackLevel);
    CHECK(EgGraph::drag(p, true, a, 3, pts[3], pts[3]).time == Param::SlopeTime);
    CHECK(EgGraph::drag(p, true, a, 3, pts[3], pts[3]).level == Param::SustainLevel);
    CHECK(EgGraph::drag(p, true, a, 5, pts[5], pts[5]).time == Param::ReleaseTime);
    CHECK(EgGraph::drag(p, true, a, 5, pts[5], pts[5]).level == Param::ReleaseLevel);
    // the start has a level and no time; the key-off point is the sustain level again
    e = EgGraph::drag(p, true, a, 0, pts[0], {300.0f, 25.0f});
    CHECK_FALSE(e.hasTime);
    CHECK(e.level == Param::StartLevel);
    CHECK(std::abs(e.levelValue - 50) <= 1);
    e = EgGraph::drag(p, true, a, 4, pts[4], {300.0f, 25.0f});
    CHECK_FALSE(e.hasTime);
    CHECK(e.level == Param::SustainLevel);
    // a drag that only goes sideways leaves the level alone
    CHECK(EgGraph::drag(p, true, a, 2, pts[2], {pts[2].x + 20.0f, pts[2].y}).levelValue == 50);

    // the amplifier's: levels from the floor, 0 to 99; start and end stay at 0
    const auto up = EgGraph::points(p, false, a);
    CHECK(std::abs(up[0].y - 100.0f) < 0.01f);
    e = EgGraph::drag(p, false, a, 1, up[1], {up[1].x, 150.0f});
    CHECK(e.levelValue == 0);
    CHECK(EgGraph::drag(p, false, a, 1, up[1], {up[1].x, 50.0f}).levelValue == 50);
    e = EgGraph::drag(p, false, a, 0, up[0], {10.0f, 10.0f});
    CHECK_FALSE(e.hasTime);
    CHECK_FALSE(e.hasLevel);
    e = EgGraph::drag(p, false, a, 5, up[5], {up[5].x - 10.0f, 10.0f});
    CHECK(e.hasTime);
    CHECK(e.timeValue == 25);
    CHECK_FALSE(e.hasLevel);
}

TEST_CASE("the filter graph: sideways the cutoff, up and down the resonance", "[plugin][editor]") {
    using m100plug::FilterGraph;
    const juce::Rectangle<float> a(0.0f, 0.0f, 300.0f, 100.0f);
    // the cutoff's place: 20 Hz at the left, 20 kHz at the right, in octaves
    const float x50 = FilterGraph::xOf(50, a);
    CHECK(x50 > 0.0f);
    CHECK(x50 < 300.0f);
    CHECK(FilterGraph::xOf(70, a) > x50);

    // the cutoff follows the mouse
    auto e = FilterGraph::drag(m100::FilterMode::LP24, 20, 10, a, {50.0f, 50.0f}, {x50, 50.0f});
    CHECK(e.cutoff == 50);
    CHECK(e.hasResonance);
    CHECK(e.resonance == 10);
    CHECK(FilterGraph::drag(m100::FilterMode::LP24, 20, 10, a, {50.0f, 50.0f}, {-80.0f, 50.0f}).cutoff <
          FilterGraph::drag(m100::FilterMode::LP24, 20, 10, a, {50.0f, 50.0f}, {40.0f, 50.0f}).cutoff);
    // the graph's height is the whole resonance
    CHECK(FilterGraph::drag(m100::FilterMode::LP24, 20, 10, a, {50.0f, 50.0f}, {50.0f, 0.0f}).resonance == 60);
    CHECK(FilterGraph::drag(m100::FilterMode::LP24, 20, 10, a, {50.0f, 50.0f}, {50.0f, -400.0f}).resonance == 99);
    CHECK(FilterGraph::drag(m100::FilterMode::LP24, 20, 10, a, {50.0f, 50.0f}, {50.0f, 400.0f}).resonance == 0);
    // Classic has no resonance: it is left alone
    CHECK_FALSE(FilterGraph::drag(m100::FilterMode::Classic, 20, 10, a, {50.0f, 50.0f}, {50.0f, 0.0f}).hasResonance);
}

TEST_CASE("the graphs' edits reach the parameters", "[plugin][editor]") {
    KongM100Processor p;
    std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());
    std::vector<m100plug::EgGraph*> egs;
    m100plug::FilterGraph *filter = nullptr, *filter2 = nullptr;
    std::function<void(juce::Component*)> walk = [&](juce::Component* c) {
        if (auto* g = dynamic_cast<m100plug::EgGraph*>(c)) egs.push_back(g);
        if (auto* f = dynamic_cast<m100plug::FilterGraph*>(c)) (f->getName() == "VDF 2 response" ? filter2 : filter) = f;
        for (auto* child : c->getChildren()) walk(child);
    };
    walk(ed.get());
    // OSC 1's three envelopes and OSC 2's two; a filter each
    REQUIRE(egs.size() == 5);
    REQUIRE(filter != nullptr);
    REQUIRE(filter2 != nullptr);
    auto plain = [&](const juce::String& id) {
        auto* par = p.parameters().getParameter(id);
        REQUIRE(par != nullptr);
        return juce::roundToInt(par->convertFrom0to1(par->getValue()));
    };
    using Param = m100plug::EgGraph::Param;
    int n = 0;
    for (auto* g : egs) {
        REQUIRE(g->onEdit);
        const juce::String name = g->getName();
        const juce::String pre = name == "Pitch EG" ? "pitch_eg" : name == "VDF EG" ? "vdf_eg" : name == "VDA EG" ? "vda_eg"
                                 : name == "VDF 2 EG" ? "vdf2_eg" : "vda2_eg";
        REQUIRE((pre != "vda2_eg" || name == "VDA 2 EG"));
        g->onEdit(Param::DecayTime, 41 + n);
        g->onEdit(Param::SustainLevel, 61 + n);
        CHECK(plain(pre + "_dt") == 41 + n);
        CHECK(plain(pre + "_sus") == 61 + n);
        ++n;
    }
    REQUIRE(filter->onEdit);
    filter->onEdit(m100plug::FilterGraph::Param::Cutoff, 33);
    filter->onEdit(m100plug::FilterGraph::Param::Resonance, 44);
    CHECK(plain("vdf_cutoff") == 33);
    CHECK(plain("vdf_res") == 44);
    REQUIRE(filter2->onEdit);
    filter2->onEdit(m100plug::FilterGraph::Param::Cutoff, 55);
    filter2->onEdit(m100plug::FilterGraph::Param::Resonance, 66);
    CHECK(plain("vdf2_cutoff") == 55);
    CHECK(plain("vdf2_res") == 66);
    CHECK(plain("vdf_cutoff") == 33);

    // OSC 2's graphs show on its section only
    auto* k = dynamic_cast<KongM100Editor*>(ed.get());
    REQUIRE(k != nullptr);
    k->showPage(KongM100Editor::Page::Program);
    k->showSection(KongM100Editor::Section::Osc2);
    CHECK(filter2->isVisible());
    CHECK_FALSE(filter->isVisible());
    CHECK(filter2->getWidth() > 300);
    k->showSection(KongM100Editor::Section::Filter);
    CHECK_FALSE(filter2->isVisible());
    CHECK(filter->isVisible());

    // dimmed while OSC 2 goes "As OSC 1", plain with its own filter and amplifier
    auto pumpUi = [] { juce::MessageManager::getInstance()->runDispatchLoopUntil(200); };
    pumpUi();
    CHECK(filter2->getAlpha() < 0.5f);
    CHECK(filter->getAlpha() == 1.0f);
    auto* own = p.parameters().getParameter("osc2_own");
    REQUIRE(own != nullptr);
    own->setValueNotifyingHost(1.0f);
    pumpUi();
    CHECK(filter2->getAlpha() == 1.0f);
    for (auto* g : egs)
        if (g->getName().contains(" 2 ")) CHECK(g->getAlpha() == 1.0f);
}

TEST_CASE("the step lane has the room of six cells beside the sequence's controls", "[plugin][editor]") {
    KongM100Processor p;
    std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());
    auto* k = dynamic_cast<KongM100Editor*>(ed.get());
    REQUIRE(k != nullptr);
    k->showPage(KongM100Editor::Page::Program);
    k->showSection(KongM100Editor::Section::Seq);
    m100plug::SeqLane* lane = nullptr;
    std::function<void(juce::Component*)> walk = [&](juce::Component* c) {
        if (auto* l = dynamic_cast<m100plug::SeqLane*>(c)) lane = l;
        for (auto* child : c->getChildren()) walk(child);
    };
    walk(ed.get());
    REQUIRE(lane != nullptr);
    CHECK(lane->isVisible());
    CHECK(lane->getWidth() >= 430);
    // presets and hosts keep the long names of the choices shortened on the panel
    auto* feel = dynamic_cast<juce::AudioParameterChoice*>(p.parameters().getParameter("seq_triplet"));
    REQUIRE(feel != nullptr);
    CHECK(feel->choices == juce::StringArray{"Straight", "Triplet"});
}

// ---- the dots that follow the sounding note

TEST_CASE("the envelope's follower: sideways by stage and progress, in height by the level", "[plugin][editor][follow]") {
    using m100plug::EgGraph;
    using Stage = m100::Eg::Stage;
    const juce::Rectangle<float> a(0.0f, 0.0f, 400.0f, 100.0f);
    const m100::EgParams p{0, 30, 99, 40, 50, 40, 20, 30, 0};
    const auto pts = EgGraph::points(p, false, a);
    juce::Point<float> at;

    // halfway up the attack: between the first two points, on the line
    REQUIRE(EgGraph::followPoint(p, false, a, {Stage::Attack, 0.5f, 0.5f}, at));
    CHECK(std::abs(at.x - (pts[0].x + pts[1].x) / 2.0f) < 0.01f);
    CHECK(std::abs(at.y - 50.0f) < 0.01f);
    // each stage on its own segment
    REQUIRE(EgGraph::followPoint(p, false, a, {Stage::Decay, 0.0f, 1.0f}, at));
    CHECK(std::abs(at.x - pts[1].x) < 0.01f);
    REQUIRE(EgGraph::followPoint(p, false, a, {Stage::Slope, 1.0f, 0.2f}, at));
    CHECK(std::abs(at.x - pts[3].x) < 0.01f);
    // held: at the key-off line, whatever the progress says
    REQUIRE(EgGraph::followPoint(p, false, a, {Stage::Sustain, 0.0f, 0.2f}, at));
    CHECK(std::abs(at.x - pts[4].x) < 0.01f);
    // a key let go early: on the release segment, at the level it has
    REQUIRE(EgGraph::followPoint(p, false, a, {Stage::Release, 0.25f, 0.8f}, at));
    CHECK(std::abs(at.x - (pts[4].x + (pts[5].x - pts[4].x) * 0.25f)) < 0.01f);
    CHECK(std::abs(at.y - 20.0f) < 0.01f);
    // bipolar: zero in the middle, and the level stays inside the graph
    REQUIRE(EgGraph::followPoint(p, true, a, {Stage::Attack, 0.0f, -0.5f}, at));
    CHECK(std::abs(at.y - 75.0f) < 0.01f);
    REQUIRE(EgGraph::followPoint(p, false, a, {Stage::Attack, 0.0f, -0.5f}, at));
    CHECK(std::abs(at.y - 100.0f) < 0.01f);
    // nothing to follow
    CHECK_FALSE(EgGraph::followPoint(p, false, a, {Stage::Idle, 0.0f, 0.0f}, at));
    CHECK_FALSE(EgGraph::followPoint(p, false, a, {Stage::Done, 1.0f, 0.0f}, at));
}

TEST_CASE("the filter's and the lane's followers stand where the engine says", "[plugin][editor][follow]") {
    using m100plug::FilterGraph;
    using m100plug::SeqLane;
    const juce::Rectangle<float> a(0.0f, 0.0f, 300.0f, 60.0f);
    // three decades from 20 Hz
    CHECK(std::abs(FilterGraph::xOfHz(20.0, a) - 0.0f) < 0.01f);
    CHECK(std::abs(FilterGraph::xOfHz(200.0, a) - 100.0f) < 0.01f);
    CHECK(std::abs(FilterGraph::xOfHz(20000.0, a) - 300.0f) < 0.01f);
    // the same axis as the handle's
    CHECK(std::abs(FilterGraph::xOfHz(m100::curves::cutoffHz(50), a) - FilterGraph::xOf(50, a)) < 0.01f);

    m100::WaveSeq s;
    s.steps = 2;
    s.sync = true;
    s.step[0] = {0, 4, 0, 0, 99};
    s.step[1] = {1, 4, 50, 0, 50};
    const auto b = SeqLane::blocks(s, a);
    REQUIRE(b.size() == 2);
    CHECK(std::abs(SeqLane::followX(s, a, 0, 0.0f) - b[0].x) < 0.01f);
    CHECK(std::abs(SeqLane::followX(s, a, 1, 0.5f) - (b[1].x + b[1].width / 2.0f)) < 0.01f);
    CHECK(SeqLane::followX(s, a, -1, 0.5f) < 0.0f);  // no sequence
    CHECK(SeqLane::followX(s, a, 2, 0.5f) < 0.0f);   // a step beyond the count
}

TEST_CASE("the follower state reaches the editor: every field, Program mode only", "[plugin][follow]") {
    using Stage = m100::Eg::Stage;
    // every field through the lock-free hand-over
    m100::Follow f;
    f.active = true;
    f.pitch = {Stage::Attack, 0.1f, -0.2f};
    f.filter = {Stage::Decay, 0.3f, 0.4f};
    f.amp = {Stage::Release, 0.5f, 0.6f};
    f.cutoffHz = 1234.5f;
    f.seqStep = 5;
    f.seqProgress = 0.7f;
    f.osc2 = true;
    f.filter2 = {Stage::Slope, 0.8f, 0.9f};
    f.amp2 = {Stage::Sustain, 1.0f, 0.25f};
    f.cutoffHz2 = 432.1f;
    FollowState state;
    CHECK_FALSE(state.load().active);
    state.store(f);
    const auto g = state.load();
    CHECK(g.active);
    CHECK(g.pitch.stage == Stage::Attack);
    CHECK(g.pitch.value == -0.2f);
    CHECK(g.filter.stage == Stage::Decay);
    CHECK(g.filter.progress == 0.3f);
    CHECK(g.amp.stage == Stage::Release);
    CHECK(g.amp.value == 0.6f);
    CHECK(g.cutoffHz == 1234.5f);
    CHECK(g.seqStep == 5);
    CHECK(g.seqProgress == 0.7f);
    CHECK(g.osc2);
    CHECK(g.filter2.stage == Stage::Slope);
    CHECK(g.amp2.stage == Stage::Sustain);
    CHECK(g.amp2.value == 0.25f);
    CHECK(g.cutoffHz2 == 432.1f);
    state.store({});
    CHECK(state.load().seqStep == -1);

    // the processor: a note in Program mode is followed, in Combi mode not
    KongM100Processor p;
    p.prepareToPlay(48000.0, 512);
    juce::AudioBuffer<float> buf(2, 512);
    juce::MidiBuffer midi;
    CHECK_FALSE(p.follow().active);
    midi.addEvent(juce::MidiMessage::noteOn(1, 60, 0.9f), 0);
    p.processBlock(buf, midi);
    CHECK(p.follow().active);
    CHECK(p.follow().cutoffHz > 20.0f);
    p.releaseResources();
    CHECK_FALSE(p.follow().active);  // no block will tell that the note ended

    p.setCombiMode(true);
    p.prepareToPlay(48000.0, 512);
    midi.clear();
    midi.addEvent(juce::MidiMessage::noteOn(1, 64, 0.9f), 0);
    p.processBlock(buf, midi);
    CHECK(p.engine().activeVoices() > 0);
    CHECK_FALSE(p.follow().active);
}

TEST_CASE("every program and combination played hard in a chord of six stays below full scale", "[plugin][level]") {
    const auto play = [](const std::function<void(KongM100Processor&)>& load) {
        KongM100Processor p;
        p.prepareToPlay(48000.0, 512);
        CHECK(p.getLatencySamples() == 72);  // the limiter's lookahead
        load(p);
        juce::AudioBuffer<float> buffer(2, 512);
        float peak = 0.0f;
        for (int block = 0; block < 200; ++block) {
            juce::MidiBuffer midi;
            if (block == 2)
                for (const int key : {36, 48, 52, 55, 60, 64}) midi.addEvent(juce::MidiMessage::noteOn(1, key, 1.0f), 0);
            buffer.clear();
            p.processBlock(buffer, midi);
            peak = juce::jmax(peak, buffer.getMagnitude(0, 0, 512), buffer.getMagnitude(1, 0, 512));
        }
        return peak;
    };
    KongM100Processor probe;
    for (int i = 0; i < probe.getNumPrograms(); ++i) {
        INFO(probe.getProgramName(i));
        CHECK(play([i](KongM100Processor& p) { p.loadProgram(i); }) <= m100::fx::Limiter::kCeiling * 1.0001f);
    }
    for (int i = 0; i < static_cast<int>(probe.bank().combis().size()); ++i) {
        INFO(probe.bank().combis()[static_cast<std::size_t>(i)].name);
        CHECK(play([i](KongM100Processor& p) { p.setCombiMode(true); p.loadCombi(i); }) <= m100::fx::Limiter::kCeiling * 1.0001f);
    }
}

TEST_CASE("the safety limiter can be switched off", "[plugin][level]") {
    KongM100Processor p;
    p.prepareToPlay(48000.0, 512);
    p.loadProgram(28);  // the loudest in a chord
    p.parameters().getParameter("limiter")->setValueNotifyingHost(0.0f);
    juce::AudioBuffer<float> buffer(2, 512);
    float peak = 0.0f;
    for (int block = 0; block < 200; ++block) {
        juce::MidiBuffer midi;
        if (block == 2)
            for (const int key : {36, 48, 52, 55, 60, 64}) midi.addEvent(juce::MidiMessage::noteOn(1, key, 1.0f), 0);
        buffer.clear();
        p.processBlock(buffer, midi);
        peak = juce::jmax(peak, buffer.getMagnitude(0, 0, 512), buffer.getMagnitude(1, 0, 512));
    }
    CHECK(peak > 1.0f);  // over full scale, as before the limiter
    CHECK(p.getLatencySamples() == 72);  // the latency stays
}
