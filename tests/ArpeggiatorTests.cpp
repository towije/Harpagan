#include "Harness.h"

#include <catch2/catch_test_macros.hpp>

using namespace harpagan;
using namespace harpagan::test;
using V = std::vector<int>;

namespace
{
    constexpr int C = 60, E = 64, G = 67;
    constexpr long long kStep = 6000; // 1/16 przy 120 BPM i 48 kHz

    std::vector<Note> play (ArpParams p, std::vector<AbsEvent> in, long long total, Host host = {}, Pattern pat = {})
    {
        Arpeggiator arp;
        arp.setParams (p);
        arp.setPattern (pat);
        return toNotes (host.run (arp, std::move (in), total));
    }

    std::vector<AbsEvent> chord (long long at, long long until, std::vector<int> notes)
    {
        std::vector<AbsEvent> ev;
        for (int n : notes) ev.push_back (on (at, n));
        for (int n : notes) ev.push_back (off (until, n));
        return ev;
    }
}

// ─── NoteList ────────────────────────────────────────────────────────────────

TEST_CASE ("NoteList: kolejności i oktawy")
{
    NoteList list;
    list.noteOn (0, G, 100);
    list.noteOn (0, C, 100);
    list.noteOn (0, E, 100);

    NoteList::Expanded out;
    auto get = [&] (PlayOrder o, int oct)
    {
        list.build (o, oct, out);
        V v;
        for (auto& n : out) v.push_back (n.pitch);
        return v;
    };

    CHECK (get (PlayOrder::LoHi, 1) == V { C, E, G });
    CHECK (get (PlayOrder::HiLo, 1) == V { G, E, C });
    CHECK (get (PlayOrder::AsPlayed, 1) == V { G, C, E });
    CHECK (get (PlayOrder::Reversed, 1) == V { E, C, G });
    CHECK (get (PlayOrder::LoHi, 2) == V { C, E, G, C + 12, E + 12, G + 12 });
    CHECK (get (PlayOrder::HiLo, 2) == V { G + 12, E + 12, C + 12, G, E, C });

    list.noteOff (0, C);
    CHECK (get (PlayOrder::LoHi, 1) == V { E, G });
}

TEST_CASE ("NoteList: oktawy powyżej 127 są pomijane")
{
    NoteList list;
    list.noteOn (0, 120, 100);
    NoteList::Expanded out;
    list.build (PlayOrder::LoHi, 3, out);
    REQUIRE (out.size() == 1);
}

// ─── Rdzeń arpeggia ──────────────────────────────────────────────────────────

TEST_CASE ("Akord Lo-Hi gra kolejne nuty co krok, zsynchronizowane z siatką")
{
    auto notes = play ({}, chord (0, 8 * kStep, { G, C, E }), 10 * kStep);

    REQUIRE (notes.size() == 8);
    CHECK (pitches (notes) == V { C, E, G, C, E, G, C, E });
    for (std::size_t i = 0; i < notes.size(); ++i)
    {
        CHECK (notes[i].on == (long long) i * kStep);
        CHECK (notes[i].off == (long long) (i + 1) * kStep); // gate 0 = pełny krok
        CHECK (notes[i].velocity == 100);
    }
}

TEST_CASE ("PLAY ORDER i OCTAVES w pętli arpeggia")
{
    ArpParams p;
    Pattern pat;
    pat.playOrder = PlayOrder::HiLo;
    p.octaves = 2;
    auto notes = play (p, chord (0, 7 * kStep, { C, E, G }), 8 * kStep, {}, pat);
    CHECK (pitches (notes) == V { G + 12, E + 12, C + 12, G, E, C, G + 12 });

    pat.playOrder = PlayOrder::AsPlayed;
    p.octaves = 1;
    notes = play (p, chord (0, 4 * kStep, { E, C, G }), 5 * kStep, {}, pat);
    CHECK (pitches (notes) == V { E, C, G, E });
}

