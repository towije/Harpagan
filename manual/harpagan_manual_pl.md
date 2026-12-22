# Harpagan v1.2 — instrukcja

[English](harpagan_manual_en.md) | **Polski**

![Okno Harpagana](gui.png)

## Wstęp

Harpagan to arpeggiator MIDI dla REAPER (CLAP i VST3, macOS). Bierze nuty, które trzymasz na klawiaturze
albo które grają z itemu MIDI, i zamienia je w rytmiczne arpeggio zsynchronizowane z tempem projektu.

Rdzeniem jest **pattern**: od 2 do 32 kroków, a dla każdego kroku osobne ustawienia na ośmiu **ścieżkach**
(która nuta, jak długo, jak głośno, o ile transponowana, czy podzielona, przesunięta w czasie albo grana
jako akord). Wtyczka przechowuje **12 patternów**, a **sekwencer patternów** potrafi grać je po kolei,
tworząc dłuższe frazy.

Harpagan jest wzorowany na części funkcji nieistniejącego już Kirnu Cream. Celowo pominięto skale,
akordy, ścieżki CC i swobodne tempo (RATE FREE).

### Podłączenie w REAPER

1. Wstaw Harpagan na ścieżkę MIDI **przed** instrumentem (syntezator, sampler) w łańcuchu FX.
2. Włącz nagrywanie/monitorowanie ścieżki albo odtwórz item MIDI z akordami.
3. Trzymaj akord — Harpagan gra arpeggio. Gdy transport stoi, arpeggio startuje od razu po pierwszym klawiszu
   w tempie projektu; gdy transport gra, kroki są wyrównane do siatki projektu.

Harpagan przekazuje dalej wszystko, czego nie przetwarza (CC, pitch bend, SysEx). Velocity i kanał nut
arpeggia pochodzą z nut wejściowych.

## Budowa okna

Okno ma cztery części, od góry:

1. **Nagłówek** — nazwa, wersja, UNDO / REDO.
2. **Parametry globalne** — RATE, GATE, SWING, OCTAVES, TRANSPOSE, NOTE RELEASE. Działają na każdy pattern
   i są parametrami hosta (można je automatyzować).
3. **Pattern** — wybór jednego z 12 patternów, jego ustawienia ogólne i edytor ścieżek kroków.
4. **Pattern sequencer** — kolejność odtwarzania patternów.

---

## Nagłówek

| Kontrolka | Działanie |
|---|---|
| **UNDO** | Cofa ostatnią zmianę patternów lub sekwencera. Skrót: **Cmd+Z**. |
| **REDO** | Przywraca cofniętą zmianę. Skróty: **Shift+Cmd+Z** lub **Cmd+Y**. |

Historia obejmuje wszystkie 12 patternów i sekwencer (do 64 kroków wstecz). Zmiany wykonane szybciej niż
pół sekundy po sobie — np. całe przeciągnięcie myszą po siatce — cofają się jako jeden krok. Wczytanie
projektu czyści historię. Parametrów globalnych (RATE, GATE…) UNDO nie obejmuje — cofa je REAPER.

---

## Parametry globalne

| Kontrolka | Zakres | Działanie |
|---|---|---|
| **RATE** | 1/1 … 1/64 (także kropkowane D i triolowe T) | Odstęp między krokami. Domyślnie 1/16. |
| **GATE** | −100 … +100 | Długość nut względem kroku: −100 = 50 %, 0 = 100 % (legato krok w krok), +100 = 150 %. Jeśli w patternie włączona jest ścieżka GATE, ona ma pierwszeństwo. |
| **SWING** | 0 … 100 | Opóźnia co drugi krok siatki, maksymalnie o połowę kroku. |
| **OCTAVES** | 1 … 5 | Ile oktaw w górę obejmuje arpeggio. 1 = tylko trzymane nuty, 2 = nuty + te same oktawę wyżej itd. |
| **TRANSPOSE** | −12 … +12 | Transpozycja całego arpeggia w półtonach. Sumuje się ze ścieżką TRANSP. |
| **NOTE RELEASE** | wł./wył. | Gdy włączone (domyślnie), puszczenie wszystkich klawiszy restartuje pattern dopiero wtedy, gdy do następnego kroku nie przyjdzie nowa nuta. Dzięki temu zmiana akordu legato (puszczasz stary i naciskasz nowy w tej samej chwili, typowe w itemach MIDI) nie zaczyna patternu od nowa. Wyłączone: każde puszczenie wszystkich klawiszy restartuje pattern. |

