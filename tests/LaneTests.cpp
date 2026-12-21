#include "Harness.h"

#include <catch2/catch_test_macros.hpp>

using namespace harpagan;
using namespace harpagan::test;
using V = std::vector<int>;
using L = std::vector<long long>;

namespace
{
    constexpr int C = 60, E = 64, G = 67;
    constexpr long long kStep = 6000; // 1/16 przy 120 BPM i 48 kHz

    std::vector<Note> play (const Pattern& pat, std::vector<int> chordNotes, int numSteps, ArpParams p = {})
    {
        Arpeggiator arp;
        arp.setParams (p);
        arp.setPattern (pat);
        std::vector<AbsEvent> in;
        for (int n : chordNotes) in.push_back (on (0, n));
        for (int n : chordNotes) in.push_back (off (numSteps * kStep, n));
        return toNotes (Host {}.run (arp, in, (numSteps + 4) * kStep));
    }

    void setValues (Pattern& pat, Lane l, std::vector<int> v)
    {
        for (std::size_t i = 0; i < v.size(); ++i)
            pat.lane (l).values[i] = std::int16_t (v[i]);
    }

    V walk (int start, int end, LoopDir dir, int n)
    {
        Cursor c;
        V out;
        for (int i = 0; i < n; ++i)
        {
            out.push_back (c.current (start, end, dir));
            c.advance (start, end, dir);
        }
        return out;
    }

    int order (OrderMode m) { return int (m); }
}

TEST_CASE ("Cursor: kierunki pętli")
{
    CHECK (walk (0, 3, LoopDir::Up, 6) == V { 0, 1, 2, 3, 0, 1 });
    CHECK (walk (0, 3, LoopDir::Down, 6) == V { 3, 2, 1, 0, 3, 2 });
    CHECK (walk (0, 3, LoopDir::UpAlt, 9) == V { 0, 1, 2, 3, 2, 1, 0, 1, 2 });
    CHECK (walk (0, 3, LoopDir::DownAlt, 9) == V { 3, 2, 1, 0, 1, 2, 3, 2, 1 });
    CHECK (walk (2, 2, LoopDir::UpAlt, 3) == V { 2, 2, 2 });
    CHECK (walk (4, 6, LoopDir::Up, 4) == V { 4, 5, 6, 4 });
}

TEST_CASE ("ORDER: LOOP DIR steruje kierunkiem po liście nut")
{
    Pattern pat;
    pat.lane (Lane::Order).dir = LoopDir::UpAlt;
    CHECK (pitches (play (pat, { C, E, G }, 7)) == V { C, E, G, E, C, E, G });

    pat.lane (Lane::Order).dir = LoopDir::Down;
    CHECK (pitches (play (pat, { C, E, G }, 4)) == V { G, E, C, G });
}

TEST_CASE ("ORDER: tryby kroków")
{
    Pattern pat;
    setValues (pat, Lane::Order, { order (OrderMode::Next), order (OrderMode::Prev), order (OrderMode::First),
                                   order (OrderMode::Last), order (OrderMode::Hi), order (OrderMode::Low),
                                   order (OrderMode::Off), order (OrderMode::Next) });
    ArpParams p;
    p.playOrder = PlayOrder::AsPlayed;

    // lista As Played: E C G
    auto notes = play (pat, { E, C, G }, 8, p);
    CHECK (pitches (notes) == V { E, E, E, G, G, C, C });
    CHECK (notes[6].on == 7 * kStep); // krok 6 (Off) milczy
}

TEST_CASE ("ORDER: wyłączony krok wycisza nutę, ale lista idzie dalej")
{
    Pattern pat;
    pat.lane (Lane::Order).enabled[1] = false;
    auto notes = play (pat, { C, E, G }, 4);
    CHECK (pitches (notes) == V { C, G, C });
    CHECK (onsets (notes) == L { 0, 2 * kStep, 3 * kStep });
}