TEST_CASE ("RATE zmienia długość kroku")
{
    ArpParams p;
    p.rateIndex = 8; // 1/8
    auto notes = play (p, chord (0, 4 * kStep, { C, E }), 5 * kStep);
    CHECK (onsets (notes) == std::vector<long long> { 0, 2 * kStep });
}

TEST_CASE ("GATE skraca i wydłuża nuty")
{
    ArpParams p;
    p.gate = -100.0f;
    auto notes = play (p, chord (0, 2 * kStep, { C, E }), 4 * kStep);
    REQUIRE (notes.size() == 2);
    CHECK (notes[0].off - notes[0].on == kStep / 2);

    p.gate = 100.0f;
    notes = play (p, chord (0, 2 * kStep, { C, E }), 4 * kStep);
    REQUIRE (notes.size() == 2);
    CHECK (notes[0].off - notes[0].on == kStep * 3 / 2);
    CHECK (notes[1].off - notes[1].on == kStep * 3 / 2); // gra do końca po puszczeniu klawisza
}

TEST_CASE ("GATE > 0 na jednej nucie: note-off przed ponownym note-on")
{
    ArpParams p;
    p.gate = 100.0f;
    Arpeggiator arp;
    arp.setParams (p);
    auto ev = Host {}.run (arp, { on (0, C), off (3 * kStep, C) }, 5 * kStep);

    // ciąg zdarzeń w kroku 1: off(C), on(C) w tej samej próbce
    std::vector<std::pair<long long, bool>> seq;
    for (auto& e : ev) seq.push_back ({ e.sample, e.event.isNoteOn() });
    REQUIRE (seq.size() >= 4);
    CHECK (seq[0] == std::pair<long long, bool> { 0, true });
    CHECK (seq[1] == std::pair<long long, bool> { kStep, false });
    CHECK (seq[2] == std::pair<long long, bool> { kStep, true });

    int balance = 0;
    for (auto& e : ev) balance += e.event.isNoteOn() ? 1 : -1;
    CHECK (balance == 0);
}

TEST_CASE ("SWING opóźnia co drugi krok siatki")
{
    ArpParams p;
    p.swing = 100.0f;
    auto notes = play (p, chord (0, 4 * kStep, { C, E }), 5 * kStep);
    CHECK (onsets (notes) == std::vector<long long> { 0, kStep + kStep / 2, 2 * kStep, 3 * kStep + kStep / 2 });
}

TEST_CASE ("TRANSPOSE przesuwa wszystkie nuty")
{
    ArpParams p;
    p.transpose = -12;
    auto notes = play (p, chord (0, 2 * kStep, { C, E }), 3 * kStep);
    CHECK (pitches (notes) == V { C - 12, E - 12 });
}

TEST_CASE ("LEN: domyślnie lista nut leci dalej, z resetem wraca na początek")
{
    ArpParams p;
    Pattern pat;
    pat.steps = 2;
    auto notes = play (p, chord (0, 4 * kStep, { C, E, G }), 5 * kStep, {}, pat);
    CHECK (pitches (notes) == V { C, E, G, C });

    pat.lane (Lane::Order).resetOnPatternReset = true;
    notes = play (p, chord (0, 4 * kStep, { C, E, G }), 5 * kStep, {}, pat);
    CHECK (pitches (notes) == V { C, E, C, E });
}

TEST_CASE ("Zmiana akordu bez puszczania kontynuuje pozycję; Reset on new note zaczyna od nowa")
{
    // C E trzymane; po 3 krokach dochodzi G
    std::vector<AbsEvent> in { on (0, C), on (0, E), on (3 * kStep - 100, G),
                               off (6 * kStep, C), off (6 * kStep, E), off (6 * kStep, G) };
    auto notes = play ({}, in, 7 * kStep);
    CHECK (pitches (notes) == V { C, E, C, E, G, C });

    Pattern pat;
    pat.resetOnNewNote = true;
    notes = play ({}, in, 7 * kStep, {}, pat);
    CHECK (pitches (notes) == V { C, E, C, C, E, G });
}

