#include "PluginEditor.h"

HarpaganEditor::HarpaganEditor (HarpaganProcessor& p)
    : AudioProcessorEditor (p)
{
    setSize (640, 360);
}

void HarpaganEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff1e2430));
    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (28.0f));
    g.drawFittedText ("Harpagan", getLocalBounds().removeFromTop (getHeight() / 2), juce::Justification::centredBottom, 1);
    g.setColour (juce::Colours::grey);
    g.setFont (juce::FontOptions (14.0f));
    g.drawFittedText ("MIDI pass-through · v" JucePlugin_VersionString,
                      getLocalBounds().removeFromBottom (getHeight() / 2), juce::Justification::centredTop, 1);
}
