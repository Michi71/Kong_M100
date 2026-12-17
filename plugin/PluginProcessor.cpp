// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#include "PluginProcessor.h"

#include "PluginEditor.h"

#include <m100/waves.h>

#include "FactorySamples.h"

namespace {
// Computed once per process: every instance shares the built-in sources:
// the additive waves and the synth kit, then the sampled multisounds.
const std::vector<std::shared_ptr<const m100::Instrument>>& builtIns() {
    static const auto lib = [] {
        auto v = m100::waves::builtIns();
        for (const auto& s : m100plug::factorySamples()) v.push_back(s);
        return v;
    }();
    return lib;
}

bool isFxSpec(const juce::String& id) { return id.startsWith("fx") || id.startsWith("eq_"); }
}  // namespace

int KongM100Processor::userSlot() { return static_cast<int>(builtIns().size()); }

KongM100Processor::KongM100Processor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts_(*this, nullptr, "KongM100", m100plug::createLayout()),
      programReader_(apvts_) {
    volume_ = apvts_.getRawParameterValue("volume");
    playMode_ = apvts_.getRawParameterValue("play_mode");
    mpe_ = apvts_.getRawParameterValue("mpe");
    mpeBend_ = apvts_.getRawParameterValue("mpe_bend");
    bendRange_ = apvts_.getRawParameterValue("bend_range");
    limiterOn_ = apvts_.getRawParameterValue("limiter");
    setUser(nullptr);
    userFolder_ = defaultUserPresetFolder();
    reloadUserPresets();
    if (!bank().combis().empty()) {
        timbres_ = bank().combis().front().timbres;
        combiIndex_ = 0;
    }
    rebuildCombination();
    // A learned controller reaches its parameter within 10 ms. The timer only
    // runs while a controller is armed or assigned, and only between
    // prepareToPlay and releaseResources, when controllers can arrive at all:
    // an idle one would wake the host's event loop a hundred times a second
    // for nothing, and on Linux hosts built with JUCE before 2026-09
    // (pluginval 1.0.4) a busy plugin event queue can crash the host when it
    // unloads the plugin. A host releases the plugin before it unloads it, so
    // the queue is quiet by then, with or without a learned controller.
    midiLearn_.onActive = [this] { updateLearnTimer(); };
}

void KongM100Processor::updateLearnTimer() {
    const juce::ScopedLock lock(learnTimerLock_);
    if (playing_ && midiLearn_.active()) {
        if (!isTimerRunning()) startTimerHz(100);
    } else {
        stopTimer();
    }
}

void KongM100Processor::timerCallback() {
    midiLearn_.apply();
    updateLearnTimer();
}

void KongM100Processor::releaseResources() {
    follow_.store({});  // no block will say that the note has ended
    {
        const juce::ScopedLock lock(learnTimerLock_);
        playing_ = false;
    }
    updateLearnTimer();
}

// ---- library

void KongM100Processor::setUser(std::shared_ptr<const m100::Instrument> inst) {
    auto lib = builtIns();
    lib.push_back(inst);
    suspendProcessing(true);
    {
        const juce::ScopedLock lock(getCallbackLock());
        user_ = std::move(inst);
        engine_.setLibrary(std::move(lib));
    }
    suspendProcessing(false);
}

void KongM100Processor::clearUserMultisound() {
    sfzFile_ = juce::File();
    setUser(nullptr);
}

m100plug::LoadResult KongM100Processor::loadMultisound(const juce::File& sfz) {
    auto res = m100plug::loadSfz(sfz);
    if (res.instrument) {
        sfzFile_ = sfz;
        setUser(res.instrument);
        setValue(m100plug::indexOfSpec("osc1_ms"), userSlot());
        programIndex_ = -1;
    }
    return res;
}

juce::String KongM100Processor::multisoundName() const { return user_ ? juce::String(user_->name) : juce::String(); }

// ---- presets

void KongM100Processor::setValue(int specIndex, int value) {
    if (specIndex < 0) return;
    const auto& s = m100plug::paramSpecs()[static_cast<std::size_t>(specIndex)];
    if (auto* p = apvts_.getParameter(s.id)) {
        const int plain = s.choices.isEmpty() ? value : value - s.min;
        p->setValueNotifyingHost(p->convertTo0to1(static_cast<float>(plain)));
    }
}

