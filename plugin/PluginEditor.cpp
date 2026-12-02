// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#include "PluginEditor.h"

#include "Theme.h"

#include <map>

namespace {
const char* kPageNames[4] = {"Program", "Effects", "Combi", "Mod"};
const char* kTimbreCols[7] = {"Lo Key", "Hi Key", "Lo Vel", "Hi Vel", "Transp", "Level", "Pan"};
}  // namespace

// ---- look

const juce::Colour KongLook::kBack{0xff15171b};
const juce::Colour KongLook::kPanel{0xff23272e};
const juce::Colour KongLook::kAccent{m100plug::theme::accent};
const juce::Colour KongLook::kText{0xffe9e6df};
const juce::Colour KongLook::kDim{0xff8b9099};

KongLook::KongLook() {
    setColour(juce::Slider::textBoxTextColourId, kText);
    setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour(juce::Slider::textBoxBackgroundColourId, kBack);
    setColour(juce::Slider::trackColourId, kAccent);
    setColour(juce::Slider::backgroundColourId, kBack);
    setColour(juce::ComboBox::backgroundColourId, kBack);
    setColour(juce::ComboBox::textColourId, kText);
    setColour(juce::ComboBox::outlineColourId, kDim.withAlpha(0.4f));
    setColour(juce::ComboBox::arrowColourId, kAccent);
    setColour(juce::PopupMenu::backgroundColourId, kPanel);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, kAccent.withAlpha(0.35f));
    setColour(juce::TextButton::buttonColourId, kPanel);
    setColour(juce::TextButton::buttonOnColourId, kAccent);
    setColour(juce::TextButton::textColourOffId, kText);
    setColour(juce::TextButton::textColourOnId, kBack);
    setColour(juce::Label::textColourId, kText);
    setColour(juce::ToggleButton::tickColourId, kAccent);
    setColour(juce::ToggleButton::textColourId, kText);
}

