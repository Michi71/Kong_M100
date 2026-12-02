# Third-party material

## Build dependencies (git submodules / fetched at build time)

| Project | License | Shipped in the binary |
|---|---|---|
| JUCE (develop, 9.0.x) | AGPL-3.0 (or commercial) | yes |
| clap-juce-extensions | MIT | yes (CLAP wrapper) |
| CLAP SDK (via clap-juce-extensions) | MIT | yes |
| Steinberg VST3 SDK (via JUCE) | MIT | yes |
| Pamplejuce cmake helpers (sudara/cmake-includes) | MIT | no |
| CPM.cmake 0.42.0 (`tools/cmake/`, kept in the repository) | MIT | no |
| Catch2 (tests only) | BSL-1.0 | no |

## Fonts

`assets/fonts/` holds the fonts of the editor (the same as in Donald D500);
they are compiled into the plugin.

- Roboto Condensed (Regular, Bold), Copyright 2011 Google Inc., Apache
  License 2.0: [assets/fonts/LICENSE-RobotoCondensed.txt](assets/fonts/LICENSE-RobotoCondensed.txt).
  Source: https://github.com/openmaptiles/fonts (roboto)
- Roboto Mono (Regular), Copyright 2015 The Roboto Mono Project Authors,
  SIL Open Font License 1.1: [assets/fonts/OFL-RobotoMono.txt](assets/fonts/OFL-RobotoMono.txt).
  Source: https://github.com/googlefonts/RobotoMono

## Factory samples: MuseScore_General.sf2 v0.2 (MIT)

`assets/samples/musescore_general/` holds 20 multisounds (256 samples, about
34 MB, 16-bit mono) exported from MuseScore_General.sf2 v0.2 with
`tools/extract/sf2_multisound.py` (job: `tools/extract/jobs/musescore_general.json`,
which also pins the SHA-256 of the source file). They are compiled into the
plugin.

Source: https://ftp.osuosl.org/pub/musescore/soundfont/MuseScore_General/

The full license, including the notices that must accompany every
derivative work, is in
[assets/samples/musescore_general/LICENSE.md](assets/samples/musescore_general/LICENSE.md);
per-preset sample credits are in `SAMPLE_SOURCES.csv` next to it.

- FluidR3 (original version) by Frank Wen, Copyright (c) 2000-02
- Mono conversion (FluidR3Mono) by Michael Cowgill, Copyright (c) 2014-17
- Adaptation for MuseScore_General.sf2 by S. Christian Collins, Copyright (c) 2018-19
- Temple Blocks instrument provided by Ethan Winer, Copyright (c) 2002
- Drumline Cymbals provided by Michael Schorsch, Copyright (c) 2016

Released under the MIT license.
