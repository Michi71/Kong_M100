// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#include "Parameters.h"

#include <m100/waves.h>

#include "FactorySamples.h"

namespace m100plug {

namespace {

const juce::StringArray kModes{"Classic", "LP 24", "LP 12", "Band", "High"};
const juce::StringArray kWaves{"Triangle", "Saw Up", "Saw Down", "Square", "Sine", "S&H"};
const juce::StringArray kOctaves{"16'", "8'", "4'"};
const juce::StringArray kModes3{"Single", "Double", "Drum"};

juce::StringArray multisoundNames() {
    juce::StringArray a;
    for (const auto& n : m100::waves::builtInNames()) a.add(n);
    for (const auto& n : factorySampleNames()) a.add(n);
    a.add("User SFZ");
    return a;
}

// EG parameters: prefix_xx; levels bipolar unless amp
void addEg(std::vector<ParamSpec>& v, const char* p, const char* group, bool bipolar, const m100::EgParams& d) {
    const int lo = bipolar ? -99 : 0;
    auto id = [p](const char* s) { return juce::String(p) + "_" + s; };
    if (bipolar) v.push_back({id("sl"), "Start Level", group, lo, 99, d.startLevel, {}});
    v.push_back({id("at"), "Attack Time", group, 0, 99, d.attackTime, {}});
    v.push_back({id("al"), "Attack Level", group, lo, 99, d.attackLevel, {}});
    v.push_back({id("dt"), "Decay Time", group, 0, 99, d.decayTime, {}});
    v.push_back({id("bl"), "Break Level", group, lo, 99, d.breakLevel, {}});
    v.push_back({id("st"), "Slope Time", group, 0, 99, d.slopeTime, {}});
    v.push_back({id("sus"), "Sustain Level", group, lo, 99, d.sustainLevel, {}});
    v.push_back({id("rt"), "Release Time", group, 0, 99, d.releaseTime, {}});
    if (bipolar) v.push_back({id("rl"), "Release Level", group, lo, 99, d.releaseLevel, {}});
    v.push_back({id("loop"), "Loop", group, 0, 1, static_cast<int>(d.loop), juce::StringArray{"Off", "On"}});
}

std::vector<ParamSpec> build() {
    const m100::Program d;
    std::vector<ParamSpec> v;
    const auto ms = multisoundNames();
    const int msMax = ms.size() - 1;
    v.push_back({"osc_mode", "Mode", "Oscillator", 0, 2, static_cast<int>(d.mode), kModes3});
    v.push_back({"osc1_ms", "Multisound", "Oscillator", 0, msMax, 1, ms});  // Soft Saw
    v.push_back({"osc1_octave", "Octave", "Oscillator", -1, 1, d.osc1.octave, kOctaves});
    v.push_back({"osc1_level", "Level", "Oscillator", 0, 99, d.osc1.level, {}});
    v.push_back({"osc_tune", "Tune", "Oscillator", -50, 50, d.tuneCents, {}});
    v.push_back({"osc2_ms", "Multisound", "OSC 2", 0, msMax, d.osc2.multisound, ms});
    v.push_back({"osc2_octave", "Octave", "OSC 2", -1, 1, d.osc2.octave, kOctaves});
    v.push_back({"osc2_level", "Level", "OSC 2", 0, 99, d.osc2.level, {}});
    v.push_back({"osc2_interval", "Interval", "OSC 2", -12, 12, d.osc2Interval, {}});
    v.push_back({"osc2_detune", "Detune", "OSC 2", -50, 50, d.osc2Detune, {}});
    v.push_back({"osc2_delay", "Delay", "OSC 2", 0, 99, d.osc2Delay, {}});
    v.push_back({"osc_xmod", "X-Mod", "OSC 2", 0, 3, static_cast<int>(d.xmodMode), juce::StringArray{"Mix", "Ring", "PM", "Sync"}});
    v.push_back({"osc_xmod_depth", "X-Mod Depth", "OSC 2", 0, 99, d.xmodDepth, {}});
    // wave sequence (its own section of the Program page): three steps a row
    v.push_back({"seq_on", "Sequence", "Wave Seq", 0, 1, static_cast<int>(d.seq.on), juce::StringArray{"Off", "On"}});
    v.push_back({"seq_steps", "Steps", "Wave Seq", 1, m100::WaveSeq::kSteps, d.seq.steps, {}});
    v.push_back({"seq_mode", "Direction", "Wave Seq", 0, 2, static_cast<int>(d.seq.mode),
                 juce::StringArray{"Forward", "Ping-Pong", "Once"}});
    v.push_back({"seq_sync", "Time", "Wave Seq", 0, 1, static_cast<int>(d.seq.sync), juce::StringArray{"Free", "Tempo 1/16"},
                 juce::StringArray{"Free", "1/16"}});
    v.push_back({"seq_triplet", "Feel", "Wave Seq", 0, 1, static_cast<int>(d.seq.triplet), juce::StringArray{"Straight", "Triplet"},
                 juce::StringArray{"Even", "Trip"}});
    v.push_back({"seq_lock", "Bar Lock", "Wave Seq", 0, 1, static_cast<int>(d.seq.lock), juce::StringArray{"Off", "On"}});
    for (int k = 1; k <= m100::WaveSeq::kSteps; ++k) {
        const juce::String pre = "seq" + juce::String(k) + "_", n = juce::String(k) + " ";
        const int first = (k - 1) / 2 * 2 + 1;
        const juce::String grp = "Seq " + juce::String(first) + "-" + juce::String(first + 1);
        const auto& st = d.seq.step[static_cast<std::size_t>(k - 1)];
        v.push_back({pre + "ms", n + "Wave", grp, 0, msMax, juce::jmin(k, msMax), ms});  // a different wave each
        v.push_back({pre + "dur", n + "Time", grp, 0, 99, st.duration, {}});
        v.push_back({pre + "xf", n + "X-Fade", grp, 0, 99, st.xfade, {}});
        v.push_back({pre + "tr", n + "Transp", grp, -24, 24, st.transpose, {}});
        v.push_back({pre + "lvl", n + "Level", grp, 0, 99, st.level, {}});
    }
    v.push_back({"pitch_eg_int", "EG Intensity", "Pitch EG", -99, 99, d.pitchEgIntensity, {}});
    addEg(v, "pitch_eg", "Pitch EG", true, d.pitchEg);
    v.push_back({"vdf_mode", "Mode", "VDF", 0, 4, static_cast<int>(d.filterMode), kModes});
    v.push_back({"vdf_cutoff", "Cutoff", "VDF", 0, 99, d.cutoff, {}});
    v.push_back({"vdf_res", "Resonance", "VDF", 0, 99, d.resonance, {}});
    v.push_back({"vdf_kbd", "Kbd Track", "VDF", -99, 99, d.filterKbdTrack, {}});
    v.push_back({"vdf_eg_int", "EG Intensity", "VDF", -99, 99, d.filterEgIntensity, {}});
    v.push_back({"vdf_vel", "Velocity", "VDF", -99, 99, d.filterVelocity, {}});
    addEg(v, "vdf_eg", "VDF EG", true, d.filterEg);
    v.push_back({"vda_level", "Level", "VDA", 0, 99, d.level, {}});
    v.push_back({"vda_vel", "Velocity", "VDA", 0, 99, d.ampVelocity, {}});
    v.push_back({"vda_kbd", "Kbd Track", "VDA", -99, 99, d.ampKbdTrack, {}});
    addEg(v, "vda_eg", "VDA EG", false, d.ampEg);
    // OSC 2's own filter and amp EG (the section "Osc 2")
    v.push_back({"osc2_own", "VDF / VDA", "VDF 2", 0, 1, static_cast<int>(d.osc2Tone.own), juce::StringArray{"As OSC 1", "Own"}});
    v.push_back({"vdf2_mode", "Mode", "VDF 2", 0, 4, static_cast<int>(d.osc2Tone.filterMode), kModes});
    v.push_back({"vdf2_cutoff", "Cutoff", "VDF 2", 0, 99, d.osc2Tone.cutoff, {}});
    v.push_back({"vdf2_res", "Resonance", "VDF 2", 0, 99, d.osc2Tone.resonance, {}});
    v.push_back({"vdf2_eg_int", "EG Intensity", "VDF 2", -99, 99, d.osc2Tone.filterEgIntensity, {}});
    addEg(v, "vdf2_eg", "VDF 2 EG", true, d.osc2Tone.filterEg);
    addEg(v, "vda2_eg", "VDA 2 EG", false, d.osc2Tone.ampEg);
    // the section "Tone"
    v.push_back({"vint_bits", "Bits", "Vintage", 0, 7, 0,
                 juce::StringArray{"Off", "16", "14", "12", "10", "8", "6", "4"}});
    v.push_back({"vint_rate", "Rate", "Vintage", 0, 99, d.vintage.rate, {}});
    v.push_back({"vint_noise", "Noise", "Vintage", 0, 99, d.vintage.noise, {}});
    v.push_back({"shp_drive", "Drive", "Shaper", 0, 99, d.shaper.drive, {}});
    v.push_back({"shp_comb", "Comb", "Shaper", -99, 99, d.shaper.comb, {}});
    v.push_back({"shp_comb_tune", "Comb Tune", "Shaper", -24, 24, d.shaper.combTune, {}});
    v.push_back({"shp_formant", "Formant", "Shaper", 0, 99, d.shaper.formant, {}});
    v.push_back({"shp_vowel", "Vowel", "Shaper", 0, 99, d.shaper.vowel, {}});
    v.push_back({"grain_on", "Grains", "Grain", 0, 1, static_cast<int>(d.grain.on), juce::StringArray{"Off", "On"}});
    v.push_back({"grain_pos", "Position", "Grain", 0, 99, d.grain.position, {}});
    v.push_back({"grain_size", "Size", "Grain", 0, 99, d.grain.size, {}});
    v.push_back({"grain_spray", "Spray", "Grain", 0, 99, d.grain.spray, {}});
    v.push_back({"uni_voices", "Voices", "Unison", 1, 4, d.unison, {}});
    v.push_back({"uni_detune", "Detune", "Unison", 0, 99, d.unisonDetune, {}});
    v.push_back({"uni_spread", "Spread", "Unison", 0, 99, d.unisonSpread, {}});
    v.push_back({"drift", "Drift", "Unison", 0, 99, d.drift, {}});
    v.push_back({"mg2_wave", "Wave", "MG 2", 0, 5, static_cast<int>(d.mg2.wave), kWaves});
    v.push_back({"mg2_freq", "Frequency", "MG 2", 0, 99, d.mg2.frequency, {}});
    v.push_back({"mg2_delay", "Delay", "MG 2", 0, 99, d.mg2.delay, {}});
    v.push_back({"mg_wave", "Wave", "MG", 0, 5, static_cast<int>(d.mg.wave), kWaves});
    v.push_back({"mg_freq", "Frequency", "MG", 0, 99, d.mg.frequency, {}});
    v.push_back({"mg_delay", "Delay", "MG", 0, 99, d.mg.delay, {}});
    v.push_back({"mg_pitch", "Pitch Int", "MG", 0, 99, d.mgPitch, {}});
    v.push_back({"mg_vdf", "VDF Int", "MG", 0, 99, d.mgFilter, {}});
    v.push_back({"mg_wheel", "Wheel > Pitch", "MG", 0, 99, d.modWheelPitch, {}});
    const juce::StringArray sources{"-", "Pitch EG", "VDF EG", "VDA EG", "MG", "Velocity", "Key",
                                    "Mod Wheel", "Aftertouch", "Pressure", "Slide", "Random", "MG 2"};
    const juce::StringArray dests{"-", "Pitch", "Cutoff", "Resonance", "Level", "Pan", "MG Rate",
                                  "X-Mod Depth", "OSC 2 Level", "Seq Rate", "Grain Pos", "Drive", "Vowel",
                                  "FX 1 Balance", "FX 2 Balance", "FX 1 A", "FX 2 A"};
    for (int k = 1; k <= m100::ModMatrix::kSlots; ++k) {
        const juce::String pre = "mod" + juce::String(k) + "_";
        const int first = (k - 1) / 2 * 2 + 1;  // two slots per row
        const juce::String grp = "Mod " + juce::String(first) + "-" + juce::String(first + 1);
        v.push_back({pre + "src", juce::String(k) + " Source", grp, 0, m100::kModSources - 1, 0, sources});
        v.push_back({pre + "dst", juce::String(k) + " Dest", grp, 0, m100::kModDests - 1, 0, dests});
        v.push_back({pre + "amt", juce::String(k) + " Amount", grp, -99, 99, 0, {}});
    }
    juce::StringArray fxNames;
    for (const auto& t : m100::fx::kTypes) fxNames.add(juce::String(std::string(t.name)));
    // plugin defaults: a medium hall on FX 1
    const int fxDef[2][5] = {{1, 45, 8, 40, 22}, {0, 50, 30, 40, 30}};
    for (int k = 0; k < 2; ++k) {
        const juce::String pre = "fx" + juce::String(k + 1) + "_";
        const juce::String grp = "FX " + juce::String(k + 1);
        v.push_back({pre + "type", "Type", grp, 0, m100::fx::kTypeCount - 1, fxDef[k][0], fxNames});
        v.push_back({pre + "a", "A", grp, 0, 99, fxDef[k][1], {}});
        v.push_back({pre + "b", "B", grp, 0, 99, fxDef[k][2], {}});
        v.push_back({pre + "c", "C", grp, 0, 99, fxDef[k][3], {}});
        v.push_back({pre + "bal", "Balance", grp, 0, 100, fxDef[k][4], {}});
    }
    v.push_back({"fx_routing", "Routing", "Master", 0, 1, 0, juce::StringArray{"Serial", "Parallel"}});
    v.push_back({"eq_low", "EQ Low", "Master", -12, 12, 0, {}});
    v.push_back({"eq_high", "EQ High", "Master", -12, 12, 0, {}});
    return v;
}

}  // namespace

const std::vector<ParamSpec>& paramSpecs() {
    static const std::vector<ParamSpec> specs = build();
    return specs;
}

juce::AudioProcessorValueTreeState::ParameterLayout createLayout() {
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"volume", 1}, "Volume", juce::NormalisableRange<float>(0.0f, 1.0f), 0.8f));
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"play_mode", 1}, "Play Mode",
                                                            juce::StringArray{"Program", "Combi"}, 0));
    // performance settings, not part of a program
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"mpe", 1}, "MPE",
                                                            juce::StringArray{"Off", "On"}, 0));
    layout.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"mpe_bend", 1}, "MPE Bend Range", 1, 96, 48));
    layout.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"bend_range", 1}, "Bend Range", 1, 24, 2));
    // A lookahead limiter at -1 dBFS after the volume, so that chords played hard do not clip.
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"limiter", 1}, "Safety Limiter",
                                                            juce::StringArray{"Off", "On"}, 1));
    for (const auto& s : paramSpecs()) {
        const juce::String name = s.group + " " + s.name;
        if (!s.choices.isEmpty())
            layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{s.id, 1}, name, s.choices,
                                                                    s.def - s.min));
        else
            layout.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{s.id, 1}, name, s.min, s.max, s.def));
    }
    return layout;
}

