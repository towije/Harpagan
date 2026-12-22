#include "Harness.h"

#include <catch2/catch_test_macros.hpp>

using namespace harpagan;
using namespace harpagan::test;
using V = std::vector<int>;

namespace
{
    constexpr int C = 60;
    constexpr long long kStep = 6000; // 1/16 przy 120 BPM i 48 kHz

    // Bank, w którym pattern i transponuje o i półtonów — po wysokości widać, który gra.
    Bank makeBank()
    {
        Bank b;
        for (int i = 0; i < kNumPatterns; ++i)
            b.patterns[std::size_t (i)].lane (Lane::Transp).values.fill (std::int16_t (i));
        return b;
    }

    struct Trace
    {
        V pattern, step, slot;
    };

    // Gra trzymane C przez `numSteps` kroków, krok po kroku; `each` może zmienić parametry przed krokiem.
    template <typename Fn>
    Trace run (const Bank& bank, ArpParams p, int numSteps, Fn&& each)
    {
        Arpeggiator arp;
        arp.setBank (bank);
        arp.setParams (p);
        std::vector<MidiEvent> out;
        Trace t;
        for (int i = 0; i < numSteps; ++i)
        {
            each (i, p);
            arp.setParams (p);
            MidiEvent in[] = { MidiEvent::noteOn (0, 0, C, 100) };
            arp.process ({ 48000.0, int (kStep), 120.0, true, i * 0.25 }, in, i == 0 ? 1 : 0, out);
            t.pattern.push_back (arp.getPlayedPattern() + 1);
            t.step.push_back (arp.getPlayedPatternStep() + 1);
            t.slot.push_back (arp.getPlayedSeqSlot() + 1);
        }
        return t;
    }

    Trace run (const Bank& bank, ArpParams p, int numSteps)
    {
        return run (bank, p, numSteps, [] (int, ArpParams&) {});
    }
}

TEST_CASE ("Parametr PATTERN wybiera grany pattern")
{
    ArpParams p;
    p.pattern = 2;
    Arpeggiator arp;
    arp.setBank (makeBank());
    arp.setParams (p);
    auto notes = toNotes (Host {}.run (arp, { on (0, C), off (2 * kStep, C) }, 3 * kStep));
    CHECK (pitches (notes) == V { C + 2, C + 2 });
}

TEST_CASE ("Zmiana PATTERN w trakcie grania wchodzi z końcem bieżącego patternu")
{
    auto bank = makeBank();
    bank.patterns[0].steps = 4;
    auto t = run (bank, {}, 7, [] (int i, ArpParams& p) { if (i == 2) p.pattern = 1; });
    CHECK (t.pattern == V { 1, 1, 1, 1, 2, 2, 2 });
    CHECK (t.step == V { 1, 2, 3, 4, 1, 2, 3 });
}

TEST_CASE ("Zmiana PATTERN dokładnie na linii patternu wchodzi od razu")
{
    auto bank = makeBank();
    bank.patterns[0].steps = 4;
    auto t = run (bank, {}, 7, [] (int i, ArpParams& p) { if (i == 4) p.pattern = 1; });
    CHECK (t.pattern == V { 1, 1, 1, 1, 2, 2, 2 });
    CHECK (t.step == V { 1, 2, 3, 4, 1, 2, 3 });
}

TEST_CASE ("Zmiana PATTERN po zagraniu kroku 1 czeka na koniec patternu")
{
    auto bank = makeBank();
    bank.patterns[0].steps = 4;
    auto t = run (bank, {}, 9, [] (int i, ArpParams& p) { if (i == 5) p.pattern = 1; });
    CHECK (t.pattern == V { 1, 1, 1, 1, 1, 1, 1, 1, 2 });
}

TEST_CASE ("Zmiana PATTERN między ostatnim krokiem a linią: liczy się ostatni wybór")
{
    auto bank = makeBank();
    bank.patterns[0].steps = 4;
    Arpeggiator arp;
    arp.setBank (bank);
    ArpParams p;
    std::vector<AbsEvent> events;
    std::vector<MidiEvent> out;
    const int block = 500; // 12 bloków na krok; linia patternu w bloku 48
    for (int i = 0; i < 60; ++i)
    {
        if (i == 40) p.pattern = 1;
        if (i == 47) p.pattern = 2;
        arp.setParams (p);
        MidiEvent in[] = { MidiEvent::noteOn (0, 0, C, 100) };
        out.clear();
        arp.process ({ 48000.0, block, 120.0, true, i * block / 24000.0 }, in, i == 0 ? 1 : 0, out);
        for (auto& e : out)
            events.push_back ({ (long long) i * block + e.sample, e });
    }
    auto notes = toNotes (events);
    CHECK (pitches (notes) == V { C, C, C, C, C + 2 });
    CHECK (onsets (notes) == std::vector<long long> { 0, kStep, 2 * kStep, 3 * kStep, 4 * kStep });
}

