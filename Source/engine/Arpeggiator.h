#pragma once

#include "NoteList.h"
#include "Pattern.h"

#include <limits>
#include <vector>

namespace harpagan
{

struct ArpParams
{
    int rateIndex = kDefaultRateIndex;
    int pattern = 0;         // grany pattern 0..11, gdy sekwencer patternów jest wyłączony
    float gate = 0.0f;       // -100..100 → długość nuty 50%..150% kroku
    float swing = 0.0f;      // 0..100   → opóźnienie co drugiego kroku 0..50% kroku
    int octaves = 1;         // 1..5
    int transpose = 0;       // -12..12 półtonów
    bool noteRelease = true;     // po puszczeniu klawiszy czekaj do następnego kroku z restartem
                                 // (zmiana akordu legato nie restartuje patternu)
};

// Informacje o bloku audio od hosta.
struct BlockInfo
{
    double sampleRate = 48000.0;
    int numSamples = 0;
    double bpm = 120.0;
    bool playing = false;
    double ppq = 0.0; // pozycja początku bloku (ćwierćnuty), ważna gdy playing
};

// Silnik arpeggiatora. Nie zależy od JUCE; w pełni deterministyczny.
//
// Model czasu: kroki leżą na siatce co `rate` ćwierćnut liczonej od początku projektu
// (gdy transport stoi — od chwili naciśnięcia pierwszego klawisza). Swing przesuwa
// nieparzyste kroki siatki, SHIFT — pojedyncze kroki patternu. Terminy liczone są w PPQ,
// a kolejność zdarzeń ustalana po numerze próbki, więc wynik nie zależy od rozmiaru bloku.
class Arpeggiator
{
public:
    Arpeggiator();

    void setParams (const ArpParams& p) noexcept;
    const ArpParams& getParams() const noexcept { return params; }

    void setBank (const Bank& b) noexcept { bank = b; }
    const Bank& getBank() const noexcept { return bank; }

    // Skrót (testy, proste użycie): pattern 1 banku.
    void setPattern (const Pattern& p) noexcept { bank.patterns[0] = p; }

    // Przetwarza jeden blok. `in` musi być posortowane po `sample`.
    // Zdarzenia nie-nutowe są przepuszczane. `out` jest dopisywane (bez czyszczenia).
    void process (const BlockInfo& info, const MidiEvent* in, std::size_t numIn, std::vector<MidiEvent>& out);

    // Natychmiast wycisza grane nuty i zapomina trzymane (np. przy resecie wtyczki).
    void reset (std::vector<MidiEvent>& out, int sample = 0);

    bool isRunning() const noexcept { return ! held.empty() || releaseGrace; }

    // Pozycja ostatnio zagranego kroku (dla GUI); -1 przed pierwszym krokiem.
    int getPlayedPatternStep() const noexcept { return playedPatternStep; }
    int getPlayedPattern() const noexcept { return playedPattern; }  // indeks patternu ostatniego kroku
    int getPlayedSeqSlot() const noexcept { return playedSeqSlot; }  // slot sekwencera, -1 gdy nie gra
    int getPlayedLanePosition (Lane l) const noexcept { return playedLanePos[std::size_t (l)]; }

private:
    struct Sounding
    {
        std::uint8_t channel, pitch;
        double offPpq;
    };

    struct PendingOn
    {
        double onPpq, offPpq;
        std::uint8_t channel, pitch, velocity;
    };

    static constexpr double kNone = -std::numeric_limits<double>::infinity();
    static constexpr double kNever = std::numeric_limits<double>::infinity();

    double rate() const noexcept;
    double gridTime (long long k) const noexcept;
    long long gridIndexAtOrBefore (double t) const noexcept;
    double nextStepTime (double from) noexcept;
    double shiftOffset() noexcept;

    void handleInput (const MidiEvent& e, double t, std::vector<MidiEvent>& out);
    void startArp (double t);
    void fireStep (double t, std::vector<MidiEvent>& out);
    void advanceLanes() noexcept;
    void resetLanes (bool patternResetOnly) noexcept;
    void startNote (int ch, int pitch, int vel, double t, double off, std::vector<MidiEvent>& out);
    void flushSounding (std::vector<MidiEvent>& out, int sample);
    long long sampleIndex (double t) const noexcept;
    int toSample (double t) const noexcept;
    std::uint32_t nextRandom() noexcept;

    const Pattern& pat() const noexcept { return bank.patterns[std::size_t (active)]; }
    int patSteps() const noexcept { return std::clamp (pat().steps, 2, kMaxSteps); }
    int laneStart (Lane l) const noexcept { return pat().lane (l).resolvedStart(); }
    int laneEnd (Lane l) const noexcept { return pat().lane (l).resolvedEnd (patSteps()); }

    int selectedPattern() const noexcept { return std::clamp (params.pattern, 0, kNumPatterns - 1); }
    bool sequencerActive() const noexcept;
    void startPatternChain() noexcept;
    void switchPattern (int index) noexcept;
    void onStepDone() noexcept;
    int laneCurrent (Lane l) noexcept;

    ArpParams params;
    Bank bank;
    int active = 0;              // grany pattern
    NoteList held;
    NoteList::Expanded expanded;
    FixedVector<Sounding, 256> sounding;
    FixedVector<PendingOn, 256> pendingOns;
    FixedVector<ListNote, 8> lastPlayed;

    // stan zegara
    bool wasPlaying = false;
    bool playingNow = false;
    double expectedPpq = kNone;  // spodziewany początek następnego bloku
    double freePpq = 0.0;        // zegar wewnętrzny, gdy transport stoi
    double gridOrigin = 0.0;     // 0 przy transporcie; moment startu przy zegarze wewnętrznym
    long long nextK = 0;         // indeks siatki następnego kroku
    bool haveNextK = false;
    double forcedStep = kNever;  // start „spóźnionego” akordu poza siatką
    double lastFire = kNone;     // czas ostatniego kroku (kroki nie cofają się w czasie)
    bool releaseGrace = false;   // klawisze puszczone, czekamy do następnego kroku (Note release)

    // stan bloku
    double blockStart = 0.0;
    double ppqPerSample = 0.0;
    double ppqPerSecond = 2.0;
    int blockLength = 0;

    // stan patternu
    int patternStep = 0;
    bool awaitingFirstStep = false; // krok 1 jeszcze nie zagrał — zmiana parametru PATTERN wchodzi od razu
    std::array<Cursor, kNumLanes> laneCursor {};
    std::array<int, kNumLanes> lanePos {};
    std::array<int, kNumLanes> playedLanePos { -1, -1, -1, -1, -1, -1, -1, -1 };
    int playedPatternStep = -1;
    int playedPattern = 0;
    int playedSeqSlot = -1;

    // stan sekwencera patternów
    int seqSlot = -1;
    int seqStepCount = 0;
    int seqRepeat = 0;
    Cursor noteCursor;
    std::uint32_t rng = 0x9E3779B9u;
};

} // namespace harpagan
