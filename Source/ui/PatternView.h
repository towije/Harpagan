#pragma once

#include "../PluginProcessor.h"
#include "../engine/LaneEdit.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <optional>

namespace ui
{

namespace colours
{
    const juce::Colour background { 0xff181c23 };
    const juce::Colour panel { 0xff212732 };
    const juce::Colour cell { 0xff2a3140 };
    const juce::Colour accent { 0xff4fa3e0 };
    const juce::Colour accentDim { 0xff2c5d82 };
    const juce::Colour text { 0xffd7dde8 };
    const juce::Colour textDim { 0xff7d8799 };
    const juce::Colour playhead { 0xfff0c05a };
    const juce::Colour laneOn { 0xff5fc77a };
    const juce::Colour laneOff { 0xffe0605a };
}

// Edytor patternu: zakładki ścieżek, opcje ścieżki, narzędzia, pętla i siatka kroków.
class PatternView final : public juce::Component, private juce::Timer
{
public:
    PatternView (BankStore&, const HarpaganProcessor::Playback&);
    ~PatternView() override;

    void setEditPattern (int index);
    int getEditPattern() const noexcept { return editIndex; }

    void resized() override;
    void paint (juce::Graphics&) override;

private:
    class LoopBar;
    class StepGrid;
    class LaneTab;

    enum class Tool { Draw, Select };

    void selectLane (int lane);
    void refreshLaneOptions();
    void refreshAll();
    void timerCallback() override;

    harpagan::Lane lane() const noexcept { return harpagan::Lane (currentLane); }
    harpagan::Pattern pattern() const { return store.getPattern (editIndex); }
    bool showsPlayingPattern() const noexcept;
    int patternSteps() const;
    template <typename Fn> void modifyLane (Fn&& fn);

    // ── narzędzia ──
    void setTool (Tool);
    harpagan::edit::Range operationRange() const;   // zaznaczenie albo cały pattern
    void setSelection (int from, int to);
    void clearSelection();
    void selectAll();
    void randomize();
    void copySteps();
    void pasteSteps();
    void clearSteps();

    BankStore& store;
    const HarpaganProcessor::Playback& playback;
    int editIndex = 0;

    int currentLane = 0;
    std::uint32_t seenVersion = 0;
    int lastPlayPos = -1;
    int lastSteps = -1;
    bool lastRunning = false;

    Tool tool = Tool::Draw;
    std::optional<harpagan::edit::Range> selection;
    std::optional<harpagan::edit::Clip> clipboard;
    std::uint32_t rng;

    juce::OwnedArray<LaneTab> laneTabs;
    juce::ToggleButton laneOn { "ON" };
    juce::Label dirLabel { {}, "LOOP DIR" };
    juce::ComboBox dirBox;
    juce::ToggleButton resetToggle { "RESET ON PATTERN RESET" };

    juce::TextButton drawButton { "DRAW" }, selectButton { "SELECT" };
    juce::TextButton randButton { "RAND" }, copyButton { "COPY" }, pasteButton { "PASTE" }, clearButton { "CLEAR" };

    std::unique_ptr<LoopBar> loopBar;
    std::unique_ptr<StepGrid> grid;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PatternView)
};

} // namespace ui
