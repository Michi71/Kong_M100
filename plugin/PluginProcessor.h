// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <m100/engine.h>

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
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Init"; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& parameters() noexcept { return apvts_; }
    const m100::Engine& engine() const noexcept { return engine_; }

    // Loads a multisound and swaps it in (message thread). On failure the
    // current one stays. The path is saved with the plugin state.
    m100plug::LoadResult loadMultisound(const juce::File& sfz);
    void useInitSound();
    juce::String multisoundName() const;
    const juce::File& multisoundFile() const noexcept { return sfzFile_; }

    static constexpr double kBendRange = 2.0;  // semitones

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    juce::AudioProcessorValueTreeState apvts_;
    std::atomic<float>* volume_ = nullptr;
    m100::Engine engine_;
    std::shared_ptr<const m100::Instrument> instrument_;
    juce::File sfzFile_;

    void swapInstrument(std::shared_ptr<const m100::Instrument> inst);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KongM100Processor)
};
