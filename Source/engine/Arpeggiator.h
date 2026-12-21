#pragma once

#include "NoteList.h"

#include <limits>
#include <vector>

namespace harpagan
{

struct ArpParams
{
    int rateIndex = kDefaultRateIndex;
    int steps = 16;          // LEN: 2–32
    float gate = 0.0f;       // -100..100 → długość nuty 50%..150% kroku
    float swing = 0.0f;      // 0..100   → opóźnienie co drugiego kroku 0..50% kroku
    int octaves = 1;         // 1..5
    int transpose = 0;       // -12..12 półtonów
    PlayOrder playOrder = PlayOrder::LoHi;
    bool resetOnNewNote = false;     // każda nowa nuta restartuje pattern
    bool resetNotesOnPatternEnd = false; // indeks listy nut wraca na początek po LEN krokach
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
// nieparzyste kroki siatki. Wszystkie terminy (kroki, note-off) liczone są w PPQ,
// więc wynik nie zależy od rozmiaru bloku.
class Arpeggiator
{
public:
    Arpeggiator();

    void setParams (const ArpParams& p) noexcept { params = p; }
    const ArpParams& getParams() const noexcept { return params; }

    // Przetwarza jeden blok. `in` musi być posortowane po `sample`.
    // Zdarzenia nie-nutowe są przepuszczane. `out` jest dopisywane (bez czyszczenia).
    void process (const BlockInfo& info, const MidiEvent* in, std::size_t numIn, std::vector<MidiEvent>& out);

    // Natychmiast wycisza grane nuty i zapomina trzymane (np. przy resecie wtyczki).
    void reset (std::vector<MidiEvent>& out, int sample = 0);

    bool isRunning() const noexcept { return ! held.empty(); }
    int getPatternStep() const noexcept { return patternStep; }

private:
    struct Sounding
    {
        std::uint8_t channel, pitch;
        double offPpq;
    };

    static constexpr double kNone = -std::numeric_limits<double>::infinity();
    static constexpr double kNever = std::numeric_limits<double>::infinity();

    double rate() const noexcept;
    double stepTime (long long k) const noexcept;
    double nextStepTime (double from) const noexcept;
    long long gridIndexAtOrBefore (double t) const noexcept;

    void handleInput (const MidiEvent& e, double t, std::vector<MidiEvent>& out);
    void fireStep (double t, std::vector<MidiEvent>& out);
    void startNote (int ch, int pitch, int vel, double t, double off, std::vector<MidiEvent>& out);
    void flushSounding (std::vector<MidiEvent>& out, int sample);
    void resetPattern() noexcept;
    long long sampleIndex (double t) const noexcept;
    int toSample (double t) const noexcept;

    ArpParams params;
    NoteList held;
    NoteList::Expanded expanded;
    FixedVector<Sounding, 256> sounding;

    // stan zegara
    bool wasPlaying = false;
    double expectedPpq = kNone;  // spodziewany początek następnego bloku
    double freePpq = 0.0;        // zegar wewnętrzny, gdy transport stoi
    double gridOrigin = 0.0;     // 0 przy transporcie; moment startu przy zegarze wewnętrznym
    double lastStepPpq = kNone;  // czas ostatniego odpalonego kroku siatki
    double forcedStep = kNever;  // start „spóźnionego” akordu poza siatką
    bool playingNow = false;

    // stan bloku
    double blockStart = 0.0;
    double ppqPerSample = 0.0;
    double ppqPerSecond = 2.0;
    int blockLength = 0;

    // stan patternu
    int patternStep = 0;
    std::size_t noteIndex = 0;
};

} // namespace harpagan