TEST_CASE ("Po puszczeniu klawiszy arp milknie, ostatnia nuta kończy się normalnie")
{
    auto notes = play ({}, chord (0, 2 * kStep + 10, { C, E }), 6 * kStep);
    REQUIRE (notes.size() == 3);
    CHECK (notes[2].on == 2 * kStep);
    CHECK (notes[2].off == 3 * kStep);
}

TEST_CASE ("Akord w środku kroku czeka na następny krok siatki")
{
    auto notes = play ({}, chord (kStep / 2, 3 * kStep, { C }), 4 * kStep);
    REQUIRE (! notes.empty());
    CHECK (notes[0].on == kStep);
}

TEST_CASE ("Akord lekko spóźniony startuje od razu, z kompletem nut")
{
    // 10 ms po kroku 1, nuty akordu w tej samej próbce
    const long long late = kStep + 480;
    Pattern pat;
    pat.playOrder = PlayOrder::HiLo;
    auto notes = play ({}, chord (late, 4 * kStep, { C, E, G }), 5 * kStep, {}, pat);
    REQUIRE (notes.size() == 3);
    CHECK (notes[0].on == late);
    CHECK (notes[0].pitch == G); // cały akord zebrany przed pierwszym krokiem
    CHECK (notes[1].on == 2 * kStep);
}

TEST_CASE ("Wynik nie zależy od rozmiaru bloku")
{
    ArpParams p;
    p.swing = 37.0f;
    p.gate = 23.0f;
    p.octaves = 2;
    p.rateIndex = 12; // 1/16T
    std::vector<AbsEvent> in { on (1234, C), on (5000, E), on (17000, G), off (40000, E), off (90000, C), off (95000, G) };

    Host a, b, c;
    a.blockSize = 64;
    b.blockSize = 512;
    c.blockSize = 4096;

    Arpeggiator x, y, z;
    x.setParams (p);
    y.setParams (p);
    z.setParams (p);
    auto ea = a.run (x, in, 120000), eb = b.run (y, in, 120000), ec = c.run (z, in, 120000);

    auto same = [] (auto& l, auto& r)
    {
        if (l.size() != r.size()) return false;
        for (std::size_t i = 0; i < l.size(); ++i)
            if (l[i].sample != r[i].sample || l[i].event.status != r[i].event.status || l[i].event.data1 != r[i].event.data1)
                return false;
        return true;
    };
    CHECK (ea.size() > 10);
    for (std::size_t i = 0; i < std::max (ea.size(), eb.size()); ++i)
    {
        auto pr = [] (auto& v, std::size_t i) { return i < v.size() ? std::to_string (v[i].sample) + (v[i].event.isNoteOn() ? " on " : " off ") + std::to_string (v[i].event.data1) : std::string ("-"); };
        if (pr (ea, i) != pr (eb, i)) UNSCOPED_INFO (i << ": " << pr (ea, i) << " | " << pr (eb, i));
    }
    CHECK (same (ea, eb));
    CHECK (same (ea, ec));
}

// ─── Transport i zdarzenia specjalne ─────────────────────────────────────────

TEST_CASE ("Skok transportu wycisza grane nuty")
{
    Arpeggiator arp;
    ArpParams p;
    p.gate = 100.0f;
    arp.setParams (p);

    std::vector<MidiEvent> out;
    MidiEvent in[] = { MidiEvent::noteOn (0, 0, C, 100) };
    arp.process ({ 48000.0, 512, 120.0, true, 0.0 }, in, 1, out);
    REQUIRE (out.size() == 1);

    out.clear();
    arp.process ({ 48000.0, 512, 120.0, true, 16.0 }, nullptr, 0, out); // pętla/przewinięcie
    REQUIRE (! out.empty());
    CHECK (out[0].isNoteOff());
    CHECK (out[0].sample == 0);
}

TEST_CASE ("Transport zatrzymany: arp startuje od razu na zegarze wewnętrznym")
{
    Host h;
    h.playing = false;
    auto notes = play ({}, chord (1000, 1000 + 3 * kStep, { C, E }), 5 * kStep, h);
    CHECK (onsets (notes) == std::vector<long long> { 1000, 1000 + kStep, 1000 + 2 * kStep });
}

