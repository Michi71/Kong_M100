// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>

#include <m100/engine.h>
#include <m100/fx/limiter.h>

#include "MidiLearn.h"
#include "Parameters.h"
#include "PresetBank.h"
#include "SfzLoader.h"

// The engine's Follow on its way from the audio thread to the editor, a
// field at a time and without a lock. A reader can get fields of two
// blocks; for dots on a graph that is of no consequence.
class FollowState {
public:
    void store(const m100::Follow& f) noexcept {
        std::size_t i = 0;
        const auto put = [&](float x) { v_[i++].store(x, std::memory_order_relaxed); };
        const auto eg = [&](const m100::EgFollow& e) {
            put(static_cast<float>(e.stage));
            put(e.progress);
            put(e.value);
        };
        put(f.active ? 1.0f : 0.0f);
        eg(f.pitch); eg(f.filter); eg(f.amp);
        put(f.cutoffHz);
        put(static_cast<float>(f.seqStep));
        put(f.seqProgress);
        put(f.osc2 ? 1.0f : 0.0f);
        eg(f.filter2); eg(f.amp2);
        put(f.cutoffHz2);
    }
    m100::Follow load() const noexcept {
        std::size_t i = 0;
        const auto get = [&] { return v_[i++].load(std::memory_order_relaxed); };
        const auto eg = [&] {
            m100::EgFollow e;
            e.stage = static_cast<m100::Eg::Stage>(static_cast<int>(get()));
            e.progress = get();
            e.value = get();
            return e;
        };
        m100::Follow f;
        f.active = get() > 0.5f;
        f.pitch = eg(); f.filter = eg(); f.amp = eg();
        f.cutoffHz = get();
        f.seqStep = static_cast<int>(get());
        f.seqProgress = get();
        f.osc2 = get() > 0.5f;
        f.filter2 = eg(); f.amp2 = eg();
        f.cutoffHz2 = get();
        return f;
    }

private:
    static constexpr std::size_t kFields = 21;  // 5 envelopes of 3, and 6 more
    std::array<std::atomic<float>, kFields> v_{};
};

// Two play modes, as on the workstations this follows:
//  - Program: the host parameters are the program being played and edited.
//  - Combi: up to eight timbres, each a factory program with its own key and
//    velocity range, transpose, level and pan. The FX parameters are the
//    combination's effects; the other program parameters are not heard.
class KongM100Processor final : public juce::AudioProcessor, private juce::Timer {
public:
    using Timbres = std::array<m100plug::TimbreSetting, m100::Combination::kTimbres>;

    KongM100Processor();
    // A host may delete the plugin on another thread than the timer's.
    ~KongM100Processor() override { stopTimer(); }

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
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

    // Host programs: the factory programs.
    int getNumPrograms() override;
    int getCurrentProgram() override { return std::max(0, programIndex_); }
    void setCurrentProgram(int index) override { loadProgram(index); }
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& parameters() noexcept { return apvts_; }
    const m100::Engine& engine() const noexcept { return engine_; }
    // Where the newest note stands, for the editor's graphs: as of the last
    // block. Nothing in Combi mode, where the graphs are not what is heard.
    m100::Follow follow() const noexcept { return follow_.load(); }
    // Controllers assigned to parameters (right click on a control); kept
    // with the session, not with a preset.
    m100plug::MidiLearn& midiLearn() noexcept { return midiLearn_; }
    // The timer that applies learned controllers; it rests while none is
    // armed or assigned.
    bool learnTimerRunning() const noexcept { return isTimerRunning(); }
    // The editor's width, kept with the session (0: the default size).
    int editorWidth() const noexcept { return editorWidth_; }
    void setEditorWidth(int width) noexcept { editorWidth_ = width; }

    // ---- presets and modes (message thread)
    bool combiMode() const;
    void setCombiMode(bool on);
    void loadProgram(int index);  // factory program into the edit parameters
    void loadCombi(int index);    // factory combination: timbres and FX
    int programIndex() const noexcept { return programIndex_; }  // -1: edited / init
    int combiIndex() const noexcept { return combiIndex_; }
    const Timbres& timbres() const noexcept { return timbres_; }
    void setTimbre(int i, const m100plug::TimbreSetting& t);