void KongLook::drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end,
                                juce::Slider& s) {
    const auto b = juce::Rectangle<int>(x, y, w, h).toFloat().reduced(4.0f);
    const float r = std::min(b.getWidth(), b.getHeight()) / 2.0f;
    const auto c = b.getCentre();
    const float angle = start + pos * (end - start);
    juce::Path track;
    track.addCentredArc(c.x, c.y, r - 2, r - 2, 0.0f, start, end, true);
    g.setColour(kBack);
    g.strokePath(track, juce::PathStrokeType(4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    // bipolar ranges light up from the centre
    const bool bipolar = s.getMinimum() < 0 && s.getMaximum() > 0;
    const float from = bipolar ? start + static_cast<float>(-s.getMinimum() / (s.getMaximum() - s.getMinimum())) * (end - start) : start;
    juce::Path value;
    value.addCentredArc(c.x, c.y, r - 2, r - 2, 0.0f, std::min(from, angle), std::max(from, angle), true);
    g.setColour(kAccent);
    g.strokePath(value, juce::PathStrokeType(4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour(kText);
    const juce::Point<float> tip(c.x + (r - 8) * std::sin(angle), c.y - (r - 8) * std::cos(angle));
    g.drawLine(c.x, c.y, tip.x, tip.y, 2.0f);
}

void KongLook::drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour& base, bool over,
                                    bool down) {
    if (!b.getProperties().contains("led")) {
        LookAndFeel_V4::drawButtonBackground(g, b, base, over, down);
        return;
    }
    auto r = b.getLocalBounds().toFloat().reduced(1.0f);
    const auto key = juce::Colour(0xff2e333b);
    g.setGradientFill(juce::ColourGradient(key.brighter(down ? 0.0f : 0.15f), r.getX(), r.getY(),
                                           key.darker(down ? 0.1f : 0.35f), r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle(r, 4.0f);
    g.setColour(juce::Colours::black.withAlpha(0.7f));
    g.drawRoundedRectangle(r, 4.0f, 1.0f);
    if (over) {
        g.setColour(juce::Colours::white.withAlpha(0.05f));
        g.fillRoundedRectangle(r, 4.0f);
    }
    // the LED
    const bool on = b.getToggleState();
    const juce::Rectangle<float> led(r.getX() + 8.0f, r.getCentreY() - 3.5f, 7.0f, 7.0f);
    if (on) {
        g.setColour(kAccent.withAlpha(0.35f));
        g.fillEllipse(led.expanded(3.0f));
    }
    g.setColour(on ? kAccent : juce::Colour(m100plug::theme::ledOff));
    g.fillEllipse(led);
}

void KongLook::drawButtonText(juce::Graphics& g, juce::TextButton& b, bool over, bool down) {
    if (!b.getProperties().contains("led")) {
        LookAndFeel_V4::drawButtonText(g, b, over, down);
        return;
    }
    g.setColour(b.getToggleState() ? kText : kText.withAlpha(0.75f));
    g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
    g.drawText(b.getButtonText().toUpperCase(), b.getLocalBounds().withTrimmedLeft(20), juce::Justification::centred);
}

// ---- editor

KongM100Editor::KongM100Editor(KongM100Processor& p)
    : AudioProcessorEditor(p),
      proc_(p),
      volumeAttachment_(p.parameters(), "volume", volume_),
      keyboard_(p.keyboardState(), juce::MidiKeyboardComponent::horizontalKeyboard),
      reader_(p.parameters()) {
    setLookAndFeel(&look_);
    for (auto* b : {&modeProgram_, &modeCombi_, &load_, &init_, &save_}) b->getProperties().set("led", true);
    lcd_.onClick = [this] { showPresetMenu(); };
    addAndMakeVisible(lcd_);
    for (auto* gph : std::initializer_list<juce::Component*>{&pitchEg_, &vdfEg_, &vdaEg_, &filter_, &mg_}) addChildComponent(gph);
    pitchWheel_.onChange = [this](double v) {
        proc_.addUiMidi(juce::MidiMessage::pitchWheel(1, juce::jlimit(0, 16383, juce::roundToInt(v * 16383.0))));
    };
    modWheel_.onChange = [this](double v) {
        proc_.addUiMidi(juce::MidiMessage::controllerEvent(1, 1, juce::roundToInt(v * 127.0)));
    };
    addAndMakeVisible(pitchWheel_);
    addAndMakeVisible(modWheel_);

    for (auto* b : {&modeProgram_, &modeCombi_}) {
        b->setClickingTogglesState(false);
        addAndMakeVisible(*b);
    }
    modeProgram_.onClick = [this] { proc_.setCombiMode(false); };
    modeCombi_.onClick = [this] { proc_.setCombiMode(true); };
    preset_.onChange = [this] {
        const int i = preset_.getSelectedItemIndex();
        if (i < 0 || i == lastPresetShown_) return;
        lastPresetShown_ = i;
        if (proc_.combiMode()) { proc_.loadCombi(i); pullTimbres(); }
        else proc_.loadProgram(i);
    };
    prev_.onClick = [this] { stepPreset(-1); };
    next_.onClick = [this] { stepPreset(1); };
    load_.onClick = [this] { chooseMultisound(); };
    init_.onClick = [this] { proc_.resetToInit(); refreshPresetList(); };
    save_.onClick = [this] { askSave(); };
    name_.setColour(juce::Label::textColourId, KongLook::kDim);
    volume_.setSliderStyle(juce::Slider::LinearHorizontal);
    volume_.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    for (auto* c : std::initializer_list<juce::Component*>{&preset_, &prev_, &next_, &load_, &init_, &save_, &name_, &volume_, &keyboard_})
        addAndMakeVisible(c);
    keyboard_.setAvailableRange(24, 108);
    keyboard_.setColour(juce::MidiKeyboardComponent::keyDownOverlayColourId, KongLook::kAccent);

    for (int i = 0; i < 4; ++i) {
        auto& b = pageButtons_[static_cast<std::size_t>(i)];
        b.setButtonText(kPageNames[i]);
        b.setRadioGroupId(42);
        b.setClickingTogglesState(true);
        b.getProperties().set("led", true);
        b.onClick = [this, i] { showPage(static_cast<Page>(i)); };
        addAndMakeVisible(b);
    }

    for (const auto& s : m100plug::paramSpecs()) {
        Control c;
        c.id = s.id;
        c.group = s.group;
        groups_.addIfNotAlreadyThere(s.group);
        c.label = std::make_unique<juce::Label>(juce::String(), s.name);
        c.label->setJustificationType(juce::Justification::centred);
        c.label->setFont(juce::FontOptions(11.0f));
        c.label->setColour(juce::Label::textColourId, KongLook::kDim);
        addChildComponent(*c.label);
        if (!s.choices.isEmpty()) {
            c.combo = std::make_unique<juce::ComboBox>();
            // two cells when the list is long or a label would not fit one
            int longest = 0;
            for (const auto& ch : s.choices) longest = std::max(longest, ch.length());
            c.wide = s.choices.size() > 6 || longest > 4;
            c.combo->addItemList(s.choices, 1);
            addChildComponent(*c.combo);
            c.cAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(p.parameters(), s.id, *c.combo);
        } else {
            c.slider = std::make_unique<juce::Slider>(juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow);
            c.slider->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 40, 15);
            addChildComponent(*c.slider);
            c.sAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.parameters(), s.id, *c.slider);
        }
        controls_.push_back(std::move(c));
    }

    // performance settings on the Mod page
    mpe_.addItemList({"Off", "On"}, 1);
    mpeAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(p.parameters(), "mpe", mpe_);
    for (auto* s : {&mpeBend_, &bendRange_}) {
        s->setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        s->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 40, 15);
    }
    mpeBendAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.parameters(), "mpe_bend", mpeBend_);
    bendRangeAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.parameters(), "bend_range", bendRange_);
    mpeLabel_.setText("MPE", juce::dontSendNotification);
    mpeBendLabel_.setText("MPE Bend", juce::dontSendNotification);
    bendRangeLabel_.setText("Bend Range", juce::dontSendNotification);
    for (auto* l : {&mpeLabel_, &mpeBendLabel_, &bendRangeLabel_}) {
        l->setJustificationType(juce::Justification::centred);
        l->setFont(juce::FontOptions(11.0f));
        l->setColour(juce::Label::textColourId, KongLook::kDim);
    }
    for (auto* c : std::initializer_list<juce::Component*>{&mpe_, &mpeBend_, &bendRange_, &mpeLabel_, &mpeBendLabel_, &bendRangeLabel_})
        addChildComponent(c);

    // combi rows
    for (int r = 0; r < m100::Combination::kTimbres; ++r) {
        auto& row = rows_[static_cast<std::size_t>(r)];
        row.on.setButtonText(juce::String(r + 1));
        row.on.onClick = [this, r] { pushTimbre(r); };
        addChildComponent(row.on);
        row.program.onChange = [this, r] { pushTimbre(r); };
        addChildComponent(row.program);
        const int lo[7] = {0, 0, 1, 1, -24, 0, -50}, hi[7] = {127, 127, 127, 127, 24, 99, 50};
        for (std::size_t c = 0; c < 7; ++c) {
            auto& s = row.values[c];
            s.setSliderStyle(juce::Slider::LinearBar);
            s.setRange(lo[c], hi[c], 1);
            s.setColour(juce::Slider::trackColourId, KongLook::kAccent.withAlpha(0.35f));
            if (c < 2)
                s.textFromValueFunction = [](double v) {
                    return juce::MidiMessage::getMidiNoteName(static_cast<int>(v), true, true, 4);
                };
            s.updateText();
            s.onValueChange = [this, r] { pushTimbre(r); };
            addChildComponent(s);
        }
    }
    pullTimbres();

    updateLabel();
    lastCombi_ = !proc_.combiMode();  // force the first refresh
    timerCallback();
    preset_.setVisible(false);  // the LCD opens the preset menu
    volume_.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    startTimerHz(20);
    setSize(graphX() + kGraph + 16, kHeader + 8 * kRow + kKeys + 20);
    pageButtons_[0].setToggleState(true, juce::dontSendNotification);
    showPage(Page::Program);
}

