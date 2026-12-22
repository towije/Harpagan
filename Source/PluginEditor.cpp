#include "PluginEditor.h"

#include <BinaryData.h>

using namespace ui;
using namespace harpagan;

HarpaganEditor::HarpaganEditor (HarpaganProcessor& p)
    : AudioProcessorEditor (p),
      proc (p),
      patternBar (p.getBankStore(), p.getPlayback()),
      patternView (p.getBankStore(), p.getPlayback()),
      sequencerView (p.getBankStore(), p.getPlayback())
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

    // globalne
    setupChoice (rate, "RATE", "rate");
    setupKnob (gate, "GATE", "gate");
    setupKnob (swing, "SWING", "swing");
    setupKnob (octaves, "OCTAVES", "octaves");
    setupKnob (transpose, "TRANSPOSE", "transpose");
    noteReleaseAttachment = std::make_unique<ButtonAttachment> (p.getState(), "noteRelease", noteRelease);
    addAndMakeVisible (noteRelease);

    // pattern
    patternBar.onSelect = [this] (int i) { selectPattern (i); };
    addAndMakeVisible (patternBar);

    setupKnob (steps, "STEPS");
    steps.slider.setRange (2.0, kMaxSteps, 1.0);
    steps.slider.onValueChange = [this]
    {
        const int v = juce::roundToInt (steps.slider.getValue());
        editPattern ([v] (Pattern& pat) { pat.steps = v; });
    };

    setupChoice (playOrder, "PLAY ORDER");
    playOrder.box.addItemList ({ "Lo-Hi", "Hi-Lo", "As Played", "Reversed" }, 1);
    playOrder.box.onChange = [this]
    {
        const auto o = PlayOrder (playOrder.box.getSelectedItemIndex());
        editPattern ([o] (Pattern& pat) { pat.playOrder = o; });
    };

    resetOnNewNote.onClick = [this]
    {
        const bool r = resetOnNewNote.getToggleState();
        editPattern ([r] (Pattern& pat) { pat.resetOnNewNote = r; });
    };
    addAndMakeVisible (resetOnNewNote);

    addAndMakeVisible (patternView);
    addAndMakeVisible (sequencerView);

    // historia zmian banku
    for (auto* b : { &undoButton, &redoButton })
    {
        b->setColour (juce::TextButton::buttonColourId, colours::cell);
        b->setColour (juce::TextButton::textColourOffId, colours::text);
        addAndMakeVisible (b);
    }
    undoButton.setTooltip ("Undo (Cmd+Z)");
    redoButton.setTooltip ("Redo (Shift+Cmd+Z)");
    undoButton.onClick = [this] { undoRedo (false); };
    redoButton.onClick = [this] { undoRedo (true); };
    setWantsKeyboardFocus (true);

    // logo: czarny kot przekolorowany na kolor tekstu (tło jest ciemne)
    logo = juce::Drawable::createFromImageData (BinaryData::BLACKCATALONE_svg, BinaryData::BLACKCATALONE_svgSize);
    if (logo != nullptr)
        logo->replaceColour (juce::Colours::black, colours::textDim);

    // na start edytujemy pattern wybrany parametrem
    lastPatternParam = juce::roundToInt (p.getState().getRawParameterValue ("pattern")->load()) - 1;
    patternBar.setEdited (lastPatternParam);
    patternView.setEditPattern (lastPatternParam);
    refreshPatternControls();

    setSize (960, 800);
    startTimerHz (15);
}

HarpaganEditor::~HarpaganEditor()
{
    setLookAndFeel (nullptr);
}

void HarpaganEditor::setupKnob (Knob& k, const juce::String& name, const juce::String& paramId)
{
    addAndMakeVisible (k.slider);
    k.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 60, 16);
    k.slider.lookAndFeelChanged(); // odtwarza pole tekstowe już z naszym LookAndFeel
    if (paramId.isNotEmpty())
        k.attachment = std::make_unique<SliderAttachment> (proc.getState(), paramId, k.slider);
    k.label.setText (name, juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    k.label.setFont (juce::FontOptions (12.0f));
    addAndMakeVisible (k.label);
}

void HarpaganEditor::setupChoice (Choice& c, const juce::String& name, const juce::String& paramId)
{
    if (paramId.isNotEmpty())
    {
        if (auto* param = dynamic_cast<juce::AudioParameterChoice*> (proc.getState().getParameter (paramId)))
            c.box.addItemList (param->choices, 1); // przed attachmentem, żeby ID pozycji się zgadzały
        c.attachment = std::make_unique<ComboAttachment> (proc.getState(), paramId, c.box);
    }
    c.label.setText (name, juce::dontSendNotification);
    c.label.setJustificationType (juce::Justification::centred);
    c.label.setFont (juce::FontOptions (12.0f));
    addAndMakeVisible (c.box);
    addAndMakeVisible (c.label);
}

// Kliknięcie patternu: edytujemy go i (gdy sekwencer jest wyłączony) gramy — parametr PATTERN.
void HarpaganEditor::selectPattern (int index)
{
    patternView.setEditPattern (index);
    refreshPatternControls();

    if (auto* param = proc.getState().getParameter ("pattern"))
    {
        param->beginChangeGesture();
        param->setValueNotifyingHost (param->convertTo0to1 (float (index + 1)));
        param->endChangeGesture();
    }
    lastPatternParam = index;
}

void HarpaganEditor::editPattern (std::function<void (Pattern&)> fn)
{
    const int idx = patternView.getEditPattern();
    proc.getBankStore().modify ([&] (Bank& b) { fn (b.patterns[std::size_t (idx)]); });
    seenVersion = proc.getBankStore().getVersion();
    patternView.repaint();
}