void KongM100Processor::resetToInit() {
    const auto defaults = m100plug::defaultValues();
    for (std::size_t i = 0; i < defaults.size(); ++i) setValue(static_cast<int>(i), defaults[i]);
    programIndex_ = -1;
}

int KongM100Processor::getNumPrograms() { return std::max(1, static_cast<int>(bank().programs().size())); }

const juce::String KongM100Processor::getProgramName(int index) {
    const auto& p = bank().programs();
    return index >= 0 && index < static_cast<int>(p.size()) ? p[static_cast<std::size_t>(index)].name : juce::String("Init");
}

void KongM100Processor::loadProgram(int index) {
    const auto& p = bank().programs();
    if (index < 0 || index >= static_cast<int>(p.size())) return;
    const auto& values = p[static_cast<std::size_t>(index)].values;
    for (std::size_t i = 0; i < values.size(); ++i) setValue(static_cast<int>(i), values[i]);
    programIndex_ = index;
}

void KongM100Processor::loadCombi(int index) {
    const auto& c = bank().combis();
    if (index < 0 || index >= static_cast<int>(c.size())) return;
    const auto& preset = c[static_cast<std::size_t>(index)];
    // FX: defaults, then the combination's values
    const auto defaults = m100plug::defaultValues();
    const auto& specs = m100plug::paramSpecs();
    for (std::size_t i = 0; i < specs.size(); ++i)
        if (isFxSpec(specs[i].id)) setValue(static_cast<int>(i), defaults[i]);
    for (const auto& [id, v] : preset.fx) setValue(m100plug::indexOfSpec(id), v);
    timbres_ = preset.timbres;
    combiIndex_ = index;
    rebuildCombination();
}

void KongM100Processor::setTimbre(int i, const m100plug::TimbreSetting& t) {
    if (i < 0 || i >= m100::Combination::kTimbres) return;
    timbres_[static_cast<std::size_t>(i)] = t;
    rebuildCombination();
}

void KongM100Processor::rebuildCombination() {
    auto c = bank_.toCombination(timbres_);
    const juce::SpinLock::ScopedLockType lock(combiLock_);
    combi_ = std::move(c);
}

bool KongM100Processor::combiMode() const { return juce::roundToInt(playMode_->load()) == 1; }

void KongM100Processor::setCombiMode(bool on) {
    if (auto* p = apvts_.getParameter("play_mode")) p->setValueNotifyingHost(on ? 1.0f : 0.0f);
}

// ---- user presets

juce::File KongM100Processor::defaultUserPresetFolder() {
    return juce::File::getSpecialLocation(juce::File::userMusicDirectory).getChildFile("Kong M100").getChildFile("Presets");
}

void KongM100Processor::setUserPresetFolder(const juce::File& dir) {
    userFolder_ = dir;
    reloadUserPresets();
}

void KongM100Processor::reloadUserPresets() {
    // indices may move: remember the choices by name
    const juce::String prog = programIndex_ >= 0 ? bank_.programs()[static_cast<std::size_t>(programIndex_)].name : juce::String();
    const juce::String combi = combiIndex_ >= 0 ? bank_.combis()[static_cast<std::size_t>(combiIndex_)].name : juce::String();
    std::array<juce::String, m100::Combination::kTimbres> names;
    for (std::size_t i = 0; i < timbres_.size(); ++i)
        if (timbres_[i].program >= 0 && timbres_[i].program < static_cast<int>(bank_.programs().size()))
            names[i] = bank_.programs()[static_cast<std::size_t>(timbres_[i].program)].name;

    bank_ = m100plug::PresetBank::factory();
    if (userFolder_.isDirectory()) bank_.addFolder(userFolder_);

    programIndex_ = prog.isEmpty() ? -1 : bank_.programIndex(prog);
    combiIndex_ = combi.isEmpty() ? -1 : bank_.combiIndex(combi);
    for (std::size_t i = 0; i < timbres_.size(); ++i)
        if (names[i].isNotEmpty()) timbres_[i].program = bank_.programIndex(names[i]);
    rebuildCombination();
}

