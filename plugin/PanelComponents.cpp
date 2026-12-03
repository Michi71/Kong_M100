// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#include "PanelComponents.h"

#include "Theme.h"

#include <FontData.h>

#include <complex>

#include <m100/curves.h>

namespace m100plug {

namespace {
const juce::Colour kLcdBack{theme::lcdBack}, kLcdDark{theme::lcdInk}, kLcdGlow{theme::lcdGlow};
const juce::Colour kGraphBack{0xff101215}, kGrid{0xff2a2f37};
const juce::Colour kTrace{theme::accent};
const juce::Colour kText{0xffe9e6df}, kDim{0xff8b9099};

// Function-local statics: built at first use, not in static-initialisation order.
juce::Typeface::Ptr embedded(const char* data, int size) {
    return juce::Typeface::createSystemTypefaceFor(data, static_cast<size_t>(size));
}
juce::Typeface::Ptr narrowFace(bool bold) {
    static const juce::Typeface::Ptr regular =
        embedded(FontData::RobotoCondensedRegular_ttf, FontData::RobotoCondensedRegular_ttfSize);
    static const juce::Typeface::Ptr heavy =
        embedded(FontData::RobotoCondensedBold_ttf, FontData::RobotoCondensedBold_ttfSize);
    return bold ? heavy : regular;
}
juce::Typeface::Ptr monoFace() {
    static const juce::Typeface::Ptr face =
        embedded(FontData::RobotoMonoRegular_ttf, FontData::RobotoMonoRegular_ttfSize);
    return face;
}

void graphFrame(juce::Graphics& g, juce::Rectangle<float> r) {
    g.setColour(kGraphBack);
    g.fillRoundedRectangle(r, 4.0f);
    g.setColour(kGrid);
    for (int i = 1; i < 4; ++i) {
        const float x = r.getX() + r.getWidth() * static_cast<float>(i) / 4.0f;
        g.drawVerticalLine(static_cast<int>(x), r.getY() + 2, r.getBottom() - 2);
    }
    g.setColour(juce::Colours::black.withAlpha(0.6f));
    g.drawRoundedRectangle(r, 4.0f, 1.0f);
}

// The heading of a graph (its component name), top left, under the trace.
void graphTitle(juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title) {
    if (title.isEmpty()) return;
    g.setColour(kDim);
    g.setFont(m100plug::uiFont(10.0f, true));
    g.drawText(title.toUpperCase(), r.reduced(8.0f, 4.0f).removeFromTop(12.0f), juce::Justification::left);
}
}  // namespace

juce::Font uiFont(float height, bool bold) {
    // Roboto Condensed is narrow: a little larger than the system sans it replaces
    return juce::Font(juce::FontOptions(narrowFace(bold)).withHeight(height * 1.12f));
}

juce::Font monoFont(float height) { return juce::Font(juce::FontOptions(monoFace()).withHeight(height)); }

void drawPanel(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour base) {
    g.setGradientFill(juce::ColourGradient(base.brighter(0.08f), r.getX(), r.getY(), base.darker(0.15f), r.getX(),
                                           r.getBottom(), false));
    g.fillRoundedRectangle(r, 6.0f);
    g.setColour(juce::Colours::white.withAlpha(0.06f));  // top highlight
    g.drawLine(r.getX() + 6, r.getY() + 1, r.getRight() - 6, r.getY() + 1, 1.0f);
    g.setColour(juce::Colours::black.withAlpha(0.5f));
    g.drawRoundedRectangle(r, 6.0f, 1.0f);
}

// ---- LCD

void Lcd::setLines(const juce::String& top, const juce::String& main, const juce::String& bottom) {
    if (top == top_ && main == main_ && bottom == bottom_) return;
    top_ = top;
    main_ = main;
    bottom_ = bottom;
    repaint();
}

void Lcd::paint(juce::Graphics& g) {
    auto r = getLocalBounds().toFloat();
    // bezel
    g.setColour(juce::Colour(0xff0b0c0e));
    g.fillRoundedRectangle(r, 6.0f);
    auto glass = r.reduced(5.0f);
    g.setGradientFill(juce::ColourGradient(kLcdGlow, glass.getCentreX(), glass.getY(), kLcdBack, glass.getCentreX(),
                                           glass.getBottom(), false));
    g.fillRoundedRectangle(glass, 3.0f);
    // dot-matrix texture
    g.setColour(kLcdDark.withAlpha(0.06f));
    for (float y = glass.getY() + 1; y < glass.getBottom(); y += 3.0f)
        g.drawHorizontalLine(static_cast<int>(y), glass.getX() + 2, glass.getRight() - 2);
    auto t = glass.reduced(10.0f, 4.0f);
    g.setColour(kLcdDark);
    g.setFont(monoFont(12.0f));
    g.drawText(top_, t.removeFromTop(16), juce::Justification::centredLeft);
    g.setFont(monoFont(24.0f));
    g.drawFittedText(main_, t.removeFromTop(28).toNearestInt(), juce::Justification::centredLeft, 1);
    g.setFont(monoFont(12.0f));
    g.drawText(bottom_, t, juce::Justification::centredLeft);
}

// ---- EG

void EgGraph::set(const m100::EgParams& p, bool bipolar) {
    const bool same = valid_ && bipolar == bipolar_ && p.startLevel == p_.startLevel && p.attackTime == p_.attackTime &&
                      p.attackLevel == p_.attackLevel && p.decayTime == p_.decayTime && p.breakLevel == p_.breakLevel &&
                      p.slopeTime == p_.slopeTime && p.sustainLevel == p_.sustainLevel &&
                      p.releaseTime == p_.releaseTime && p.releaseLevel == p_.releaseLevel;
    if (same) return;
    p_ = p;
    bipolar_ = bipolar;
    valid_ = true;
    repaint();
}

void EgGraph::paint(juce::Graphics& g) {
    auto r = getLocalBounds().toFloat().reduced(1.0f);
    graphFrame(g, r);
    graphTitle(g, r, getName());
    auto a = r.reduced(6.0f, 6.0f).withTrimmedTop(12.0f);  // the heading keeps its line
    // segment widths follow sqrt(seconds) so short and long times stay visible
    auto w = [](int t) { return std::sqrt(m100::curves::egSeconds(t)) + 0.02; };
    const double ws[5] = {w(p_.attackTime), w(p_.decayTime), w(p_.slopeTime), 0.6, w(p_.releaseTime)};
    double total = 0;
    for (double x : ws) total += x;
    const double lv[6] = {p_.startLevel / 99.0, p_.attackLevel / 99.0, p_.breakLevel / 99.0, p_.sustainLevel / 99.0,
                          p_.sustainLevel / 99.0, p_.releaseLevel / 99.0};
    auto yOf = [&](double l) {
        return bipolar_ ? a.getCentreY() - static_cast<float>(l) * a.getHeight() / 2.0f
                        : a.getBottom() - static_cast<float>(std::max(0.0, l)) * a.getHeight();
    };
    if (bipolar_) {
        g.setColour(kGrid.brighter(0.2f));
        g.drawHorizontalLine(static_cast<int>(a.getCentreY()), a.getX(), a.getRight());
    }
    juce::Path path;
    float x = a.getX();
    path.startNewSubPath(x, yOf(lv[0]));
    std::vector<juce::Point<float>> points{{x, yOf(lv[0])}};
    for (int i = 0; i < 5; ++i) {
        x += static_cast<float>(ws[i] / total) * a.getWidth();
        path.lineTo(x, yOf(lv[i + 1]));
        points.emplace_back(x, yOf(lv[i + 1]));
    }
    juce::Path fill = path;
    const float base = bipolar_ ? a.getCentreY() : a.getBottom();
    fill.lineTo(x, base);
    fill.lineTo(a.getX(), base);
    fill.closeSubPath();
    g.setColour(kTrace.withAlpha(0.15f));
    g.fillPath(fill);
    g.setColour(kTrace);
    g.strokePath(path, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    for (auto& pt : points) {
        g.setColour(kText);
        g.fillEllipse(pt.x - 2.5f, pt.y - 2.5f, 5.0f, 5.0f);
    }
    // key-off marker
    const float off = points[4].x;
    g.setColour(kDim);
    g.drawVerticalLine(static_cast<int>(off), a.getY(), a.getBottom());
    g.setFont(uiFont(9.0f));
    g.drawText("OFF", juce::Rectangle<float>(off + 2, a.getY(), 24, 10), juce::Justification::left);
}

// ---- filter

double FilterGraph::responseDb(m100::FilterMode mode, int cutoff, int resonance, double f) {
    // the SVF is the bilinear (prewarped) image of the analog prototype:
    // evaluate the prototype at s = j * tan(pi f / fs) / tan(pi fc / fs)
    constexpr double fs = 48000.0;
    const double fc = std::min(m100::curves::cutoffHz(cutoff), 0.49 * fs);
    const double q = m100::curves::resonanceQ(resonance);
    const std::complex<double> s(0.0, std::tan(juce::MathConstants<double>::pi * std::min(f, 0.499 * fs) / fs) /
                                          std::tan(juce::MathConstants<double>::pi * fc / fs));
    auto den = [&](double qq) { return s * s + s / qq + 1.0; };
    std::complex<double> h;
    switch (mode) {
        case m100::FilterMode::Classic: h = 1.0 / (den(0.5412) * den(1.3066)); break;
        case m100::FilterMode::LP24: h = 1.0 / (den(0.5412) * den(std::max(1.3066, q))); break;
        case m100::FilterMode::LP12: h = 1.0 / den(std::max(0.5, q)); break;
        case m100::FilterMode::BP: h = (s / std::max(0.5, q)) / den(std::max(0.5, q)); break;  // unity at the centre
        case m100::FilterMode::HP: h = s * s / den(std::max(0.5, q)); break;
    }
    return 20.0 * std::log10(std::max(std::abs(h), 1e-9));
}

void FilterGraph::set(m100::FilterMode mode, int cutoff, int resonance) {
    if (mode == mode_ && cutoff == cutoff_ && resonance == res_) return;
    mode_ = mode;
    cutoff_ = cutoff;
    res_ = resonance;
    repaint();
}

void FilterGraph::paint(juce::Graphics& g) {
    auto r = getLocalBounds().toFloat().reduced(1.0f);
    graphFrame(g, r);
    graphTitle(g, r, getName());
    auto a = r.reduced(6.0f, 6.0f).withTrimmedTop(12.0f);  // the heading keeps its line
    const double top = 18.0, bottom = -48.0;  // dB range
    juce::Path path, fill;
    const int n = static_cast<int>(a.getWidth());
    for (int i = 0; i <= n; ++i) {
        const double f = 20.0 * std::pow(1000.0, static_cast<double>(i) / n);  // 20 Hz .. 20 kHz
        const double db = std::clamp(responseDb(mode_, cutoff_, res_, f), bottom, top);
        const float x = a.getX() + static_cast<float>(i);
        const float y = a.getY() + static_cast<float>((top - db) / (top - bottom)) * a.getHeight();
        if (i == 0) { path.startNewSubPath(x, y); fill.startNewSubPath(x, a.getBottom()); }
        else path.lineTo(x, y);
        fill.lineTo(x, y);
    }
    fill.lineTo(a.getRight(), a.getBottom());
    fill.closeSubPath();
    // 0 dB line
    g.setColour(kGrid.brighter(0.2f));
    g.drawHorizontalLine(static_cast<int>(a.getY() + top / (top - bottom) * a.getHeight()), a.getX(), a.getRight());
    g.setColour(kTrace.withAlpha(0.15f));
    g.fillPath(fill);
    g.setColour(kTrace);
    g.strokePath(path, juce::PathStrokeType(2.0f));
    g.setColour(kDim);
    g.setFont(uiFont(9.0f));
    const double hz = m100::curves::cutoffHz(cutoff_);
    g.drawText(hz >= 1000 ? juce::String(hz / 1000.0, 1) + " kHz" : juce::String(juce::roundToInt(hz)) + " Hz",
               r.reduced(8.0f, 4.0f).removeFromTop(12.0f), juce::Justification::right);
}

// ---- MG

std::vector<double> SeqLane::widths(const m100::WaveSeq& s) {
    const int n = std::clamp(s.steps, 1, m100::WaveSeq::kSteps);
    std::vector<double> w;
    double total = 0;
    for (int k = 0; k < n; ++k) {
        const int d = s.step[static_cast<std::size_t>(k)].duration;
        // tempo: so many units; free: the square root keeps short steps visible
        w.push_back(s.sync ? std::max(1, d) : std::sqrt(m100::curves::seqSeconds(d)) + 0.05);
        total += w.back();
    }
    for (double& x : w) x /= total;
    return w;
}

void SeqLane::set(const m100::WaveSeq& s) {
    bool same = valid_ && s.on == seq_.on && s.steps == seq_.steps && s.mode == seq_.mode && s.sync == seq_.sync &&
                s.triplet == seq_.triplet && s.lock == seq_.lock;
    for (std::size_t k = 0; same && k < s.step.size(); ++k) {
        const auto &a = s.step[k], &b = seq_.step[k];
        same = a.multisound == b.multisound && a.duration == b.duration && a.xfade == b.xfade &&
               a.transpose == b.transpose && a.level == b.level;
    }
    if (same) return;
    seq_ = s;
    valid_ = true;
    repaint();
}

void SeqLane::paint(juce::Graphics& g) {
    auto r = getLocalBounds().toFloat().reduced(1.0f);
    g.setColour(kGraphBack);
    g.fillRoundedRectangle(r, 4.0f);
    g.setColour(juce::Colours::black.withAlpha(0.6f));
    g.drawRoundedRectangle(r, 4.0f, 1.0f);
    const auto a = r.reduced(5.0f, 4.0f);
    const auto w = widths(seq_);
    const int n = static_cast<int>(w.size());
    const juce::Colour trace = seq_.on ? kTrace : kDim;
    float x = a.getX();
    for (int k = 0; k < n; ++k) {
        const auto& st = seq_.step[static_cast<std::size_t>(k)];
        const float width = static_cast<float>(w[static_cast<std::size_t>(k)]) * a.getWidth();
        const float top = a.getBottom() - std::max(0.04f, static_cast<float>(st.level) / 99.0f) * (a.getHeight() - 12.0f);
        // the fade into the next step: the block's right edge leans over it
        const bool last = k == n - 1 && seq_.mode == m100::SeqMode::Once;
        const float fade = last ? 0.0f : width * static_cast<float>(std::clamp(st.xfade, 0, 99)) / 99.0f;
        juce::Path block;
        block.startNewSubPath(x + 1.0f, a.getBottom());
        block.lineTo(x + 1.0f, top);
        block.lineTo(x + width - fade - 1.0f, top);
        block.lineTo(x + width - 1.0f, a.getBottom());
        block.closeSubPath();
        g.setColour(trace.withAlpha(k % 2 ? 0.22f : 0.32f));
        g.fillPath(block);
        g.setColour(trace);
        g.strokePath(block, juce::PathStrokeType(1.2f));
        // the wave's number in the block, the transpose above it
        g.setFont(m100plug::uiFont(10.0f, true));
        g.setColour(seq_.on ? juce::Colours::white.withAlpha(0.85f) : kDim);
        if (width > 14.0f)
            g.drawText(juce::String(st.multisound + 1), juce::Rectangle<float>(x + 3.0f, a.getBottom() - 13.0f, width - 6.0f, 12.0f),
                       juce::Justification::left);
        if (st.transpose != 0 && width > 20.0f) {
            g.setColour(kDim);
            g.drawText((st.transpose > 0 ? "+" : "") + juce::String(st.transpose),
                       juce::Rectangle<float>(x + 3.0f, a.getY(), width - 6.0f, 11.0f), juce::Justification::left);
        }
        x += width;
    }
    // how the lane is read: the mode and the clock, top right
    g.setColour(kDim);
    g.setFont(m100plug::uiFont(10.0f, true));
    const char* modes[] = {"FORWARD", "PING-PONG", "ONCE"};
    juce::String info = modes[std::clamp(static_cast<int>(seq_.mode), 0, 2)];
    if (seq_.sync) info << (seq_.triplet ? "  1/16 T" : "  1/16") << (seq_.lock ? "  LOCK" : "");
    g.drawText(info, r.reduced(8.0f, 3.0f).removeFromTop(12.0f), juce::Justification::right);
}

void MgGraph::set(m100::MgWave w, int frequency) {
    if (w == wave_ && frequency == freq_) return;
    wave_ = w;
    freq_ = frequency;
    repaint();
}

void MgGraph::paint(juce::Graphics& g) {
    auto r = getLocalBounds().toFloat().reduced(1.0f);
    graphFrame(g, r);
    graphTitle(g, r, getName());
    auto a = r.reduced(6.0f, 8.0f).withTrimmedTop(10.0f);  // the heading keeps its line
    juce::Path path;
    const int n = static_cast<int>(a.getWidth());
    std::uint32_t seed = 7;
    double hold = 0;
    for (int i = 0; i <= n; ++i) {
        const double ph = 2.0 * static_cast<double>(i) / n;  // two cycles
        const double p = ph - std::floor(ph);
        double v = 0;
        switch (wave_) {
            case m100::MgWave::Triangle: v = p < 0.5 ? 4 * p - 1 : 3 - 4 * p; break;
            case m100::MgWave::SawUp: v = 2 * p - 1; break;
            case m100::MgWave::SawDown: v = 1 - 2 * p; break;
            case m100::MgWave::Square: v = p < 0.5 ? 1 : -1; break;
            case m100::MgWave::Sine: v = std::sin(2 * juce::MathConstants<double>::pi * p); break;
            case m100::MgWave::SampleHold:
                if (i % std::max(1, n / 8) == 0) {
                    seed = seed * 1664525u + 1013904223u;
                    hold = (seed >> 8) / static_cast<double>(1u << 24) * 2 - 1;
                }
                v = hold;
                break;
        }
        const float x = a.getX() + static_cast<float>(i);
        const float y = a.getCentreY() - static_cast<float>(v) * a.getHeight() / 2;
        if (i == 0) path.startNewSubPath(x, y);
        else path.lineTo(x, y);
    }
    g.setColour(kTrace);
    g.strokePath(path, juce::PathStrokeType(2.0f));
    g.setColour(kDim);
    g.setFont(uiFont(9.0f));
    g.drawText(juce::String(m100::curves::mgHz(freq_), 2) + " Hz", r.reduced(8.0f, 4.0f).removeFromTop(12.0f),
               juce::Justification::right);
}

// ---- wheels

void Wheel::setValue(double v) {
    v = std::clamp(v, 0.0, 1.0);
    if (std::abs(v - value_) < 1e-9) return;
    value_ = v;
    repaint();
    if (onChange) onChange(value_);
}

void Wheel::mouseDown(const juce::MouseEvent&) { dragStart_ = value_; }

void Wheel::mouseDrag(const juce::MouseEvent& e) {
    setValue(dragStart_ - e.getDistanceFromDragStartY() / static_cast<double>(getHeight() - 10));
}

void Wheel::mouseUp(const juce::MouseEvent&) {
    if (spring_) setValue(0.5);
}

void Wheel::paint(juce::Graphics& g) {
    auto r = getLocalBounds().toFloat().reduced(2.0f);
    g.setColour(juce::Colour(0xff0b0c0e));
    g.fillRoundedRectangle(r, 5.0f);
    auto w = r.reduced(5.0f, 4.0f);
    // the wheel's rim: shaded like a cylinder, with ribs that move with the value
    juce::ColourGradient cyl(juce::Colour(0xff121417), w.getX(), w.getY(), juce::Colour(0xff121417), w.getX(),
                             w.getBottom(), false);
    cyl.addColour(0.5, juce::Colour(0xff4a505a));
    g.setGradientFill(cyl);
    g.fillRoundedRectangle(w, 4.0f);
    g.setColour(juce::Colours::black.withAlpha(0.45f));
    const float off = static_cast<float>(value_) * 40.0f;
    for (float y = std::fmod(off, 8.0f); y < w.getHeight(); y += 8.0f) {
        const float yy = w.getY() + y;
        const float dist = std::abs(yy - w.getCentreY()) / (w.getHeight() / 2);
        g.setColour(juce::Colours::black.withAlpha(0.5f * (1.0f - dist * dist)));
        g.drawHorizontalLine(static_cast<int>(yy), w.getX() + 2, w.getRight() - 2);
    }
    // position marker
    const float my = w.getBottom() - static_cast<float>(value_) * w.getHeight();
    g.setColour(juce::Colour(theme::accent));
    g.fillRect(w.getX() + 2, my - 2, w.getWidth() - 4, 4.0f);
}

}  // namespace m100plug
