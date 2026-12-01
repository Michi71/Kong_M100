// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// The sampled multisounds compiled into the plugin (assets/samples/*:
// WAV + SFZ written by tools/extract/sf2_multisound.py, with their
// manifest and licence). Loaded and prepared once per process.
#pragma once

#include <memory>
#include <string>
#include <vector>

#include <m100/instrument.h>

namespace m100plug {

// Names in library order (from the manifests, without loading any audio).
const std::vector<std::string>& factorySampleNames();

// The prepared multisounds, same order. The first call loads them (about
// 34 MB of PCM); later calls return the same instruments.
const std::vector<std::shared_ptr<const m100::Instrument>>& factorySamples();

}  // namespace m100plug