Wybrany pattern (**PATTERN**, 1–12) też jest parametrem hosta — można go automatyzować, gdy sekwencer
patternów jest wyłączony.

---

## Pattern

### Pasek patternów 1–12

- **Klik** — wybiera pattern do edycji i ustawia go jako grany (parametr PATTERN). Edytowany pattern jest
  podświetlony na niebiesko.
- **Żółta kreska** pod numerem — ten pattern właśnie gra.
- **Prawy klik** — menu: *Copy pattern*, *Paste to pattern*, *Clear pattern* (kopiowanie całego patternu
  ze wszystkimi ścieżkami między slotami).

Zmiana patternu w trakcie grania wchodzi z końcem bieżącego patternu, żeby nie zgubić rytmu. Gdy
arpeggio stoi — od razu. Liczy się wybór w chwili, gdy ma zabrzmieć krok 1, więc punkt obwiedni PATTERN
można postawić dokładnie na linii zmiany frazy; zmiana spóźniona czeka na koniec kolejnego przebiegu patternu.

### Ustawienia patternu

Każdy z 12 patternów ma własne:

| Kontrolka | Działanie |
|---|---|
| **STEPS** | Długość patternu: 2–32 kroki. Kroki poza długością są w siatce przyciemnione. |
| **PLAY ORDER** | Kolejność nut na liście, po której chodzi arpeggio: **Lo-Hi** (od najniższej), **Hi-Lo** (od najwyższej), **As Played** (w kolejności naciśnięcia), **Reversed** (odwrotnie do naciśnięcia). Oktawy z OCTAVES są dołączane do listy. |
| **RESET ON NEW NOTE** | Każda nowo naciśnięta nuta restartuje pattern i listę nut od początku. Wyłączone: dokładane nuty wchodzą do listy bez przerywania rytmu. |

---

## Edytor ścieżek

Pattern składa się z ośmiu ścieżek. Każda ma 32 kroki, ale grane są tylko kroki z pętli ścieżki
(domyślnie: kroki 1 … STEPS).

### Zakładki ścieżek

**ORDER, LENGTH, GATE, ACCENT, TRANSP, DIV, SHIFT, SEQ** — klik wybiera ścieżkę do edycji. Kropki na zakładce:

- **zielona** z lewej — ścieżka włączona, **czerwona** — wyłączona,
- **biała** z prawej — ścieżka ma wartości inne niż domyślne (coś w niej ustawiono).

### Opcje ścieżki

| Kontrolka | Działanie |
|---|---|
| **ON** | Włącza ścieżkę. Wyłączona ścieżka zachowuje wartości, ale gra wartością domyślną. Domyślnie włączone są wszystkie poza GATE. |
| **LOOP DIR** | Kierunek przechodzenia przez pętlę ścieżki: **Up** (do przodu), **Down** (do tyłu), **Up alt** / **Down alt** (tam i z powrotem, zaczynając w górę / w dół). Na zakładce ORDER opcja nazywa się **NOTE DIR** i steruje kierunkiem chodzenia po liście nut (patrz ścieżka ORDER). |
| **RESET ON PATTERN RESET** | Ścieżka wraca na początek swojej pętli, gdy pattern zaczyna się od nowa. Domyślnie włączone; na ORDER domyślnie wyłączone — wtedy lista nut płynie dalej niezależnie od patternu. |

### Narzędzia

