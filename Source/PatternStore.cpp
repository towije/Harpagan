#include "PatternStore.h"

using namespace harpagan;

namespace
{
    const juce::Identifier kLane { "Lane" };
    const juce::Identifier kName { "name" };
    const juce::Identifier kOn { "on" };
    const juce::Identifier kLoopStart { "loopStart" };
    const juce::Identifier kLoopEnd { "loopEnd" };
    const juce::Identifier kDir { "dir" };
    const juce::Identifier kReset { "resetOnPatternReset" };
    const juce::Identifier kValues { "values" };
    const juce::Identifier kEnabled { "enabled" };
}

juce::ValueTree PatternStore::toValueTree() const
{
    const auto p = get();
    juce::ValueTree tree (kTreeType);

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

void PatternStore::fromValueTree (const juce::ValueTree& tree)
{
    Pattern p; // domyślny — brakujące dane zostają domyślne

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

    set (p);
}
