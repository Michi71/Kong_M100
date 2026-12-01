# Kong M100

Kong M100 is a ROM-free sample-and-synthesis synthesizer, as a plugin and
standalone app, inspired by the late-80s workstation sound and extended
beyond it. Sister project of Donald D500: same build, same provenance rules,
its own engine. The plan is in [KONZEPT.md](KONZEPT.md).

Kong M100 is an independent project. It is not affiliated with or endorsed
by Korg Inc.; "M1" is mentioned only to describe the inspiration.

**State: M2** – a playable single program: a 64-voice sampler over a
multisound from SFZ (WAV / AIFF / FLAC; band-limited 32-tap sinc
interpolation with octave mip levels, loop crossfades), then pitch EG, VDF
(Classic 24 dB without resonance, or LP24 / LP12 / band / high-pass with
resonance) with its EG, keyboard tracking and velocity, VDA with its EG,
velocity and keyboard tracking, and one MG for vibrato and filter sweeps
(mod wheel adds vibrato). Sustain pedal and pitch bend. Without a loaded
SFZ it plays a built-in additive saw. Effects, combinations and presets
follow; see [KONZEPT.md](KONZEPT.md).

## Building

```bash
git clone --recursive https://github.com/Michi71/Kong_M100.git
cd Kong_M100
cmake -B Builds -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build Builds
ctest --test-dir Builds --output-on-failure
```

Requires CMake 3.25+, Ninja and a C++20 compiler. `-DM100_LTO=OFF` for faster
development builds. Plugins land in `Builds/KongM100_artefacts/Release/`.

## Layout

| Folder | Contents |
|---|---|
| `engine/` | the engine (`namespace m100`), plain C++20, no JUCE |
| `plugin/` | JUCE processor and editor |
| `tests/` | Catch2 tests |
| `tools/` | provenance check (more tools follow with M1+) |
| `docs/` | [PROVENANCE.md](docs/PROVENANCE.md) |

## License

AGPL-3.0-or-later, see [LICENSE](LICENSE) and [THIRD_PARTY.md](THIRD_PARTY.md).