| Przycisk | Skrót | Działanie |
|---|---|---|
| **DRAW** | D | Rysowanie wartości myszą (domyślne narzędzie). |
| **SELECT** | S | Zaznaczanie zakresu kroków przeciąganiem. Ponowny klik w zaznaczenie je zdejmuje. |
| **RAND** | R | Losowe wartości w umiarkowanych, muzycznych zakresach (np. TRANSP ±12, LENGTH 1–4, ACCENT 20–100, ORDER w połowie przypadków Next). |
| **COPY** | Cmd+C | Kopiuje kroki bieżącej ścieżki do schowka. |
| **PASTE** | Cmd+V | Wkleja schowek — tylko do tej samej ścieżki, z której skopiowano (inaczej przycisk jest nieaktywny). Jeden zaznaczony krok lub brak zaznaczenia: schowek wkleja się od tego kroku (od kroku 1). Dłuższe zaznaczenie: schowek wypełnia je, powtarzając się w kółko. |
| **CLEAR** | Delete | Przywraca wartości domyślne i włącza kroki. |

RAND, COPY i CLEAR działają na **zaznaczeniu**, a gdy nic nie jest zaznaczone — na całym patternie
(kroki 1 … STEPS) bieżącej ścieżki. Zaznaczenie zostaje po przełączeniu na DRAW, więc można zaznaczyć
fragment, a potem rysować i losować tylko w nim. **Cmd+A** zaznacza cały pattern, **Esc** zdejmuje zaznaczenie.

Skróty klawiszowe działają po kliknięciu w siatkę.

### Pasek pętli

Cienki pasek nad siatką pokazuje pętlę bieżącej ścieżki. Ciemniejszy niebieski — pętla podąża za STEPS;
jasny — pętla ustawiona ręcznie. Kroki poza pętlą są w siatce przyciemnione.

- **Klik / przeciąganie poza pętlą** — przesuwa bliższy koniec pętli.
- **Klik w pętlę** — lewym przyciskiem ustawia początek, prawym koniec.
- **Podwójny klik** — przywraca pętlę na cały pattern.

Pętle ścieżek są od siebie niezależne. Ścieżka z pętlą 3 kroków w patternie 16-krokowym tworzy
polirytm — wraca do początku co 3 kroki, podczas gdy pozostałe ścieżki idą dalej.

### Siatka kroków

Kolumny to kroki 1–32, wysokość słupka to wartość. Ciemniejszy kolor słupka oznacza wartość domyślną.
Rząd pod słupkami to **włączenie kroku** (jasny = włączony). Wyłączony krok gra wartością domyślną ścieżki
(wyjątek: na ORDER wyłączony krok to pauza). Podczas grania aktualny krok ścieżki ma żółtą ramkę.

Mysz w narzędziu **DRAW**:

| Gest | Działanie |
|---|---|
| Klik / przeciąganie | Ustawia wartości; przy przeciąganiu w poprzek rysuje linię. |
| **Shift** + przeciąganie | Precyzyjna zmiana wartości jednego kroku. |
| **Alt** + przeciąganie | Kopiuje wartość (i włączenie) klikniętego kroku na kolejne kroki. |
| Podwójny klik | Wartość domyślna kroku. |
| Klik / przeciąganie w dolnym rzędzie | Włącza lub wyłącza kroki (działa też w SELECT). |
| Prawy klik | Menu: *Randomize, Copy, Paste, Clear, Copy step N to all, Reset steps, Select all, Deselect*. |

---

## Ścieżki

