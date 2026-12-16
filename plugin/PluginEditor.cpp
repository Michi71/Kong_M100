// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#include "PluginEditor.h"

#include "Theme.h"

#include <map>

namespace {
const char* kPageNames[4] = {"Program", "Effects", "Combi", "Mod"};
const juce::StringArray kToneGroups{"Vintage", "Shaper", "Grain", "Unison", "MG 2"};

// The modulation generators keep their name from the hardware; the panel adds
// the word most people look for.
juce::String groupTitle(const juce::String& group) { return group.startsWith("MG") ? group + " (LFO)" : group; }
const char* kSectionNames[6] = {"Osc", "Filter", "Amp", "Seq", "Osc 2", "Tone"};
const char* kTimbreCols[7] = {"Lo Key", "Hi Key", "Lo Vel", "Hi Vel", "Transp", "Level", "Pan"};

// Where "M100" starts after "KONG" in the wordmark (30 px bold).
int wordGap() {
    return juce::roundToInt(juce::GlyphArrangement::getStringWidth(m100plug::uiFont(30.0f, true), "KONG")) + 8;
}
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
    setColour(juce::PopupMenu::textColourId, kText);
    setColour(juce::PopupMenu::headerTextColourId, kAccent);
    setColour(juce::TooltipWindow::backgroundColourId, kPanel);
    setColour(juce::TooltipWindow::textColourId, kText);
    setColour(juce::TooltipWindow::outlineColourId, kDim.withAlpha(0.6f));
}

