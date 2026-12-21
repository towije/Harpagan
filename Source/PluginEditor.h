#pragma once

#include "PluginProcessor.h"
#include "ui/PatternView.h"

class HarpaganEditor final : public juce::AudioProcessorEditor
{
public:
    explicit HarpaganEditor (HarpaganProcessor&);
    ~HarpaganEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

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

    void setupKnob (Knob&, const juce::String& paramId, const juce::String& name);
    void setupChoice (Choice&, const juce::String& paramId, const juce::String& name);

    HarpaganProcessor& proc;
    juce::LookAndFeel_V4 lookAndFeel;

    Knob gate, swing, octaves, transpose, steps;
    Choice rate, playOrder;
    juce::ToggleButton resetOnNewNote { "RESET ON NEW NOTE" };
    std::unique_ptr<ButtonAttachment> resetOnNewNoteAttachment;
    juce::ToggleButton noteRelease { "NOTE RELEASE" };
    std::unique_ptr<ButtonAttachment> noteReleaseAttachment;

    ui::PatternView patternView;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HarpaganEditor)
};
