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

## Założenia silnika (do weryfikacji z Cream DEMO)

- Siatka kroków przyczepiona do początku projektu (PPQ 0); swing opóźnia nieparzyste kroki siatki.
- Transport stoi → zegar wewnętrzny w tempie projektu, start natychmiast po pierwszym klawiszu.
- Akord do 30 ms (max ½ kroku) po kroku siatki startuje od razu; później — czeka na następny krok.
- Wszystkie nuty z tej samej próbki są zbierane przed odpaleniem kroku (akord z itemu MIDI startuje kompletny).
- Indeks listy nut zeruje się po puszczeniu wszystkich klawiszy; przy zmianie akordu bez puszczania pozycja jest zachowana.
- Reset on new note: każda nowa nuta restartuje pattern i listę nut.
- Reset notes on pattern end (odpowiednik „Reset on ptn reset” na zakładce ORDER): po LEN krokach lista nut od początku.
- GATE −100..100 → długość nuty 50–150% kroku; SWING 0..100 → opóźnienie 0–50% kroku.
- Oktawy w górę; Hi-Lo i Reversed to odwrócone Lo-Hi i As Played (razem z oktawami).
- Velocity = velocity nuty wejściowej; kanał = kanał nuty wejściowej.
- Skok/pętla transportu i stop → natychmiastowe note-off dla granych nut. CC 120/123 czyści też trzymane nuty.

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
cmake --build build --target Harpagan_VST3 Harpagan_CLAP harpagan_tests
./build/harpagan_tests
```

Wtyczki są kopiowane do `~/Library/Audio/Plug-Ins/{VST3,CLAP}`.