KongM100Editor::~KongM100Editor() { setLookAndFeel(nullptr); }

bool KongM100Editor::isGroupOnPage(const juce::String& group, Page p) const {
    const bool fx = group.startsWith("FX") || group == "Master";
    const bool mod = group.startsWith("Mod");
    switch (p) {
        case Page::Effects: return fx;
        case Page::Mod: return mod;
        case Page::Program: return !fx && !mod;
        case Page::Combi: return false;
    }
    return false;
}

void KongM100Editor::showPage(Page p) {
    page_ = p;
    pageButtons_[static_cast<std::size_t>(p)].setToggleState(true, juce::dontSendNotification);
    for (auto& c : controls_) {
        const bool vis = isGroupOnPage(c.group, p);
        c.label->setVisible(vis);
        if (c.slider) c.slider->setVisible(vis);
        if (c.combo) c.combo->setVisible(vis);
    }
    for (auto* c : std::initializer_list<juce::Component*>{&mpe_, &mpeBend_, &bendRange_, &mpeLabel_, &mpeBendLabel_, &bendRangeLabel_})
        c->setVisible(p == Page::Mod);
    for (auto* gph : std::initializer_list<juce::Component*>{&pitchEg_, &vdfEg_, &vdaEg_, &filter_, &mg_})
        gph->setVisible(p == Page::Program);
    for (auto& row : rows_) {
        row.on.setVisible(p == Page::Combi);
        row.program.setVisible(p == Page::Combi);
        for (auto& s : row.values) s.setVisible(p == Page::Combi);
    }
    resized();
    repaint();
}

