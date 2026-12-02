// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#include <catch2/catch_test_macros.hpp>

#include <m100/sfz.h>

using m100::sfz::parse;
using m100::sfz::parseKey;
using LM = m100::sfz::Region::LoopMode;

TEST_CASE("sfz note names", "[sfz]") {
    CHECK(parseKey("c4") == 60);
    CHECK(parseKey("C#4") == 61);
    CHECK(parseKey("db4") == 61);
    CHECK(parseKey("a4") == 69);
    CHECK(parseKey("c-1") == 0);
    CHECK(parseKey("g9") == 127);
    CHECK(parseKey("72") == 72);
    CHECK(parseKey("h3") == -1);
    CHECK(parseKey("200") == -1);
}

TEST_CASE("sfz headers inherit, regions override", "[sfz]") {
    const auto r = parse(R"(
// a comment
<control> default_path=samples\piano/
<global> volume=-3 loop_mode=one_shot
<group> lovel=1 hivel=64 tune=-5
<region> sample=Soft C4.wav key=c4
<region> sample=Soft E4.wav lokey=62 hikey=65 pitch_keycenter=64 volume=-1 /* inline */ pan=-50
<group> lovel=65 transpose=1
<region> sample=Loud C4.wav lokey=c4 hikey=c5 loop_mode=loop_continuous loop_start=100 loop_end=999 unknown_op=1
)");
    REQUIRE(r.regions.size() == 3);
    const auto& a = r.regions[0];
    CHECK(a.sample == "samples/piano/Soft C4.wav");
    CHECK(a.loKey == 60);
    CHECK(a.hiKey == 60);
    CHECK(a.keyCenter == 60);
    CHECK(a.volumeDb == -3.0f);
    CHECK(a.hiVel == 64);
    CHECK(a.tuneCents == -5.0f);
    CHECK(a.loopMode == LM::OneShot);
    const auto& b = r.regions[1];
    CHECK(b.keyCenter == 64);
    CHECK(b.volumeDb == -1.0f);
    CHECK(b.pan == -0.5f);
    const auto& c = r.regions[2];
    CHECK(c.loVel == 65);
    CHECK(c.hiVel == 127);  // the new group dropped hivel=64
    CHECK(c.tuneCents == 100.0f);
    CHECK(c.hiKey == 72);
    CHECK(c.loopMode == LM::Continuous);
    CHECK(c.loopStart == 100);
    CHECK(c.loopEnd == 999);
    CHECK(r.warnings.size() == 1);
}

TEST_CASE("sfz: numbers that are not finite are ignored, extreme ones limited", "[sfz][robust]") {
    const auto r = parse("<region> sample=a.wav tune=nan volume=inf pan=1e9 transpose=-1e9 "
                         "loop_start=-99999999999999999999 loop_end=99999999999999999999 lovel=99999999999999999999\n");
    REQUIRE(r.regions.size() == 1);
    const auto& a = r.regions[0];
    CHECK(a.tuneCents == -12700.0f);  // tune ignored, transpose limited to -127
    CHECK(a.volumeDb == 0.0f);
    CHECK(a.pan == 1.0f);
    CHECK(a.loopStart == -(1 << 30));
    CHECK(a.loopEnd == (1 << 30));  // + 1 for the exclusive end must not overflow
    CHECK(a.loVel == (1 << 30));
    CHECK(r.warnings.size() == 2);  // tune and volume
    CHECK(parseKey("99999999999999999999") == -1);
}

TEST_CASE("sfz: region without sample is skipped with a warning", "[sfz]") {
    const auto r = parse("<region> key=60\n<region> sample=a.wav\n");
    CHECK(r.regions.size() == 1);
    CHECK(r.warnings.size() == 1);
}
