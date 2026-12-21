#pragma once

#include "PatternView.h"

namespace ui
{

// Sekwencer patternów: 16 slotów (pattern, length, repeat) i włącznik.
class SequencerView final : public juce::Component, private juce::Timer
{
public:
    SequencerView (BankStore&, const HarpaganProcessor::Playback&);

    void paint (juce::Graphics&) override;
    void resized() override;

    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void focusLost (FocusChangeType) override { repaint(); }

private:
    enum Row { PatternRow, LengthRow, RepeatRow, NumRows };

    void timerCallback() override;
    juce::Rectangle<int> gridArea() const;
    juce::Rectangle<int> cellBounds (int slot, int row) const;
    bool hitCell (juce::Point<int>, int& slot, int& row) const;
    int getValue (const harpagan::SeqSlot&, int row) const;
    void setValue (int slot, int row, int value);
    void resetValue (int slot, int row);
    void select (int slot, int row);
    void beginEdit (int slot, int row, const juce::String& initialText = {});
    void finishEdit (bool commit);

    BankStore& store;
    const HarpaganProcessor::Playback& playback;

    juce::ToggleButton onButton { "PATTERN SEQUENCER" };

    int dragSlot = -1, dragRow = -1, dragStartValue = 0;
    int selSlot = -1, selRow = -1;             // zaznaczona komórka (sterowanie z klawiatury)
    std::unique_ptr<juce::TextEditor> textEditor;
    int editSlot = -1, editRow = -1;
    std::uint32_t seenVersion = 0;
    int lastSlot = -2;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SequencerView)
};

// Pasek 12 patternów: wybór edytowanego (i granego, gdy sekwencer wyłączony), znacznik granego,
// menu kontekstowe kopiuj / wklej / wyczyść.
class PatternBar final : public juce::Component, private juce::Timer
{
public:
    PatternBar (BankStore&, const HarpaganProcessor::Playback&);

    std::function<void (int)> onSelect; // kliknięcie: indeks patternu

    void setEdited (int index);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    int indexAt (int x) const;
    void showMenu (int index);

    BankStore& store;
    const HarpaganProcessor::Playback& playback;
    int edited = 0;
    int lastPlayed = -2;
    bool lastRunning = false;
    std::optional<harpagan::Pattern> clipboard;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PatternBar)
};

} // namespace ui
