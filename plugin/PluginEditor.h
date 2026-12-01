// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "PluginProcessor.h"

class KongM100Editor final : public juce::AudioProcessorEditor {
public:
    explicit KongM100Editor(KongM100Processor&);

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    juce::Slider volume_;
    juce::AudioProcessorValueTreeState::SliderAttachment volumeAttachment_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KongM100Editor)
};
