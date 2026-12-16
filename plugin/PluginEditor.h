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
    juce::Font getLabelFont(juce::Label&) override;
    juce::Font getComboBoxFont(juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
    // Menus open inside the editor, not as windows of their own: a host that
    // runs the plugin in another process (GarageBand) shows such windows
    // late or not at all and passes no click to a submenu's.
    juce::Component* getParentComponentForMenuOptions(const juce::PopupMenu::Options&) override;
    // A long list is laid out in columns instead of scrolling: a scrolling menu
    // takes a click near its ends as a scroll, and a click right after it
    // scrolled can choose the item that was highlighted before.
    juce::PopupMenu::Options getOptionsForComboBoxPopupMenu(juce::ComboBox&, juce::Label&) override;
    juce::Font getTextButtonFont(juce::TextButton&, int buttonHeight) override;
    // the about box: an opaque panel with a thin edge
    void drawCallOutBoxBackground(juce::CallOutBox&, juce::Graphics&, const juce::Path&, juce::Image&) override;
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
    // The Program page shows one section at a time, each with its graphs.
    enum class Section { Osc, Filter, Amp, Seq, Osc2, Tone };
    static constexpr int kSections = 6;
    void showSection(Section s);
    Section section() const noexcept { return section_; }
    // Whether the control of this parameter is on the page shown now.
    bool showsParameter(const juce::String& id) const;
    // Where that control is, with its label, in the editor's coordinates
    // (empty when it is not on the page shown). For the feature video.
    juce::Rectangle<int> parameterBounds(const juce::String& id);
    // What the timers do, at once: graphs, LCD, keys and the follower dots
    // follow the sound. For the feature video, which draws the editor frame
    // by frame.
    void refreshNow() {
        timerCallback();
        updateFollow();
    }

    // The about box (a click on the wordmark): version, licence, credits.
    void showAbout();
    bool aboutShowing() const noexcept { return aboutBox_ != nullptr; }
    // The MIDI learn menu of a parameter (a right click on its control).
    void showMidiMenu(const juce::String& id, juce::Component& target);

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

    // A choice box that opens a menu of its own in place of its list.
    struct MenuBox final : juce::ComboBox {
        std::function<void()> onShowMenu;
        void showPopup() override {
            if (onShowMenu) onShowMenu();
            else juce::ComboBox::showPopup();
        }
    };

    struct TimbreRow {
        juce::ToggleButton on;
        MenuBox program;  // the programs by category, like the preset menu
        std::array<juce::Slider, 7> values;  // lo key, hi key, lo vel, hi vel, transpose, level, pan
    };

    void timerCallback() override;
    void paintPlate(juce::Graphics&);  // the panel, on the design grid
    void layout();                     // places the controls of the current page on the plate
    void updateLcd();
    void updateGraphs();
    void updateFollow();  // the dots that follow the sounding note
    void showPresetMenu();
    // The programs or the combinations, one submenu to a category; item IDs are index + 1.
    juce::PopupMenu presetMenu(bool combi, int current) const;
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
    m100plug::Faceplate plate_;  // holds every control; scaled to the window
    Page page_ = Page::Program;
    Section section_ = Section::Osc;
    std::array<juce::TextButton, kSections> sectionButtons_;
    static Section sectionOf(const juce::String& group);
    // where the rows of the current page start: under the section buttons on the Program page
    int rowsTop() const { return kHeader + (page_ == Page::Program ? kSub : 0); }
    // The Seq section has five rows under the section buttons; they are a
    // little lower so the last one clears the keyboard.
    int rowHeight() const { return page_ == Page::Program && (section_ == Section::Seq || section_ == Section::Tone) ? 78 : kRow; }

    juce::TextButton modeProgram_{"PROGRAM"}, modeCombi_{"COMBI"};
    juce::ComboBox preset_;
    juce::TextButton prev_{"<"}, next_{">"};
    juce::TextButton load_{"Load SFZ..."};
    juce::TextButton init_{"Init"};
    juce::TextButton save_{"Save"};
    juce::Label name_;
    std::unique_ptr<juce::FileChooser> chooser_;
    m100plug::ClickArea about_;  // over the wordmark
    juce::Component::SafePointer<juce::CallOutBox> aboutBox_;
    m100plug::Knob volume_;
    juce::AudioProcessorValueTreeState::SliderAttachment volumeAttachment_;
    std::array<juce::TextButton, 4> pageButtons_;
    juce::ComboBox mpe_;
    m100plug::Knob mpeBend_, bendRange_;
    juce::Label mpeLabel_, mpeBendLabel_, bendRangeLabel_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> mpeAtt_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> mpeBendAtt_, bendRangeAtt_;

    std::vector<Control> controls_;
    juce::StringArray groups_;
    std::array<TimbreRow, m100::Combination::kTimbres> rows_;
    juce::MidiKeyboardComponent keyboard_;
    m100plug::Lcd lcd_;
    m100plug::EgGraph pitchEg_, vdfEg_, vdaEg_, vdf2Eg_, vda2Eg_;
    m100plug::FilterGraph filter_, filter2_;
    m100plug::MgGraph mg_;
    m100plug::SeqLane seqLane_;
    m100plug::Wheel pitchWheel_{true}, modWheel_{false};
    m100plug::ProgramReader reader_;
    std::vector<int> lastValues_;
    juce::String lastTouched_;
    bool lastCombi_ = false;
    int lastPresetShown_ = -2;

    static constexpr int kHeader = 126, kRow = 82, kCell = 72, kGroupLabel = 92, kKeys = 72, kTimbreRow = 34,
                         kGraph = 224, kWheels = 76,
                         kSub = 30,  // the strip of the section buttons
                         kRows = 5;  // rows of controls a page has room for
    // the grid everything is laid out on, and the widths the window may take
    static constexpr int kDesignWidth = kGroupLabel + 10 * kCell + 8 + kGraph + 16,
                         kDesignHeight = kHeader + kRows * kRow + kKeys + 20, kMinWidth = 800, kMaxWidth = 2120;
    bool sized_ = false;
    bool osc2Own_ = false;
    juce::TooltipWindow tooltips_{this, 700};
    // The dots move faster than the panel's own timer runs. Declared last:
    // it stops before the graphs it moves go.
    struct FollowTimer final : juce::Timer {
        ~FollowTimer() override { stopTimer(); }
        std::function<void()> tick;
        void timerCallback() override {
            if (tick) tick();
        }
    } followTimer_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KongM100Editor)
};
