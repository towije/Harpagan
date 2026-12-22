# Harpagan

[English](README.md) | **Polski**

Arpeggiator MIDI z sekwencerem kroków, przeznaczony dla REAPER.
Formaty: **CLAP** i **VST3** (macOS).

> Status: wersja v1.2. Instrukcja: [manual/harpagan_manual_pl.md](manual/harpagan_manual_pl.md)
> ([English](manual/harpagan_manual_en.md)).

## Funkcje

- Arpeggio z trzymanych nut i ich oktaw, zsynchronizowane z tempem projektu
- Wzór od 2 do 32 kroków, prędkość (RATE), gate, swing, oktawy, transpozycja
- Ścieżki kroków: ORDER, LENGTH, GATE, ACCENT, TRANSP, DIV, SHIFT, SEQ, wyciszanie kroków
- 12 patternów i sekwencer patternów

## Budowanie

Wymagania: macOS 12+, Xcode, CMake ≥ 3.25, Ninja.

```sh
git clone --recurse-submodules <url-repo>
cd harpagan
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target Harpagan_CLAP Harpagan_VST3
```

Po zbudowaniu wtyczki są kopiowane do `~/Library/Audio/Plug-Ins/CLAP` i `~/Library/Audio/Plug-Ins/VST3`.

## Użycie w REAPER

Wstaw Harpagan na ścieżkę MIDI **przed** instrumentem w łańcuchu FX.

## Licencja

[GNU AGPLv3](LICENSE). Projekt korzysta z [JUCE](https://juce.com) (AGPLv3)
oraz [clap-juce-extensions](https://github.com/free-audio/clap-juce-extensions) (MIT).
