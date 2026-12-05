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
const juce::Colour kFollow{0xffffffff};  // what follows the sounding note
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

// The dot that follows the sounding note: white in a soft ring, so it reads
// on the trace and on the fill.
void followDot(juce::Graphics& g, juce::Point<float> at) {
    g.setColour(kFollow.withAlpha(0.25f));
    g.fillEllipse(at.x - 6.0f, at.y - 6.0f, 12.0f, 12.0f);
    g.setColour(kFollow);
    g.fillEllipse(at.x - 3.0f, at.y - 3.0f, 6.0f, 6.0f);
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

EgGraph::EgGraph() {
    setTooltip("Drag a point: up and down its level, sideways the time that leads to it");
}

std::vector<juce::Point<float>> EgGraph::points(const m100::EgParams& p, bool bipolar, juce::Rectangle<float> a) {
    // segment widths follow sqrt(seconds) so short and long times stay visible
    auto w = [](int t) { return std::sqrt(m100::curves::egSeconds(t)) + 0.02; };
    const double ws[5] = {w(p.attackTime), w(p.decayTime), w(p.slopeTime), 0.6, w(p.releaseTime)};
    double total = 0;
    for (double x : ws) total += x;
    const double lv[6] = {p.startLevel / 99.0, p.attackLevel / 99.0, p.breakLevel / 99.0,
                          p.sustainLevel / 99.0, p.sustainLevel / 99.0, p.releaseLevel / 99.0};
    auto yOf = [&](double l) {
        return bipolar ? a.getCentreY() - static_cast<float>(l) * a.getHeight() / 2.0f
                       : a.getBottom() - static_cast<float>(std::max(0.0, l)) * a.getHeight();
    };
    std::vector<juce::Point<float>> pts{{a.getX(), yOf(lv[0])}};
    double run = 0;
    for (int i = 0; i < 5; ++i) {
        run += ws[i];
        pts.emplace_back(a.getX() + static_cast<float>(run / total) * a.getWidth(), yOf(lv[i + 1]));
    }
    return pts;
}

bool EgGraph::followPoint(const m100::EgParams& p, bool bipolar, juce::Rectangle<float> a, const m100::EgFollow& f,
                          juce::Point<float>& at) {
    using Stage = m100::Eg::Stage;
    const auto pts = points(p, bipolar, a);
    // the segment the stage runs along: from one of the graph's points to the next
    int from = 0;
    switch (f.stage) {
        case Stage::Attack: from = 0; break;
        case Stage::Decay: from = 1; break;
        case Stage::Slope: from = 2; break;
        case Stage::Sustain: from = 3; break;
        case Stage::Release: from = 4; break;
        case Stage::Idle:
        case Stage::Done: return false;
    }
    // held at the sustain level, the dot waits at the key-off line
    const float t = f.stage == Stage::Sustain ? 1.0f : std::clamp(f.progress, 0.0f, 1.0f);
    const float x0 = pts[static_cast<std::size_t>(from)].x, x1 = pts[static_cast<std::size_t>(from) + 1].x;
    // the height is the level the envelope has, not the drawn line: a key
    // let go early releases from where the envelope stood
    const float l = std::clamp(f.value, bipolar ? -1.0f : 0.0f, 1.0f);
    at = {x0 + (x1 - x0) * t, bipolar ? a.getCentreY() - l * a.getHeight() / 2.0f : a.getBottom() - l * a.getHeight()};
    return true;
}

void EgGraph::follow(const m100::EgFollow* f) {
    const bool on = f != nullptr && f->stage != m100::Eg::Stage::Idle && f->stage != m100::Eg::Stage::Done;
    if (!on && !following_) return;
    if (on && following_ && f->stage == follow_.stage && f->progress == follow_.progress && f->value == follow_.value)
        return;
    following_ = on;
    if (on) follow_ = *f;
    repaint();
}

int EgGraph::hit(const m100::EgParams& p, bool bipolar, juce::Rectangle<float> a, juce::Point<float> at) {
    const auto pts = points(p, bipolar, a);
    int best = -1;
    float nearest = 9.0f;  // the reach of a point, in pixels
    for (int i = 0; i < static_cast<int>(pts.size()); ++i) {
        // the amplifier's start and the end of its release are fixed
        if (!bipolar && i == 0) continue;
        const float d = pts[static_cast<std::size_t>(i)].getDistanceFrom(at);
        if (d < nearest) { nearest = d; best = i; }
    }
    return best;
}

EgGraph::Edit EgGraph::drag(const m100::EgParams& p, bool bipolar, juce::Rectangle<float> a, int index,
                            juce::Point<float> down, juce::Point<float> now) {
    Edit e;
    struct Time { Param param; int value; };
    struct Level { Param param; int value; };
    const Time times[6] = {{Param::AttackTime, -1}, {Param::AttackTime, p.attackTime}, {Param::DecayTime, p.decayTime},
                           {Param::SlopeTime, p.slopeTime}, {Param::SlopeTime, -1}, {Param::ReleaseTime, p.releaseTime}};
    const Level levels[6] = {{Param::StartLevel, p.startLevel},     {Param::AttackLevel, p.attackLevel},
                             {Param::BreakLevel, p.breakLevel},     {Param::SustainLevel, p.sustainLevel},
                             {Param::SustainLevel, p.sustainLevel}, {Param::ReleaseLevel, p.releaseLevel}};
    if (index < 0 || index > 5) return e;
    const auto i = static_cast<std::size_t>(index);
    if (times[i].value >= 0) {
        e.hasTime = true;
        e.time = times[i].param;
        e.timeValue = std::clamp(times[i].value + static_cast<int>(std::lround((now.x - down.x) / 2.0f)), 0, 99);
    }
    // the amplifier starts and ends at nothing
    if (bipolar || (index != 0 && index != 5)) {
        const float range = bipolar ? a.getHeight() / 2.0f : a.getHeight();
        e.hasLevel = true;
        e.level = levels[i].param;
        e.levelValue = std::clamp(static_cast<int>(std::lround(static_cast<float>(levels[i].value) + (down.y - now.y) / range * 99.0f)),
                                  bipolar ? -99 : 0, 99);
    }
    return e;
}

void EgGraph::mouseMove(const juce::MouseEvent& e) {
    const int h = hit(p_, bipolar_, area(), e.position);
    if (h == hover_) return;
    hover_ = h;
    setMouseCursor(h >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
    repaint();
}

void EgGraph::mouseExit(const juce::MouseEvent&) {
    if (held_ >= 0 || hover_ < 0) return;
    hover_ = -1;
    repaint();
}

void EgGraph::mouseDown(const juce::MouseEvent& e) {
    held_ = hover_ = hit(p_, bipolar_, area(), e.position);
    atDown_ = p_;
    begun_ = {};
    repaint();
}

void EgGraph::mouseDrag(const juce::MouseEvent& e) {
    if (held_ < 0) return;
    const Edit ed = drag(atDown_, bipolar_, area(), held_, e.mouseDownPosition, e.position);
    if (!begun_.hasTime && !begun_.hasLevel) {
        begun_ = ed;
        if (onGesture && ed.hasTime) onGesture(ed.time, true);
        if (onGesture && ed.hasLevel) onGesture(ed.level, true);
    }
    if (onEdit && ed.hasTime) onEdit(ed.time, ed.timeValue);
    if (onEdit && ed.hasLevel) onEdit(ed.level, ed.levelValue);
}

void EgGraph::mouseUp(const juce::MouseEvent& e) {
    if (onGesture && begun_.hasTime) onGesture(begun_.time, false);
    if (onGesture && begun_.hasLevel) onGesture(begun_.level, false);
    begun_ = {};
    held_ = -1;
    hover_ = hit(p_, bipolar_, area(), e.position);
    repaint();
}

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
    const auto a = area();  // the heading keeps its line
    if (bipolar_) {
        g.setColour(kGrid.brighter(0.2f));
        g.drawHorizontalLine(static_cast<int>(a.getCentreY()), a.getX(), a.getRight());
    }
    const auto pts = points(p_, bipolar_, a);
    juce::Path path;
    path.startNewSubPath(pts[0]);
    for (std::size_t i = 1; i < pts.size(); ++i) path.lineTo(pts[i]);
    juce::Path fill = path;
    const float base = bipolar_ ? a.getCentreY() : a.getBottom();
    fill.lineTo(pts.back().x, base);
    fill.lineTo(a.getX(), base);
    fill.closeSubPath();
    g.setColour(kTrace.withAlpha(0.15f));
    g.fillPath(fill);
    g.setColour(kTrace);
    g.strokePath(path, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    for (int i = 0; i < static_cast<int>(pts.size()); ++i) {
        const auto& pt = pts[static_cast<std::size_t>(i)];
        const bool lit = i == (held_ >= 0 ? held_ : hover_);
        const float d = lit ? 8.0f : 5.0f;
        g.setColour(lit ? kTrace.brighter(0.6f) : kText);
        g.fillEllipse(pt.x - d / 2, pt.y - d / 2, d, d);
    }
    // key-off marker
    const float off = pts[4].x;
    g.setColour(kDim);
    g.drawVerticalLine(static_cast<int>(off), a.getY(), a.getBottom());
    g.setFont(uiFont(9.0f));
    g.drawText("OFF", juce::Rectangle<float>(off + 2, a.getY(), 24, 10), juce::Justification::left);
    if (juce::Point<float> at; following_ && followPoint(p_, bipolar_, a, follow_, at)) followDot(g, at);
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

float FilterGraph::xOfHz(double hz, juce::Rectangle<float> a) {
    return a.getX() + static_cast<float>(std::log10(std::max(1.0, hz) / 20.0) / 3.0) * a.getWidth();
}

void FilterGraph::follow(float hz) {
    if (hz == followHz_) return;
    followHz_ = hz;
    repaint();
}

FilterGraph::FilterGraph() {
    setTooltip("Drag: sideways the cutoff, up and down the resonance");
    setMouseCursor(juce::MouseCursor::UpDownLeftRightResizeCursor);
}

float FilterGraph::xOf(int cutoff, juce::Rectangle<float> a) {
    // the axis: 20 Hz .. 20 kHz, three decades
    return a.getX() + static_cast<float>(std::log10(m100::curves::cutoffHz(cutoff) / 20.0) / 3.0) * a.getWidth();
}

FilterGraph::Edit FilterGraph::drag(m100::FilterMode mode, int, int resonance, juce::Rectangle<float> a,
                                    juce::Point<float> down, juce::Point<float> now) {
    Edit e;
    // the cutoff's ten octaves, as the axis has them
    const double octaves = static_cast<double>(now.x - a.getX()) / a.getWidth() * 3.0 / std::log10(2.0);
    e.cutoff = std::clamp(static_cast<int>(std::lround(octaves / 10.0 * 99.0)), 0, 99);
    e.hasResonance = mode != m100::FilterMode::Classic;
    e.resonance =
        std::clamp(static_cast<int>(std::lround(static_cast<float>(resonance) + (down.y - now.y) / a.getHeight() * 99.0f)), 0, 99);
    return e;
}

void FilterGraph::mouseDown(const juce::MouseEvent&) {
    modeAtDown_ = mode_;
    cutoffAtDown_ = cutoff_;
    resAtDown_ = res_;
    gesture_ = resGesture_ = false;
}

void FilterGraph::mouseDrag(const juce::MouseEvent& e) {
    const Edit ed = drag(modeAtDown_, cutoffAtDown_, resAtDown_, area(), e.mouseDownPosition, e.position);
    if (!gesture_) {
        gesture_ = true;
        resGesture_ = ed.hasResonance;
        if (onGesture) onGesture(Param::Cutoff, true);
        if (onGesture && resGesture_) onGesture(Param::Resonance, true);
    }
    if (onEdit) onEdit(Param::Cutoff, ed.cutoff);
    if (onEdit && resGesture_) onEdit(Param::Resonance, ed.resonance);
}

void FilterGraph::mouseUp(const juce::MouseEvent&) {
    if (gesture_ && onGesture) {
        onGesture(Param::Cutoff, false);
        if (resGesture_) onGesture(Param::Resonance, false);
    }
    gesture_ = resGesture_ = false;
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
    // the handle: on the curve, at the cutoff
    const double hz = m100::curves::cutoffHz(cutoff_);
    const float hx = std::clamp(xOf(cutoff_, a), a.getX(), a.getRight());
    const double hdb = std::clamp(responseDb(mode_, cutoff_, res_, hz), bottom, top);
    const float hy = a.getY() + static_cast<float>((top - hdb) / (top - bottom)) * a.getHeight();
    const float hd = isMouseButtonDown() ? 8.0f : 5.0f;
    g.setColour(isMouseButtonDown() ? kTrace.brighter(0.6f) : kText);
    g.fillEllipse(hx - hd / 2, hy - hd / 2, hd, hd);
    // the follower: where the cutoff of the sounding note stands, at the
    // height of the handle (the curve moves sideways with the cutoff)
    if (followHz_ > 0.0f) followDot(g, {std::clamp(xOfHz(followHz_, a), a.getX(), a.getRight()), hy});
    g.setColour(kDim);
    g.setFont(uiFont(9.0f));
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

SeqLane::SeqLane() {
    setTooltip("Drag a block up or down for its level (with shift: its transpose), "
               "its right edge for its time, the dot for its crossfade.");
}

namespace {
constexpr float kLaneHead = 12.0f;  // room above the highest block
}

std::vector<SeqLane::Block> SeqLane::blocks(const m100::WaveSeq& s, juce::Rectangle<float> a) {
    const auto w = widths(s);
    const int n = static_cast<int>(w.size());
    std::vector<Block> v;
    float x = a.getX();
    for (int k = 0; k < n; ++k) {
        const auto& st = s.step[static_cast<std::size_t>(k)];
        Block b;
        b.x = x;
        b.width = static_cast<float>(w[static_cast<std::size_t>(k)]) * a.getWidth();
        b.top = a.getBottom() - std::max(0.04f, static_cast<float>(std::clamp(st.level, 0, 99)) / 99.0f) * (a.getHeight() - kLaneHead);
        // the fade into the next step: the block's right edge leans over it
        const bool last = k == n - 1 && s.mode == m100::SeqMode::Once;
        b.fade = last ? 0.0f : b.width * static_cast<float>(std::clamp(st.xfade, 0, 99)) / 99.0f;
        v.push_back(b);
        x += b.width;
    }
    return v;
}

SeqLane::Hit SeqLane::hit(const m100::WaveSeq& s, juce::Rectangle<float> a, juce::Point<float> at) {
    if (!a.expanded(4.0f).contains(at)) return {};
    const auto bl = blocks(s, a);
    // the crossfade's corner first: it is the smallest target
    for (int k = 0; k < static_cast<int>(bl.size()); ++k) {
        const Block& b = bl[static_cast<std::size_t>(k)];
        if (at.getDistanceFrom({b.x + b.width - b.fade, b.top}) <= 7.0f) return {k, Part::Fade};
    }
    for (int k = 0; k < static_cast<int>(bl.size()); ++k) {
        const Block& b = bl[static_cast<std::size_t>(k)];
        if (std::abs(at.x - (b.x + b.width)) <= 5.0f) return {k, Part::Time};
    }
    for (int k = 0; k < static_cast<int>(bl.size()); ++k) {
        const Block& b = bl[static_cast<std::size_t>(k)];
        if (at.x >= b.x && at.x < b.x + b.width) return {k, Part::Level};
    }
    return {};
}

SeqLane::Edit SeqLane::drag(const m100::WaveSeq& s, juce::Rectangle<float> a, Hit h, juce::Point<float> down,
                            juce::Point<float> now, bool shift) {
    const auto bl = blocks(s, a);
    if (h.step < 0 || h.step >= static_cast<int>(bl.size())) return {};
    const auto& st = s.step[static_cast<std::size_t>(h.step)];
    const Block& b = bl[static_cast<std::size_t>(h.step)];
    switch (h.part) {
        case Part::Level:
            if (shift) return {Param::Transpose, std::clamp(st.transpose + juce::roundToInt((down.y - now.y) / 4.0f), -24, 24)};
            return {Param::Level, std::clamp(juce::roundToInt((a.getBottom() - now.y) / (a.getHeight() - kLaneHead) * 99.0f), 0, 99)};
        case Part::Time: {
            // tempo: the edge follows the mouse, a unit as wide as it is
            // drawn; free time is not drawn to scale, so two pixels a unit
            double perUnit = 2.0;
            if (s.sync) {
                double total = 0;
                for (int k = 0; k < static_cast<int>(bl.size()); ++k) total += std::max(1, s.step[static_cast<std::size_t>(k)].duration);
                perUnit = a.getWidth() / total;
            }
            const int start = s.sync ? std::max(1, st.duration) : st.duration;
            return {Param::Time, std::clamp(start + juce::roundToInt((now.x - down.x) / perUnit), s.sync ? 1 : 0, 99)};
        }
        case Part::Fade:
            return {Param::Fade, std::clamp(juce::roundToInt((b.x + b.width - now.x) / std::max(1.0f, b.width) * 99.0f), 0, 99)};
        case Part::None: break;
    }
    return {};
}

void SeqLane::mouseMove(const juce::MouseEvent& e) {
    switch (hit(seq_, area(), e.position).part) {
        case Part::Level: setMouseCursor(juce::MouseCursor::UpDownResizeCursor); break;
        case Part::Time:
        case Part::Fade: setMouseCursor(juce::MouseCursor::LeftRightResizeCursor); break;
        case Part::None: setMouseCursor(juce::MouseCursor::NormalCursor); break;
    }
}

void SeqLane::mouseDown(const juce::MouseEvent& e) {
    held_ = hit(seq_, area(), e.position);
    atDown_ = seq_;
    gesture_ = false;
}

void SeqLane::mouseDrag(const juce::MouseEvent& e) {
    if (held_.part == Part::None) return;
    const Edit ed = drag(atDown_, area(), held_, e.mouseDownPosition, e.position, e.mods.isShiftDown());
    // shift pressed or let go on the way: the gesture moves to the other parameter
    if (gesture_ && ed.param != heldParam_) {
        if (onGesture) onGesture(held_.step, heldParam_, false);
        gesture_ = false;
    }
    if (!gesture_) {
        heldParam_ = ed.param;
        gesture_ = true;
        if (onGesture) onGesture(held_.step, heldParam_, true);
    }
    if (onEdit) onEdit(held_.step, ed.param, ed.value);
}

void SeqLane::mouseUp(const juce::MouseEvent&) {
    if (gesture_ && onGesture) onGesture(held_.step, heldParam_, false);
    gesture_ = false;
    held_ = {};
}

float SeqLane::followX(const m100::WaveSeq& s, juce::Rectangle<float> a, int step, float progress) {
    const auto bl = blocks(s, a);
    if (step < 0 || step >= static_cast<int>(bl.size())) return -1.0f;
    const Block& b = bl[static_cast<std::size_t>(step)];
    return b.x + b.width * std::clamp(progress, 0.0f, 1.0f);
}

void SeqLane::follow(int step, float progress) {
    if (step < 0 && followStep_ < 0) return;
    if (step == followStep_ && progress == followProgress_) return;
    followStep_ = step;
    followProgress_ = progress;
    repaint();
}

void SeqLane::paint(juce::Graphics& g) {
    auto r = getLocalBounds().toFloat().reduced(1.0f);
    g.setColour(kGraphBack);
    g.fillRoundedRectangle(r, 4.0f);
    g.setColour(juce::Colours::black.withAlpha(0.6f));
    g.drawRoundedRectangle(r, 4.0f, 1.0f);
    const auto a = area();
    const auto bl = blocks(seq_, a);
    const juce::Colour trace = seq_.on ? kTrace : kDim;
    for (int k = 0; k < static_cast<int>(bl.size()); ++k) {
        const auto& st = seq_.step[static_cast<std::size_t>(k)];
        const Block& b = bl[static_cast<std::size_t>(k)];
        juce::Path block;
        block.startNewSubPath(b.x + 1.0f, a.getBottom());
        block.lineTo(b.x + 1.0f, b.top);
        block.lineTo(b.x + b.width - b.fade - 1.0f, b.top);
        block.lineTo(b.x + b.width - 1.0f, a.getBottom());
        block.closeSubPath();
        // the step that sounds is lit
        g.setColour(trace.withAlpha(k == followStep_ ? 0.6f : k % 2 ? 0.22f : 0.32f));
        g.fillPath(block);
        g.setColour(trace);
        g.strokePath(block, juce::PathStrokeType(1.2f));
        // the handle of the crossfade
        g.fillEllipse(b.x + b.width - b.fade - 3.5f, b.top - 2.5f, 5.0f, 5.0f);
        // the wave's number in the block, with the transpose
        g.setFont(m100plug::uiFont(10.0f, true));
        g.setColour(seq_.on ? juce::Colours::white.withAlpha(0.85f) : kDim);
        juce::String label(st.multisound + 1);
        if (st.transpose != 0 && b.width > 34.0f) label << "  " << (st.transpose > 0 ? "+" : "") << st.transpose;
        if (b.width > 14.0f)
            g.drawText(label, juce::Rectangle<float>(b.x + 3.0f, a.getBottom() - 13.0f, b.width - 6.0f, 12.0f),
                       juce::Justification::left);
    }
    // the play head
    if (const float x = followX(seq_, a, followStep_, followProgress_); x >= 0.0f) {
        g.setColour(kFollow);
        g.fillRect(juce::Rectangle<float>(x - 1.0f, a.getY() + kLaneHead - 4.0f, 2.0f, a.getBottom() - a.getY() - kLaneHead + 4.0f));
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
