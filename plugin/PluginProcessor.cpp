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

const m100plug::PresetBank& bank() { return m100plug::PresetBank::factory(); }

bool isFxSpec(const juce::String& id) { return id.startsWith("fx") || id.startsWith("eq_"); }
}  // namespace

int KongM100Processor::userSlot() { return static_cast<int>(builtIns().size()); }

KongM100Processor::KongM100Processor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts_(*this, nullptr, "KongM100", m100plug::createLayout()),
      programReader_(apvts_) {
    volume_ = apvts_.getRawParameterValue("volume");
    playMode_ = apvts_.getRawParameterValue("play_mode");
    setUser(nullptr);
    if (!bank().combis().empty()) {
        timbres_ = bank().combis().front().timbres;
        combiIndex_ = 0;
    }
    rebuildCombination();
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
    auto c = bank().toCombination(timbres_);
    const juce::SpinLock::ScopedLockType lock(combiLock_);
    combi_ = std::move(c);
}

bool KongM100Processor::combiMode() const { return juce::roundToInt(playMode_->load()) == 1; }

void KongM100Processor::setCombiMode(bool on) {
    if (auto* p = apvts_.getParameter("play_mode")) p->setValueNotifyingHost(on ? 1.0f : 0.0f);
}

// ---- audio

void KongM100Processor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    engine_.prepare(sampleRate, samplesPerBlock);
}

bool KongM100Processor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void KongM100Processor::handleMidi(const juce::MidiMessage& msg) {
    if (msg.isNoteOn())
        engine_.noteOn(msg.getNoteNumber(), msg.getVelocity());
    else if (msg.isNoteOff())
        engine_.noteOff(msg.getNoteNumber());
    else if (msg.isSustainPedalOn())
        engine_.sustain(true);
    else if (msg.isSustainPedalOff())
        engine_.sustain(false);
    else if (msg.isControllerOfType(1))
        engine_.modWheel(msg.getControllerValue() / 127.0);
    else if (msg.isPitchWheel())
        engine_.pitchBend((msg.getPitchWheelValue() - 8192) / 8192.0 * kBendRange);
    else if (msg.isAllNotesOff() || msg.isAllSoundOff())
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
    const int n = buffer.getNumSamples();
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
    buffer.applyGain(volume_->load());
}

juce::AudioProcessorEditor* KongM100Processor::createEditor() { return new KongM100Editor(*this); }

// ---- state

void KongM100Processor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts_.copyState();
    state.setProperty("multisound", sfzFile_.getFullPathName(), nullptr);
    state.setProperty("program", programIndex_ >= 0 ? getProgramName(programIndex_) : juce::String(), nullptr);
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
            clearUserMultisound();  // the file is gone: an empty slot, not a stale sound
        }
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new KongM100Processor(); }