void KongM100Editor::paint(juce::Graphics& g) {
    g.fillAll(KongLook::kBack);
    // top plate: brushed graphite with a fine grain
    const auto plate = juce::Rectangle<float>(0, 0, static_cast<float>(getWidth()), kHeader - 6.0f);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff3a3f47), 0, 0, juce::Colour(0xff22262c), 0, plate.getBottom(), false));
    g.fillRect(plate);
    juce::Random grain(42);
    for (int y = 0; y < static_cast<int>(plate.getBottom()); y += 2) {
        g.setColour(juce::Colours::white.withAlpha(0.012f + 0.012f * grain.nextFloat()));
        g.drawHorizontalLine(y, 0, plate.getRight());
    }
    g.setColour(KongLook::kAccent);
    g.fillRect(0.0f, plate.getBottom() - 3.0f, plate.getWidth(), 3.0f);
    // wordmark
    g.setColour(KongLook::kText);
    g.setFont(juce::FontOptions(30.0f, juce::Font::bold));
    g.drawText("KONG", 16, 14, 100, 34, juce::Justification::centredLeft);
    g.setColour(KongLook::kAccent);
    g.drawText("M100", 106, 14, 90, 34, juce::Justification::centredLeft);
    g.setFont(juce::FontOptions(9.5f, juce::Font::bold));
    g.setColour(KongLook::kDim);
    g.drawText("SAMPLE & SYNTHESIS WORKSTATION", 17, 46, 190, 14, juce::Justification::centredLeft);
    g.drawText("v" VERSION, 17, 60, 100, 12, juce::Justification::centredLeft);
    g.drawText("VOLUME", getWidth() - 86, 74, 70, 12, juce::Justification::centred);
    // wheel well next to the keyboard
    m100plug::drawPanel(g, juce::Rectangle<float>(8, static_cast<float>(getHeight() - kKeys - 8),
                                                  kWheels - 4.0f, static_cast<float>(kKeys)), KongLook::kPanel);

    if (page_ == Page::Combi) {
        const int top = kHeader + 6;
        g.setColour(KongLook::kPanel);
        g.fillRoundedRectangle(8.0f, static_cast<float>(top), static_cast<float>(getWidth() - 16),
                               static_cast<float>(26 + m100::Combination::kTimbres * kTimbreRow + 8), 6.0f);
        g.setColour(KongLook::kAccent);
        g.setFont(juce::FontOptions(12.0f, juce::Font::bold));
        g.drawText("Timbre", 18, top + 4, 70, 18, juce::Justification::centredLeft);
        g.drawText("Program", 80, top + 4, 200, 18, juce::Justification::centredLeft);
        for (int c = 0; c < 7; ++c)
            g.drawText(kTimbreCols[c], 270 + c * 78, top + 4, 74, 18, juce::Justification::centred);
        g.setColour(KongLook::kDim);
        g.setFont(juce::FontOptions(12.0f));
        g.drawFittedText(proc_.combiMode() ? "Playing this combination. Its effects are on the Effects page."
                                           : "Switch to COMBI to play this combination.",
                         18, top + 26 + m100::Combination::kTimbres * kTimbreRow + 20, getWidth() - 36, 20,
                         juce::Justification::centredLeft, 1);
        return;
    }
    if (page_ == Page::Mod) {
        const int y = kHeader + 4 * kRow;
        g.setColour(KongLook::kPanel);
        g.fillRoundedRectangle(8.0f, static_cast<float>(y + 3), static_cast<float>(getWidth() - 16), kRow - 6.0f, 6.0f);
        g.setColour(KongLook::kAccent);
        g.setFont(juce::FontOptions(12.0f, juce::Font::bold));
        g.drawText("PLAY", 16, y, kGroupLabel - 12, kRow, juce::Justification::centredLeft);
    }
    int row = 0;
    for (const auto& gname : groups_) {
        if (!isGroupOnPage(gname, page_)) continue;
        const int y = kHeader + row * kRow;
        m100plug::drawPanel(g, juce::Rectangle<float>(8.0f, static_cast<float>(y + 3), static_cast<float>(getWidth() - 16), kRow - 6.0f),
                            KongLook::kPanel);
        g.setColour(KongLook::kAccent);
        g.setFont(juce::FontOptions(12.0f, juce::Font::bold));
        g.drawText(gname.toUpperCase(), 16, y, kGroupLabel - 12, kRow, juce::Justification::centredLeft);
        ++row;
    }
}

