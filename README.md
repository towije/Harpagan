# Harpagan

**English** | [Polski](readme_pl.md)

A MIDI arpeggiator with a step sequencer, made for REAPER.
Formats: **CLAP** and **VST3** (macOS).

> Status: version v1.2. Manual: [manual/harpagan_manual_en.md](manual/harpagan_manual_en.md)
> ([Polski](manual/harpagan_manual_pl.md)).

## Features

- Arpeggio from held notes and their octaves, synced to the project tempo
- Pattern of 2 to 32 steps, RATE, gate, swing, octaves, transpose
- Step lanes: ORDER, LENGTH, GATE, ACCENT, TRANSP, DIV, SHIFT, SEQ, step muting
- 12 patterns and a pattern sequencer

## Building

Requirements: macOS 12+, Xcode, CMake ≥ 3.25, Ninja.

```sh
git clone --recurse-submodules <repo-url>
cd harpagan
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target Harpagan_CLAP Harpagan_VST3
```

After building, the plugins are copied to `~/Library/Audio/Plug-Ins/CLAP` and `~/Library/Audio/Plug-Ins/VST3`.

## Using it in REAPER

Insert Harpagan on a MIDI track **before** the instrument in the FX chain.

## License

[GNU AGPLv3](LICENSE). The project uses [JUCE](https://juce.com) (AGPLv3)
and [clap-juce-extensions](https://github.com/free-audio/clap-juce-extensions) (MIT).
