// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// The feature video's sound and pictures: a MIDI file played through the
// plugin, the editor drawn once per video frame. Rendered offline, so sound
// and pictures are in step by construction. Hidden; run it as
//
//   M100_VIDEO_MIDI=video/score.mid M100_VIDEO_AUTOMATION=video/score.automation.txt \
//       M100_VIDEO_DIR=video/frames Builds/Tests "[.video]"
//
// It writes into M100_VIDEO_DIR:
//   f00000.png ...   the editor, one picture per frame
//   audio.wav        the sound, 48 kHz, 24 bit
//   controls.txt     where every control and graph is ("id x y w h", in
//                    picture pixels; "editor" is the whole picture)
//
// The automation file has lines "seconds id value" ('#' starts a comment):
//   program <name>   a factory program        combi <name>   a combination
//   page <0..3>      Program, Effects, Combi, Mod
//   section <0..5>   Osc, Filter, Amp, Seq, OSC 2, Tone (shows the Program page)
//   gain <dB>        the level of what follows (to balance the scenes)
//   <parameter id> <value in the parameter's own unit>
// tools/video/make_video_midi.py writes both files, tools/video/make_video.py
// makes the video of the result. M100_VIDEO_FPS (30), M100_VIDEO_SCALE (1.5)
// and M100_VIDEO_PICTURES=0 (sound only) are optional.
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <map>
#include <vector>

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>

#include "PanelComponents.h"
#include "Parameters.h"
#include "PluginEditor.h"
#include "PluginProcessor.h"

namespace {

struct Point {
    double seconds;
    juce::String id;
    juce::String value;
};

std::vector<Point> readAutomation(const juce::File& file) {
    std::vector<Point> points;
    juce::StringArray lines;
    file.readLines(lines);
    for (auto line : lines) {
        line = line.upToFirstOccurrenceOf("#", false, false).trim();
        if (line.isEmpty()) continue;
        const auto seconds = line.upToFirstOccurrenceOf(" ", false, false);
        const auto rest = line.fromFirstOccurrenceOf(" ", false, false).trim();
        const auto id = rest.upToFirstOccurrenceOf(" ", false, false);
        const auto value = rest.fromFirstOccurrenceOf(" ", false, false).trim();
        REQUIRE(value.isNotEmpty());
        points.push_back({seconds.getDoubleValue(), id, value});
    }
    std::stable_sort(points.begin(), points.end(), [](const Point& a, const Point& b) { return a.seconds < b.seconds; });
    return points;
}

// The graphs shown below `c`, by name, with their bounds in the editor.
void collectGraphs(juce::Component& c, juce::Component& editor, std::map<juce::String, juce::Rectangle<int>>& out) {
    for (auto* child : c.getChildren()) {
        if (!child->isVisible()) continue;  // (isShowing needs a window on screen)
        juce::String name;
        if (dynamic_cast<m100plug::SeqLane*>(child) != nullptr) name = "Step lane";
        else if (dynamic_cast<m100plug::EgGraph*>(child) != nullptr || dynamic_cast<m100plug::FilterGraph*>(child) != nullptr ||
                 dynamic_cast<m100plug::MgGraph*>(child) != nullptr)
            name = child->getName();
        if (name.isNotEmpty()) out["graph:" + name.replaceCharacter(' ', '_')] = editor.getLocalArea(child, child->getLocalBounds());
        collectGraphs(*child, editor, out);
    }
}

}  // namespace

