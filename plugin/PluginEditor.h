// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// M2 editor: the multisound selector and one row of controls per program
// section, generated from the parameter table. The designed panel follows
// with M6.
#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "PluginProcessor.h"

class KongM100Editor final : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit KongM100Editor(KongM100Processor&);
    ~KongM100Editor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    struct Control {
        juce::String id;
        juce::String group;
        bool wide = false;  // a long choice list gets two cells
        std::unique_ptr<juce::Label> label;
        std::unique_ptr<juce::Slider> slider;
        std::unique_ptr<juce::ComboBox> combo;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> cAtt;
    };

    void timerCallback() override;  // FX knob names follow the chosen type
    void chooseMultisound();
    void updateLabel();

    KongM100Processor& proc_;
    juce::TextButton load_{"Load SFZ..."};
    juce::TextButton init_{"Init Program"};
    juce::Label name_;
    std::unique_ptr<juce::FileChooser> chooser_;
    juce::Slider volume_;
    juce::AudioProcessorValueTreeState::SliderAttachment volumeAttachment_;
    std::vector<Control> controls_;
    juce::StringArray groups_;
    juce::MidiKeyboardComponent keyboard_;

    static constexpr int kHeader = 64, kRow = 92, kCell = 76, kGroupLabel = 96, kKeys = 60;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KongM100Editor)
};
