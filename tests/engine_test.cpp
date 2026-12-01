// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#include <catch2/catch_test_macros.hpp>

#include <vector>

#include <m100/engine.h>

TEST_CASE("engine tracks held notes", "[engine]") {
    m100::Engine e;
    e.prepare(48000.0, 256);
    e.noteOn(60, 0.8f);
    e.noteOn(64, 0.8f);
    CHECK(e.heldNotes() == 2);
    e.noteOff(60);
    CHECK(e.heldNotes() == 1);
    e.noteOn(200, 1.0f);  // out of range is ignored
    CHECK(e.heldNotes() == 1);
    e.allNotesOff();
    CHECK(e.heldNotes() == 0);
}

TEST_CASE("M0 engine renders silence", "[engine]") {
    m100::Engine e;
    e.prepare(48000.0, 256);
    e.noteOn(60, 1.0f);
    std::vector<float> l(256, 0.0f), r(256, 0.0f);
    e.render(l.data(), r.data(), 256);
    for (int i = 0; i < 256; ++i) {
        CHECK(l[static_cast<size_t>(i)] == 0.0f);
        CHECK(r[static_cast<size_t>(i)] == 0.0f);
    }
}
