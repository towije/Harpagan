#include "BankStore.h"

using namespace harpagan;

namespace
{
    const juce::Identifier kPattern { "Pattern" };
    const juce::Identifier kIndex { "index" };
    const juce::Identifier kSteps { "steps" };
    const juce::Identifier kPlayOrder { "playOrder" };
    const juce::Identifier kResetOnNewNote { "resetOnNewNote" };

    const juce::Identifier kLane { "Lane" };
    const juce::Identifier kName { "name" };
    const juce::Identifier kOn { "on" };
    const juce::Identifier kLoopStart { "loopStart" };
    const juce::Identifier kLoopEnd { "loopEnd" };
    const juce::Identifier kDir { "dir" };
    const juce::Identifier kReset { "resetOnPatternReset" };
    const juce::Identifier kValues { "values" };
    const juce::Identifier kEnabled { "enabled" };

    const juce::Identifier kSequencer { "Sequencer" };
    const juce::Identifier kSlot { "Slot" };
    const juce::Identifier kLength { "length" };
    const juce::Identifier kRepeat { "repeat" };
}

// ─── Pattern ─────────────────────────────────────────────────────────────────

juce::ValueTree BankStore::patternToTree (const Pattern& p, int index)
{
    juce::ValueTree tree (kPattern);
    tree.setProperty (kIndex, index, nullptr);
    tree.setProperty (kSteps, p.steps, nullptr);
    tree.setProperty (kPlayOrder, int (p.playOrder), nullptr);
    tree.setProperty (kResetOnNewNote, p.resetOnNewNote, nullptr);

    for (int l = 0; l < kNumLanes; ++l)
    {
        const auto& lane = p.lanes[std::size_t (l)];
        juce::StringArray values;
        juce::String enabled;
        for (int s = 0; s < kMaxSteps; ++s)
        {
            values.add (juce::String (lane.values[std::size_t (s)]));
            enabled << (lane.enabled[std::size_t (s)] ? '1' : '0');
        }

        juce::ValueTree t (kLane);
        t.setProperty (kName, kLaneSpecs[std::size_t (l)].name, nullptr);
        t.setProperty (kOn, lane.on, nullptr);
        t.setProperty (kLoopStart, lane.loopStart, nullptr);
        t.setProperty (kLoopEnd, lane.loopEnd, nullptr);
        t.setProperty (kDir, int (lane.dir), nullptr);
        t.setProperty (kReset, lane.resetOnPatternReset, nullptr);
        t.setProperty (kValues, values.joinIntoString (","), nullptr);
        t.setProperty (kEnabled, enabled, nullptr);
        tree.appendChild (t, nullptr);
    }
    return tree;
}

Pattern BankStore::patternFromTree (const juce::ValueTree& tree)
{
    Pattern p; // brakujące dane zostają domyślne
    p.steps = juce::jlimit (2, kMaxSteps, int (tree.getProperty (kSteps, p.steps)));
    p.playOrder = PlayOrder (juce::jlimit (0, 3, int (tree.getProperty (kPlayOrder, int (p.playOrder)))));
    p.resetOnNewNote = tree.getProperty (kResetOnNewNote, p.resetOnNewNote);

    for (const auto& t : tree)
    {
        if (! t.hasType (kLane))
            continue;

        // ścieżki rozpoznajemy po nazwie, nie po kolejności
        const auto name = t.getProperty (kName).toString();
        int l = -1;
        for (int i = 0; i < kNumLanes; ++i)
            if (name == kLaneSpecs[std::size_t (i)].name)
                l = i;
        if (l < 0)
            continue;

        const auto& sp = kLaneSpecs[std::size_t (l)];
        auto& lane = p.lanes[std::size_t (l)];
        lane.on = t.getProperty (kOn, lane.on);
        lane.loopStart = juce::jlimit (0, kMaxSteps - 1, int (t.getProperty (kLoopStart, lane.loopStart)));
        lane.loopEnd = juce::jlimit (kLoopFollowsLength, kMaxSteps - 1, int (t.getProperty (kLoopEnd, lane.loopEnd)));
        lane.dir = LoopDir (juce::jlimit (0, 3, int (t.getProperty (kDir, int (lane.dir)))));
        lane.resetOnPatternReset = t.getProperty (kReset, lane.resetOnPatternReset);

        auto values = juce::StringArray::fromTokens (t.getProperty (kValues).toString(), ",", {});
        for (int s = 0; s < kMaxSteps && s < values.size(); ++s)
            lane.values[std::size_t (s)] = std::int16_t (juce::jlimit (sp.min, sp.max, values[s].getIntValue()));

        const auto enabled = t.getProperty (kEnabled).toString();
        for (int s = 0; s < kMaxSteps && s < enabled.length(); ++s)
            lane.enabled[std::size_t (s)] = enabled[s] == '1';
    }
    return p;
}

// ─── Bank ────────────────────────────────────────────────────────────────────

juce::ValueTree BankStore::toValueTree() const
{
    const auto b = getBank();
    juce::ValueTree tree (kTreeType);

    for (int i = 0; i < kNumPatterns; ++i)
        tree.appendChild (patternToTree (b.patterns[std::size_t (i)], i), nullptr);

    juce::ValueTree seq (kSequencer);
    seq.setProperty (kOn, b.sequencer.on, nullptr);
    for (const auto& slot : b.sequencer.slots)
    {
        juce::ValueTree s (kSlot);
        s.setProperty (kPattern, slot.pattern, nullptr);
        s.setProperty (kLength, slot.length, nullptr);
        s.setProperty (kRepeat, slot.repeat, nullptr);
        seq.appendChild (s, nullptr);
    }
    tree.appendChild (seq, nullptr);
    return tree;
}

void BankStore::fromValueTree (const juce::ValueTree& tree)
{
    Bank b;

    if (tree.hasType (kLegacyPatternType))
    {
        b.patterns[0] = patternFromTree (tree); // stary stan: jeden pattern
    }
    else
    {
        for (const auto& t : tree)
        {
            if (t.hasType (kPattern))
            {
                const int i = t.getProperty (kIndex, -1);
                if (i >= 0 && i < kNumPatterns)
                    b.patterns[std::size_t (i)] = patternFromTree (t);
            }
            else if (t.hasType (kSequencer))
            {
                b.sequencer.on = t.getProperty (kOn, false);
                int i = 0;
                for (const auto& s : t)
                {
                    if (! s.hasType (kSlot) || i >= kNumSeqSlots)
                        continue;
                    auto& slot = b.sequencer.slots[std::size_t (i++)];
                    slot.pattern = juce::jlimit (kEmptySlot, kNumPatterns - 1, int (s.getProperty (kPattern, kEmptySlot)));
                    slot.length = juce::jlimit (1, kMaxSlotLength, int (s.getProperty (kLength, slot.length)));
                    slot.repeat = juce::jlimit (1, kMaxSlotRepeat, int (s.getProperty (kRepeat, slot.repeat)));
                }
            }
        }
    }

    modify ([&] (Bank& dst) { dst = b; });
}