juce::File KongM100Processor::presetFile(const juce::String& prefix, const juce::String& name) const {
    juce::String slug;
    for (auto c : name.toLowerCase()) slug += juce::CharacterFunctions::isLetterOrDigit(c) ? juce::String::charToString(c) : "_";
    return userFolder_.getChildFile(prefix + "_user_" + slug + ".json");
}

// Different names can share a file name ("Pad!" and "pad?"). Saving must not
// replace another preset that way: the error text, empty when f is free or
// already holds the preset called name.
static juce::String fileTakenBy(const juce::File& f, const juce::String& name) {
    if (!f.existsAsFile()) return {};
    const auto other = juce::JSON::parse(f.loadFileAsString())["name"].toString();
    if (other.isEmpty() || other == name) return {};
    return "\"" + name + "\" would replace the file of \"" + other + "\" (" + f.getFileName() +
           "); choose another name.";
}

juce::String KongM100Processor::saveProgram(const juce::String& rawName) {
    const auto name = rawName.trim();
    if (name.isEmpty()) return "The program needs a name.";
    const int existing = bank_.programIndex(name);
    if (existing >= 0 && !bank_.programs()[static_cast<std::size_t>(existing)].user)
        return "\"" + name + "\" is a factory program; choose another name.";
    const auto& specs = m100plug::paramSpecs();
    std::vector<int> values;
    for (const auto& sp : specs) {
        const int raw = juce::roundToInt(apvts_.getRawParameterValue(sp.id)->load());
        values.push_back(sp.choices.isEmpty() ? raw : raw + sp.min);
    }
    if (!userFolder_.createDirectory()) return "Cannot create " + userFolder_.getFullPathName();
    const auto f = presetFile("p", name);
    if (const auto taken = fileTakenBy(f, name); taken.isNotEmpty()) return taken;
    if (!f.replaceWithText(m100plug::PresetBank::programJson(name, "User", values))) return "Cannot write " + f.getFullPathName();
    reloadUserPresets();
    programIndex_ = bank_.programIndex(name);
    return {};
}

juce::String KongM100Processor::saveCombi(const juce::String& rawName) {
    const auto name = rawName.trim();
    if (name.isEmpty()) return "The combination needs a name.";
    const int existing = bank_.combiIndex(name);
    if (existing >= 0 && !bank_.combis()[static_cast<std::size_t>(existing)].user)
        return "\"" + name + "\" is a factory combination; choose another name.";
    std::vector<std::pair<juce::String, int>> fx;
    for (const auto& sp : m100plug::paramSpecs())
        if (isFxSpec(sp.id)) {
            const int raw = juce::roundToInt(apvts_.getRawParameterValue(sp.id)->load());
            fx.emplace_back(sp.id, sp.choices.isEmpty() ? raw : raw + sp.min);
        }
    if (!userFolder_.createDirectory()) return "Cannot create " + userFolder_.getFullPathName();
    const auto f = presetFile("c", name);
    if (const auto taken = fileTakenBy(f, name); taken.isNotEmpty()) return taken;
    if (!f.replaceWithText(bank_.combiJson(name, "User", timbres_, fx))) return "Cannot write " + f.getFullPathName();
    reloadUserPresets();
    combiIndex_ = bank_.combiIndex(name);
    return {};
}

// ---- audio

void KongM100Processor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    engine_.prepare(sampleRate, samplesPerBlock);
    limiter_.prepare(sampleRate);
    setLatencySamples(limiter_.latency());  // the same with the limiter on or off
    {
        const juce::ScopedLock lock(learnTimerLock_);
        playing_ = true;
    }
    updateLearnTimer();
}

bool KongM100Processor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