TEST_CASE ("Zdarzenia nie-nutowe przechodzą, All Notes Off czyści stan")
{
    Arpeggiator arp;
    ArpParams p;
    p.gate = 100.0f;
    arp.setParams (p);
    std::vector<MidiEvent> out;

    MidiEvent in1[] = { MidiEvent::noteOn (0, 0, C, 100), { 10, 0xB0, 1, 64 } };
    arp.process ({ 48000.0, 512, 120.0, true, 0.0 }, in1, 2, out);
    REQUIRE (out.size() == 2);
    CHECK (out[1].type() == 0xB0);
    CHECK (out[1].sample == 10);

    out.clear();
    MidiEvent in2[] = { { 5, 0xB0, 123, 0 } };
    arp.process ({ 48000.0, 512, 120.0, true, 512.0 / 24000.0 }, in2, 1, out);
    REQUIRE (out.size() == 2);
    CHECK (out[0].isNoteOff());
    CHECK (out[1].isAllNotesOff());
    CHECK (! arp.isRunning());
}

// ─── Note release ────────────────────────────────────────────────────────────

namespace
{
    // dwa akordy legato: koniec pierwszego i początek drugiego w tej samej próbce
    std::vector<AbsEvent> legatoChords (long long change, long long end)
    {
        return { on (0, C), on (0, E), off (change, C), off (change, E),
                 on (change, C + 2), on (change, E + 2), off (end, C + 2), off (end, E + 2) };
    }
}

TEST_CASE ("Note release: zmiana akordu legato nie restartuje patternu")
{
    Arpeggiator arp;
    Pattern pat;
    pat.steps = 6;
    arp.setPattern (pat);

    std::vector<int> steps;
    Host h;
    h.blockSize = int (kStep);
    auto in = legatoChords (3 * kStep, 9 * kStep);
    std::vector<MidiEvent> out;
    std::size_t next = 0;
    for (int i = 0; i < 9; ++i)
    {
        std::vector<MidiEvent> block;
        while (next < in.size() && in[next].sample < (i + 1) * kStep)
        {
            auto e = in[next].event;
            e.sample = int (in[next].sample - i * kStep);
            block.push_back (e);
            ++next;
        }
        arp.process ({ 48000.0, int (kStep), 120.0, true, i * 0.25 }, block.data(), block.size(), out);
        steps.push_back (arp.getPlayedPatternStep() + 1);
    }
    CHECK (steps == V { 1, 2, 3, 4, 5, 6, 1, 2, 3 });
}

TEST_CASE ("Note release wyłączone: każde puszczenie restartuje pattern")
{
    ArpParams p;
    p.noteRelease = false;
    auto notes = play (p, legatoChords (3 * kStep, 6 * kStep), 7 * kStep);
    // po zmianie akordu lista nut zaczyna od początku (dolna nuta)
    CHECK (pitches (notes) == V { C, E, C, C + 2, E + 2, C + 2 });

    p.noteRelease = true;
    notes = play (p, legatoChords (3 * kStep, 6 * kStep), 7 * kStep);
    // pozycja na liście nut idzie dalej
    CHECK (pitches (notes) == V { C, E, C, E + 2, C + 2, E + 2 });
}

TEST_CASE ("Note release: klawisz po następnym kroku startuje pattern od nowa")
{
    std::vector<AbsEvent> in { on (0, C), off (2 * kStep - 10, C), on (3 * kStep + 100, E), off (5 * kStep, E) };
    Arpeggiator arp;
    auto ev = Host {}.run (arp, in, 6 * kStep);
    auto notes = toNotes (ev);
    // C na krokach 0,1; krok 2 bez klawiszy kończy grace; E zaczyna od razu (spóźnienie 100 próbek)
    CHECK (onsets (notes) == std::vector<long long> { 0, kStep, 3 * kStep + 100, 4 * kStep });
}
