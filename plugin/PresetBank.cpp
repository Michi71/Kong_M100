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

bool PresetBank::add(const juce::String& json, juce::String& error, bool user) {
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
        p.user = user;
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
        c.user = user;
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

juce::StringArray PresetBank::addFolder(const juce::File& dir) {
    juce::StringArray rejected;
    auto files = dir.findChildFiles(juce::File::findFiles, false, "*.json");
    std::sort(files.begin(), files.end(), [](const juce::File& a, const juce::File& b) {
        const bool pa = a.getFileName().startsWith("p"), pb = b.getFileName().startsWith("p");
        return pa != pb ? pa : a.getFileName() < b.getFileName();
    });
    for (const auto& f : files) {
        juce::String err;
        if (!add(f.loadFileAsString(), err, true)) rejected.add(f.getFileName() + ": " + err);
    }
    return rejected;
}

namespace {
juce::var valueVar(int specIndex, int value) {
    const auto& s = paramSpecs()[static_cast<std::size_t>(specIndex)];
    if (!s.choices.isEmpty()) return s.choices[value - s.min];
    return value;
}
}  // namespace

juce::String PresetBank::programJson(const juce::String& name, const juce::String& category,
                                     const std::vector<int>& values) {
    auto* root = new juce::DynamicObject();
    root->setProperty("format", 1);
    root->setProperty("type", "program");
    root->setProperty("name", name);
    root->setProperty("category", category);
    auto* params = new juce::DynamicObject();
    const auto& specs = paramSpecs();
    for (std::size_t i = 0; i < specs.size() && i < values.size(); ++i)
        params->setProperty(specs[i].id, valueVar(static_cast<int>(i), values[i]));
    root->setProperty("params", juce::var(params));
    return juce::JSON::toString(juce::var(root));
}

juce::String PresetBank::combiJson(const juce::String& name, const juce::String& category,
                                   const std::array<TimbreSetting, m100::Combination::kTimbres>& timbres,
                                   const std::vector<std::pair<juce::String, int>>& fx) const {
    auto* root = new juce::DynamicObject();
    root->setProperty("format", 1);
    root->setProperty("type", "combi");
    root->setProperty("name", name);
    root->setProperty("category", category);
    juce::Array<juce::var> ts;
    for (const auto& t : timbres) {
        if (!t.on || t.program < 0 || t.program >= static_cast<int>(programs_.size())) continue;
        auto* o = new juce::DynamicObject();
        o->setProperty("program", programs_[static_cast<std::size_t>(t.program)].name);
        o->setProperty("lokey", t.loKey);
        o->setProperty("hikey", t.hiKey);
        o->setProperty("lovel", t.loVel);
        o->setProperty("hivel", t.hiVel);
        o->setProperty("transpose", t.transpose);
        o->setProperty("level", t.level);
        o->setProperty("pan", t.pan);
        ts.add(juce::var(o));
    }
    root->setProperty("timbres", ts);
    auto* f = new juce::DynamicObject();
    for (const auto& [id, v] : fx) f->setProperty(id, valueVar(indexOfSpec(id), v));
    root->setProperty("fx", juce::var(f));
    return juce::JSON::toString(juce::var(root));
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