TEST_CASE ("ORDER Rnd jest deterministyczne i wybiera z listy")
{
    Pattern pat;
    pat.lane (Lane::Order).values.fill (std::int16_t (OrderMode::Rnd));
    auto a = pitches (play (pat, { C, E, G }, 16));
    auto b = pitches (play (pat, { C, E, G }, 16));
    CHECK (a == b);
    for (int n : a) CHECK ((n == C || n == E || n == G));
}

TEST_CASE ("LENGTH mnoży długość nuty")
{
    Pattern pat;
    setValues (pat, Lane::Length, { 2, 1 });
    auto notes = play (pat, { C, E }, 2);
    REQUIRE (notes.size() == 2);
    CHECK (notes[0].off - notes[0].on == 2 * kStep);
    CHECK (notes[1].off - notes[1].on == kStep);
}

TEST_CASE ("GATE (ścieżka) nadpisuje globalne GATE tylko gdy jest włączona")
{
    Pattern pat;
    setValues (pat, Lane::Gate, { 50, -50 });
    ArpParams p;
    p.gate = -100.0f; // globalnie 50%

    auto notes = play (pat, { C, E }, 2, p);
    CHECK (notes[0].off - notes[0].on == kStep / 2); // ścieżka wyłączona domyślnie

    pat.lane (Lane::Gate).on = true;
    notes = play (pat, { C, E }, 2, p);
    CHECK (notes[0].off - notes[0].on == kStep * 3 / 2);
    CHECK (notes[1].off - notes[1].on == kStep / 2);

    // przykład z manuala: LENGTH 2, GATE 50 → 3 kroki
    setValues (pat, Lane::Length, { 2 });
    notes = play (pat, { C, E }, 1, p);
    CHECK (notes[0].off - notes[0].on == 3 * kStep);
}

TEST_CASE ("ACCENT podnosi velocity akcentu i ścisza resztę, gdy trzeba")
{
    Pattern pat;
    setValues (pat, Lane::Accent, { 100, 50, 25 });
    auto notes = play (pat, { C }, 3); // velocity wejścia 100
    REQUIRE (notes.size() == 3);
    CHECK (notes[0].velocity == 127);
    CHECK (notes[1].velocity == 64);
    CHECK (notes[2].velocity == 32);

    Pattern soft;
    setValues (soft, Lane::Accent, { 50, 25 });
    notes = play (soft, { C }, 2);
    CHECK (notes[0].velocity == 100); // bez akcentów > 50 nic się nie zmienia
    CHECK (notes[1].velocity == 50);
}

TEST_CASE ("TRANSP dodaje się do globalnej transpozycji")
{
    Pattern pat;
    setValues (pat, Lane::Transp, { 0, 12, -1 });
    ArpParams p;
    p.transpose = 1;
    CHECK (pitches (play (pat, { C }, 3, p)) == V { C + 1, C + 13, C });
}

TEST_CASE ("DIV dzieli krok na powtórzenia tej samej nuty")
{
    Pattern pat;
    setValues (pat, Lane::Div, { 3, 1 });
    auto notes = play (pat, { C, E }, 2);
    CHECK (pitches (notes) == V { C, C, C, E });
    CHECK (onsets (notes) == L { 0, kStep / 3, 2 * kStep / 3, kStep });
    CHECK (notes[0].off - notes[0].on == kStep / 3);
}

TEST_CASE ("SHIFT przesuwa krok w czasie, także do tyłu")
{
    Pattern pat;
    setValues (pat, Lane::Shift, { 0, 50, -50, 0 });
    auto notes = play (pat, { C, E }, 4);
    CHECK (onsets (notes) == L { 0, kStep + kStep / 2, 2 * kStep - kStep / 2, 3 * kStep });
}

