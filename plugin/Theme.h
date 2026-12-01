// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// The panel's colours in one place. The accent is a cool teal-green; the LCD
// is a green-backlit display with dark ink. M100_THEME_BLUE switches to the
// blue variant (blue accent, negative blue LCD) for comparison.
#pragma once

#include <juce_graphics/juce_graphics.h>

namespace m100plug::theme {

#ifdef M100_THEME_BLUE
inline const juce::Colour accent{0xff4aa8f0};
inline const juce::Colour ledOff{0xff1c2e40};
inline const juce::Colour lcdBack{0xff2a66ad}, lcdGlow{0xff4f8fd8}, lcdInk{0xffeaf3ff};
#else
inline const juce::Colour accent{0xff2fc4a8};
inline const juce::Colour ledOff{0xff1d3a34};
inline const juce::Colour lcdBack{0xff58b88a}, lcdGlow{0xff8fdcb0}, lcdInk{0xff07261a};
#endif

}  // namespace m100plug::theme
