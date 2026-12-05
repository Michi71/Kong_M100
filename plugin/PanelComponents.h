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

#include <m100/engine.h>
#include <m100/program.h>

namespace m100plug {

// The panel's fonts, compiled in (assets/fonts): Roboto Condensed for
// captions and values, Roboto Mono for the LCD. `height` is the font height
// in pixels of the design grid.
juce::Font uiFont(float height, bool bold = false);
juce::Font monoFont(float height);

// Everything of the editor sits on this plate, which the editor scales to
// its window; the editor paints it through onPaint.
class Faceplate final : public juce::Component {
public:
    std::function<void(juce::Graphics&)> onPaint;
    void paint(juce::Graphics& g) override {
        if (onPaint) onPaint(g);
    }
};

class Lcd final : public juce::Component, public juce::SettableTooltipClient {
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

// An envelope as its six points: start, attack, break, sustain, key-off,
// release. The mouse drags them: up and down a point's level, sideways the
// time of the segment that leads to it.
class EgGraph final : public juce::Component, public juce::SettableTooltipClient {
public:
    enum class Param {
        StartLevel, AttackTime, AttackLevel, DecayTime, BreakLevel, SlopeTime, SustainLevel, ReleaseTime, ReleaseLevel
    };
    // What a drag sets: a time, a level, both or neither.
    struct Edit {
        bool hasTime = false, hasLevel = false;
        Param time = Param::AttackTime, level = Param::StartLevel;
        int timeValue = 0, levelValue = 0;
    };

    EgGraph();
    void set(const m100::EgParams& p, bool bipolar);
    // The dot that follows the envelope of the sounding note; nullptr: none.
    void follow(const m100::EgFollow* f);
    void paint(juce::Graphics&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;

    std::function<void(Param, int value)> onEdit;
    std::function<void(Param, bool begin)> onGesture;

    // The geometry, public for the tests. `area` is where the curve stands.
    static std::vector<juce::Point<float>> points(const m100::EgParams& p, bool bipolar, juce::Rectangle<float> area);
    // Where the follower dot stands: sideways by the stage and how far it
    // has run, in height by the level the envelope really has. False where
    // there is nothing to follow (idle, done).
    static bool followPoint(const m100::EgParams& p, bool bipolar, juce::Rectangle<float> area,
                            const m100::EgFollow& f, juce::Point<float>& at);
    // The point at `at`, or -1.
    static int hit(const m100::EgParams& p, bool bipolar, juce::Rectangle<float> area, juce::Point<float> at);
    // What dragging point `index` from `down` to `now` sets, for the envelope
    // as it was when the mouse went down. Two pixels sideways are a step of
    // time, whatever the segment's width; the height is the whole level range.
    static Edit drag(const m100::EgParams& p, bool bipolar, juce::Rectangle<float> area, int index,
                     juce::Point<float> down, juce::Point<float> now);

private:
    juce::Rectangle<float> area() const {
        return getLocalBounds().toFloat().reduced(1.0f).reduced(6.0f, 6.0f).withTrimmedTop(12.0f);
    }

    m100::EgParams p_, atDown_;
    bool bipolar_ = false, valid_ = false;
    int held_ = -1, hover_ = -1;
    Edit begun_;  // the parameters whose gesture is open
    m100::EgFollow follow_;
    bool following_ = false;
};

// The filter's response. The mouse drags it: sideways the cutoff follows,
// up and down goes the resonance.
class FilterGraph final : public juce::Component, public juce::SettableTooltipClient {
public:
    enum class Param { Cutoff, Resonance };
    struct Edit {
        int cutoff = 0;
        bool hasResonance = false;  // Classic has none
        int resonance = 0;
    };

    FilterGraph();
    void set(m100::FilterMode mode, int cutoff, int resonance);
    // The dot at the cutoff the sounding note's filter stands at, after
    // envelope, tracking and modulation; 0: none.
    void follow(float hz);
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;

    std::function<void(Param, int value)> onEdit;
    std::function<void(Param, bool begin)> onGesture;

    // Where a cutoff stands on the frequency axis of `area` (20 Hz .. 20 kHz).
    static float xOf(int cutoff, juce::Rectangle<float> area);
    static float xOfHz(double hz, juce::Rectangle<float> area);
    // What dragging from `down` to `now` sets, for the filter as it was when
    // the mouse went down: the cutoff under the mouse, the resonance by the
    // way up or down (the height is its whole range).
    static Edit drag(m100::FilterMode mode, int cutoff, int resonance, juce::Rectangle<float> area,
                     juce::Point<float> down, juce::Point<float> now);

