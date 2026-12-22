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
- Note release (domyślnie wł., jak opcja w Cream): po puszczeniu wszystkich klawiszy restart patternu dopiero,
  gdy do następnego kroku nie przyjdzie nowa nuta — zmiana akordu legato (off/on w tej samej chwili) nie restartuje.
- Reset on new note: każda nowa nuta restartuje pattern i listę nut.
- „Reset on pattern reset” na zakładce ORDER: po LEN krokach lista nut od początku (domyślnie wyłączone).
- GATE −100..100 → długość nuty 50–150% kroku; SWING 0..100 → opóźnienie 0–50% kroku.
- Oktawy w górę; Hi-Lo i Reversed to odwrócone Lo-Hi i As Played (razem z oktawami).
- Velocity = velocity nuty wejściowej; kanał = kanał nuty wejściowej.
- Skok/pętla transportu i stop → natychmiastowe note-off dla granych nut. CC 120/123 czyści też trzymane nuty.

## Założenia ścieżek kroków (do weryfikacji z Cream DEMO)

- Każda ścieżka: wł./wył., własna pętla (domyślnie = długość patternu), kierunek (Up, Down, Up alt, Down alt),
  reset przy restarcie patternu (domyślnie wł., poza ORDER). Wyłączony krok lub ścieżka = wartość domyślna.
- ORDER: wartości Off / Next (domyślna) / Prev / 1st / Last / Hi / Low / Rnd. LOOP DIR ścieżki ORDER
  steruje kierunkiem po liście nut (Up/Down/Up-Down). Off — cisza, lista stoi. Wyłączony krok — cisza, lista idzie dalej.
  1st/Last/Hi/Low/Rnd/Prev nie przesuwają listy.
- LENGTH 1–16 × RATE (tylko długość nuty, nie odstęp kroków).
- GATE (ścieżka) −100..+100 % długości; nadpisuje globalne GATE; ścieżka domyślnie wyłączona.
- ACCENT 0–100, 50 = neutralnie, mnożnik velocity 0–2; gdy najmocniejszy akcent przekroczyłby 127, wszystkie nuty
  są proporcjonalnie ściszane.
- TRANSP −24..+24, sumuje się z globalnym TRANSPOSE.
- DIV 1–8: krok dzielony na N powtórzeń tej samej nuty.
- SHIFT −50..+50 % kroku (także do tyłu); kroki nie cofają się przed poprzedni krok.
- SEQ: 8 rzędów = nuty listy (z oktawami) od najniższej; zaznaczone grają razem; pusta kolumna = zwykłe ORDER.
- Pattern (ścieżki) zapisywany w stanie wtyczki, nie jako parametry hosta.

## Założenia patternów i sekwencera (do weryfikacji z Cream DEMO)

- 12 patternów. Ustawienia patternu: ścieżki, STEPS, PLAY ORDER, RESET ON NEW NOTE.
  Globalne (parametry hosta): RATE, GATE, SWING, OCTAVES, TRANSPOSE, NOTE RELEASE, PATTERN.
- PATTERN (1–12) wybiera grany pattern, gdy sekwencer jest wyłączony; zmiana w trakcie grania wchodzi
  z końcem bieżącego patternu (wybór otwarty aż do kroku 1 następnego przebiegu), gdy arp stoi — od razu.
- Edytowany pattern niezależny od granego; kliknięcie patternu = edycja + ustawienie PATTERN.
- Sekwencer: 16 slotów (pattern lub „–” = pusty, pomijany; length w krokach RATE 1–128; repeat 1–16).
  Każdy slot i każde powtórzenie startuje pattern od kroku 1; slot dłuższy niż pattern zapętla pattern.
  Start od pierwszego używanego slotu przy starcie arpa; włączenie w trakcie — z końcem patternu.
- Stan sprzed banku (jeden pattern, STEPS/PLAY ORDER jako parametry) wczytuje się jako pattern 1.

## Założenia narzędzi edycji (etap 5)

- Narzędzia działają na zaznaczeniu, a bez zaznaczenia na całym patternie (kroki 1..STEPS) bieżącej ścieżki.
- PASTE tylko do tej samej ścieżki. Jeden zaznaczony krok (lub brak zaznaczenia) = wklejenie całego schowka
  od tego kroku; dłuższe zaznaczenie wypełniane schowkiem powtarzanym w kółko.
- CLEAR = wartość domyślna ścieżki i włączony krok.
- RAND w zakresach „muzycznych”: ORDER ~50% Next; LENGTH 1–4; GATE ±50; ACCENT 20–100; TRANSP ±12;
  DIV głównie 1, czasem 2–4; SHIFT ±25; SEQ 1–2 bity w rzędach 1–4.
- Draw: Shift = drobna zmiana jednego kroku, Alt = kopiowanie wartości kroku na przeciągane kroki.
- Undo/Redo obejmuje cały bank (patterny + sekwencer); zmiany szybsze niż 500 ms łączą się w jeden krok;
  historia 64 kroki; wczytanie stanu czyści historię. Parametry hosta (RATE, GATE…) mają undo hosta.
- Skróty siatki (po kliknięciu w siatkę): Cmd+C/V/A, Delete, R, D, S, Esc; edytora: Cmd+Z, Shift+Cmd+Z, Cmd+Y.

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