TEST_CASE ("SEQ gra wybrane nuty (od najniższej) jako akord")
{
    Pattern pat;
    setValues (pat, Lane::Seq, { 0b101, 0, 0b010 });
    ArpParams p;
    p.playOrder = PlayOrder::HiLo;
    auto notes = play (pat, { E, G, C }, 3, p);
    CHECK (pitches (notes) == V { C, G, G, E });
    CHECK (onsets (notes) == L { 0, 0, kStep, 2 * kStep });
}

TEST_CASE ("Ścieżka ma własną pętlę niezależną od długości patternu")
{
    Pattern pat;
    setValues (pat, Lane::Transp, { 0, 12 });
    pat.lane (Lane::Transp).loopEnd = 1;
    ArpParams p;
    p.steps = 3;
    CHECK (pitches (play (pat, { C }, 6, p)) == V { C, C + 12, C, C, C + 12, C });

    pat.lane (Lane::Transp).resetOnPatternReset = false;
    CHECK (pitches (play (pat, { C }, 6, p)) == V { C, C + 12, C, C + 12, C, C + 12 });
}

TEST_CASE ("Wyłączona ścieżka i wyłączony krok dają wartości domyślne")
{
    Pattern pat;
    setValues (pat, Lane::Transp, { 5, 5 });
    pat.lane (Lane::Transp).enabled[1] = false;
    CHECK (pitches (play (pat, { C }, 2)) == V { C + 5, C });

    pat.lane (Lane::Transp).on = false;
    CHECK (pitches (play (pat, { C }, 2)) == V { C, C });
}

TEST_CASE ("Ścieżki: wynik nie zależy od rozmiaru bloku")
{
    Pattern pat;
    setValues (pat, Lane::Div, { 3, 1, 2, 1, 5 });
    setValues (pat, Lane::Shift, { 0, -30, 20, 0, 13 });
    setValues (pat, Lane::Length, { 1, 3, 1, 2 });
    pat.lane (Lane::Order).dir = LoopDir::UpAlt;
    ArpParams p;
    p.swing = 40.0f;
    p.rateIndex = 12;

    std::vector<AbsEvent> in { on (0, C), on (700, E), on (9000, G), off (50000, C), off (80000, E), off (81000, G) };
    std::vector<std::vector<AbsEvent>> results;
    for (int bs : { 32, 480, 2048 })
    {
        Host h;
        h.blockSize = bs;
        Arpeggiator arp;
        arp.setParams (p);
        arp.setPattern (pat);
        results.push_back (h.run (arp, in, 100000));
    }
    auto key = [] (const std::vector<AbsEvent>& v)
    {
        std::vector<std::tuple<long long, int, int>> k;
        for (auto& e : v) k.emplace_back (e.sample, e.event.status, e.event.data1);
        return k;
    };
    CHECK (results[0].size() > 20);
    CHECK (key (results[0]) == key (results[1]));
    CHECK (key (results[0]) == key (results[2]));
}

TEST_CASE ("Pozycja dla GUI wskazuje krok, który właśnie zagrał")
{
    Pattern pat;
    pat.lane (Lane::Transp).loopEnd = 2; // pętla 3 kroków przy patternie 16
    Arpeggiator arp;
    arp.setPattern (pat);

    std::vector<MidiEvent> out;
    MidiEvent in[] = { MidiEvent::noteOn (0, 0, C, 100) };
    BlockInfo b { 48000.0, int (kStep), 120.0, true, 0.0 };

    arp.process (b, in, 1, out); // krok 0
    CHECK (arp.getPlayedPatternStep() == 0);
    CHECK (arp.getPlayedLanePosition (Lane::Order) == 0);

    std::vector<int> transp, order;
    for (int i = 1; i <= 4; ++i)
    {
        b.ppq = double (i) * 0.25;
        arp.process (b, nullptr, 0, out); // kroki 1..4
        transp.push_back (arp.getPlayedLanePosition (Lane::Transp));
        order.push_back (arp.getPlayedPatternStep());
    }
    CHECK (order == V { 1, 2, 3, 4 });
    CHECK (transp == V { 1, 2, 0, 1 });
}
