// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#include "PluginEditor.h"

KongM100Editor::KongM100Editor(KongM100Processor& p)
    : AudioProcessorEditor(p), proc_(p), volumeAttachment_(p.parameters(), "volume", volume_) {
    load_.onClick = [this] { chooseMultisound(); };
    init_.onClick = [this] { proc_.useInitSound(); updateLabel(); };
    name_.setJustificationType(juce::Justification::centred);
    name_.setColour(juce::Label::textColourId, juce::Colours::white);
    addAndMakeVisible(load_);
    addAndMakeVisible(init_);
    addAndMakeVisible(name_);
    updateLabel();
    volume_.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    volume_.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 64, 18);
    addAndMakeVisible(volume_);
    setSize(640, 360);
}

void KongM100Editor::paint(juce::Graphics& g) {
    g.fillAll(juce::Colour(0xff1c1f24));
    g.setColour(juce::Colours::white);
    g.setFont(juce::FontOptions(28.0f, juce::Font::bold));
    g.drawText("Kong M100", getLocalBounds().removeFromTop(80), juce::Justification::centred);
    g.setFont(juce::FontOptions(13.0f));
    g.setColour(juce::Colours::grey);
    g.drawText("v" VERSION " - M0 scaffold", getLocalBounds().removeFromBottom(30), juce::Justification::centred);
}

void KongM100Editor::resized() {
    auto r = getLocalBounds().reduced(16);
    r.removeFromTop(70);
    auto row = r.removeFromTop(28);
    load_.setBounds(row.removeFromLeft(120));
    row.removeFromLeft(8);
    init_.setBounds(row.removeFromLeft(60));
    row.removeFromLeft(8);
    name_.setBounds(row);
    volume_.setBounds(r.withSizeKeepingCentre(120, 140));
}

void KongM100Editor::updateLabel() { name_.setText(proc_.multisoundName(), juce::dontSendNotification); }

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
