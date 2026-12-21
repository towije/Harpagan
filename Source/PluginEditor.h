#pragma once

#include "PluginProcessor.h"
#include "ui/PatternView.h"
#include "ui/SequencerView.h"

class HarpaganEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit HarpaganEditor (HarpaganProcessor&);
    ~HarpaganEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        juce::Label label;
        std::unique_ptr<SliderAttachment> attachment;
    };

    struct Choice
    {
        juce::ComboBox box;
        juce::Label label;
        std::unique_ptr<ComboAttachment> attachment;
    };

    void setupKnob (Knob&, const juce::String& name, const juce::String& paramId = {});
    void setupChoice (Choice&, const juce::String& name, const juce::String& paramId = {});
    void selectPattern (int index);
    void refreshPatternControls();
    void editPattern (std::function<void (harpagan::Pattern&)> fn);
    void timerCallback() override;
    void undoRedo (bool redo);

    HarpaganProcessor& proc;
    juce::LookAndFeel_V4 lookAndFeel;
    juce::TooltipWindow tooltipWindow { this, 700 };

    // globalne (parametry hosta)
    Knob gate, swing, octaves, transpose;
    Choice rate;
    juce::ToggleButton noteRelease { "NOTE RELEASE" };
    std::unique_ptr<ButtonAttachment> noteReleaseAttachment;

    // ustawienia edytowanego patternu
    ui::PatternBar patternBar;
    Knob steps;
    Choice playOrder;
    juce::ToggleButton resetOnNewNote { "RESET ON NEW NOTE" };

    std::unique_ptr<juce::Drawable> logo;
    juce::Rectangle<int> logoArea;

    juce::TextButton undoButton { "UNDO" }, redoButton { "REDO" };

    ui::PatternView patternView;
    ui::SequencerView sequencerView;

    int lastPatternParam = -1;
    std::uint32_t seenVersion = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HarpaganEditor)
};