TEST_CASE("Render a MIDI file as sound and pictures of the editor", "[.video]") {
    const auto env = [](const char* name) { return juce::SystemStats::getEnvironmentVariable(name, {}); };
    if (env("M100_VIDEO_MIDI").isEmpty() || env("M100_VIDEO_DIR").isEmpty()) SKIP("set M100_VIDEO_MIDI and M100_VIDEO_DIR");
    juce::ScopedJuceInitialiser_GUI juceInit;
    const auto cwd = juce::File::getCurrentWorkingDirectory();
    const juce::File dir = cwd.getChildFile(env("M100_VIDEO_DIR"));
    REQUIRE(dir.createDirectory());
    const int fps = juce::jlimit(1, 120, env("M100_VIDEO_FPS").isEmpty() ? 30 : env("M100_VIDEO_FPS").getIntValue());
    const float scale = juce::jlimit(0.25f, 4.0f, env("M100_VIDEO_SCALE").isEmpty() ? 1.5f : env("M100_VIDEO_SCALE").getFloatValue());
    const bool pictures = env("M100_VIDEO_PICTURES") != "0";

    juce::MidiFile file;
    {
        juce::FileInputStream in(cwd.getChildFile(env("M100_VIDEO_MIDI")));
        REQUIRE(in.openedOk());
        REQUIRE(file.readFrom(in));
    }
    file.convertTimestampTicksToSeconds();
    juce::MidiMessageSequence seq;
    for (int t = 0; t < file.getNumTracks(); ++t) seq.addSequence(*file.getTrack(t), 0.0);
    seq.sort();
    std::vector<Point> automation;
    if (env("M100_VIDEO_AUTOMATION").isNotEmpty()) {
        const auto f = cwd.getChildFile(env("M100_VIDEO_AUTOMATION"));
        REQUIRE(f.existsAsFile());
        automation = readAutomation(f);
    }

    constexpr double rate = 48000.0;
    const int perFrame = static_cast<int>(rate) / fps;
    REQUIRE(perFrame * fps == static_cast<int>(rate));
    KongM100Processor proc;
    proc.setPlayConfigDetails(0, 2, rate, perFrame);
    proc.prepareToPlay(rate, perFrame);
    std::unique_ptr<juce::AudioProcessorEditor> base(proc.createEditorAndMakeActive());
    auto* editor = dynamic_cast<KongM100Editor*>(base.get());
    REQUIRE(editor != nullptr);

    // Where every control and graph sits, page by page and section by section.
    std::map<juce::String, juce::Rectangle<int>> controls;
    const auto collect = [&] {
        for (const auto& spec : m100plug::paramSpecs()) {
            const auto r = editor->parameterBounds(spec.id);
            if (!r.isEmpty() && controls.count(spec.id) == 0) controls[spec.id] = r;
        }
        collectGraphs(*editor, *editor, controls);
    };
    for (int s = 0; s < KongM100Editor::kSections; ++s) {
        editor->showPage(KongM100Editor::Page::Program);
        editor->showSection(static_cast<KongM100Editor::Section>(s));
        collect();
    }
    for (auto page : {KongM100Editor::Page::Effects, KongM100Editor::Page::Combi, KongM100Editor::Page::Mod}) {
        editor->showPage(page);
        collect();
    }
    editor->showPage(KongM100Editor::Page::Program);
    editor->showSection(KongM100Editor::Section::Osc);
    {
        const auto px = [scale](int v) { return juce::roundToInt(static_cast<float>(v) * scale); };
        juce::String text;
        for (const auto& [id, r] : controls)
            text << id << " " << px(r.getX()) << " " << px(r.getY()) << " " << px(r.getWidth()) << " " << px(r.getHeight())
                 << "\n";
        text << "editor 0 0 " << px(editor->getWidth()) << " " << px(editor->getHeight()) << "\n";
        REQUIRE(dir.getChildFile("controls.txt").replaceWithText(text));
    }

    float gain = 1.0f;
    const auto apply = [&](const Point& p) {
        INFO("automation " << p.id << " " << p.value);
        if (p.id == "gain") {
            gain = juce::Decibels::decibelsToGain(p.value.getFloatValue());
        } else if (p.id == "page") {
            editor->showPage(static_cast<KongM100Editor::Page>(juce::jlimit(0, 3, juce::roundToInt(p.value.getDoubleValue()))));
        } else if (p.id == "section") {
            editor->showPage(KongM100Editor::Page::Program);
            editor->showSection(static_cast<KongM100Editor::Section>(
                juce::jlimit(0, KongM100Editor::kSections - 1, juce::roundToInt(p.value.getDoubleValue()))));
        } else if (p.id == "program") {
            const auto& list = proc.bank().programs();
            const auto it = std::find_if(list.begin(), list.end(), [&](const auto& x) { return x.name == p.value; });
            REQUIRE(it != list.end());
            proc.setCombiMode(false);
            proc.loadProgram(static_cast<int>(it - list.begin()));
        } else if (p.id == "combi") {
            const auto& list = proc.bank().combis();
            const auto it = std::find_if(list.begin(), list.end(), [&](const auto& x) { return x.name == p.value; });
            REQUIRE(it != list.end());
            proc.setCombiMode(true);
            proc.loadCombi(static_cast<int>(it - list.begin()));
        } else {
            auto* param = proc.parameters().getParameter(p.id);
            REQUIRE(param != nullptr);
            // a control that moves must be on the page shown, or the video marks a place where nothing happens
            REQUIRE(editor->showsParameter(p.id));
            param->setValueNotifyingHost(param->convertTo0to1(p.value.getFloatValue()));
        }
    };

    const double length = seq.getEndTime() + 3.0;
    const int frames = static_cast<int>(std::ceil(length * fps));
    juce::AudioBuffer<float> audio(2, frames * perFrame);
    audio.clear();
    int next = 0;
    std::size_t nextPoint = 0;
    for (int f = 0; f < frames; ++f) {
        const int from = f * perFrame, to = from + perFrame;
        // Automation up to the end of this frame, then the MIDI of the frame.
        while (nextPoint < automation.size() && automation[nextPoint].seconds * rate < to) apply(automation[nextPoint++]);
        juce::AudioBuffer<float> block(2, perFrame);
        block.clear();
        juce::MidiBuffer midi;
        for (; next < seq.getNumEvents(); ++next) {
            const auto& m = seq.getEventPointer(next)->message;
            const int at = static_cast<int>(m.getTimeStamp() * rate);
            if (at >= to) break;
            if (m.isMetaEvent()) continue;
            midi.addEvent(m, std::max(0, at - from));
        }
        proc.processBlock(block, midi);
        block.applyGain(gain);
        for (int ch = 0; ch < 2; ++ch) audio.copyFrom(ch, from, block, ch, 0, perFrame);

        if (pictures) {
            juce::MessageManager::getInstance()->runDispatchLoopUntil(5);  // the controls follow their parameters
            editor->refreshNow();                                          // graphs, LCD, keys
            const auto image = editor->createComponentSnapshot(editor->getLocalBounds(), true, scale);
            juce::PNGImageFormat png;
            const auto out = dir.getChildFile(juce::String::formatted("f%05d.png", f));
            out.deleteFile();
            juce::FileOutputStream stream(out);
            REQUIRE(png.writeImageToStream(image, stream));
        }
    }

    float peak = 0.0f;
    for (int ch = 0; ch < 2; ++ch) peak = std::max(peak, audio.getMagnitude(ch, 0, audio.getNumSamples()));
    WARN(frames << " frames at " << fps << " fps, peak " << juce::Decibels::gainToDecibels(peak) << " dBFS");
    CHECK(std::isfinite(peak));
    CHECK(peak < 1.0f);

    const auto wav = dir.getChildFile("audio.wav");
    wav.deleteFile();
    juce::WavAudioFormat format;
    std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream>(wav);
    auto writer = format.createWriterFor(
        stream, juce::AudioFormatWriterOptions{}.withSampleRate(rate).withNumChannels(2).withBitsPerSample(24));
    REQUIRE(writer != nullptr);
    writer->writeFromAudioSampleBuffer(audio, 0, audio.getNumSamples());
}
