// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// Hardware-style panel parts of the editor, drawn in code (no bitmaps):
//  - Lcd: an amber backlit dot display (mode, preset, last touched value);
//  - EgGraph / FilterGraph / MgGraph: live drawings of the program's
//    envelopes, filter response and MG wave;
//  - Wheel: pitch (springs back) and modulation wheels that send MIDI.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

#include <m100/program.h>

namespace m100plug {

class Lcd final : public juce::Component {
public:
    void setLines(const juce::String& top, const juce::String& main, const juce::String& bottom);
    std::function<void()> onClick;

    void paint(juce::Graphics&) override;
    void mouseUp(const juce::MouseEvent&) override {
        if (onClick) onClick();
    }

private:
    juce::String top_, main_, bottom_;
};

class EgGraph final : public juce::Component {
public:
    void set(const m100::EgParams& p, bool bipolar);
    void paint(juce::Graphics&) override;

private:
    m100::EgParams p_;
    bool bipolar_ = false, valid_ = false;
};

class FilterGraph final : public juce::Component {
public:
    void set(m100::FilterMode mode, int cutoff, int resonance);
    void paint(juce::Graphics&) override;

    // dB at frequency f of the VDF as configured (public for the tests)
    static double responseDb(m100::FilterMode mode, int cutoff, int resonance, double f);

private:
    m100::FilterMode mode_ = m100::FilterMode::Classic;
    int cutoff_ = 99, res_ = 0;
};

class MgGraph final : public juce::Component {
public:
    void set(m100::MgWave w, int frequency);
    void paint(juce::Graphics&) override;

private:
    m100::MgWave wave_ = m100::MgWave::Triangle;
    int freq_ = 60;
};

class Wheel final : public juce::Component {
public:
    // springBack: returns to the centre on release (pitch wheel)
    explicit Wheel(bool springBack) : spring_(springBack), value_(springBack ? 0.5 : 0.0) {}
    std::function<void(double)> onChange;  // 0..1
    double value() const noexcept { return value_; }

    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;

private:
    void setValue(double v);
    bool spring_;
    double value_, dragStart_ = 0;
};

// Draws a bevelled hardware panel (used by the editor for its sections).
void drawPanel(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour base);

}  // namespace m100plug
