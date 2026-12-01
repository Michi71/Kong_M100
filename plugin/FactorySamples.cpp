// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#include "FactorySamples.h"

#include <SampleData.h>

#include <juce_core/juce_core.h>

#include "SfzLoader.h"

namespace m100plug {

namespace {

struct Entry {
    std::string id, name;
};

// the embedded file with this original name, or nullptr
const char* resource(const juce::String& file, int& size) {
    for (int i = 0; i < SampleData::namedResourceListSize; ++i)
        if (file == SampleData::originalFilenames[i]) return SampleData::getNamedResource(SampleData::namedResourceList[i], size);
    size = 0;
    return nullptr;
}

const std::vector<Entry>& entries() {
    static const std::vector<Entry> list = [] {
        std::vector<Entry> v;
        int size = 0;
        if (const char* m = resource("manifest.json", size)) {
            const auto root = juce::JSON::parse(juce::String::fromUTF8(m, size));
            if (const auto* ms = root["multisounds"].getArray())
                for (const auto& e : *ms) v.push_back({e["id"].toString().toStdString(), e["name"].toString().toStdString()});
        }
        return v;
    }();
    return list;
}

}  // namespace

const std::vector<std::string>& factorySampleNames() {
    static const std::vector<std::string> names = [] {
        std::vector<std::string> v;
        for (const auto& e : entries()) v.push_back(e.name);
        return v;
    }();
    return names;
}

const std::vector<std::shared_ptr<const m100::Instrument>>& factorySamples() {
    static const std::vector<std::shared_ptr<const m100::Instrument>> list = [] {
        std::vector<std::shared_ptr<const m100::Instrument>> v;
        const auto opener = [](const juce::String& path) -> std::unique_ptr<juce::InputStream> {
            int size = 0;
            const char* d = resource(path, size);
            if (!d) return nullptr;
            return std::make_unique<juce::MemoryInputStream>(d, static_cast<size_t>(size), false);
        };
        for (const auto& e : entries()) {
            int size = 0;
            const char* sfz = resource(juce::String(e.id) + ".sfz", size);
            std::shared_ptr<const m100::Instrument> inst;
            if (sfz) {
                auto res = loadSfzText(juce::String(e.name), juce::String::fromUTF8(sfz, size), opener);
                jassert(res.instrument != nullptr);
                inst = res.instrument;
            }
            v.push_back(inst);  // a missing one stays an empty slot, keeping the order
        }
        return v;
    }();
    return list;
}

}  // namespace m100plug
