# Kong M100

Kong M100 is a ROM-free sample-and-synthesis synthesizer, as a plugin and
standalone app, inspired by the late-80s workstation sound and extended
beyond it. Sister project of Donald D500: same build, same provenance rules,
its own engine. The plan is in [KONZEPT.md](KONZEPT.md).

Kong M100 is an independent project. It is not affiliated with or endorsed
by Korg Inc.; "M1" is mentioned only to describe the inspiration.

**State: M1** – a 64-voice sampler: multisounds from SFZ (WAV / AIFF / FLAC,
loops from the file or the SFZ), band-limited 32-tap sinc interpolation with
octave mip levels, loop crossfades, sustain pedal and pitch bend. Without a
loaded SFZ it plays a built-in additive saw. Envelopes, filter and effects
follow in M2 and later; see [KONZEPT.md](KONZEPT.md).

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
