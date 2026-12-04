// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// The host parameters of a single program: one table drives the layout,
// the program read-out and the editor.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <vector>

#include <m100/program.h>

namespace m100plug {

struct ParamSpec {
    juce::String id;
    juce::String name;
    juce::String group;     // editor section
    int min, max, def;
    juce::StringArray choices;  // non-empty: a choice parameter (index = min..max)
    // Shorter texts for the panel, where the choices' own would take two
    // cells. Presets and hosts keep the choices' own.
    juce::StringArray panel = {};
};

const std::vector<ParamSpec>& paramSpecs();

juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

// "Program values": one int per paramSpecs() entry, in panel units (a
// choice gives min + its index, e.g. octave -1..1).
std::vector<int> defaultValues();
int indexOfSpec(const juce::String& id);  // -1 if unknown
m100::Program programFromValues(const std::vector<int>& values) noexcept;

// Raw-value pointers resolved once; read() fills a Program on the audio
// thread without allocating.
class ProgramReader {
public:
    explicit ProgramReader(juce::AudioProcessorValueTreeState& s);
    m100::Program read() const noexcept;

private:
    std::vector<std::atomic<float>*> v_;  // in paramSpecs() order
    mutable std::vector<int> values_;
};

}  // namespace m100plug