void KongM100Editor::resized() {
    lcd_.setBounds(214, 10, 400, 76);
    modeProgram_.setBounds(626, 12, 104, 26);
    modeCombi_.setBounds(626, 46, 104, 26);
    prev_.setBounds(736, 12, 44, 26);
    next_.setBounds(784, 12, 44, 26);
    save_.setBounds(736, 46, 92, 26);
    preset_.setBounds(0, 0, 1, 1);
    volume_.setBounds(getWidth() - 80, 8, 60, 64);
    load_.setBounds(16, 92, 110, 24);
    init_.setBounds(130, 92, 70, 24);
    name_.setBounds(214, 92, 300, 24);
    for (int i = 0; i < 4; ++i)
        pageButtons_[static_cast<std::size_t>(i)].setBounds(getWidth() - 4 * 96 - 12 + i * 96, 92, 92, 24);

    std::vector<int> used(static_cast<std::size_t>(groups_.size()), 0);
    std::vector<int> rowOf(static_cast<std::size_t>(groups_.size()), -1);
    int rows = 0;
    for (int gi = 0; gi < groups_.size(); ++gi)
        if (isGroupOnPage(groups_[gi], page_)) rowOf[static_cast<std::size_t>(gi)] = rows++;
    for (auto& c : controls_) {
        const int gi = groups_.indexOf(c.group);
        if (rowOf[static_cast<std::size_t>(gi)] < 0) continue;
        const int col = used[static_cast<std::size_t>(gi)]++;
        const int x = kGroupLabel + col * kCell;
        const int y = kHeader + rowOf[static_cast<std::size_t>(gi)] * kRow + 6;
        c.label->setBounds(x, y, c.wide ? 2 * kCell : kCell, 14);
        if (c.slider) c.slider->setBounds(x + 6, y + 14, kCell - 12, kRow - 24);
        if (c.combo) c.combo->setBounds(x + 4, y + 30, (c.wide ? 2 * kCell : kCell) - 8, 24);
        if (c.wide) ++used[static_cast<std::size_t>(gi)];
    }

    const int top = kHeader + 6 + 26;
    for (int r = 0; r < m100::Combination::kTimbres; ++r) {
        auto& row = rows_[static_cast<std::size_t>(r)];
        const int y = top + r * kTimbreRow;
        row.on.setBounds(18, y + 4, 56, 24);
        row.program.setBounds(80, y + 4, 180, 24);
        for (int c = 0; c < 7; ++c) row.values[static_cast<std::size_t>(c)].setBounds(270 + c * 78, y + 4, 74, 24);
    }
    // performance row under the matrix
    {
        const int y = kHeader + 4 * kRow + 6;
        mpeLabel_.setBounds(kGroupLabel, y, kCell, 14);
        mpe_.setBounds(kGroupLabel + 4, y + 30, kCell - 8, 24);
        mpeBendLabel_.setBounds(kGroupLabel + kCell, y, kCell, 14);
        mpeBend_.setBounds(kGroupLabel + kCell + 6, y + 14, kCell - 12, kRow - 24);
        bendRangeLabel_.setBounds(kGroupLabel + 2 * kCell, y, kCell, 14);
        bendRange_.setBounds(kGroupLabel + 2 * kCell + 6, y + 14, kCell - 12, kRow - 24);
    }
    pitchWheel_.setBounds(14, getHeight() - kKeys - 4, 30, kKeys - 8);
    modWheel_.setBounds(46, getHeight() - kKeys - 4, 30, kKeys - 8);
    keyboard_.setBounds(8 + kWheels, getHeight() - kKeys - 8, getWidth() - 16 - kWheels, kKeys);
    keyboard_.setKeyWidth(static_cast<float>(keyboard_.getWidth()) / 50.0f);  // C1..C8: 50 white keys

    // graphs in the right column of the program page, next to their rows
    auto rowRect = [this](const juce::String& group) {
        const int row = groups_.indexOf(group);
        return juce::Rectangle<int>(graphX(), kHeader + row * kRow + 10, kGraph - 8, kRow - 20);
    };
    pitchEg_.setBounds(rowRect("Pitch EG"));
    filter_.setBounds(rowRect("VDF"));
    vdfEg_.setBounds(rowRect("VDF EG"));
    vdaEg_.setBounds(rowRect("VDA EG"));
    mg_.setBounds(rowRect("MG"));
}

