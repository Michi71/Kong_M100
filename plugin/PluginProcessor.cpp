// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#include "PluginProcessor.h"

#include "PluginEditor.h"

#include <m100/waves.h>

KongM100Processor::KongM100Processor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts_(*this, nullptr, "KongM100", createLayout()) {
    volume_ = apvts_.getRawParameterValue("volume");
    useInitSound();
}

void KongM100Processor::swapInstrument(std::shared_ptr<const m100::Instrument> inst) {
    suspendProcessing(true);
    {
        const juce::ScopedLock lock(getCallbackLock());
        instrument_ = inst;
        engine_.setInstrument(std::move(inst));
    }
    suspendProcessing(false);
}

void KongM100Processor::useInitSound() {
    sfzFile_ = juce::File();
    swapInstrument(m100::waves::initInstrument());
}

m100plug::LoadResult KongM100Processor::loadMultisound(const juce::File& sfz) {
    auto res = m100plug::loadSfz(sfz);
    if (res.instrument) {
        sfzFile_ = sfz;
        swapInstrument(res.instrument);
    }
    return res;
}

juce::String KongM100Processor::multisoundName() const {
    return instrument_ ? juce::String(instrument_->name) : juce::String();
}

juce::AudioProcessorValueTreeState::ParameterLayout KongM100Processor::createLayout() {
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"volume", 1}, "Volume", juce::NormalisableRange<float>(0.0f, 1.0f), 0.8f));
    return layout;
}

void KongM100Processor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    engine_.prepare(sampleRate, samplesPerBlock);
}

bool KongM100Processor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void KongM100Processor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    for (const auto meta : midi) {
        const auto msg = meta.getMessage();
        if (msg.isNoteOn())
            engine_.noteOn(msg.getNoteNumber(), msg.getVelocity());
        else if (msg.isNoteOff())
            engine_.noteOff(msg.getNoteNumber());
        else if (msg.isSustainPedalOn())
            engine_.sustain(true);
        else if (msg.isSustainPedalOff())
            engine_.sustain(false);
        else if (msg.isPitchWheel())
            engine_.pitchBend((msg.getPitchWheelValue() - 8192) / 8192.0 * kBendRange);
        else if (msg.isAllNotesOff() || msg.isAllSoundOff())
            engine_.allNotesOff();
    }

    engine_.render(buffer.getWritePointer(0), buffer.getWritePointer(1), buffer.getNumSamples());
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
        if (path.isEmpty())
            useInitSound();
        else if (juce::File::isAbsolutePath(path) && !loadMultisound(juce::File(path)).instrument)
            useInitSound();  // the file is gone: fall back rather than keep a stale sound
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new KongM100Processor(); }