// Without MPE every channel plays the same notes and controls. With MPE
// (lower zone), channel 1 is the master channel for global controls and
// channels 2..16 carry one note each with its own bend, pressure and slide.
void KongM100Processor::handleMidi(const juce::MidiMessage& msg) {
    const bool mpe = juce::roundToInt(mpe_->load()) == 1;
    const int ch = msg.getChannel();  // 1..16
    const bool member = mpe && ch >= 2;
    const int noteCh = member ? ch - 1 : 0;
    // A learned controller moves its parameter and keeps its own meaning (the
    // mod wheel). Not from an MPE member channel: those controllers belong to a note.
    if (msg.isController() && !member) midiLearn_.controller(msg.getControllerNumber(), msg.getControllerValue());
    if (msg.isNoteOn())
        engine_.noteOn(msg.getNoteNumber(), msg.getVelocity(), noteCh);
    else if (msg.isNoteOff())
        engine_.noteOff(msg.getNoteNumber(), mpe ? noteCh : -1);
    else if (msg.isPitchWheel()) {
        const double x = (msg.getPitchWheelValue() - 8192) / 8192.0;
        if (member) engine_.channelBend(noteCh, x * mpeBend_->load());
        else engine_.pitchBend(x * bendRange_->load());
    } else if (msg.isChannelPressure()) {
        const double v = msg.getChannelPressureValue() / 127.0;
        if (member) engine_.channelPressure(noteCh, v);
        else engine_.aftertouch(v);
    } else if (msg.isControllerOfType(74) && member) {
        engine_.channelSlide(noteCh, msg.getControllerValue() / 127.0);
    } else if (msg.isSustainPedalOn())
        engine_.sustain(true);
    else if (msg.isSustainPedalOff())
        engine_.sustain(false);
    else if (msg.isControllerOfType(1))
        engine_.modWheel(msg.getControllerValue() / 127.0);
    else if (msg.isControllerOfType(121)) {
        // Reset All Controllers: a wheel or pressure value left behind (a
        // controller unplugged, a clip cut off) must not colour every sound.
        if (member) {
            engine_.channelBend(noteCh, 0.0);
            engine_.channelPressure(noteCh, 0.0);
        } else
            engine_.resetControllers();
    } else if (msg.isAllNotesOff() || msg.isAllSoundOff())
        engine_.allNotesOff();
}

// Events take effect at their sample position: the block is rendered in
// pieces between them.
void KongM100Processor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();
    const m100::Program edit = programReader_.read();
    if (combiMode()) {
        // keep the last combination if the editor is writing a new one
        if (const juce::SpinLock::ScopedTryLockType lock(combiLock_); lock.isLocked()) audioCombi_ = combi_;
        audioCombi_.fx = edit.fx;
        engine_.setCombination(audioCombi_);
    } else {
        engine_.setProgram(edit);
    }
    // host tempo for tempo-synced wave sequences (120 without a host)
    // and the song position, for sequences locked to the bar
    double beat = -1.0;
    if (auto* head = getPlayHead()) {
        if (const auto pos = head->getPosition()) {
            if (const auto bpm = pos->getBpm()) engine_.tempo(*bpm);
            if (const auto ppq = pos->getPpqPosition(); ppq && pos->getIsPlaying()) beat = std::max(0.0, *ppq);
        }
    }
    engine_.transport(beat);
    const int n = buffer.getNumSamples();
    if (const juce::SpinLock::ScopedTryLockType lock(uiLock_); lock.isLocked() && !uiMidi_.isEmpty()) {
        midi.addEvents(uiMidi_, 0, -1, 0);  // at the block start
        uiMidi_.clear();
    }
    keyboard_.processNextMidiBuffer(midi, 0, n, true);

    float* l = buffer.getWritePointer(0);
    float* r = buffer.getWritePointer(1);
    int done = 0;
    for (const auto meta : midi) {
        const int at = std::clamp(meta.samplePosition, done, n);
        if (at > done) {
            engine_.render(l + done, r + done, at - done);
            done = at;
        }
        handleMidi(meta.getMessage());
    }
    if (n > done) engine_.render(l + done, r + done, n - done);
    follow_.store(combiMode() ? m100::Follow{} : engine_.follow());
    buffer.applyGain(volume_->load());
    // The voices add up: a chord played hard can go over full scale.
    limiter_.setOn(limiterOn_->load() > 0.5f);
    limiter_.process(l, r, n);
}