    // Factory presets plus the user's (from userPresetFolder()).
    const m100plug::PresetBank& bank() const noexcept { return bank_; }
    static juce::File defaultUserPresetFolder();  // ~/Music/Kong M100/Presets
    const juce::File& userPresetFolder() const noexcept { return userFolder_; }
    void setUserPresetFolder(const juce::File& dir);  // reloads the user presets
    // Save the edit parameters as a user program / the current combination
    // (timbres and FX) as a user combination; the same name overwrites.
    // Returns an error text, empty on success.
    juce::String saveProgram(const juce::String& name);
    juce::String saveCombi(const juce::String& name);

    // The user multisound slot (the last entry of the library, after the
    // built-in waves and kit). Loading puts the SFZ there and points OSC 1 at
    // it. On failure the slot keeps its sound. The path is saved with the
    // plugin state.
    m100plug::LoadResult loadMultisound(const juce::File& sfz);
    void clearUserMultisound();
    juce::String multisoundName() const;
    const juce::File& multisoundFile() const noexcept { return sfzFile_; }
    // A saved state named an SFZ that could not be loaded here (another
    // machine, a moved folder): the slot is empty, the path is kept and
    // saved again, so the sound returns where the file exists.
    bool multisoundMissing() const noexcept { return sfzFile_ != juce::File() && !user_; }
    static int userSlot();

    // All program parameters back to their defaults (the init program).
    void resetToInit();


    // The on-screen keyboard's notes are merged into the MIDI input.
    juce::MidiKeyboardState& keyboardState() noexcept { return keyboard_; }
    // Messages from the editor's wheels (any thread), merged at the next block.
    void addUiMidi(const juce::MidiMessage& m) {
        const juce::SpinLock::ScopedLockType lock(uiLock_);
        uiMidi_.addEvent(m, 0);
    }

private:
    void setUser(std::shared_ptr<const m100::Instrument> inst);
    void handleMidi(const juce::MidiMessage& msg);
    void setValue(int specIndex, int value);
    void rebuildCombination();
    void timerCallback() override;  // moves learned controllers' parameters

    juce::AudioProcessorValueTreeState apvts_;
    m100plug::MidiLearn midiLearn_{apvts_};
    void updateLearnTimer();  // runs it while playing with a controller armed or assigned
    juce::CriticalSection learnTimerLock_;  // a state may arrive on any thread
    bool playing_ = false;  // between prepareToPlay and releaseResources; under the lock
    int editorWidth_ = 0;  // message thread
    std::atomic<float>* volume_ = nullptr;
    std::atomic<float>* playMode_ = nullptr;
    std::atomic<float>* mpe_ = nullptr;
    std::atomic<float>* mpeBend_ = nullptr;
    std::atomic<float>* bendRange_ = nullptr;
    std::atomic<float>* limiterOn_ = nullptr;
    m100::fx::Limiter limiter_;  // last, after the volume: keeps the output below full scale
    m100plug::ProgramReader programReader_;
    m100::Engine engine_;
    FollowState follow_;
    juce::MidiKeyboardState keyboard_;
    juce::SpinLock uiLock_;
    juce::MidiBuffer uiMidi_;  // filled by the editor, emptied at the next block
    std::shared_ptr<const m100::Instrument> user_;
    juce::File sfzFile_;

    void reloadUserPresets();
    juce::File presetFile(const juce::String& prefix, const juce::String& name) const;

    m100plug::PresetBank bank_ = m100plug::PresetBank::factory();
    juce::File userFolder_;
    int programIndex_ = -1, combiIndex_ = -1;
    Timbres timbres_{};
    // the resolved combination, handed to the audio thread under the lock
    juce::SpinLock combiLock_;
    m100::Combination combi_;
    m100::Combination audioCombi_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KongM100Processor)
};