// The embedded fonts for the stock components (labels, value boxes, choice
// boxes, buttons, menus).
juce::Font KongLook::getLabelFont(juce::Label& l) {
    const auto f = l.getFont();
    return m100plug::uiFont(f.getHeight(), f.isBold());
}
juce::Font KongLook::getComboBoxFont(juce::ComboBox& box) {
    return m100plug::uiFont(juce::jmin(15.0f, static_cast<float>(box.getHeight()) * 0.85f));
}
juce::Font KongLook::getPopupMenuFont() { return m100plug::uiFont(15.0f); }
juce::Component* KongLook::getParentComponentForMenuOptions(const juce::PopupMenu::Options& options) {
    if (auto* parent = options.getParentComponent()) return parent;
    auto* target = options.getTargetComponent();
    if (auto* editor = dynamic_cast<juce::AudioProcessorEditor*>(target)) return editor;
    return target != nullptr ? target->findParentComponentOfClass<juce::AudioProcessorEditor>() : nullptr;
}
juce::PopupMenu::Options KongLook::getOptionsForComboBoxPopupMenu(juce::ComboBox& box, juce::Label& label) {
    return juce::LookAndFeel_V4::getOptionsForComboBoxPopupMenu(box, label).withMaximumNumColumns(0);  // 0: up to 7
}
juce::Font KongLook::getTextButtonFont(juce::TextButton&, int buttonHeight) {
    return m100plug::uiFont(juce::jmin(15.0f, static_cast<float>(buttonHeight) * 0.6f));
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
    g.setFont(m100plug::uiFont(11.0f, true));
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
    plate_.onPaint = [this](juce::Graphics& g) { paintPlate(g); };
    addAndMakeVisible(plate_);
    for (auto* b : {&modeProgram_, &modeCombi_, &load_, &init_, &save_}) b->getProperties().set("led", true);
    lcd_.setTooltip("Choose a preset from the list");
    prev_.setTooltip("Previous preset");
    next_.setTooltip("Next preset");
    save_.setTooltip("Save the current sound as a user preset");
    load_.setTooltip("Load an SFZ multisound (WAV / AIFF / FLAC) into the user slot");
    init_.setTooltip("All program parameters back to their defaults");
    modeProgram_.setTooltip("Play and edit one program");
    modeCombi_.setTooltip("Play a combination of up to eight timbres");
    volume_.setTooltip("Volume: double click to reset, right click for MIDI learn");
    lcd_.onClick = [this] { showPresetMenu(); };
    plate_.addAndMakeVisible(lcd_);
    about_.setTooltip("About Kong M100");
    about_.setTitle("About Kong M100");
    about_.setMouseCursor(juce::MouseCursor::PointingHandCursor);
    about_.onClick = [this] { showAbout(); };
    plate_.addAndMakeVisible(about_);
    for (auto* gph : std::initializer_list<juce::Component*>{&pitchEg_, &vdfEg_, &vdaEg_, &vdf2Eg_, &vda2Eg_, &filter_, &filter2_,
                                                              &mg_, &seqLane_})
        plate_.addChildComponent(gph);
    // the names are the headings the graphs show
    pitchEg_.setName("Pitch EG");
    filter_.setName("VDF response");
    vdfEg_.setName("VDF EG");
    vdaEg_.setName("VDA EG");
    filter2_.setName("VDF 2 response");
    vdf2Eg_.setName("VDF 2 EG");
    vda2Eg_.setName("VDA 2 EG");
    mg_.setName("MG (LFO)");
    // the step lane writes to the steps' parameters, as their knobs do
    const auto laneParam = [this](int step, m100plug::SeqLane::Param which) -> juce::RangedAudioParameter* {
        if (step < 0 || step >= m100::WaveSeq::kSteps) return nullptr;
        static constexpr const char* kSuffix[] = {"_lvl", "_dur", "_xf", "_tr"};
        return proc_.parameters().getParameter("seq" + juce::String(step + 1) + kSuffix[static_cast<int>(which)]);
    };
    seqLane_.onEdit = [laneParam](int step, m100plug::SeqLane::Param which, int value) {
        if (auto* par = laneParam(step, which)) {
            const float to = par->convertTo0to1(static_cast<float>(value));
            if (!juce::exactlyEqual(par->getValue(), to)) par->setValueNotifyingHost(to);
        }
    };
    seqLane_.onGesture = [laneParam](int step, m100plug::SeqLane::Param which, bool begin) {
        if (auto* par = laneParam(step, which)) begin ? par->beginChangeGesture() : par->endChangeGesture();
    };
    // the graphs write to the parameters they show, as the knobs do
    const auto setParam = [](juce::RangedAudioParameter* par, int value) {
        if (par == nullptr) return;
        const float to = par->convertTo0to1(static_cast<float>(value));
        if (!juce::exactlyEqual(par->getValue(), to)) par->setValueNotifyingHost(to);
    };
    const auto gesture = [](juce::RangedAudioParameter* par, bool begin) {
        if (par != nullptr) begin ? par->beginChangeGesture() : par->endChangeGesture();
    };
    const auto bindEg = [this, setParam, gesture](m100plug::EgGraph& graph, const char* prefix) {
        const auto egParam = [this, prefix](m100plug::EgGraph::Param which) {
            static constexpr const char* kSuffix[] = {"_sl", "_at", "_al", "_dt", "_bl", "_st", "_sus", "_rt", "_rl"};
            return proc_.parameters().getParameter(juce::String(prefix) + kSuffix[static_cast<int>(which)]);
        };
        graph.onEdit = [egParam, setParam](m100plug::EgGraph::Param which, int value) { setParam(egParam(which), value); };
        graph.onGesture = [egParam, gesture](m100plug::EgGraph::Param which, bool begin) { gesture(egParam(which), begin); };
    };
    bindEg(pitchEg_, "pitch_eg");
    bindEg(vdfEg_, "vdf_eg");
    bindEg(vdaEg_, "vda_eg");
    bindEg(vdf2Eg_, "vdf2_eg");
    bindEg(vda2Eg_, "vda2_eg");
    const auto bindFilter = [this, setParam, gesture](m100plug::FilterGraph& graph, const char* prefix) {
        const auto filterParam = [this, prefix](m100plug::FilterGraph::Param which) {
            return proc_.parameters().getParameter(juce::String(prefix) +
                                                   (which == m100plug::FilterGraph::Param::Cutoff ? "_cutoff" : "_res"));
        };
        graph.onEdit = [filterParam, setParam](m100plug::FilterGraph::Param which, int value) {
            setParam(filterParam(which), value);
        };
        graph.onGesture = [filterParam, gesture](m100plug::FilterGraph::Param which, bool begin) {
            gesture(filterParam(which), begin);
        };
    };
    bindFilter(filter_, "vdf");
    bindFilter(filter2_, "vdf2");
    pitchWheel_.onChange = [this](double v) {
        proc_.addUiMidi(juce::MidiMessage::pitchWheel(1, juce::jlimit(0, 16383, juce::roundToInt(v * 16383.0))));
    };
    modWheel_.onChange = [this](double v) {
        proc_.addUiMidi(juce::MidiMessage::controllerEvent(1, 1, juce::roundToInt(v * 127.0)));
    };
    plate_.addAndMakeVisible(pitchWheel_);
    plate_.addAndMakeVisible(modWheel_);

    for (auto* b : {&modeProgram_, &modeCombi_}) {
        b->setClickingTogglesState(false);
        plate_.addAndMakeVisible(*b);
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
        plate_.addAndMakeVisible(c);
    keyboard_.setAvailableRange(24, 108);
    keyboard_.setColour(juce::MidiKeyboardComponent::keyDownOverlayColourId, KongLook::kAccent);

    for (int i = 0; i < 4; ++i) {
        auto& b = pageButtons_[static_cast<std::size_t>(i)];
        b.setButtonText(kPageNames[i]);
        b.setRadioGroupId(42);
        b.setClickingTogglesState(true);
        b.getProperties().set("led", true);
        // a radio button also reports the click when another one switches it off
        b.onClick = [this, i] {
            if (pageButtons_[static_cast<std::size_t>(i)].getToggleState()) showPage(static_cast<Page>(i));
        };
        plate_.addAndMakeVisible(b);
    }
    const char* sectionTips[kSections] = {"Oscillators and pitch EG", "VDF and its EG", "VDA, its EG and the MG (LFO)",
                                          "Wave sequence: OSC 1 steps through up to eight waves",
                                          "OSC 2's own filter and amp EG (Double programs, X-Mod Mix)",
                                          "The voice's character: vintage converter and more"};
    for (int i = 0; i < kSections; ++i) {
        auto& b = sectionButtons_[static_cast<std::size_t>(i)];
        b.setButtonText(kSectionNames[i]);
        b.setRadioGroupId(43);
        b.setClickingTogglesState(true);
        b.getProperties().set("led", true);
        b.setTooltip(sectionTips[i]);
        b.onClick = [this, i] {
            if (sectionButtons_[static_cast<std::size_t>(i)].getToggleState()) showSection(static_cast<Section>(i));
        };
        plate_.addAndMakeVisible(b);
    }
    sectionButtons_[0].setToggleState(true, juce::dontSendNotification);

    for (const auto& s : m100plug::paramSpecs()) {
        Control c;
        c.id = s.id;
        c.group = s.group;
        groups_.addIfNotAlreadyThere(s.group);
        c.label = std::make_unique<juce::Label>(juce::String(), s.name);
        c.label->setJustificationType(juce::Justification::centred);
        c.label->setFont(m100plug::uiFont(11.0f));
        c.label->setColour(juce::Label::textColourId, KongLook::kDim);
        plate_.addChildComponent(*c.label);
        if (!s.choices.isEmpty()) {
            auto choice = std::make_unique<m100plug::Choice>();
            choice->onContext = [this, id = s.id, target = choice.get()] { showMidiMenu(id, *target); };
            choice->setTooltip(groupTitle(s.group) + " " + s.name + ": right click for MIDI learn");
            c.combo = std::move(choice);
            // two cells when the list is long or a label would not fit one
            int longest = 0;
            const auto& texts = s.panel.isEmpty() ? s.choices : s.panel;
            for (const auto& ch : texts) longest = std::max(longest, ch.length());
            c.wide = texts.size() > 6 || longest > 4;
            c.combo->addItemList(texts, 1);
            plate_.addChildComponent(*c.combo);
            c.cAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(p.parameters(), s.id, *c.combo);
        } else {
            auto knob = std::make_unique<m100plug::Knob>(juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow);
            knob->onContext = [this, id = s.id, target = knob.get()] { showMidiMenu(id, *target); };
            knob->setTooltip(s.id == "mg_wheel"
                                 ? juce::String("How much vibrato the mod wheel adds (0: none): double click to reset, right click for MIDI learn")
                                 : groupTitle(s.group) + ": double click to reset, right click for MIDI learn");
            c.slider = std::move(knob);
            c.slider->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 40, 15);
            plate_.addChildComponent(*c.slider);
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
    volume_.onContext = [this] { showMidiMenu("volume", volume_); };
    mpeBend_.onContext = [this] { showMidiMenu("mpe_bend", mpeBend_); };
    bendRange_.onContext = [this] { showMidiMenu("bend_range", bendRange_); };
    mpeLabel_.setText("MPE", juce::dontSendNotification);
    mpeBendLabel_.setText("MPE Bend", juce::dontSendNotification);
    bendRangeLabel_.setText("Bend Range", juce::dontSendNotification);
    for (auto* l : {&mpeLabel_, &mpeBendLabel_, &bendRangeLabel_}) {
        l->setJustificationType(juce::Justification::centred);
        l->setFont(m100plug::uiFont(11.0f));
        l->setColour(juce::Label::textColourId, KongLook::kDim);
    }
    for (auto* c : std::initializer_list<juce::Component*>{&mpe_, &mpeBend_, &bendRange_, &mpeLabel_, &mpeBendLabel_, &bendRangeLabel_})
        plate_.addChildComponent(c);

    // combi rows
    for (int r = 0; r < m100::Combination::kTimbres; ++r) {
        auto& row = rows_[static_cast<std::size_t>(r)];
        row.on.setButtonText(juce::String(r + 1));
        row.on.onClick = [this, r] { pushTimbre(r); };
        plate_.addChildComponent(row.on);
        row.program.onChange = [this, r] { pushTimbre(r); };
        row.program.onShowMenu = [this, r] {
            auto& box = rows_[static_cast<std::size_t>(r)].program;
            auto menu = presetMenu(false, box.getSelectedItemIndex());
            menu.setLookAndFeel(&look_);  // it places the menu inside the editor
            menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&box),
                               [safe = juce::Component::SafePointer<juce::ComboBox>(&box)](int id) {
                                   if (safe != nullptr && id > 0) safe->setSelectedId(id, juce::sendNotificationSync);
                               });
        };
        plate_.addChildComponent(row.program);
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
            plate_.addChildComponent(s);
        }
    }
    pullTimbres();

    updateLabel();
    lastCombi_ = !proc_.combiMode();  // force the first refresh
    timerCallback();
    preset_.setVisible(false);  // the LCD opens the preset menu
    volume_.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    startTimerHz(20);
    followTimer_.tick = [this] { updateFollow(); };
    followTimer_.startTimerHz(30);
    const float knobFrom = juce::MathConstants<float>::pi * 1.25f, knobTo = juce::MathConstants<float>::pi * 2.75f;
    for (auto* s : {static_cast<juce::Slider*>(&volume_), static_cast<juce::Slider*>(&mpeBend_), static_cast<juce::Slider*>(&bendRange_)})
        s->setRotaryParameters(knobFrom, knobTo, true);
    for (auto& c : controls_)
        if (c.slider) c.slider->setRotaryParameters(knobFrom, knobTo, true);
    pageButtons_[0].setToggleState(true, juce::dontSendNotification);
    showPage(Page::Program);

    // Any size at the design's proportions, as Donald D500: the plate is scaled.
    setResizable(true, true);
    if (auto* constrainer = getConstrainer())
        constrainer->setFixedAspectRatio(static_cast<double>(kDesignWidth) / static_cast<double>(kDesignHeight));
    setResizeLimits(kMinWidth, kMinWidth * kDesignHeight / kDesignWidth, kMaxWidth, kMaxWidth * kDesignHeight / kDesignWidth);
    const int width = proc_.editorWidth() > 0 ? juce::jlimit(kMinWidth, kMaxWidth, proc_.editorWidth()) : kDesignWidth;
    setSize(width, juce::roundToInt(static_cast<double>(width) * kDesignHeight / kDesignWidth));
    sized_ = true;
}

