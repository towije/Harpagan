#include "PluginProcessor.h"

namespace
{
    namespace id
    {
        const juce::ParameterID rate { "rate", 1 };
        const juce::ParameterID steps { "steps", 1 };
        const juce::ParameterID gate { "gate", 1 };
        const juce::ParameterID swing { "swing", 1 };
        const juce::ParameterID octaves { "octaves", 1 };
        const juce::ParameterID transpose { "transpose", 1 };
        const juce::ParameterID playOrder { "playOrder", 1 };
        const juce::ParameterID resetOnNewNote { "resetOnNewNote", 1 };
        const juce::ParameterID resetNotesOnPatternEnd { "resetNotesOnPatternEnd", 1 };
    }

    template <typename T>
    T* getParam (juce::AudioProcessorValueTreeState& s, const juce::ParameterID& pid)
    {
        auto* p = dynamic_cast<T*> (s.getParameter (pid.getParamID()));
        jassert (p != nullptr);
        return p;
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout HarpaganProcessor::createLayout()
{
    juce::StringArray rateNames;
    for (const auto& r : harpagan::kRates)
        rateNames.add (r.name);

    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<AudioParameterChoice> (id::rate, "Rate", rateNames, harpagan::kDefaultRateIndex));
    layout.add (std::make_unique<AudioParameterInt> (id::steps, "Steps", 2, 32, 16));
    layout.add (std::make_unique<AudioParameterFloat> (id::gate, "Gate", NormalisableRange<float> (-100.0f, 100.0f, 1.0f), 0.0f));
    layout.add (std::make_unique<AudioParameterFloat> (id::swing, "Swing", NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f));
    layout.add (std::make_unique<AudioParameterInt> (id::octaves, "Octaves", 1, 5, 1));
    layout.add (std::make_unique<AudioParameterInt> (id::transpose, "Transpose", -12, 12, 0));
    layout.add (std::make_unique<AudioParameterChoice> (id::playOrder, "Play Order",
                                                        StringArray { "Lo-Hi", "Hi-Lo", "As Played", "Reversed" }, 0));
    layout.add (std::make_unique<AudioParameterBool> (id::resetOnNewNote, "Reset On New Note", false));
    layout.add (std::make_unique<AudioParameterBool> (id::resetNotesOnPatternEnd, "Reset Notes On Pattern End", false));
    return layout;
}

HarpaganProcessor::HarpaganProcessor()
    : AudioProcessor (BusesProperties()), // efekt MIDI: bez szyn audio
      state (*this, nullptr, "Harpagan", createLayout())
{
    params.rate = getParam<juce::AudioParameterChoice> (state, id::rate);
    params.steps = getParam<juce::AudioParameterInt> (state, id::steps);
    params.gate = getParam<juce::AudioParameterFloat> (state, id::gate);
    params.swing = getParam<juce::AudioParameterFloat> (state, id::swing);
    params.octaves = getParam<juce::AudioParameterInt> (state, id::octaves);
    params.transpose = getParam<juce::AudioParameterInt> (state, id::transpose);
    params.playOrder = getParam<juce::AudioParameterChoice> (state, id::playOrder);
    params.resetOnNewNote = getParam<juce::AudioParameterBool> (state, id::resetOnNewNote);
    params.resetNotesOnPatternEnd = getParam<juce::AudioParameterBool> (state, id::resetNotesOnPatternEnd);
}

void HarpaganProcessor::prepareToPlay (double, int samplesPerBlock)
{
    inEvents.reserve (1024);
    outEvents.reserve (size_t (std::max (4096, samplesPerBlock * 4)));
    outBuffer.ensureSize (8192);
    resetPending = true;
}

harpagan::ArpParams HarpaganProcessor::readParams() const
{
    harpagan::ArpParams p;
    p.rateIndex = params.rate->getIndex();
    p.steps = params.steps->get();
    p.gate = params.gate->get();
    p.swing = params.swing->get();
    p.octaves = params.octaves->get();
    p.transpose = params.transpose->get();
    p.playOrder = static_cast<harpagan::PlayOrder> (params.playOrder->getIndex());
    p.resetOnNewNote = params.resetOnNewNote->get();
    p.resetNotesOnPatternEnd = params.resetNotesOnPatternEnd->get();
    return p;
}

void HarpaganProcessor::processBlock (juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi)
{
    audio.clear();
    outEvents.clear();

    if (resetPending)
    {
        arp.reset (outEvents);
        resetPending = false;
    }

    // transport hosta
    harpagan::BlockInfo info;
    info.sampleRate = getSampleRate();
    info.numSamples = audio.getNumSamples();
    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            if (auto bpm = pos->getBpm()) info.bpm = *bpm;
            if (auto ppq = pos->getPpqPosition()) info.ppq = *ppq;
            info.playing = pos->getIsPlaying() && pos->getPpqPosition().hasValue();
        }
    }

    // wejście: zdarzenia 1–3 bajtowe do silnika, reszta (SysEx) przechodzi bez zmian
    outBuffer.clear();
    inEvents.clear();
    for (const auto meta : midi)
    {
        const auto* raw = meta.data;
        if (meta.numBytes >= 1 && meta.numBytes <= 3 && raw[0] < 0xF0)
            inEvents.push_back ({ meta.samplePosition, raw[0],
                                  meta.numBytes > 1 ? raw[1] : std::uint8_t (0),
                                  meta.numBytes > 2 ? raw[2] : std::uint8_t (0) });
        else
            outBuffer.addEvent (meta.data, meta.numBytes, meta.samplePosition);
    }

    arp.setParams (readParams());
    if (info.numSamples > 0)
        arp.process (info, inEvents.data(), inEvents.size(), outEvents);

    for (const auto& e : outEvents)
    {
        const std::uint8_t bytes[] { e.status, e.data1, e.data2 };
        const int size = (e.type() == 0xC0 || e.type() == 0xD0) ? 2 : 3;
        outBuffer.addEvent (bytes, size, e.sample);
    }
    midi.swapWith (outBuffer);
}

void HarpaganProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = state.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void HarpaganProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* HarpaganProcessor::createEditor()
{
    return new juce::GenericAudioProcessorEditor (*this); // tymczasowo, do etapu GUI
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new HarpaganProcessor();
}
