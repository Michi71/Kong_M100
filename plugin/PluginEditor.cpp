// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#include "PluginEditor.h"

KongM100Editor::KongM100Editor(KongM100Processor& p)
    : AudioProcessorEditor(p),
      proc_(p),
      volumeAttachment_(p.parameters(), "volume", volume_),
      keyboard_(p.keyboardState(), juce::MidiKeyboardComponent::horizontalKeyboard) {
    load_.onClick = [this] { chooseMultisound(); };
    init_.onClick = [this] { proc_.resetToInit(); };
    name_.setJustificationType(juce::Justification::centredLeft);
    name_.setColour(juce::Label::textColourId, juce::Colours::white);
    volume_.setSliderStyle(juce::Slider::LinearHorizontal);
    volume_.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    addAndMakeVisible(load_);
    addAndMakeVisible(init_);
    addAndMakeVisible(name_);
    addAndMakeVisible(volume_);
    addAndMakeVisible(keyboard_);
    keyboard_.setAvailableRange(24, 108);

    for (const auto& s : m100plug::paramSpecs()) {
        Control c;
        c.id = s.id;
        c.group = s.group;
        groups_.addIfNotAlreadyThere(s.group);
        c.label = std::make_unique<juce::Label>(juce::String(), s.name);
        c.label->setJustificationType(juce::Justification::centred);
        c.label->setFont(juce::FontOptions(11.0f));
        c.label->setColour(juce::Label::textColourId, juce::Colours::lightgrey);
        addAndMakeVisible(*c.label);
        if (!s.choices.isEmpty()) {
            c.combo = std::make_unique<juce::ComboBox>();
            c.wide = s.choices.size() > 6;
            c.combo->addItemList(s.choices, 1);
            addAndMakeVisible(*c.combo);
            c.cAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(p.parameters(), s.id, *c.combo);
        } else {
            c.slider = std::make_unique<juce::Slider>(juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow);
            c.slider->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 44, 16);
            addAndMakeVisible(*c.slider);
            c.sAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.parameters(), s.id, *c.slider);
        }
        controls_.push_back(std::move(c));
    }
    updateLabel();
    startTimerHz(10);
    timerCallback();
    setSize(kGroupLabel + 10 * kCell + 24, kHeader + groups_.size() * kRow + kKeys + 16);
}

KongM100Editor::~KongM100Editor() = default;

void KongM100Editor::paint(juce::Graphics& g) {
    g.fillAll(juce::Colour(0xff1c1f24));
    g.setColour(juce::Colours::white);
    g.setFont(juce::FontOptions(24.0f, juce::Font::bold));
    g.drawText("Kong M100", 12, 8, 200, 30, juce::Justification::centredLeft);
    g.setFont(juce::FontOptions(11.0f));
    g.setColour(juce::Colours::grey);
    g.drawText("v" VERSION, 12, 36, 200, 16, juce::Justification::centredLeft);
    g.drawText("Volume", getWidth() - 220, 8, 60, 28, juce::Justification::centredRight);
    for (int i = 0; i < groups_.size(); ++i) {
        const int y = kHeader + i * kRow;
        g.setColour(juce::Colour(0xff2a2e35));
        g.fillRoundedRectangle(8.0f, static_cast<float>(y + 2), static_cast<float>(getWidth() - 16), kRow - 4.0f, 6.0f);
        g.setColour(juce::Colour(0xffe0a040));
        g.setFont(juce::FontOptions(13.0f, juce::Font::bold));
        g.drawText(groups_[i], 16, y, kGroupLabel - 12, kRow, juce::Justification::centredLeft);
    }
}

void KongM100Editor::resized() {
    load_.setBounds(220, 14, 100, 26);
    init_.setBounds(326, 14, 96, 26);
    name_.setBounds(430, 14, 260, 26);
    volume_.setBounds(getWidth() - 156, 12, 140, 30);
    std::vector<int> used(static_cast<std::size_t>(groups_.size()), 0);
    for (auto& c : controls_) {
        const int gi = groups_.indexOf(c.group);
        const int col = used[static_cast<std::size_t>(gi)]++;
        const int x = kGroupLabel + col * kCell;
        const int y = kHeader + gi * kRow + 4;
        c.label->setBounds(x, y, kCell, 14);
        if (c.slider) c.slider->setBounds(x + 4, y + 14, kCell - 8, kRow - 22);
        if (c.combo) c.combo->setBounds(x + 4, y + 34, (c.wide ? 2 * kCell : kCell) - 8, 24);
        if (c.wide) {
            c.label->setBounds(x, y, 2 * kCell, 14);
            ++used[static_cast<std::size_t>(gi)];
        }
    }
    keyboard_.setBounds(8, getHeight() - kKeys - 8, getWidth() - 16, kKeys);
}

void KongM100Editor::timerCallback() {
    for (int k = 1; k <= 2; ++k) {
        const juce::String pre = "fx" + juce::String(k) + "_";
        auto* t = proc_.parameters().getRawParameterValue(pre + "type");
        const auto& info = m100::fx::typeInfo(juce::roundToInt(t->load()));
        for (auto& c : controls_)
            for (int i = 0; i < 3; ++i)
                if (c.id == pre + juce::String::charToString(static_cast<juce::juce_wchar>('a' + i)))
                    c.label->setText(juce::String(std::string(info.knobs[static_cast<std::size_t>(i)])), juce::dontSendNotification);
    }
}

void KongM100Editor::updateLabel() {
    const auto n = proc_.multisoundName();
    name_.setText(n.isEmpty() ? "User SFZ: (none loaded)" : "User SFZ: " + n, juce::dontSendNotification);
}

void KongM100Editor::chooseMultisound() {
    chooser_ = std::make_unique<juce::FileChooser>("Load a multisound", proc_.multisoundFile(), "*.sfz");
    chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this](const juce::FileChooser& fc) {
                              const auto f = fc.getResult();
                              if (f == juce::File()) return;
                              const auto res = proc_.loadMultisound(f);
                              updateLabel();
                              if (!res.instrument || !res.messages.isEmpty())
                                  juce::AlertWindow::showMessageBoxAsync(
                                      res.instrument ? juce::MessageBoxIconType::InfoIcon
                                                     : juce::MessageBoxIconType::WarningIcon,
                                      "Multisound", res.messages.joinIntoString("\n").substring(0, 2000));
                          });
}
