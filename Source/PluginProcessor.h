#pragma once

#include "BankStore.h"
#include "engine/Arpeggiator.h"

#include <juce_audio_processors/juce_audio_processors.h>

class HarpaganProcessor final : public juce::AudioProcessor
{
public:
    HarpaganProcessor();
    ~HarpaganProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override { return true; }

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return true; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState& getState() noexcept { return state; }
    BankStore& getBankStore() noexcept { return bankStore; }

    // Pozycja odtwarzania publikowana przez wątek audio dla GUI.
    struct Playback
    {
        std::atomic<bool> running { false };
        std::atomic<int> patternStep { 0 };
        std::atomic<int> pattern { 0 };   // indeks granego patternu
        std::atomic<int> seqSlot { -1 };  // grany slot sekwencera, -1 gdy sekwencer nie gra
        std::array<std::atomic<int>, harpagan::kNumLanes> lanePos {};
    };
    const Playback& getPlayback() const noexcept { return playback; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    harpagan::ArpParams readParams() const;

    juce::AudioProcessorValueTreeState state;

    struct Params
    {
        juce::AudioParameterChoice* rate {};
        juce::AudioParameterFloat* gate {};
        juce::AudioParameterFloat* swing {};
        juce::AudioParameterInt* octaves {};
        juce::AudioParameterInt* transpose {};
        juce::AudioParameterInt* pattern {};
        juce::AudioParameterBool* noteRelease {};
    } params;

    BankStore bankStore;
    harpagan::Bank audioBank;
    std::uint32_t seenBankVersion = 0;
    Playback playback;

    harpagan::Arpeggiator arp;
    std::vector<harpagan::MidiEvent> inEvents, outEvents;
    juce::MidiBuffer outBuffer;
    bool resetPending = true;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HarpaganProcessor)
};