// ---- presets and combi

void KongM100Editor::refreshPresetList() {
    preset_.clear(juce::dontSendNotification);
    const auto& bank = proc_.bank();
    for (auto& row : rows_) {
        row.program.clear(juce::dontSendNotification);
        for (std::size_t i = 0; i < bank.programs().size(); ++i)
            row.program.addItem((bank.programs()[i].user ? "* " : "") + bank.programs()[i].name, static_cast<int>(i) + 1);
    }
    pullTimbres();
    if (proc_.combiMode()) {
        for (std::size_t i = 0; i < bank.combis().size(); ++i)
            preset_.addItem(bank.combis()[i].category + " / " + bank.combis()[i].name, static_cast<int>(i) + 1);
        lastPresetShown_ = proc_.combiIndex();
    } else {
        for (std::size_t i = 0; i < bank.programs().size(); ++i)
            preset_.addItem(bank.programs()[i].category + " / " + bank.programs()[i].name, static_cast<int>(i) + 1);
        lastPresetShown_ = proc_.programIndex();
    }
    if (lastPresetShown_ >= 0) preset_.setSelectedItemIndex(lastPresetShown_, juce::dontSendNotification);
    else preset_.setText("(edited)", juce::dontSendNotification);
}

void KongM100Editor::stepPreset(int delta) {
    const int n = preset_.getNumItems();
    if (n == 0) return;
    const int cur = std::max(0, preset_.getSelectedItemIndex());
    preset_.setSelectedItemIndex((cur + delta + n) % n, juce::sendNotificationSync);
}

