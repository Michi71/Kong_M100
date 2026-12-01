// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#include "PluginProcessor.h"

#include "PluginEditor.h"

#include <m100/waves.h>

namespace {
// Computed once per process: every instance shares the built-in sources.
const std::vector<std::shared_ptr<const m100::Instrument>>& builtIns() {
    static const auto lib = m100::waves::builtIns();
    return lib;
}
}  // namespace

int KongM100Processor::userSlot() { return static_cast<int>(builtIns().size()); }

KongM100Processor::KongM100Processor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts_(*this, nullptr, "KongM100", m100plug::createLayout()),
      programReader_(apvts_) {
    volume_ = apvts_.getRawParameterValue("volume");
    setUser(nullptr);
}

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
        if (auto* p = apvts_.getParameter("osc1_ms")) p->setValueNotifyingHost(p->convertTo0to1(static_cast<float>(userSlot())));
    }
    return res;
}

juce::String KongM100Processor::multisoundName() const { return user_ ? juce::String(user_->name) : juce::String(); }

void KongM100Processor::resetToInit() {
    for (auto* p : getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(p)) r->setValueNotifyingHost(r->getDefaultValue());
}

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
    engine_.setProgram(programReader_.read());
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

void KongM100Processor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts_.copyState();
    state.setProperty("multisound", sfzFile_.getFullPathName(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary(*xml, destData);
}

void KongM100Processor::setStateInformation(const void* data, int sizeInBytes) {
    if (auto xml = getXmlFromBinary(data, sizeInBytes); xml && xml->hasTagName(apvts_.state.getType()))
    {
        auto state = juce::ValueTree::fromXml(*xml);
        const juce::String path = state.getProperty("multisound").toString();
        state.removeProperty("multisound", nullptr);
        apvts_.replaceState(state);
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
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new KongM100Processor(); }