void HarpaganEditor::refreshPatternControls()
{
    const auto pat = proc.getBankStore().getPattern (patternView.getEditPattern());
    steps.slider.setValue (pat.steps, juce::dontSendNotification);
    playOrder.box.setSelectedItemIndex (int (pat.playOrder), juce::dontSendNotification);
    resetOnNewNote.setToggleState (pat.resetOnNewNote, juce::dontSendNotification);
}

void HarpaganEditor::timerCallback()
{
    // automatyzacja PATTERN (gdy sekwencer nie gra) — edytor idzie za wybranym patternem
    const int param = juce::roundToInt (proc.getState().getRawParameterValue ("pattern")->load()) - 1;
    if (param != lastPatternParam)
    {
        lastPatternParam = param;
        if (! proc.getBankStore().getSequencer().on)
        {
            patternBar.setEdited (param);
            patternView.setEditPattern (param);
            refreshPatternControls();
        }
    }

    // zmiany z zewnątrz (wczytanie projektu, wklejenie patternu, undo)
    if (const auto v = proc.getBankStore().getVersion(); v != seenVersion)
    {
        seenVersion = v;
        refreshPatternControls();
    }

    undoButton.setEnabled (proc.getBankStore().canUndo());
    redoButton.setEnabled (proc.getBankStore().canRedo());
}

void HarpaganEditor::undoRedo (bool redo)
{
    auto& store = proc.getBankStore();
    if (redo ? store.redo() : store.undo())
        timerCallback(); // natychmiastowe odświeżenie; widoki patternu/sekwencera łapią wersję same
}

bool HarpaganEditor::keyPressed (const juce::KeyPress& key)
{
    const auto cmd = juce::ModifierKeys::commandModifier;
    const auto shift = juce::ModifierKeys::shiftModifier;
    if (key == juce::KeyPress ('z', cmd, 0))
        undoRedo (false);
    else if (key == juce::KeyPress ('z', cmd | shift, 0) || key == juce::KeyPress ('y', cmd, 0))
        undoRedo (true);
    else
        return false;
    return true;
}

void HarpaganEditor::paint (juce::Graphics& g)
{
    g.fillAll (colours::background);
    g.setColour (colours::text);
    g.setFont (juce::FontOptions (20.0f, juce::Font::bold));
    g.drawText ("HARPAGAN", juce::Rectangle<int> (16, 12, 200, 30), juce::Justification::centredLeft);

    // wersja: numer główny i poboczny, np. „v1.2”
    const auto titleWidth = juce::GlyphArrangement::getStringWidthInt (juce::FontOptions (20.0f, juce::Font::bold), "HARPAGAN");
    g.setColour (colours::textDim);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText ("v" + juce::String (JucePlugin_VersionString).upToLastOccurrenceOf (".", false, false),
                juce::Rectangle<int> (16 + titleWidth + 6, 17, 60, 24), juce::Justification::centredLeft);

    if (logo != nullptr)
        logo->drawWithin (g, logoArea.toFloat(), juce::RectanglePlacement::xRight | juce::RectanglePlacement::yTop, 1.0f);

    g.setColour (colours::textDim);
    g.setFont (juce::FontOptions (11.0f));
    g.drawText ("PATTERN", patternBar.getBounds().translated (0, -18).withHeight (14), juce::Justification::centredLeft);
}

void HarpaganEditor::resized()
{
    auto r = getLocalBounds().reduced (12);
    auto title = r.removeFromTop (34);
    redoButton.setBounds (title.removeFromRight (64).withSizeKeepingCentre (64, 24));
    title.removeFromRight (6);
    undoButton.setBounds (title.removeFromRight (64).withSizeKeepingCentre (64, 24));

    // logo pod przyciskami Undo/Redo, nad paskiem patternów
    logoArea = juce::Rectangle<int> (redoButton.getRight() - 200, redoButton.getBottom() + 14, 200, 86);

    // ── globalne ──
    auto top = r.removeFromTop (110);
    auto placeKnob = [] (juce::Rectangle<int>& area, Knob& k)
    {
        auto a = area.removeFromLeft (84);
        k.label.setBounds (a.removeFromBottom (16));
        k.slider.setBounds (a);
    };
    auto placeChoice = [] (juce::Rectangle<int>& area, Choice& c, int width)
    {
        auto a = area.removeFromLeft (width).reduced (6, 0);
        c.label.setBounds (a.removeFromBottom (16));
        c.box.setBounds (a.withSizeKeepingCentre (a.getWidth(), 26));
    };

    placeChoice (top, rate, 100);
    top.removeFromLeft (8);
    placeKnob (top, gate);
    placeKnob (top, swing);
    placeKnob (top, octaves);
    placeKnob (top, transpose);
    top.removeFromLeft (12);
    noteRelease.setBounds (top.removeFromLeft (160).withSizeKeepingCentre (160, 24));

    // ── pattern: wybór i ustawienia ──
    r.removeFromTop (24); // etykieta „PATTERN”
    patternBar.setBounds (r.removeFromTop (40));
    r.removeFromTop (8);

    auto patternRow = r.removeFromTop (100);
    placeKnob (patternRow, steps);
    patternRow.removeFromLeft (8);
    placeChoice (patternRow, playOrder, 140);
    patternRow.removeFromLeft (8);
    resetOnNewNote.setBounds (patternRow.removeFromLeft (200).withSizeKeepingCentre (200, 24));

    // ── sekwencer na dole, ścieżki pomiędzy ──
    sequencerView.setBounds (r.removeFromBottom (150));
    r.removeFromBottom (10);
    patternView.setBounds (r);
}