void KongM100Editor::pullTimbres() {
    const auto& ts = proc_.timbres();
    for (std::size_t r = 0; r < ts.size(); ++r) {
        auto& row = rows_[r];
        const auto& t = ts[r];
        row.on.setToggleState(t.on, juce::dontSendNotification);
        if (t.program >= 0) row.program.setSelectedItemIndex(t.program, juce::dontSendNotification);
        else row.program.setSelectedId(0, juce::dontSendNotification);
        const int v[7] = {t.loKey, t.hiKey, t.loVel, t.hiVel, t.transpose, t.level, t.pan};
        for (std::size_t c = 0; c < 7; ++c) {
            row.values[c].setValue(v[c], juce::dontSendNotification);
            row.values[c].updateText();
        }
    }
}

void KongM100Editor::pushTimbre(int r) {
    auto& row = rows_[static_cast<std::size_t>(r)];
    m100plug::TimbreSetting t;
    t.program = row.program.getSelectedItemIndex();
    t.on = row.on.getToggleState() && t.program >= 0;
    auto v = [&](std::size_t c) { return static_cast<int>(row.values[c].getValue()); };
    t.loKey = v(0); t.hiKey = v(1); t.loVel = v(2); t.hiVel = v(3);
    t.transpose = v(4); t.level = v(5); t.pan = v(6);
    proc_.setTimbre(r, t);
}

