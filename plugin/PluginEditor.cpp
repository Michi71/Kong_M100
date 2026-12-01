// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#include "PluginEditor.h"

namespace {
const char* kPageNames[4] = {"Program", "Effects", "Combi", "Mod"};
const char* kTimbreCols[7] = {"Lo Key", "Hi Key", "Lo Vel", "Hi Vel", "Transp", "Level", "Pan"};
}  // namespace

// ---- look

const juce::Colour KongLook::kBack{0xff15171b};
const juce::Colour KongLook::kPanel{0xff23272e};
const juce::Colour KongLook::kAccent{0xffe8a33d};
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

// ---- editor

KongM100Editor::KongM100Editor(KongM100Processor& p)
    : AudioProcessorEditor(p),
      proc_(p),
      volumeAttachment_(p.parameters(), "volume", volume_),
      keyboard_(p.keyboardState(), juce::MidiKeyboardComponent::horizontalKeyboard) {
    setLookAndFeel(&look_);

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
            c.wide = s.choices.size() > 6;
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
    startTimerHz(10);
    setSize(kGroupLabel + 10 * kCell + 24, kHeader + 8 * kRow + kKeys + 20);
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
    g.setColour(KongLook::kText);
    g.setFont(juce::FontOptions(26.0f, juce::Font::bold));
    g.drawText("KONG", 14, 8, 90, 30, juce::Justification::centredLeft);
    g.setColour(KongLook::kAccent);
    g.drawText("M100", 90, 8, 90, 30, juce::Justification::centredLeft);
    g.setFont(juce::FontOptions(10.0f));
    g.setColour(KongLook::kDim);
    g.drawText("v" VERSION, 14, 36, 100, 14, juce::Justification::centredLeft);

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
        g.setColour(KongLook::kPanel);
        g.fillRoundedRectangle(8.0f, static_cast<float>(y + 3), static_cast<float>(getWidth() - 16), kRow - 6.0f, 6.0f);
        g.setColour(KongLook::kAccent);
        g.setFont(juce::FontOptions(12.0f, juce::Font::bold));
        g.drawText(gname.toUpperCase(), 16, y, kGroupLabel - 12, kRow, juce::Justification::centredLeft);
        ++row;
    }
}

void KongM100Editor::resized() {
    modeProgram_.setBounds(190, 12, 84, 26);
    modeCombi_.setBounds(276, 12, 70, 26);
    prev_.setBounds(358, 12, 26, 26);
    preset_.setBounds(386, 12, 220, 26);
    next_.setBounds(608, 12, 26, 26);
    volume_.setBounds(getWidth() - 140, 12, 124, 26);
    load_.setBounds(190, 50, 100, 24);
    init_.setBounds(294, 50, 52, 24);
    next_.setBounds(608, 12, 26, 26);
    save_.setBounds(640, 12, 60, 26);
    name_.setBounds(354, 50, 200, 24);
    for (int i = 0; i < 4; ++i)
        pageButtons_[static_cast<std::size_t>(i)].setBounds(getWidth() - 4 * 78 - 12 + i * 78, 50, 76, 24);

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
    keyboard_.setBounds(8, getHeight() - kKeys - 8, getWidth() - 16, kKeys);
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
        modeProgram_.setColour(juce::TextButton::buttonColourId, combi ? KongLook::kPanel : KongLook::kAccent);
        modeProgram_.setColour(juce::TextButton::textColourOffId, combi ? KongLook::kText : KongLook::kBack);
        modeCombi_.setColour(juce::TextButton::buttonColourId, combi ? KongLook::kAccent : KongLook::kPanel);
        modeCombi_.setColour(juce::TextButton::textColourOffId, combi ? KongLook::kBack : KongLook::kText);
        refreshPresetList();
        repaint();
    }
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
    w->enterModalState(true, juce::ModalCallbackFunction::create([this, w, combi](int result) {
        if (result != 1) return;
        const auto name = w->getTextEditorContents("name");
        const auto err = combi ? proc_.saveCombi(name) : proc_.saveProgram(name);
        if (err.isNotEmpty())
            juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Save", err);
        refreshPresetList();
    }), true);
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
                              refreshPresetList();
                              if (!res.instrument || !res.messages.isEmpty())
                                  juce::AlertWindow::showMessageBoxAsync(
                                      res.instrument ? juce::MessageBoxIconType::InfoIcon
                                                     : juce::MessageBoxIconType::WarningIcon,
                                      "Multisound", res.messages.joinIntoString("\n").substring(0, 2000));
                          });
}
