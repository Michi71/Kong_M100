// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#include "SfzLoader.h"

#include <map>
#include <optional>

#include <m100/sfz.h>

namespace m100plug {

namespace {

constexpr double kMaxSeconds = 60.0;

std::optional<m100::SampleData> readSample(juce::AudioFormatManager& fm, const juce::File& f, juce::String& err) {
    std::unique_ptr<juce::AudioFormatReader> reader(fm.createReaderFor(f));
    if (!reader) { err = "cannot read " + f.getFullPathName(); return std::nullopt; }
    if (reader->lengthInSamples <= 0 || static_cast<double>(reader->lengthInSamples) > reader->sampleRate * kMaxSeconds) {
        err = "empty or too long: " + f.getFileName();
        return std::nullopt;
    }
    const int n = static_cast<int>(reader->lengthInSamples);
    const int ch = static_cast<int>(reader->numChannels);
    juce::AudioBuffer<float> buf(ch, n);
    reader->read(&buf, 0, n, 0, true, ch > 1);

    m100::SampleData s;
    s.id = f.getFileName().toStdString();
    s.rate = reader->sampleRate;
    s.data.resize(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i) {
        float v = 0.0f;
        for (int c = 0; c < ch; ++c) v += buf.getSample(c, i);
        s.data[static_cast<std::size_t>(i)] = v / static_cast<float>(ch);
    }
    const auto& meta = reader->metadataValues;
    if (meta.containsKey("Loop0Start") && meta.containsKey("Loop0End")) {
        s.loopStart = meta["Loop0Start"].getIntValue();
        s.loopEnd = meta["Loop0End"].getIntValue() + 1;  // inclusive in the file
    }
    return s;
}

}  // namespace

LoadResult loadSfz(const juce::File& sfzFile) {
    LoadResult res;
    if (!sfzFile.existsAsFile()) {
        res.messages.add("file not found: " + sfzFile.getFullPathName());
        return res;
    }
    const auto parsed = m100::sfz::parse(sfzFile.loadFileAsString().toStdString());
    for (const auto& w : parsed.warnings) res.messages.add(w);

    juce::AudioFormatManager fm;
    fm.registerBasicFormats();

    auto inst = std::make_shared<m100::Instrument>();
    inst->name = sfzFile.getFileNameWithoutExtension().toStdString();
    // a sample used by several regions with different loop settings is
    // prepared once per setting
    std::map<std::string, int> cache;

    for (const auto& r : parsed.regions) {
        const juce::File wav = sfzFile.getParentDirectory().getChildFile(juce::String(r.sample));
        const std::string cacheKey = wav.getFullPathName().toStdString() + "|" +
                                     std::to_string(r.loopStart.value_or(-1)) + "|" +
                                     std::to_string(r.loopEnd.value_or(-1));
        int index;
        if (auto it = cache.find(cacheKey); it != cache.end()) {
            index = it->second;
        } else {
            juce::String err;
            auto s = readSample(fm, wav, err);
            if (!s) { res.messages.add(err); continue; }
            if (r.loopStart && r.loopEnd) {
                s->loopStart = *r.loopStart;
                s->loopEnd = *r.loopEnd + 1;
            }
            if (!s->looped()) { s->loopStart = s->loopEnd = -1; }
            index = static_cast<int>(inst->samples.size());
            inst->samples.emplace_back(std::move(*s));
            cache[cacheKey] = index;
        }
        m100::Zone z;
        z.sample = index;
        z.loKey = r.loKey;
        z.hiKey = r.hiKey;
        z.loVel = r.loVel;
        z.hiVel = r.hiVel;
        z.rootKey = static_cast<float>(r.keyCenter);
        z.tuneCents = r.tuneCents;
        z.gainDb = r.volumeDb;
        z.pan = r.pan;
        using LM = m100::sfz::Region::LoopMode;
        z.loop = !(r.loopMode == LM::NoLoop || r.loopMode == LM::OneShot);
        inst->zones.push_back(z);
    }
    if (inst->zones.empty()) {
        res.messages.add("no playable regions in " + sfzFile.getFileName());
        return res;
    }
    res.instrument = std::move(inst);
    return res;
}

}  // namespace m100plug
