// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// The audio demos' sound: a MIDI file played through several instances of
// the plugin, one per track, each written as its own stem. Hidden; run it as
//
//   M100_SONG_MIDI=clips/work/song/score.mid M100_SONG_TRACKS=clips/work/song/tracks.txt \
//       M100_SONG_DIR=clips/work/song Builds/Tests "[.song]"
//
// The tracks file has lines ('#' starts a comment):
//   tempo <bpm>                              what the plugin is told by its "host"
//   track <channel> <stem> program <name>    a factory program on a MIDI channel (1..16)
//   track <channel> <stem> combi <name>      a combination
//   set <stem> <parameter id> <value>        a parameter, in its own unit, after the load
// Every stem is written as <stem>.wav into M100_SONG_DIR (48 kHz, 32 bit
// float, not normalised: the mix is made by tools/demo/make_demo.py, which
// writes both input files).
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>

#include "PluginProcessor.h"

namespace {

struct Track {
    int channel = 1;
    juce::String stem;
    bool combi = false;
    juce::String name;
    std::vector<std::pair<juce::String, float>> sets;
};

// The host's transport, as far as the plugin reads it: tempo and song position.
struct Transport : juce::AudioPlayHead {
    double bpm = 120.0;
    double seconds = 0.0;
    juce::Optional<PositionInfo> getPosition() const override {
        PositionInfo info;
        info.setBpm(bpm);
        info.setPpqPosition(seconds * bpm / 60.0);
        info.setTimeInSeconds(seconds);
        info.setIsPlaying(true);
        return info;
    }
};

}  // namespace

TEST_CASE("Render a MIDI file as one stem per track", "[.song]") {
    const auto env = [](const char* name) { return juce::SystemStats::getEnvironmentVariable(name, {}); };
    if (env("M100_SONG_MIDI").isEmpty() || env("M100_SONG_TRACKS").isEmpty() || env("M100_SONG_DIR").isEmpty())
        SKIP("set M100_SONG_MIDI, M100_SONG_TRACKS and M100_SONG_DIR");
    juce::ScopedJuceInitialiser_GUI juceInit;
    const auto cwd = juce::File::getCurrentWorkingDirectory();
    const juce::File dir = cwd.getChildFile(env("M100_SONG_DIR"));
    REQUIRE(dir.createDirectory());

    double bpm = 120.0;
    std::vector<Track> tracks;
    {
        juce::StringArray lines;
        const auto f = cwd.getChildFile(env("M100_SONG_TRACKS"));
        REQUIRE(f.existsAsFile());
        f.readLines(lines);
        for (auto line : lines) {
            line = line.upToFirstOccurrenceOf("#", false, false).trim();
            if (line.isEmpty()) continue;
            INFO(line);
            const auto words = juce::StringArray::fromTokens(line, " ", "");
            if (words[0] == "tempo") {
                bpm = words[1].getDoubleValue();
                REQUIRE(bpm > 20.0);
            } else if (words[0] == "track") {
                REQUIRE(words.size() >= 5);
                Track t;
                t.channel = words[1].getIntValue();
                REQUIRE((t.channel >= 1 && t.channel <= 16));
                t.stem = words[2];
                REQUIRE((words[3] == "program" || words[3] == "combi"));
                t.combi = words[3] == "combi";
                t.name = words.joinIntoString(" ", 4);
                tracks.push_back(t);
            } else if (words[0] == "set") {
                REQUIRE(words.size() == 4);
                const auto it = std::find_if(tracks.begin(), tracks.end(), [&](const Track& t) { return t.stem == words[1]; });
                REQUIRE(it != tracks.end());
                it->sets.emplace_back(words[2], words[3].getFloatValue());
            } else {
                FAIL("unknown line");
            }
        }
    }
    REQUIRE_FALSE(tracks.empty());

    juce::MidiFile file;
    {
        juce::FileInputStream in(cwd.getChildFile(env("M100_SONG_MIDI")));
        REQUIRE(in.openedOk());
        REQUIRE(file.readFrom(in));
    }
    file.convertTimestampTicksToSeconds();
    juce::MidiMessageSequence all;
    for (int t = 0; t < file.getNumTracks(); ++t) all.addSequence(*file.getTrack(t), 0.0);
    all.sort();

    constexpr double rate = 48000.0;
    constexpr int block = 256;
    const int samples = static_cast<int>(std::ceil((all.getEndTime() + 4.0) * rate / block)) * block;

    for (const auto& track : tracks) {
        INFO("track " << track.stem);
        KongM100Processor proc;
        Transport transport;
        transport.bpm = bpm;
        proc.setPlayHead(&transport);
        proc.setPlayConfigDetails(0, 2, rate, block);
        proc.prepareToPlay(rate, block);
        if (track.combi) {
            const auto& list = proc.bank().combis();
            const auto it = std::find_if(list.begin(), list.end(), [&](const auto& x) { return x.name == track.name; });
            REQUIRE(it != list.end());
            proc.setCombiMode(true);
            proc.loadCombi(static_cast<int>(it - list.begin()));
        } else {
            const auto& list = proc.bank().programs();
            const auto it = std::find_if(list.begin(), list.end(), [&](const auto& x) { return x.name == track.name; });
            REQUIRE(it != list.end());
            proc.setCombiMode(false);
            proc.loadProgram(static_cast<int>(it - list.begin()));
        }
        for (const auto& [id, value] : track.sets) {
            INFO("set " << id);
            auto* param = proc.parameters().getParameter(id);
            REQUIRE(param != nullptr);
            param->setValueNotifyingHost(param->convertTo0to1(value));
        }

        juce::AudioBuffer<float> audio(2, samples);
        audio.clear();
        int next = 0;
        for (int from = 0; from < samples; from += block) {
            const int to = from + block;
            transport.seconds = from / rate;
            juce::AudioBuffer<float> buffer(2, block);
            buffer.clear();
            juce::MidiBuffer midi;
            for (; next < all.getNumEvents(); ++next) {
                auto m = all.getEventPointer(next)->message;
                const int at = static_cast<int>(m.getTimeStamp() * rate);
                if (at >= to) break;
                if (m.isMetaEvent() || m.getChannel() != track.channel) continue;
                m.setChannel(1);
                midi.addEvent(m, std::max(0, at - from));
            }
            proc.processBlock(buffer, midi);
            for (int ch = 0; ch < 2; ++ch) audio.copyFrom(ch, from, buffer, ch, 0, block);
        }
        proc.releaseResources();

        const float peak = std::max(audio.getMagnitude(0, 0, samples), audio.getMagnitude(1, 0, samples));
        WARN(track.stem << ": peak " << juce::Decibels::gainToDecibels(peak) << " dBFS");
        CHECK(std::isfinite(peak));
        CHECK(peak > 0.0f);

        const auto wav = dir.getChildFile(track.stem + ".wav");
        wav.deleteFile();
        juce::WavAudioFormat format;
        std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream>(wav);
        auto writer = format.createWriterFor(stream, juce::AudioFormatWriterOptions{}
                                                         .withSampleRate(rate)
                                                         .withNumChannels(2)
                                                         .withBitsPerSample(32)
                                                         .withSampleFormat(juce::AudioFormatWriterOptions::SampleFormat::floatingPoint));
        REQUIRE(writer != nullptr);
        writer->writeFromAudioSampleBuffer(audio, 0, samples);
    }
}