KongM100Editor::~KongM100Editor() {
    // An open about box goes with the editor. It belongs to its modal
    // callback, so it is dismissed here, not deleted.
    if (aboutBox_ != nullptr) aboutBox_->dismiss();
    setLookAndFeel(nullptr);
}

// ---- about and MIDI learn

namespace {
// Name, version, licence and credits (packaging/CREDITS.md in short), the links as buttons.
class AboutPanel final : public juce::Component {
public:
    AboutPanel() {
        auto link = [this](const char* text, const char* url) {
            auto& b = links_.emplace_back(std::make_unique<juce::HyperlinkButton>(text, juce::URL(url)));
            b->setFont(m100plug::uiFont(12.0f, true), false, juce::Justification::centredLeft);
            b->setColour(juce::HyperlinkButton::textColourId, KongLook::kAccent);
            addAndMakeVisible(*b);
        };
        link("Project page", "https://github.com/Michi71/Kong_M100");
        link("JUCE", "https://juce.com");
        link("MuseScore_General", "https://ftp.osuosl.org/pub/musescore/soundfont/MuseScore_General/");
        setSize(440, 418);
    }

    void paint(juce::Graphics& g) override {
        g.setFont(m100plug::uiFont(30.0f, true));
        g.setColour(KongLook::kText);
        g.drawText("KONG", 24, 16, 100, 36, juce::Justification::centredLeft);
        g.setColour(KongLook::kAccent);
        g.drawText("M100", 24 + wordGap(), 16, 100, 36, juce::Justification::centredLeft);
        g.setFont(m100plug::uiFont(9.5f, true));
        g.setColour(KongLook::kDim);
        g.drawText(juce::String(juce::CharPointer_UTF8("SAMPLE & SYNTHESIS WORKSTATION  \xc2\xb7  v")) + VERSION, 25, 54, 390, 14,
                   juce::Justification::centredLeft);
        paragraph(g, "A ROM-free sample-and-synthesis synthesizer: Single, Double and Drum programs, combinations "
                     "of up to eight timbres, two effect processors and a modulation matrix.",
                  80, 34);
        heading(g, "LICENCE", 126);
        paragraph(g, juce::String(juce::CharPointer_UTF8(
                         "AGPL-3.0-or-later. \xc2\xa9 2026 Michi71. An independent project, not affiliated with or "
                         "endorsed by Korg Inc.")),
                  144, 34);
        heading(g, "CREDITS", 190);
        paragraph(g, "Factory samples: cut from MuseScore_General.sf2 (MIT). FluidR3 by Frank Wen, mono conversion by "
                     "Michael Cowgill, adaptation by S. Christian Collins, temple blocks by Ethan Winer, drumline "
                     "cymbals by Michael Schorsch.",
                  208, 50);
        paragraph(g, "Built with JUCE (AGPLv3), clap-juce-extensions and the CLAP SDK (MIT), the VST3 SDK (MIT) and "
                     "the Pamplejuce CMake helpers (MIT).",
                  264, 34);
        paragraph(g, "Fonts: Roboto Condensed by Google (Apache License 2.0), Roboto Mono by The Roboto Mono Project "
                     "Authors (SIL Open Font License 1.1).",
                  302, 34);
        heading(g, "MIDI LEARN", 346);
        paragraph(g, "Right click a knob or a choice box, choose MIDI learn and move a controller.", 364, 18);
    }