TEST_CASE ("Ustawienia patternu: każdy pattern ma własną długość")
{
    auto bank = makeBank();
    bank.patterns[0].steps = 3;
    bank.patterns[1].steps = 5;
    CHECK (run (bank, {}, 7).step == V { 1, 2, 3, 1, 2, 3, 1 });
    ArpParams p;
    p.pattern = 1;
    CHECK (run (bank, p, 7).step == V { 1, 2, 3, 4, 5, 1, 2 });
}

TEST_CASE ("Sekwencer patternów: length, repeat i pomijanie pustych slotów")
{
    auto bank = makeBank();
    auto& seq = bank.sequencer;
    seq.on = true;
    seq.slots[0] = { 0, 2, 2 };  // pattern 1, 2 kroki, 2 razy
    seq.slots[2] = { 1, 3, 1 };  // slot 2 pusty (pomijany); pattern 2, 3 kroki

    auto t = run (bank, {}, 11);
    CHECK (t.pattern == V { 1, 1, 1, 1, 2, 2, 2, 1, 1, 1, 1 });
    CHECK (t.step == V { 1, 2, 1, 2, 1, 2, 3, 1, 2, 1, 2 }); // każde powtórzenie od kroku 1
    CHECK (t.slot == V { 1, 1, 1, 1, 3, 3, 3, 1, 1, 1, 1 });
}

TEST_CASE ("Sekwencer: slot dłuższy niż pattern zapętla pattern w obrębie slotu")
{
    auto bank = makeBank();
    bank.patterns[3].steps = 2;
    bank.sequencer.on = true;
    bank.sequencer.slots[0] = { 3, 5, 1 };
    bank.sequencer.slots[1] = { 0, 1, 1 };

    auto t = run (bank, {}, 7);
    CHECK (t.pattern == V { 4, 4, 4, 4, 4, 1, 4 });
    CHECK (t.step == V { 1, 2, 1, 2, 1, 1, 1 });
}

TEST_CASE ("Sekwencer bez używanych slotów: gra pattern wybrany parametrem")
{
    auto bank = makeBank();
    bank.sequencer.on = true;
    bank.sequencer.slots[0].pattern = kEmptySlot;
    ArpParams p;
    p.pattern = 5;
    auto t = run (bank, p, 3);
    CHECK (t.pattern == V { 6, 6, 6 });
    CHECK (t.slot == V { 0, 0, 0 });
}

TEST_CASE ("Sekwencer startuje od pierwszego slotu przy nowym akordzie")
{
    auto bank = makeBank();
    bank.sequencer.on = true;
    bank.sequencer.slots[0] = { 0, 2, 1 };
    bank.sequencer.slots[1] = { 1, 2, 1 };

    ArpParams p;
    p.noteRelease = false;
    std::vector<AbsEvent> in { on (0, C), off (3 * kStep - 10, C), on (5 * kStep, C), off (7 * kStep, C) };
    Arpeggiator arp;
    arp.setBank (bank);
    arp.setParams (p);
    auto notes = toNotes (Host {}.run (arp, in, 8 * kStep));
    // 1,1,2 | przerwa | 1,1
    CHECK (pitches (notes) == V { C, C, C + 1, C, C });
}

TEST_CASE ("Sekwencer włączony w trakcie wchodzi z końcem patternu")
{
    auto bank = makeBank();
    bank.patterns[0].steps = 3;
    bank.sequencer.slots[0] = { 2, 4, 1 };

    Arpeggiator arp;
    arp.setBank (bank);
    std::vector<MidiEvent> out;
    V pattern;
    for (int i = 0; i < 6; ++i)
    {
        if (i == 1)
        {
            bank.sequencer.on = true;
            arp.setBank (bank);
        }
        MidiEvent in[] = { MidiEvent::noteOn (0, 0, C, 100) };
        arp.process ({ 48000.0, int (kStep), 120.0, true, i * 0.25 }, in, i == 0 ? 1 : 0, out);
        pattern.push_back (arp.getPlayedPattern() + 1);
    }
    CHECK (pattern == V { 1, 1, 1, 3, 3, 3 });
}
