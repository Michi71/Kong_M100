// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// Plugin-level checks: the processor as a host would see it.
#include <catch2/catch_test_macros.hpp>

#include <juce_audio_processors/juce_audio_processors.h>

#include "PluginEditor.h"
#include "PluginProcessor.h"

TEST_CASE("processor reports its name and stereo output", "[plugin]") {
    KongM100Processor p;
    CHECK(p.getName() == juce::String("Kong M100"));
    CHECK(p.getTotalNumOutputChannels() == 2);
    CHECK(p.acceptsMidi());
}

TEST_CASE("processor handles MIDI and renders a block", "[plugin]") {
    KongM100Processor p;
    p.prepareToPlay(48000.0, 512);
    juce::AudioBuffer<float> buf(2, 512);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, 60, 0.9f), 0);
    p.processBlock(buf, midi);
    CHECK(p.engine().heldNotes() == 1);
    CHECK(buf.getMagnitude(0, 512) == 0.0f);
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