    void resized() override {
        int x = 24;
        for (auto& b : links_) {
            b->setSize(10, 22);
            b->changeWidthToFitText();
            b->setTopLeftPosition(x, getHeight() - 32);
            x += b->getWidth() + 16;
        }
    }

private:
    void heading(juce::Graphics& g, const juce::String& t, int y) {
        g.setColour(KongLook::kAccent);
        g.setFont(m100plug::uiFont(10.0f, true));
        g.drawText(t, 24, y, 200, 12, juce::Justification::centredLeft);
    }
    void paragraph(juce::Graphics& g, const juce::String& t, int y, int h) {
        g.setColour(KongLook::kText);
        g.setFont(m100plug::uiFont(12.0f));
        g.drawFittedText(t, juce::Rectangle<int>(24, y, getWidth() - 48, h), juce::Justification::topLeft, 4, 1.0f);
    }

    std::vector<std::unique_ptr<juce::HyperlinkButton>> links_;
};
}  // namespace

void KongLook::drawCallOutBoxBackground(juce::CallOutBox&, juce::Graphics& g, const juce::Path& path, juce::Image&) {
    g.setColour(kPanel);
    g.fillPath(path);
    g.setColour(kDim.withAlpha(0.6f));
    g.strokePath(path, juce::PathStrokeType(1.0f));
}

