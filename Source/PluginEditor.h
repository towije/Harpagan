#pragma once

#include "PluginProcessor.h"

class HarpaganEditor final : public juce::AudioProcessorEditor
{
public:
    explicit HarpaganEditor (HarpaganProcessor&);

    void paint (juce::Graphics&) override;
    void resized() override {}

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HarpaganEditor)
};
