// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// The panel: a header (play mode, preset browser, user multisound, volume),
// three pages (Program, Effects, Combi) and an on-screen keyboard. The
// Program and Effects pages are laid out from the parameter table; the
// Combi page edits the eight timbres.
#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "PanelComponents.h"
#include "PluginProcessor.h"

class KongLook final : public juce::LookAndFeel_V4 {
public:
    KongLook();
    void drawRotarySlider(juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end,
                          juce::Slider&) override;
    // buttons with the "led" property: a hardware key with an LED
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText(juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    static const juce::Colour kBack, kPanel, kAccent, kText, kDim;
};

class KongM100Editor final : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit KongM100Editor(KongM100Processor&);
    ~KongM100Editor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

    enum class Page { Program, Effects, Combi, Mod };
    void showPage(Page p);  // public for the snapshot test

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

    struct TimbreRow {
        juce::ToggleButton on;
        juce::ComboBox program;
        std::array<juce::Slider, 7> values;  // lo key, hi key, lo vel, hi vel, transpose, level, pan
    };

    void timerCallback() override;
    void updateLcd();
    void updateGraphs();
    void showPresetMenu();
    void chooseMultisound();
    void updateLabel();
    void refreshPresetList();
    void stepPreset(int delta);
    void askSave();
    void pushTimbre(int i);
    void pullTimbres();
    bool isGroupOnPage(const juce::String& group, Page p) const;

    KongM100Processor& proc_;
    KongLook look_;
    Page page_ = Page::Program;

    juce::TextButton modeProgram_{"PROGRAM"}, modeCombi_{"COMBI"};
    juce::ComboBox preset_;
    juce::TextButton prev_{"<"}, next_{">"};
    juce::TextButton load_{"Load SFZ..."};
    juce::TextButton init_{"Init"};
    juce::TextButton save_{"Save"};
    juce::Label name_;
    std::unique_ptr<juce::FileChooser> chooser_;
    juce::Slider volume_;
    juce::AudioProcessorValueTreeState::SliderAttachment volumeAttachment_;
    std::array<juce::TextButton, 4> pageButtons_;
    juce::ComboBox mpe_;
    juce::Slider mpeBend_, bendRange_;
    juce::Label mpeLabel_, mpeBendLabel_, bendRangeLabel_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> mpeAtt_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> mpeBendAtt_, bendRangeAtt_;

    std::vector<Control> controls_;
    juce::StringArray groups_;
    std::array<TimbreRow, m100::Combination::kTimbres> rows_;
    juce::MidiKeyboardComponent keyboard_;
    m100plug::Lcd lcd_;
    m100plug::EgGraph pitchEg_, vdfEg_, vdaEg_;
    m100plug::FilterGraph filter_;
    m100plug::MgGraph mg_;
    m100plug::Wheel pitchWheel_{true}, modWheel_{false};
    m100plug::ProgramReader reader_;
    std::vector<int> lastValues_;
    juce::String lastTouched_;
    bool lastCombi_ = false;
    int lastPresetShown_ = -2;

    static constexpr int kHeader = 126, kRow = 82, kCell = 72, kGroupLabel = 92, kKeys = 72, kTimbreRow = 34,
                         kGraph = 224, kWheels = 76;
    int graphX() const { return kGroupLabel + 10 * kCell + 8; }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KongM100Editor)
};