juce::AudioProcessorEditor* KongM100Processor::createEditor() { return new KongM100Editor(*this); }

// ---- state

void KongM100Processor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts_.copyState();
    state.setProperty("multisound", sfzFile_.getFullPathName(), nullptr);
    state.setProperty("program", programIndex_ >= 0 ? getProgramName(programIndex_) : juce::String(), nullptr);
    if (midiLearn_.any()) state.setProperty("midiLearn", juce::JSON::toString(midiLearn_.toVar(), true), nullptr);
    if (editorWidth_ > 0) state.setProperty("editorWidth", editorWidth_, nullptr);
    juce::ValueTree combi("Combi");
    combi.setProperty("name", combiIndex_ >= 0 ? bank().combis()[static_cast<std::size_t>(combiIndex_)].name : juce::String(), nullptr);
    for (const auto& t : timbres_) {
        juce::ValueTree tv("Timbre");
        tv.setProperty("on", t.on, nullptr);
        tv.setProperty("program", t.program >= 0 ? getProgramName(t.program) : juce::String(), nullptr);
        tv.setProperty("lokey", t.loKey, nullptr);
        tv.setProperty("hikey", t.hiKey, nullptr);
        tv.setProperty("lovel", t.loVel, nullptr);
        tv.setProperty("hivel", t.hiVel, nullptr);
        tv.setProperty("transpose", t.transpose, nullptr);
        tv.setProperty("level", t.level, nullptr);
        tv.setProperty("pan", t.pan, nullptr);
        combi.appendChild(tv, nullptr);
    }
    state.appendChild(combi, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary(*xml, destData);
}

void KongM100Processor::setStateInformation(const void* data, int sizeInBytes) {
    auto xml = getXmlFromBinary(data, sizeInBytes);
    if (!xml || !xml->hasTagName(apvts_.state.getType())) return;
    auto state = juce::ValueTree::fromXml(*xml);
    const juce::String path = state.getProperty("multisound").toString();
    const juce::String programName = state.getProperty("program").toString();
    const auto combi = state.getChildWithName("Combi");
    state.removeProperty("multisound", nullptr);
    // a state from before MIDI learn has no such property: no controllers
    midiLearn_.fromVar(juce::JSON::parse(state.getProperty("midiLearn").toString()));
    state.removeProperty("midiLearn", nullptr);
    if (const int width = state.getProperty("editorWidth", 0); width > 0) editorWidth_ = width;
    state.removeProperty("editorWidth", nullptr);
    state.removeProperty("program", nullptr);
    state.removeChild(combi, nullptr);
    apvts_.replaceState(state);
    programIndex_ = bank().programIndex(programName);

    if (combi.isValid()) {
        combiIndex_ = bank().combiIndex(combi.getProperty("name").toString());
        Timbres ts{};
        for (int i = 0; i < combi.getNumChildren() && i < m100::Combination::kTimbres; ++i) {
            const auto tv = combi.getChild(i);
            auto& t = ts[static_cast<std::size_t>(i)];
            t.program = bank().programIndex(tv.getProperty("program").toString());
            t.on = static_cast<bool>(tv.getProperty("on")) && t.program >= 0;
            t.loKey = tv.getProperty("lokey", 0);
            t.hiKey = tv.getProperty("hikey", 127);
            t.loVel = tv.getProperty("lovel", 1);
            t.hiVel = tv.getProperty("hivel", 127);
            t.transpose = tv.getProperty("transpose", 0);
            t.level = tv.getProperty("level", 99);
            t.pan = tv.getProperty("pan", 0);
        }
        timbres_ = ts;
        rebuildCombination();
    }

    if (path.isEmpty() || !juce::File::isAbsolutePath(path)) {
        clearUserMultisound();
    } else {
        auto res = m100plug::loadSfz(juce::File(path));
        if (res.instrument) {
            sfzFile_ = juce::File(path);
            setUser(res.instrument);  // keeps the saved oscillator choices
        } else {
            // the file is not here: an empty slot, not a stale sound, but the
            // path stays in the state (see multisoundMissing())
            setUser(nullptr);
            sfzFile_ = juce::File(path);
        }
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new KongM100Processor(); }