void KongM100Editor::showAbout() {
    // Inside the editor: its look, and closed with it.
    if (aboutBox_ != nullptr) return;
    aboutBox_ = &juce::CallOutBox::launchAsynchronously(std::make_unique<AboutPanel>(),
                                                        getLocalArea(&about_, about_.getLocalBounds()), this);
}

void KongM100Editor::showMidiMenu(const juce::String& id, juce::Component& target) {
    auto* param = proc_.parameters().getParameter(id);
    if (param == nullptr) return;
    auto& learn = proc_.midiLearn();
    const int cc = learn.controllerOf(id);
    const bool armed = learn.learning() == id;
    juce::PopupMenu menu;
    menu.setLookAndFeel(&look_);
    menu.addSectionHeader(param->getName(64) + (cc >= 0 ? "  (CC " + juce::String(cc) + ")" : juce::String()));
    menu.addItem(1, armed ? "Cancel MIDI learn" : "MIDI learn");
    menu.addItem(2, cc >= 0 ? "Remove CC " + juce::String(cc) : juce::String("Remove controller"), cc >= 0);
    menu.addSeparator();
    menu.addItem(3, "Remove all controllers", learn.any());
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&target),
                       [safe = juce::Component::SafePointer<KongM100Editor>(this), id, armed](int result) {
                           if (safe == nullptr) return;
                           auto& l = safe->proc_.midiLearn();
                           if (result == 1) l.learn(armed ? juce::String() : id);
                           else if (result == 2) l.clear(id);
                           else if (result == 3) l.clearAll();
                           safe->updateLcd();
                       });
}

bool KongM100Editor::isGroupOnPage(const juce::String& group, Page p) const {
    const bool fx = group.startsWith("FX") || group == "Master";
    const bool mod = group.startsWith("Mod");
    switch (p) {
        case Page::Effects: return fx;
        case Page::Mod: return mod;
        case Page::Program: return !fx && !mod && sectionOf(group) == section_;
        case Page::Combi: return false;
    }
    return false;
}

