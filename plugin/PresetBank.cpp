// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#include "PresetBank.h"

#include <PresetData.h>

#include "Parameters.h"

namespace m100plug {

bool valueFor(int specIndex, const juce::var& v, int& out) {
    if (specIndex < 0) return false;
    const auto& s = paramSpecs()[static_cast<std::size_t>(specIndex)];
    if (v.isString()) {
        const int i = s.choices.indexOf(v.toString());
        if (i < 0) return false;
        out = s.min + i;
        return true;
    }
    if (!v.isInt() && !v.isInt64() && !v.isDouble()) return false;
    out = juce::jlimit(s.min, s.max, static_cast<int>(v));
    return true;
}

bool PresetBank::add(const juce::String& json, juce::String& error) {
    const auto root = juce::JSON::parse(json);
    if (!root.isObject() || static_cast<int>(root["format"]) != 1) {
        error = "not a format-1 preset";
        return false;
    }
    const juce::String type = root["type"];
    const juce::String name = root["name"];
    if (name.isEmpty()) { error = "preset without name"; return false; }

    if (type == "program") {
        ProgramPreset p;
        p.name = name;
        p.category = root["category"];
        p.values = defaultValues();
        if (auto* params = root["params"].getDynamicObject()) {
            for (const auto& kv : params->getProperties()) {
                const int idx = indexOfSpec(kv.name.toString());
                int value = 0;
                if (!valueFor(idx, kv.value, value)) {
                    error = name + ": bad value for " + kv.name.toString();
                    return false;
                }
                p.values[static_cast<std::size_t>(idx)] = value;
            }
        }
        programs_.push_back(std::move(p));
        return true;
    }
    if (type == "combi") {
        CombiPreset c;
        c.name = name;
        c.category = root["category"];
        const auto* timbres = root["timbres"].getArray();
        if (!timbres || timbres->size() > m100::Combination::kTimbres) { error = name + ": bad timbres"; return false; }
        for (int i = 0; i < timbres->size(); ++i) {
            const auto& t = timbres->getReference(i);
            auto& s = c.timbres[static_cast<std::size_t>(i)];
            s.program = programIndex(t["program"]);
            if (s.program < 0) { error = name + ": unknown program " + t["program"].toString(); return false; }
            s.on = true;
            s.loKey = t.getProperty("lokey", 0);
            s.hiKey = t.getProperty("hikey", 127);
            s.loVel = t.getProperty("lovel", 1);
            s.hiVel = t.getProperty("hivel", 127);
            s.transpose = t.getProperty("transpose", 0);
            s.level = t.getProperty("level", 99);
            s.pan = t.getProperty("pan", 0);
        }
        if (auto* fx = root["fx"].getDynamicObject())
            for (const auto& kv : fx->getProperties()) {
                const int idx = indexOfSpec(kv.name.toString());
                int value = 0;
                if (!valueFor(idx, kv.value, value)) { error = name + ": bad fx value " + kv.name.toString(); return false; }
                c.fx.emplace_back(kv.name.toString(), value);
            }
        combis_.push_back(std::move(c));
        return true;
    }
    error = name + ": unknown type " + type;
    return false;
}

int PresetBank::programIndex(const juce::String& name) const {
    for (std::size_t i = 0; i < programs_.size(); ++i)
        if (programs_[i].name == name) return static_cast<int>(i);
    return -1;
}

int PresetBank::combiIndex(const juce::String& name) const {
    for (std::size_t i = 0; i < combis_.size(); ++i)
        if (combis_[i].name == name) return static_cast<int>(i);
    return -1;
}

m100::Combination PresetBank::toCombination(const std::array<TimbreSetting, m100::Combination::kTimbres>& ts) const {
    m100::Combination c;
    for (std::size_t i = 0; i < ts.size(); ++i) {
        const auto& s = ts[i];
        auto& t = c.timbres[i];
        t.on = s.on && s.program >= 0 && s.program < static_cast<int>(programs_.size());
        if (!t.on) continue;
        t.program = programFromValues(programs_[static_cast<std::size_t>(s.program)].values);
        t.loKey = s.loKey; t.hiKey = s.hiKey; t.loVel = s.loVel; t.hiVel = s.hiVel;
        t.transpose = s.transpose; t.level = s.level; t.pan = s.pan;
    }
    return c;
}

const PresetBank& PresetBank::factory() {
    static const PresetBank bank = [] {
        PresetBank b;
        // programs first (combinations refer to them), each list in file-name order
        std::vector<std::pair<juce::String, juce::String>> files;
        for (int i = 0; i < PresetData::namedResourceListSize; ++i) {
            int size = 0;
            const char* data = PresetData::getNamedResource(PresetData::namedResourceList[i], size);
            files.emplace_back(PresetData::originalFilenames[i], juce::String::fromUTF8(data, size));
        }
        std::sort(files.begin(), files.end(), [](auto& a, auto& c) {
            const bool pa = a.first.startsWith("p"), pc = c.first.startsWith("p");
            return pa != pc ? pa : a.first < c.first;
        });
        for (auto& [file, text] : files) {
            juce::String err;
            if (!b.add(text, err)) DBG("preset " << file << ": " << err);
            jassert(err.isEmpty());
        }
        return b;
    }();
    return bank;
}

}  // namespace m100plug