| Ścieżka | Zakres (domyślnie) | Działanie w kroku |
|---|---|---|
| **ORDER** | Off … Rnd (Next) | Którą nutę z listy zagrać. |
| **LENGTH** | 1 … 16 (1) | Długość nuty w krokach RATE. Odstęp między krokami się nie zmienia — długa nuta nachodzi na kolejne. |
| **GATE** | −100 … +100 (0) | Długość nuty: −100 = bardzo krótka, 0 = cały krok, +100 = dwa kroki. Gdy włączona, zastępuje globalne GATE. Domyślnie wyłączona. |
| **ACCENT** | 0 … 100 (50) | Głośność: 50 = velocity nuty wejściowej, 0 = najciszej (velocity 1), 100 = dwukrotnie głośniej. Gdy akcenty przekroczyłyby 127, cały pattern jest proporcjonalnie ściszany, żeby zachować różnice. |
| **TRANSP** | −24 … +24 (0) | Transpozycja nuty kroku w półtonach. |
| **DIV** | 1 … 8 (1) | Dzieli krok na N szybkich powtórzeń tej samej nuty (rolki, tremolo). |
| **SHIFT** | −50 … +50 (0) | Przesuwa krok w czasie o ±50 % kroku (do przodu lub do tyłu). Krok nigdy nie wypada przed poprzednim. |
| **SEQ** | 8 rzędów (pusto) | Akord z listy nut: rzędy 1–8 to nuty listy (z oktawami) od najniższej. Zaznaczone rzędy grają razem. Kolumna pusta = krok gra według ORDER. |

### Wartości ORDER

| Wartość | Działanie |
|---|---|
| **Off** | Pauza; lista nut stoi. |
| **Next** | Następna nuta z listy (kierunek wg NOTE DIR). |
| **Prev** | Powtarza poprzednio zagraną nutę. |
| **1st** / **Last** | Pierwsza / ostatnia nuta listy (wg PLAY ORDER). |
| **Hi** / **Low** | Najwyższa / najniższa trzymana nuta. |
| **Rnd** | Losowa nuta z listy. |

Tylko **Next** przesuwa listę; pozostałe wartości grają nutę bez przesuwania. Wyłączony krok ORDER (dolny
rząd) daje pauzę, ale lista przesuwa się dalej — tak jakby nuta zagrała bezgłośnie.

---

## Pattern sequencer

Sekwencer gra patterny po kolei, zamiast jednego wybranego. **Włącza go** przełącznik **PATTERN SEQUENCER**.

16 slotów, każdy ma trzy pola:

| Pole | Zakres | Działanie |
|---|---|---|
| **PATTERN** | 1–12 lub „–” | Który pattern gra w slocie. „–” = slot pusty, pomijany. |
| **LENGTH** | 1–128 (16) | Jak długo gra slot, w krokach RATE. Krótszy pattern zapętla się w slocie; dłuższy jest ucinany. |
| **REPEAT** | 1–16 (1) | Ile razy powtórzyć slot. |

Każdy slot i każde powtórzenie zaczyna pattern od kroku 1. Po ostatnim używanym slocie sekwencer wraca
do pierwszego. Grający slot ma żółtą ramkę.

Edycja pól:

- **Przeciąganie w górę/w dół** lub **kółko myszy** — zmiana wartości.
- **Klik** — zaznacza pole; potem **+** / **−** lub **↑** / **↓** zmieniają wartość, **←** / **→** przechodzą
  do sąsiedniego slotu, **Esc** odznacza.
- **Podwójny klik**, **Enter** lub wpisanie cyfry — wpisanie wartości z klawiatury (puste pole PATTERN = slot pusty).
- **Delete** — wartość domyślna pola.

Gdy sekwencer jest włączony, parametr PATTERN nie zmienia granego patternu, a pasek patternów służy już
tylko do wyboru patternu do edycji.

---

## Przykładowy scenariusz: bas i fraza na 4 takty

Cel: arpeggio szesnastkowe z akcentami i oktawowym skokiem, a co czwarty takt wariacja.

1. **Przygotowanie.** W REAPER na ścieżce MIDI wstaw Harpagan, a za nim syntezator. Stwórz item MIDI
   z jednym akordem (np. C-mol: C, Es, G) trwającym 4 takty, kolejne akordy w kolejnych taktach.
2. **Podstawa.** RATE = **1/16**, GATE = **−40** (krótkie, sprężyste nuty), OCTAVES = **2**.
   W patternie 1: STEPS = **16**, PLAY ORDER = **Lo-Hi**. Odtwórz — słychać równe arpeggio w górę przez dwie oktawy.