KongM100Editor::Section KongM100Editor::sectionOf(const juce::String& group) {
    if (group.startsWith("VDF 2") || group.startsWith("VDA 2")) return Section::Osc2;
    if (kToneGroups.contains(group)) return Section::Tone;
    if (group.startsWith("VDF")) return Section::Filter;
    if (group.startsWith("VDA") || group == "MG") return Section::Amp;
    if (group == "Wave Seq" || group.startsWith("Seq ")) return Section::Seq;
    return Section::Osc;
}

void KongM100Editor::showSection(Section s) {
    section_ = s;
    sectionButtons_[static_cast<std::size_t>(s)].setToggleState(true, juce::dontSendNotification);
    showPage(page_);
}

bool KongM100Editor::showsParameter(const juce::String& id) const {
    for (const auto& c : controls_)
        if (c.id == id) return isGroupOnPage(c.group, page_);
    return false;
}

juce::Rectangle<int> KongM100Editor::parameterBounds(const juce::String& id) {
    for (const auto& c : controls_) {
        if (c.id != id || !isGroupOnPage(c.group, page_)) continue;
        auto r = c.label->getBounds();
        if (c.slider) r = r.getUnion(c.slider->getBounds());
        if (c.combo) r = r.getUnion(c.combo->getBounds());
        return getLocalArea(&plate_, r);
    }
    return {};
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
    const bool prog = p == Page::Program;
    for (auto& b : sectionButtons_) b.setVisible(prog);
    pitchEg_.setVisible(prog && section_ == Section::Osc);
    filter_.setVisible(prog && section_ == Section::Filter);
    vdfEg_.setVisible(prog && section_ == Section::Filter);
    vdaEg_.setVisible(prog && section_ == Section::Amp);
    for (auto* g : std::initializer_list<juce::Component*>{&filter2_, &vdf2Eg_, &vda2Eg_})
        g->setVisible(prog && section_ == Section::Osc2);
    mg_.setVisible(prog && section_ == Section::Amp);
    seqLane_.setVisible(prog && section_ == Section::Seq);
    for (auto& row : rows_) {
        row.on.setVisible(p == Page::Combi);
        row.program.setVisible(p == Page::Combi);
        for (auto& s : row.values) s.setVisible(p == Page::Combi);
    }
    layout();
    repaint();
}

void KongM100Editor::paint(juce::Graphics& g) { g.fillAll(KongLook::kBack); }

// The plate keeps its design size and is scaled to the window, centred.
void KongM100Editor::resized() {
    if (sized_) proc_.setEditorWidth(getWidth());
    const float scale = juce::jmin(static_cast<float>(getWidth()) / static_cast<float>(kDesignWidth),
                                   static_cast<float>(getHeight()) / static_cast<float>(kDesignHeight));
    plate_.setTransform(juce::AffineTransform::scale(scale).translated(
        (static_cast<float>(getWidth()) - static_cast<float>(kDesignWidth) * scale) * 0.5f,
        (static_cast<float>(getHeight()) - static_cast<float>(kDesignHeight) * scale) * 0.5f));
    plate_.setBounds(0, 0, kDesignWidth, kDesignHeight);
    layout();
}

