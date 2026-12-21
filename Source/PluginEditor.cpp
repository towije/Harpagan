#include "PluginEditor.h"

using namespace ui;

HarpaganEditor::HarpaganEditor (HarpaganProcessor& p)
    : AudioProcessorEditor (p),
      proc (p),
      patternView (p.getPatternStore(), p.getPlayback(), *p.getState().getRawParameterValue ("steps"))
{
    auto& c = lookAndFeel;
    c.setColour (juce::Slider::rotarySliderFillColourId, colours::accent);
    c.setColour (juce::Slider::rotarySliderOutlineColourId, colours::cell);
    c.setColour (juce::Slider::thumbColourId, colours::text);
    c.setColour (juce::Slider::textBoxTextColourId, colours::text);
    c.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    c.setColour (juce::ComboBox::backgroundColourId, colours::cell);
    c.setColour (juce::ComboBox::outlineColourId, juce::Colours::transparentBlack);
    c.setColour (juce::ComboBox::textColourId, colours::text);
    c.setColour (juce::ComboBox::arrowColourId, colours::textDim);
    c.setColour (juce::PopupMenu::backgroundColourId, colours::panel);
    c.setColour (juce::PopupMenu::textColourId, colours::text);
    c.setColour (juce::PopupMenu::highlightedBackgroundColourId, colours::accent);
    c.setColour (juce::ToggleButton::textColourId, colours::textDim);
    c.setColour (juce::ToggleButton::tickColourId, colours::accent);
    c.setColour (juce::ToggleButton::tickDisabledColourId, colours::textDim);
    c.setColour (juce::Label::textColourId, colours::textDim);
    setLookAndFeel (&lookAndFeel);

    setupKnob (gate, "gate", "GATE");
    setupKnob (swing, "swing", "SWING");
    setupKnob (octaves, "octaves", "OCTAVES");
    setupKnob (transpose, "transpose", "TRANSPOSE");
    setupKnob (steps, "steps", "STEPS");
    setupChoice (rate, "rate", "RATE");
    setupChoice (playOrder, "playOrder", "PLAY ORDER");

    resetOnNewNoteAttachment = std::make_unique<ButtonAttachment> (p.getState(), "resetOnNewNote", resetOnNewNote);
    addAndMakeVisible (resetOnNewNote);
    noteReleaseAttachment = std::make_unique<ButtonAttachment> (p.getState(), "noteRelease", noteRelease);
    addAndMakeVisible (noteRelease);
    addAndMakeVisible (patternView);

    setSize (960, 560);
}

HarpaganEditor::~HarpaganEditor()
{
    setLookAndFeel (nullptr);
}

void HarpaganEditor::setupKnob (Knob& k, const juce::String& paramId, const juce::String& name)
{
    addAndMakeVisible (k.slider);
    k.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 60, 16);
    k.slider.lookAndFeelChanged(); // odtwarza pole tekstowe już z naszym LookAndFeel
    k.attachment = std::make_unique<SliderAttachment> (proc.getState(), paramId, k.slider);
    k.label.setText (name, juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    k.label.setFont (juce::FontOptions (12.0f));
    addAndMakeVisible (k.label);
}

void HarpaganEditor::setupChoice (Choice& c, const juce::String& paramId, const juce::String& name)
{
    if (auto* param = dynamic_cast<juce::AudioParameterChoice*> (proc.getState().getParameter (paramId)))
        c.box.addItemList (param->choices, 1); // przed attachmentem, żeby ID pozycji się zgadzały
    c.attachment = std::make_unique<ComboAttachment> (proc.getState(), paramId, c.box);
    c.label.setText (name, juce::dontSendNotification);
    c.label.setJustificationType (juce::Justification::centred);
    c.label.setFont (juce::FontOptions (12.0f));
    addAndMakeVisible (c.box);
    addAndMakeVisible (c.label);
}

void HarpaganEditor::paint (juce::Graphics& g)
{
    g.fillAll (colours::background);
    g.setColour (colours::text);
    g.setFont (juce::FontOptions (20.0f, juce::Font::bold));
    g.drawText ("HARPAGAN", getLocalBounds().removeFromTop (44).reduced (16, 0), juce::Justification::centredLeft);
}

void HarpaganEditor::resized()
{
    auto r = getLocalBounds().reduced (12);
    r.removeFromTop (32); // tytuł

    auto top = r.removeFromTop (110);
    auto placeKnob = [&] (Knob& k)
    {
        auto a = top.removeFromLeft (84);
        k.label.setBounds (a.removeFromBottom (16));
        k.slider.setBounds (a);
    };
    auto placeChoice = [&] (Choice& c, int width)
    {
        auto a = top.removeFromLeft (width).reduced (6, 0);
        c.label.setBounds (a.removeFromBottom (16));
        c.box.setBounds (a.withSizeKeepingCentre (a.getWidth(), 26));
    };

    placeChoice (rate, 100);
    placeKnob (steps);
    top.removeFromLeft (12);
    placeKnob (gate);
    placeKnob (swing);
    placeKnob (octaves);
    placeKnob (transpose);
    top.removeFromLeft (12);
    placeChoice (playOrder, 130);
    auto toggles = top.removeFromLeft (180).withSizeKeepingCentre (180, 56);
    resetOnNewNote.setBounds (toggles.removeFromTop (24));
    toggles.removeFromTop (8);
    noteRelease.setBounds (toggles.removeFromTop (24));

    r.removeFromTop (10);
    patternView.setBounds (r);
}
