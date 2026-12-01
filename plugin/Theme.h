// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// The panel's colours in one place. The accent is a cool teal-green; the LCD
// is a green-backlit display with dark ink. M100_THEME_BLUE switches to the
// blue variant (blue accent, negative blue LCD) for comparison.
//
// The values are constexpr ARGB numbers, not juce::Colour objects: a static
// Colour copied from another static Colour in a different translation unit
// can be read before it is initialised (it was, in the LTO release build:
// the accent came out transparent).
#pragma once

#include <cstdint>

namespace m100plug::theme {

#ifdef M100_THEME_BLUE
inline constexpr std::uint32_t accent = 0xff4aa8f0;
inline constexpr std::uint32_t ledOff = 0xff1c2e40;
inline constexpr std::uint32_t lcdBack = 0xff2a66ad, lcdGlow = 0xff4f8fd8, lcdInk = 0xffeaf3ff;
#else
inline constexpr std::uint32_t accent = 0xff2fc4a8;
inline constexpr std::uint32_t ledOff = 0xff1d3a34;
inline constexpr std::uint32_t lcdBack = 0xff58b88a, lcdGlow = 0xff8fdcb0, lcdInk = 0xff07261a;
#endif

}  // namespace m100plug::theme