void KongM100Editor::timerCallback() {
    const bool combi = proc_.combiMode();
    if (combi != lastCombi_) {
        lastCombi_ = combi;
        modeProgram_.setToggleState(!combi, juce::dontSendNotification);
        modeCombi_.setToggleState(combi, juce::dontSendNotification);
        refreshPresetList();
        repaint();
    }
    updateGraphs();
    updateLcd();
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

void KongM100Editor::askSave() {
    const bool combi = proc_.combiMode();
    auto* w = new juce::AlertWindow(combi ? "Save Combination" : "Save Program",
                                    "Saved to " + proc_.userPresetFolder().getFullPathName(),
                                    juce::MessageBoxIconType::NoIcon);
    w->addTextEditor("name", preset_.getText().fromLastOccurrenceOf(" / ", false, false), "Name:");
    w->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    // the dialog is its own window and can outlive the editor (the host
    // closes the plugin window while it is open): then there is nothing to save to
    juce::Component::SafePointer<KongM100Editor> self(this);
    w->enterModalState(true, juce::ModalCallbackFunction::create([self, w, combi](int result) {
        if (self == nullptr || result != 1) return;
        const auto name = w->getTextEditorContents("name");
        const auto err = combi ? self->proc_.saveCombi(name) : self->proc_.saveProgram(name);
        if (err.isNotEmpty())
            juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Save", err);
        self->refreshPresetList();
    }), true);
}

void KongM100Editor::updateGraphs() {
    const auto p = reader_.read();
    pitchEg_.set(p.pitchEg, true);
    vdfEg_.set(p.filterEg, true);
    vdaEg_.set(p.ampEg, false);
    filter_.set(p.filterMode, p.cutoff, p.resonance);
    mg_.set(p.mg.wave, p.mg.frequency);
}

void KongM100Editor::updateLcd() {
    // the parameter touched last, shown in the LCD's bottom line
    const auto& specs = m100plug::paramSpecs();
    std::vector<int> now;
    now.reserve(specs.size());
    for (const auto& sp : specs) {
        const int raw = juce::roundToInt(proc_.parameters().getRawParameterValue(sp.id)->load());
        now.push_back(sp.choices.isEmpty() ? raw : raw + sp.min);
    }
    if (lastValues_.size() == now.size())
        for (std::size_t i = 0; i < now.size(); ++i)
            if (now[i] != lastValues_[i]) {
                const auto& sp = specs[i];
                const juce::String v = sp.choices.isEmpty() ? juce::String(now[i]) : sp.choices[now[i] - sp.min];
                juce::String name = sp.name;
                if (sp.group.startsWith("FX") && (sp.id.endsWith("_a") || sp.id.endsWith("_b") || sp.id.endsWith("_c"))) {
                    const int t = now[static_cast<std::size_t>(m100plug::indexOfSpec(sp.id.upToLastOccurrenceOf("_", false, false) + "_type"))];
                    name = juce::String(std::string(m100::fx::typeInfo(t).knobs[static_cast<std::size_t>(sp.id.getLastCharacter() - 'a')]));
                }
                lastTouched_ = sp.group.toUpperCase() + "  " + name + " = " + v;
            }
    lastValues_ = std::move(now);

    const auto& bank = proc_.bank();
    juce::String top, main;
    if (proc_.combiMode()) {
        const int i = proc_.combiIndex();
        top = "COMBI  " + (i >= 0 ? "C" + juce::String(i + 1).paddedLeft('0', 3) + "  " + bank.combis()[static_cast<std::size_t>(i)].category.toUpperCase() : juce::String("---"));
        main = i >= 0 ? bank.combis()[static_cast<std::size_t>(i)].name : juce::String("Combination");
    } else {
        const int i = proc_.programIndex();
        top = "PROGRAM  " + (i >= 0 ? "P" + juce::String(i + 1).paddedLeft('0', 3) + "  " + bank.programs()[static_cast<std::size_t>(i)].category.toUpperCase() : juce::String("---"));
        main = i >= 0 ? bank.programs()[static_cast<std::size_t>(i)].name : juce::String("Init Program");
        if (i >= 0 && lastValues_ != bank.programs()[static_cast<std::size_t>(i)].values) main += " *";  // edited
    }
    lcd_.setLines(top, main, lastTouched_.isEmpty() ? juce::String("Click here for the preset list") : lastTouched_);
}

void KongM100Editor::showPresetMenu() {
    const auto& bank = proc_.bank();
    juce::PopupMenu menu;
    std::map<juce::String, juce::PopupMenu> cats;
    juce::StringArray order;
    const bool combi = proc_.combiMode();
    const int n = static_cast<int>(combi ? bank.combis().size() : bank.programs().size());
    const int current = combi ? proc_.combiIndex() : proc_.programIndex();
    for (int i = 0; i < n; ++i) {
        const auto& cat = combi ? bank.combis()[static_cast<std::size_t>(i)].category : bank.programs()[static_cast<std::size_t>(i)].category;
        const auto& name = combi ? bank.combis()[static_cast<std::size_t>(i)].name : bank.programs()[static_cast<std::size_t>(i)].name;
        order.addIfNotAlreadyThere(cat);
        cats[cat].addItem(i + 1, (combi ? "C" : "P") + juce::String(i + 1).paddedLeft('0', 3) + "  " + name, true, i == current);
    }
    for (const auto& c : order) menu.addSubMenu(c, cats[c]);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&lcd_), [this, combi](int r) {
        if (r <= 0) return;
        if (combi) { proc_.loadCombi(r - 1); pullTimbres(); }
        else proc_.loadProgram(r - 1);
        refreshPresetList();
    });
}

void KongM100Editor::updateLabel() {
    const auto n = proc_.multisoundName();
    if (proc_.multisoundMissing())
        name_.setText("User SFZ: missing - " + proc_.multisoundFile().getFileName(), juce::dontSendNotification);
    else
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
                              refreshPresetList();
                              if (!res.instrument || !res.messages.isEmpty())
                                  juce::AlertWindow::showMessageBoxAsync(
                                      res.instrument ? juce::MessageBoxIconType::InfoIcon
                                                     : juce::MessageBoxIconType::WarningIcon,
                                      "Multisound", res.messages.joinIntoString("\n").substring(0, 2000));
                          });
}