3. **Akcenty.** Zakładka **ACCENT**: w DRAW narysuj wysokie słupki (≈90) na krokach 1, 5, 9, 13 i niskie (≈30)
   na pozostałych. Arpeggio zaczyna „pompować” na ćwierćnutach.
4. **Skok oktawowy.** Zakładka **TRANSP**: na kroku 8 i 16 ustaw **+12** (Shift + przeciąganie pozwala trafić
   dokładnie). Zakładka **ORDER**: na kroku 4 ustaw **Off** — oddech w rytmie.
5. **Rolka.** Zakładka **DIV**: na kroku 15 ustaw **2** — dwie trzydziestodwójki przed początkiem taktu.
6. **Polirytm.** Zakładka **LENGTH**: na kroku 1 ustaw **3**, a na pasku pętli zawęź pętlę do kroków 1–3.
   Dłuższa nuta wraca co 3 kroki i przesuwa się względem taktu.
7. **Wariacja.** Prawy klik na pattern **1** → *Copy pattern 1*, prawy klik na **2** → *Paste to pattern 2*.
   Kliknij **2**, na zakładce TRANSP zaznacz (SELECT) kroki 9–16 i naciśnij **RAND** — druga połowa dostaje losowe
   transpozycje. Jeśli wynik się nie podoba, **R** jeszcze raz albo **Cmd+Z**.
8. **Fraza.** W sekwencerze: slot 1 = pattern **1**, LENGTH **16**, REPEAT **3**; slot 2 = pattern **2**, LENGTH **16**,
   REPEAT **1**. Włącz **PATTERN SEQUENCER**. Teraz trzy takty gra pattern 1, czwarty — wariacja.
9. **Zapis.** Zapisz projekt REAPER — wszystkie patterny, sekwencer i parametry zapisują się razem z nim.
   Ustawienia można też zachować jako preset FX w REAPER.

---

## Zapis i automatyzacja

- Patterny i sekwencer zapisują się w stanie wtyczki (projekt REAPER, presety FX).
- Parametry hosta, dostępne do automatyzacji: **Rate, Gate, Swing, Octaves, Transpose, Pattern, Note Release**.
- Ścieżki kroków nie są parametrami hosta — edytuje się je tylko w oknie wtyczki.

## Wskazówki dla REAPER

- **Skróty klawiszowe nie działają?** W oknie FX włącz *Send all keyboard input to plug-in*; inaczej REAPER
  przechwytuje klawisze (np. Cmd+Z cofa wtedy zmianę w projekcie zamiast w Harpaganie — użyj przycisków UNDO / REDO).
- **Żółte podświetlenie kroku wyprzedza dźwięk?** To efekt *Anticipative FX processing* (REAPER przetwarza FX
  z wyprzedzeniem). Na dźwięk nie ma to wpływu.
- Przeskok lub pętla transportu i zatrzymanie od razu wyciszają grane nuty; CC 120/123 (All Sound/Notes Off)
  czyści też trzymane nuty.

## Skróty — podsumowanie

| Skrót | Gdzie | Działanie |
|---|---|---|
| Cmd+Z | okno | Cofnij |
| Shift+Cmd+Z, Cmd+Y | okno | Ponów |
| D / S | siatka | Narzędzie DRAW / SELECT |
| R | siatka | Losuj |
| Cmd+C / Cmd+V | siatka | Kopiuj / wklej kroki |
| Cmd+A | siatka | Zaznacz cały pattern |
| Delete | siatka | Wyczyść (wartości domyślne) |
| Esc | siatka | Zdejmij zaznaczenie |
| + / − / ↑ / ↓ | sekwencer | Zmiana wartości pola |
| ← / → | sekwencer | Sąsiedni slot |
| Enter, cyfra | sekwencer | Wpisanie wartości |
| Delete | sekwencer | Wartość domyślna pola |
