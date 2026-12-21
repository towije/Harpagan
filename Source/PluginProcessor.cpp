#include "PluginProcessor.h"
#include "PluginEditor.h"

HarpaganProcessor::HarpaganProcessor()
    : AudioProcessor (BusesProperties()) // efekt MIDI: bez szyn audio
{
}

void HarpaganProcessor::prepareToPlay (double, int)
{
}

void HarpaganProcessor::processBlock (juce::AudioBuffer<float>& audio, juce::MidiBuffer&)
{
    audio.clear();
    // MidiBuffer zostaje nietknięty → nuty wejściowe trafiają na wyjście.
}

juce::AudioProcessorEditor* HarpaganProcessor::createEditor()
{
    return new HarpaganEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new HarpaganProcessor();
}