void KongM100Editor::paintPlate(juce::Graphics& g) {
    g.fillAll(KongLook::kBack);
    // top plate: brushed graphite with a fine grain
    const auto plate = juce::Rectangle<float>(0, 0, static_cast<float>(kDesignWidth), kHeader - 6.0f);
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
    g.setFont(m100plug::uiFont(30.0f, true));
    g.drawText("KONG", 16, 14, 100, 34, juce::Justification::centredLeft);
    g.setColour(KongLook::kAccent);
    g.drawText("M100", 16 + wordGap(), 14, 90, 34, juce::Justification::centredLeft);
    g.setFont(m100plug::uiFont(9.5f, true));
    g.setColour(KongLook::kDim);
    g.drawText("SAMPLE & SYNTHESIS WORKSTATION", 17, 46, 190, 14, juce::Justification::centredLeft);
    g.drawText("v" VERSION, 17, 60, 100, 12, juce::Justification::centredLeft);
    g.drawText("VOLUME", kDesignWidth - 86, 74, 70, 12, juce::Justification::centred);
    // wheel well next to the keyboard
    m100plug::drawPanel(g, juce::Rectangle<float>(8, static_cast<float>(kDesignHeight - kKeys - 8),
                                                  kWheels - 4.0f, static_cast<float>(kKeys)), KongLook::kPanel);

    if (page_ == Page::Combi) {
        const int top = kHeader + 6;
        g.setColour(KongLook::kPanel);
        g.fillRoundedRectangle(8.0f, static_cast<float>(top), static_cast<float>(kDesignWidth - 16),
                               static_cast<float>(26 + m100::Combination::kTimbres * kTimbreRow + 8), 6.0f);
        g.setColour(KongLook::kAccent);
        g.setFont(m100plug::uiFont(12.0f, true));
        g.drawText("Timbre", 18, top + 4, 70, 18, juce::Justification::centredLeft);
        g.drawText("Program", 80, top + 4, 200, 18, juce::Justification::centredLeft);
        for (int c = 0; c < 7; ++c)
            g.drawText(kTimbreCols[c], 270 + c * 78, top + 4, 74, 18, juce::Justification::centred);
        g.setColour(KongLook::kDim);
        g.setFont(m100plug::uiFont(12.0f));
        g.drawFittedText(proc_.combiMode() ? "Playing this combination. Its effects are on the Effects page."
                                           : "Switch to COMBI to play this combination.",
                         18, top + 26 + m100::Combination::kTimbres * kTimbreRow + 20, kDesignWidth - 36, 20,
                         juce::Justification::centredLeft, 1);
        return;
    }
    if (page_ == Page::Mod) {
        const int y = kHeader + 4 * kRow;
        g.setColour(KongLook::kPanel);
        g.fillRoundedRectangle(8.0f, static_cast<float>(y + 3), static_cast<float>(kDesignWidth - 16), kRow - 6.0f, 6.0f);
        g.setColour(KongLook::kAccent);
        g.setFont(m100plug::uiFont(12.0f, true));
        g.drawText("PLAY", 16, y, kGroupLabel - 12, kRow, juce::Justification::centredLeft);
    }
    int row = 0;
    for (const auto& gname : groups_) {
        if (!isGroupOnPage(gname, page_)) continue;
        const int y = rowsTop() + row * rowHeight();
        m100plug::drawPanel(g, juce::Rectangle<float>(8.0f, static_cast<float>(y + 3), static_cast<float>(kDesignWidth - 16),
                                                      static_cast<float>(rowHeight()) - 6.0f),
                            KongLook::kPanel);
        g.setColour(KongLook::kAccent);
        g.setFont(m100plug::uiFont(12.0f, true));
        g.drawText(groupTitle(gname).toUpperCase(), 16, y, kGroupLabel - 12, rowHeight(), juce::Justification::centredLeft);
        ++row;
    }
}

void KongM100Editor::layout() {
    lcd_.setBounds(214, 10, 400, 76);
    about_.setBounds(12, 10, 196, 66);
    modeProgram_.setBounds(626, 12, 104, 26);
    modeCombi_.setBounds(626, 46, 104, 26);
    prev_.setBounds(736, 12, 44, 26);
    next_.setBounds(784, 12, 44, 26);
    save_.setBounds(736, 46, 92, 26);
    preset_.setBounds(0, 0, 1, 1);
    volume_.setBounds(kDesignWidth - 80, 8, 60, 64);
    load_.setBounds(16, 92, 110, 24);
    init_.setBounds(130, 92, 70, 24);
    name_.setBounds(214, 92, 300, 24);
    for (int i = 0; i < 4; ++i)
        pageButtons_[static_cast<std::size_t>(i)].setBounds(kDesignWidth - 4 * 96 - 12 + i * 96, 92, 92, 24);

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
        const int y = rowsTop() + rowOf[static_cast<std::size_t>(gi)] * rowHeight() + 6;
        c.label->setBounds(x, y, c.wide ? 2 * kCell : kCell, 14);
        if (c.slider) c.slider->setBounds(x + 6, y + 14, kCell - 12, rowHeight() - 24);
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
    pitchWheel_.setBounds(14, kDesignHeight - kKeys - 4, 30, kKeys - 8);
    modWheel_.setBounds(46, kDesignHeight - kKeys - 4, 30, kKeys - 8);
    keyboard_.setBounds(8 + kWheels, kDesignHeight - kKeys - 8, kDesignWidth - 16 - kWheels, kKeys);
    keyboard_.setKeyWidth(static_cast<float>(keyboard_.getWidth()) / 50.0f);  // C1..C8: 50 white keys

    for (int i = 0; i < kSections; ++i)
        sectionButtons_[static_cast<std::size_t>(i)].setBounds(8 + i * 96, kHeader + 2, 92, 24);

    // the graphs of the section fill the room under its rows
    if (page_ == Page::Program) {
        const int graphTop = rowsTop() + rows * kRow + 5;
        const juce::Rectangle<int> strip(8, graphTop, kDesignWidth - 16, kHeader + kRows * kRow - 5 - graphTop);
        const auto left = strip.withWidth((strip.getWidth() - 8) / 2);
        const auto right = strip.withTrimmedLeft(left.getWidth() + 8);
        pitchEg_.setBounds(strip);
        filter_.setBounds(left);
        vdfEg_.setBounds(right);
        vdaEg_.setBounds(left);
        mg_.setBounds(right);
        // OSC 2: its filter and both its envelopes, a third each
        const int third = (strip.getWidth() - 16) / 3;
        filter2_.setBounds(strip.withWidth(third));
        vdf2Eg_.setBounds(strip.withTrimmedLeft(third + 8).withWidth(third));
        vda2Eg_.setBounds(strip.withTrimmedLeft(2 * (third + 8)));
        // the step lane: beside the controls of the sequence's own row
        const int gi = groups_.indexOf("Wave Seq");
        if (gi >= 0 && rowOf[static_cast<std::size_t>(gi)] >= 0) {
            const int x = kGroupLabel + used[static_cast<std::size_t>(gi)] * kCell + 10;
            seqLane_.setBounds(x, rowsTop() + rowOf[static_cast<std::size_t>(gi)] * rowHeight() + 8, kDesignWidth - 18 - x,
                               rowHeight() - 16);
        }
    }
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
    filter2_.set(p.osc2Tone.filterMode, p.osc2Tone.cutoff, p.osc2Tone.resonance);
    vdf2Eg_.set(p.osc2Tone.filterEg, true);
    vda2Eg_.set(p.osc2Tone.ampEg, false);
    // dimmed while OSC 2 goes through OSC 1's filter and amplifier
    for (auto* g : std::initializer_list<juce::Component*>{&filter2_, &vdf2Eg_, &vda2Eg_})
        g->setAlpha(p.osc2Tone.own ? 1.0f : 0.35f);
    mg_.set(p.mg.wave, p.mg.frequency);
    seqLane_.set(p.seq);
    osc2Own_ = p.osc2Tone.own;
}

