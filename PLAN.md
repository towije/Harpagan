# Harpagan — plan

Arpeggiator MIDI dla REAPER, wzorowany na fragmencie funkcjonalności Kirnu Cream
(bez skal, akordów, CHRDMEM, CC, RATE FREE).

## Decyzje

- Host docelowy: **wyłącznie REAPER**.
- Formaty: **CLAP** (główny), **VST3** (zapasowy). Bez AU.
- Stos: **JUCE 9.0.7** + **clap-juce-extensions** (JUCE 9 nie ma jeszcze natywnego CLAP),
  C++20, CMake + Ninja, Xcode (debug).
- Wtyczka typu MIDI effect (bez szyn audio), CLAP feature `note-effect`.
- Licencja: **AGPLv3** (wymóg JUCE przy otwartym repo). Grafiki/dokumentacja mogą iść na CC BY 4.0.
- Materiały Kirnu (PDF manuala, zrzuty ekranu) i wytyczne `harpagan_project.md` zostają lokalnie, poza repo.
- Manual Harpagana piszemy w trakcie pracy.

## Etapy

1. **Szkielet** — pusta wtyczka przepuszczająca MIDI, ładuje się w REAPER (CLAP i VST3), pluginval.
2. **Rdzeń arpa** (`Source/engine/`, czysty C++ + testy Catch2): lista nut, PLAY ORDER, oktawy,
   RATE zsynchronizowany z PPQ hosta, LEN 2–32, globalne GATE / SWING / TRANSPOSE,
   śledzenie note-off, obsługa stopu i pętli transportu.
3. **Ścieżki kroków**: ORDER, LENGTH, GATE, ACCENT, TRANSP, DIV, SHIFT, SEQ + rząd mute.
4. **Patterny** 1–12 i **Pattern Sequencer** (16 slotów: pattern / length / repeat),
   LOOP DIR, Reset on new note, Reset on ptn reset.
5. **GUI**: gałki, edytor kroków (wygaszanie > LEN), narzędzia Draw / Select / Rand / Copy / Paste / Clear,
   reset dwuklikiem i z menu.
6. **Stan i automatyzacja**: zapis w projekcie REAPER, parametry automatyzowane.
7. **Testy w REAPER**, porównanie z Kirnu Cream DEMO.

## Build

```sh
git submodule update --init --recursive
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build --target Harpagan_VST3 Harpagan_CLAP
```

Wtyczki są kopiowane do `~/Library/Audio/Plug-Ins/{VST3,CLAP}`.