    // dB at frequency f of the VDF as configured (public for the tests)
    static double responseDb(m100::FilterMode mode, int cutoff, int resonance, double f);

private:
    juce::Rectangle<float> area() const {
        return getLocalBounds().toFloat().reduced(1.0f).reduced(6.0f, 6.0f).withTrimmedTop(12.0f);
    }

    m100::FilterMode mode_ = m100::FilterMode::Classic, modeAtDown_ = m100::FilterMode::Classic;
    int cutoff_ = 99, res_ = 0, cutoffAtDown_ = 0, resAtDown_ = 0;
    bool gesture_ = false, resGesture_ = false;
    float followHz_ = 0.0f;
};

class MgGraph final : public juce::Component {
public:
    void set(m100::MgWave w, int frequency);
    void paint(juce::Graphics&) override;

private:
    m100::MgWave wave_ = m100::MgWave::Triangle;
    int freq_ = 60;
};

// The wave sequence as a lane: a block per step, as wide as its time and as
// high as its level, slanted where it fades into the next, with the wave's
// number and the transpose. Steps beyond the count are left out.
//
// The mouse edits it: drag a block up or down for its level (with shift:
// its transpose), its right edge for its time, and the corner where the
// slope begins for its crossfade.
class SeqLane final : public juce::Component, public juce::SettableTooltipClient {
public:
    enum class Part { None, Level, Time, Fade };
    enum class Param { Level, Time, Fade, Transpose };
    struct Block {
        float x = 0, width = 0, top = 0, fade = 0;
    };
    struct Hit {
        int step = -1;
        Part part = Part::None;
    };
    struct Edit {
        Param param = Param::Level;
        int value = 0;
    };

    SeqLane();
    void set(const m100::WaveSeq& s);
    // The play head in the step that sounds, `progress` 0..1 through it;
    // step -1: none.
    void follow(int step, float progress);
    void paint(juce::Graphics&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;

    // A step's parameter gets a new value (step from 0), between the start
    // and the end of a gesture.
    std::function<void(int step, Param, int value)> onEdit;
    std::function<void(int step, Param, bool begin)> onGesture;

    // The geometry, public for the tests. `area` is where the blocks stand.
    static std::vector<double> widths(const m100::WaveSeq& s);
    static std::vector<Block> blocks(const m100::WaveSeq& s, juce::Rectangle<float> area);
    // Where the play head stands; negative where the step is not on the lane.
    static float followX(const m100::WaveSeq& s, juce::Rectangle<float> area, int step, float progress);
    static Hit hit(const m100::WaveSeq& s, juce::Rectangle<float> area, juce::Point<float> at);
    // What dragging from `down` to `now` sets, for the sequence as it was
    // when the mouse went down.
    static Edit drag(const m100::WaveSeq& s, juce::Rectangle<float> area, Hit h, juce::Point<float> down,
                     juce::Point<float> now, bool shift);

private:
    juce::Rectangle<float> area() const { return getLocalBounds().toFloat().reduced(1.0f).reduced(5.0f, 4.0f); }

    m100::WaveSeq seq_, atDown_;
    bool valid_ = false;
    Hit held_;
    Param heldParam_ = Param::Level;
    bool gesture_ = false;
    int followStep_ = -1;
    float followProgress_ = 0.0f;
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

// A knob whose right click asks for the context menu (MIDI learn) instead of
// moving it.
class Knob final : public juce::Slider {
public:
    using juce::Slider::Slider;
    std::function<void()> onContext;

    void mouseDown(const juce::MouseEvent& e) override {
        context_ = e.mods.isPopupMenu();
        if (!context_) Slider::mouseDown(e);
        else if (onContext) onContext();
    }
    void mouseDrag(const juce::MouseEvent& e) override {
        if (!context_) Slider::mouseDrag(e);
    }
    void mouseUp(const juce::MouseEvent& e) override {
        if (!context_) Slider::mouseUp(e);
    }

private:
    bool context_ = false;
};

// The same for a choice box: a right click does not open its list.
class Choice final : public juce::ComboBox {
public:
    std::function<void()> onContext;

    void mouseDown(const juce::MouseEvent& e) override {
        context_ = e.mods.isPopupMenu();
        if (!context_) ComboBox::mouseDown(e);
        else if (onContext) onContext();
    }
    void mouseDrag(const juce::MouseEvent& e) override {
        if (!context_) ComboBox::mouseDrag(e);
    }
    void mouseUp(const juce::MouseEvent& e) override {
        if (!context_) ComboBox::mouseUp(e);
    }

private:
    bool context_ = false;
};

// An invisible button over something drawn by its parent (the wordmark).
class ClickArea final : public juce::Button {
public:
    ClickArea() : Button({}) {}
    void paintButton(juce::Graphics&, bool, bool) override {}
};

// Draws a bevelled hardware panel (used by the editor for its sections).
void drawPanel(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour base);

}  // namespace m100plug