void KongM100Editor::updateFollow() {
    const auto f = proc_.follow();
    pitchEg_.follow(f.active ? &f.pitch : nullptr);
    vdfEg_.follow(f.active ? &f.filter : nullptr);
    vdaEg_.follow(f.active ? &f.amp : nullptr);
    filter_.follow(f.active ? f.cutoffHz : 0.0f);
    seqLane_.follow(f.active ? f.seqStep : -1, f.seqProgress);
    // OSC 2's graphs only while it has a filter and an amplifier of its own
    const bool two = f.active && f.osc2 && osc2Own_;
    vdf2Eg_.follow(two ? &f.filter2 : nullptr);
    vda2Eg_.follow(two ? &f.amp2 : nullptr);
    filter2_.follow(two ? f.cutoffHz2 : 0.0f);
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
    juce::String bottom = lastTouched_.isEmpty() ? juce::String("Click here for the preset list") : lastTouched_;
    // an armed parameter waits for its controller
    if (const auto id = proc_.midiLearn().learning(); id.isNotEmpty())
        if (auto* p = proc_.parameters().getParameter(id)) bottom = "MIDI LEARN: move a controller for " + p->getName(32);
    lcd_.setLines(top, main, bottom);
}

juce::PopupMenu KongM100Editor::presetMenu(bool combi, int current) const {
    const auto& bank = proc_.bank();
    std::map<juce::String, juce::PopupMenu> cats;
    juce::StringArray order;
    juce::String currentCat;  // its submenu is ticked
    const int n = static_cast<int>(combi ? bank.combis().size() : bank.programs().size());
    for (int i = 0; i < n; ++i) {
        const auto& cat = combi ? bank.combis()[static_cast<std::size_t>(i)].category : bank.programs()[static_cast<std::size_t>(i)].category;
        const auto& name = combi ? bank.combis()[static_cast<std::size_t>(i)].name : bank.programs()[static_cast<std::size_t>(i)].name;
        order.addIfNotAlreadyThere(cat);
        if (i == current) currentCat = cat;
        cats[cat].addItem(i + 1, (combi ? "C" : "P") + juce::String(i + 1).paddedLeft('0', 3) + "  " + name, true, i == current);
    }
    juce::PopupMenu menu;
    for (const auto& c : order) menu.addSubMenu(c, cats[c], true, nullptr, current >= 0 && c == currentCat);
    return menu;
}

void KongM100Editor::showPresetMenu() {
    const bool combi = proc_.combiMode();
    auto menu = presetMenu(combi, combi ? proc_.combiIndex() : proc_.programIndex());
    menu.setLookAndFeel(&look_);  // it places the menu inside the editor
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
