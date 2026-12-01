// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#include "PluginEditor.h"

KongM100Editor::KongM100Editor(KongM100Processor& p)
    : AudioProcessorEditor(p), volumeAttachment_(p.parameters(), "volume", volume_) {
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

void KongM100Editor::resized() { volume_.setBounds(getLocalBounds().withSizeKeepingCentre(120, 140)); }