ProgramReader::ProgramReader(juce::AudioProcessorValueTreeState& s) : values_(paramSpecs().size(), 0) {
    for (const auto& p : paramSpecs()) v_.push_back(s.getRawParameterValue(p.id));
}

m100::Program ProgramReader::read() const noexcept {
    // raw values: int params give their value, choice params their index
    const auto& specs = paramSpecs();
    for (std::size_t i = 0; i < specs.size(); ++i) {
        const int raw = juce::roundToInt(v_[i]->load());
        values_[i] = specs[i].choices.isEmpty() ? raw : raw + specs[i].min;
    }
    return programFromValues(values_);
}

std::vector<int> defaultValues() {
    std::vector<int> v;
    for (const auto& s : paramSpecs()) v.push_back(s.def);
    return v;
}

int indexOfSpec(const juce::String& id) {
    const auto& specs = paramSpecs();
    for (std::size_t i = 0; i < specs.size(); ++i)
        if (specs[i].id == id) return static_cast<int>(i);
    return -1;
}

m100::Program programFromValues(const std::vector<int>& values) noexcept {
    m100::Program p;
    std::size_t i = 0;
    const auto& specs = paramSpecs();
    auto next = [&]() {
        const auto& s = specs[i];
        return juce::jlimit(s.min, s.max, values[i++]);
    };
    auto eg = [&](m100::EgParams& e, bool bipolar) {
        if (bipolar) e.startLevel = next();
        e.attackTime = next();
        e.attackLevel = next();
        e.decayTime = next();
        e.breakLevel = next();
        e.slopeTime = next();
        e.sustainLevel = next();
        e.releaseTime = next();
        if (bipolar) e.releaseLevel = next();
        else { e.startLevel = 0; e.releaseLevel = 0; }
        e.loop = next() != 0;
    };
    p.mode = static_cast<m100::OscMode>(next());
    p.osc1.multisound = next();
    p.osc1.octave = next();
    p.osc1.level = next();
    p.tuneCents = next();
    p.osc2.multisound = next();
    p.osc2.octave = next();
    p.osc2.level = next();
    p.osc2Interval = next();
    p.osc2Detune = next();
    p.osc2Delay = next();
    p.xmodMode = static_cast<m100::XmodMode>(next());
    p.xmodDepth = next();
    p.seq.on = next() == 1;
    p.seq.steps = next();
    p.seq.mode = static_cast<m100::SeqMode>(next());
    p.seq.sync = next() == 1;
    p.seq.triplet = next() == 1;
    p.seq.lock = next() == 1;
    for (auto& st : p.seq.step) {
        st.multisound = next();
        st.duration = next();
        st.xfade = next();
        st.transpose = next();
        st.level = next();
    }
    p.pitchEgIntensity = next();
    eg(p.pitchEg, true);
    p.filterMode = static_cast<m100::FilterMode>(next());
    p.cutoff = next();
    p.resonance = next();
    p.filterKbdTrack = next();
    p.filterEgIntensity = next();
    p.filterVelocity = next();
    eg(p.filterEg, true);
    p.level = next();
    p.ampVelocity = next();
    p.ampKbdTrack = next();
    eg(p.ampEg, false);
    p.osc2Tone.own = next() == 1;
    p.osc2Tone.filterMode = static_cast<m100::FilterMode>(next());
    p.osc2Tone.cutoff = next();
    p.osc2Tone.resonance = next();
    p.osc2Tone.filterEgIntensity = next();
    eg(p.osc2Tone.filterEg, true);
    eg(p.osc2Tone.ampEg, false);
    {
        const int bits[8] = {0, 16, 14, 12, 10, 8, 6, 4};
        p.vintage.bits = bits[juce::jlimit(0, 7, next())];
    }
    p.vintage.rate = next();
    p.vintage.noise = next();
    p.shaper.drive = next();
    p.shaper.comb = next();
    p.shaper.combTune = next();
    p.shaper.formant = next();
    p.shaper.vowel = next();
    p.grain.on = next() != 0;
    p.grain.position = next();
    p.grain.size = next();
    p.grain.spray = next();
    p.unison = next();
    p.unisonDetune = next();
    p.unisonSpread = next();
    p.drift = next();
    p.mg2.wave = static_cast<m100::MgWave>(next());
    p.mg2.frequency = next();
    p.mg2.delay = next();
    p.mg.wave = static_cast<m100::MgWave>(next());
    p.mg.frequency = next();
    p.mg.delay = next();
    p.mgPitch = next();
    p.mgFilter = next();
    p.modWheelPitch = next();
    for (auto& m : p.mod.slot) {
        m.source = static_cast<m100::ModSource>(next());
        m.dest = static_cast<m100::ModDest>(next());
        m.amount = next();
    }
    for (auto& slot : p.fx.slot) {
        slot.type = next();
        slot.a = next();
        slot.b = next();
        slot.c = next();
        slot.balance = next();
    }
    p.fx.parallel = next() == 1;
    p.fx.eqLow = next();
    p.fx.eqHigh = next();
    jassert(i == specs.size());
    return p;
}

}  // namespace m100plug
