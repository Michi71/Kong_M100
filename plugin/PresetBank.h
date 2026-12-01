// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// The factory presets compiled into the plugin (assets/presets/*.json,
// written by tools/presets/make_presets.py): programs as parameter values,
// combinations as timbres that name programs.
#pragma once

#include <juce_core/juce_core.h>

#include <array>
#include <vector>

#include <m100/combination.h>

namespace m100plug {

struct ProgramPreset {
    juce::String name, category;
    bool user = false;
    std::vector<int> values;  // program values in paramSpecs() order
};

struct TimbreSetting {
    bool on = false;
    int program = -1;  // index into PresetBank::programs()
    int loKey = 0, hiKey = 127, loVel = 1, hiVel = 127;
    int transpose = 0, level = 99, pan = 0;
};

struct CombiPreset {
    juce::String name, category;
    bool user = false;
    std::array<TimbreSetting, m100::Combination::kTimbres> timbres;
    std::vector<std::pair<juce::String, int>> fx;  // FX parameter values
};

class PresetBank {
public:
    static const PresetBank& factory();

    // Parses one preset file's text into the matching list; returns false
    // with a reason if it is not a valid preset (public for the tests).
    bool add(const juce::String& json, juce::String& error, bool user = false);

    // Adds the *.json files of a folder (programs before combinations, each
    // in file-name order) as user presets; returns the files it rejected.
    juce::StringArray addFolder(const juce::File& dir);

    // JSON text of a program (all values; choices as labels) and of a
    // combination (timbres by program name, FX values).
    static juce::String programJson(const juce::String& name, const juce::String& category,
                                    const std::vector<int>& values);
    juce::String combiJson(const juce::String& name, const juce::String& category,
                           const std::array<TimbreSetting, m100::Combination::kTimbres>& timbres,
                           const std::vector<std::pair<juce::String, int>>& fx) const;

    const std::vector<ProgramPreset>& programs() const { return programs_; }
    const std::vector<CombiPreset>& combis() const { return combis_; }
    int programIndex(const juce::String& name) const;
    int combiIndex(const juce::String& name) const;

    // a combination's timbres with their programs resolved (FX left default)
    m100::Combination toCombination(const std::array<TimbreSetting, m100::Combination::kTimbres>& t) const;

private:
    std::vector<ProgramPreset> programs_;
    std::vector<CombiPreset> combis_;
};

// Converts a preset value (int, or a choice label) for the spec at index.
bool valueFor(int specIndex, const juce::var& v, int& out);

}  // namespace m100plug
