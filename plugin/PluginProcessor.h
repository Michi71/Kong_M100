// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>

#include <m100/engine.h>

#include "Parameters.h"
#include "SfzLoader.h"

class KongM100Processor final : public juce::AudioProcessor {
public:
    KongM100Processor();
    ~KongM100Processor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 12.0; }  // longest reverb

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Init"; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& parameters() noexcept { return apvts_; }
    const m100::Engine& engine() const noexcept { return engine_; }

    // The user multisound slot (the last entry of the library, after the
    // built-in waves and kit). Loading puts the SFZ there and points OSC 1 at
    // it (message thread). On failure the slot keeps its sound. The path is
    // saved with the plugin state.
    m100plug::LoadResult loadMultisound(const juce::File& sfz);
    void clearUserMultisound();
    juce::String multisoundName() const;
    const juce::File& multisoundFile() const noexcept { return sfzFile_; }
    static int userSlot();

    // All parameters back to their defaults (the init program).
    void resetToInit();

    static constexpr double kBendRange = 2.0;  // semitones

    // The on-screen keyboard's notes are merged into the MIDI input.
    juce::MidiKeyboardState& keyboardState() noexcept { return keyboard_; }

private:
    juce::AudioProcessorValueTreeState apvts_;
    std::atomic<float>* volume_ = nullptr;
    m100plug::ProgramReader programReader_;
    m100::Engine engine_;
    juce::MidiKeyboardState keyboard_;
    std::shared_ptr<const m100::Instrument> user_;
    juce::File sfzFile_;

    void setUser(std::shared_ptr<const m100::Instrument> inst);
    void handleMidi(const juce::MidiMessage& msg);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KongM100Processor)
};
