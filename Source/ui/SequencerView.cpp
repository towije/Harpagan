#include "SequencerView.h"

using namespace harpagan;

namespace ui
{

namespace
{
    constexpr int kLabelWidth = 80;
    constexpr int kHeaderHeight = 26;
    const char* const kRowNames[] { "PATTERN", "LENGTH", "REPEAT" };
}

// ═════════════════════════════════════════════════════════════════════════════
// SequencerView
// ═════════════════════════════════════════════════════════════════════════════

SequencerView::SequencerView (BankStore& s, const HarpaganProcessor::Playback& pb)
    : store (s), playback (pb)
{
    onButton.setToggleState (store.getSequencer().on, juce::dontSendNotification);
    onButton.onClick = [this]
    {
        const bool on = onButton.getToggleState();
        store.modify ([on] (Bank& b) { b.sequencer.on = on; });
        repaint();
    };
    addAndMakeVisible (onButton);
    setWantsKeyboardFocus (true);
    startTimerHz (20);
}

juce::Rectangle<int> SequencerView::gridArea() const
{
    return getLocalBounds().reduced (10).withTrimmedTop (kHeaderHeight + 6).withTrimmedLeft (kLabelWidth);
}

juce::Rectangle<int> SequencerView::cellBounds (int slot, int row) const
{
    const auto g = gridArea();
    const float w = float (g.getWidth()) / float (kNumSeqSlots);
    const float h = float (g.getHeight()) / float (NumRows);
    return juce::Rectangle<float> (float (g.getX()) + float (slot) * w, float (g.getY()) + float (row) * h, w, h)
        .reduced (1.0f).toNearestInt();
}

bool SequencerView::hitCell (juce::Point<int> p, int& slot, int& row) const
{
    const auto g = gridArea();
    if (! g.contains (p))
        return false;
    slot = juce::jlimit (0, kNumSeqSlots - 1, (p.x - g.getX()) * kNumSeqSlots / g.getWidth());
    row = juce::jlimit (0, NumRows - 1, (p.y - g.getY()) * NumRows / g.getHeight());
    return true;
}

int SequencerView::getValue (const SeqSlot& s, int row) const
{
    switch (row)
    {
        case PatternRow: return s.pattern;
        case LengthRow:  return s.length;
        default:         return s.repeat;
    }
}

void SequencerView::setValue (int slot, int row, int value)
{
    store.modify ([&] (Bank& b)
    {
        auto& s = b.sequencer.slots[std::size_t (slot)];
        switch (row)
        {
            case PatternRow: s.pattern = juce::jlimit (kEmptySlot, kNumPatterns - 1, value); break;
            case LengthRow:  s.length = juce::jlimit (1, kMaxSlotLength, value); break;
            default:         s.repeat = juce::jlimit (1, kMaxSlotRepeat, value); break;
        }
    });
    seenVersion = store.getVersion();
    repaint();
}

void SequencerView::resetValue (int slot, int row)
{
    const SeqSlot def;
    setValue (slot, row, row == PatternRow ? (slot == 0 ? 0 : kEmptySlot) : getValue (def, row));
}

void SequencerView::paint (juce::Graphics& g)
{
    g.setColour (colours::panel);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);

    const auto seq = store.getSequencer();
    const bool running = playback.running.load();
    const int playing = playback.seqSlot.load();

    // etykiety rzędów i numery slotów
    g.setFont (juce::FontOptions (11.0f));
    const auto grid = gridArea();
    for (int r = 0; r < NumRows; ++r)
    {
        g.setColour (colours::textDim);
        const auto cell = cellBounds (0, r);
        g.drawText (kRowNames[r], juce::Rectangle<int> (grid.getX() - kLabelWidth, cell.getY(), kLabelWidth - 8, cell.getHeight()),
                    juce::Justification::centredRight);
    }

    for (int i = 0; i < kNumSeqSlots; ++i)
    {
        const auto& slot = seq.slots[std::size_t (i)];
        const float alpha = (seq.on && slot.used()) ? 1.0f : 0.4f;

        for (int r = 0; r < NumRows; ++r)
        {
            const auto cell = cellBounds (i, r);
            g.setColour (r == PatternRow && slot.used() ? colours::accentDim.withAlpha (alpha) : colours::cell);
            g.fillRect (cell);

            juce::String text;
            if (r == PatternRow)
                text = slot.used() ? juce::String (slot.pattern + 1) : juce::String (juce::CharPointer_UTF8 ("\xe2\x80\x93"));
            else if (slot.used())
                text = juce::String (getValue (slot, r));

            g.setColour (colours::text.withAlpha (alpha));
            g.setFont (juce::FontOptions (13.0f));
            g.drawText (text, cell, juce::Justification::centred);
        }

        g.setColour (colours::textDim);
        g.setFont (juce::FontOptions (10.0f));
        g.drawText (juce::String (i + 1), cellBounds (i, RepeatRow).translated (0, cellBounds (i, RepeatRow).getHeight()).withHeight (12),
                    juce::Justification::centredTop);

        if (running && seq.on && i == playing)
        {
            g.setColour (colours::playhead);
            g.drawRect (cellBounds (i, PatternRow).getUnion (cellBounds (i, RepeatRow)).toFloat(), 1.5f);
        }
    }

    if (selSlot >= 0 && selRow >= 0)
    {
        g.setColour (hasKeyboardFocus (false) ? colours::accent : colours::textDim);
        g.drawRect (cellBounds (selSlot, selRow).toFloat().reduced (0.5f), 2.0f);
    }
}

void SequencerView::resized()
{
    auto r = getLocalBounds().reduced (10);
    onButton.setBounds (r.removeFromTop (kHeaderHeight).removeFromLeft (220));
}

void SequencerView::mouseDown (const juce::MouseEvent& e)
{
    dragSlot = -1;
    int slot, row;
    if (! hitCell (e.getPosition(), slot, row))
    {
        select (-1, -1);
        return;
    }
    select (slot, row);
    grabKeyboardFocus();
    dragSlot = slot;
    dragRow = row;
    dragStartValue = getValue (store.getSequencer().slots[std::size_t (slot)], row); // z „–” w górę → pattern 1
}

void SequencerView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragSlot < 0)
        return;
    const int pixelsPerUnit = dragRow == LengthRow ? 3 : 8;
    const int delta = -e.getDistanceFromDragStartY() / pixelsPerUnit;
    setValue (dragSlot, dragRow, dragStartValue + delta);
}

void SequencerView::mouseDoubleClick (const juce::MouseEvent& e)
{
    int slot, row;
    if (hitCell (e.getPosition(), slot, row))
        beginEdit (slot, row);
}

void SequencerView::select (int slot, int row)
{
    selSlot = slot;
    selRow = row;
    repaint();
}

// ── klawiatura ──
//  + / = / ↑   wartość +1         ← / →   sąsiedni slot
//  - / ↓       wartość −1         Enter, cyfra   edycja tekstowa
//  Delete / Backspace — wartość domyślna (PATTERN: „–”)
bool SequencerView::keyPressed (const juce::KeyPress& key)
{
    if (selSlot < 0 || selRow < 0)
        return false;

    const int code = key.getKeyCode();
    const auto ch = key.getTextCharacter();
    const int v = getValue (store.getSequencer().slots[std::size_t (selSlot)], selRow);

    if (ch == '+' || ch == '=' || code == juce::KeyPress::upKey)        setValue (selSlot, selRow, v + 1);
    else if (ch == '-' || code == juce::KeyPress::downKey)              setValue (selSlot, selRow, v - 1);
    else if (code == juce::KeyPress::leftKey)                           select (juce::jmax (0, selSlot - 1), selRow);
    else if (code == juce::KeyPress::rightKey)                          select (juce::jmin (kNumSeqSlots - 1, selSlot + 1), selRow);
    else if (code == juce::KeyPress::returnKey)                         beginEdit (selSlot, selRow);
    else if (code == juce::KeyPress::deleteKey || code == juce::KeyPress::backspaceKey) resetValue (selSlot, selRow);
    else if (ch >= '0' && ch <= '9')                                    beginEdit (selSlot, selRow, juce::String::charToString (ch));
    else if (code == juce::KeyPress::escapeKey)                         select (-1, -1);
    else return false;

    return true;
}

void SequencerView::beginEdit (int slot, int row, const juce::String& initialText)
{
    finishEdit (false);
    select (slot, row);
    editSlot = slot;
    editRow = row;

    const int v = getValue (store.getSequencer().slots[std::size_t (slot)], row);
    const juce::String current = row == PatternRow ? (v == kEmptySlot ? juce::String() : juce::String (v + 1))
                                                   : juce::String (v);

    textEditor = std::make_unique<juce::TextEditor>();
    auto& ed = *textEditor;
    ed.setJustification (juce::Justification::centred);
    ed.setFont (juce::FontOptions (13.0f));
    ed.setInputRestrictions (3, row == PatternRow ? "0123456789-" : "0123456789");
    ed.setColour (juce::TextEditor::backgroundColourId, colours::background);
    ed.setColour (juce::TextEditor::textColourId, colours::text);
    ed.setColour (juce::TextEditor::outlineColourId, colours::accent);
    ed.setColour (juce::TextEditor::focusedOutlineColourId, colours::accent);
    ed.setColour (juce::TextEditor::highlightColourId, colours::accentDim);
    ed.setBounds (cellBounds (slot, row));
    ed.setText (initialText.isNotEmpty() ? initialText : current, false);
    if (initialText.isEmpty())
        ed.selectAll();

    // zamknięcie edytora z jego własnego callbacku — asynchronicznie, żeby nie usuwać go w trakcie
    auto finishLater = [safe = juce::Component::SafePointer<SequencerView> (this)] (bool commit)
    {
        juce::MessageManager::callAsync ([safe, commit] { if (safe != nullptr) safe->finishEdit (commit); });
    };
    ed.onReturnKey = [finishLater] { finishLater (true); };
    ed.onEscapeKey = [finishLater] { finishLater (false); };
    ed.onFocusLost = [finishLater] { finishLater (true); };

    addAndMakeVisible (ed);
    ed.grabKeyboardFocus();
}

void SequencerView::finishEdit (bool commit)
{
    if (textEditor == nullptr)
        return;

    const auto text = textEditor->getText().trim();
    const int slot = editSlot, row = editRow;
    textEditor.reset();
    editSlot = editRow = -1;

    if (commit)
    {
        if (row == PatternRow && (text.isEmpty() || text == "-"))
            setValue (slot, row, kEmptySlot);
        else if (text.containsOnly ("0123456789") && text.isNotEmpty())
            setValue (slot, row, row == PatternRow ? text.getIntValue() - 1 : text.getIntValue());
    }

    if (isShowing())
        grabKeyboardFocus(); // dalej sterujemy zaznaczoną komórką z klawiatury
    repaint();
}

void SequencerView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    int slot, row;
    if (! hitCell (e.getPosition(), slot, row) || w.deltaY == 0.0f)
        return;
    const int v = getValue (store.getSequencer().slots[std::size_t (slot)], row);
    setValue (slot, row, v + (w.deltaY > 0.0f ? 1 : -1));
}

void SequencerView::timerCallback()
{
    const auto v = store.getVersion();
    const int slot = playback.running.load() ? playback.seqSlot.load() : -1;
    if (v != seenVersion || slot != lastSlot)
    {
        seenVersion = v;
        lastSlot = slot;
        onButton.setToggleState (store.getSequencer().on, juce::dontSendNotification);
        repaint();
    }
}

// ═════════════════════════════════════════════════════════════════════════════
// PatternBar
// ═════════════════════════════════════════════════════════════════════════════

PatternBar::PatternBar (BankStore& s, const HarpaganProcessor::Playback& pb)
    : store (s), playback (pb)
{
    startTimerHz (20);
}

void PatternBar::setEdited (int index)
{
    edited = index;
    repaint();
}

int PatternBar::indexAt (int x) const
{
    return juce::jlimit (0, kNumPatterns - 1, x * kNumPatterns / std::max (1, getWidth()));
}

void PatternBar::paint (juce::Graphics& g)
{
    const bool running = playback.running.load();
    const int played = playback.pattern.load();
    const float w = float (getWidth()) / float (kNumPatterns);

    for (int i = 0; i < kNumPatterns; ++i)
    {
        auto r = juce::Rectangle<float> (float (i) * w, 0.0f, w, float (getHeight())).reduced (2.0f, 0.0f);
        auto led = r.removeFromBottom (4.0f);
        r.removeFromBottom (3.0f);

        g.setColour (i == edited ? colours::accent : colours::cell);
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (i == edited ? colours::background : colours::text);
        g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        g.drawText (juce::String (i + 1), r, juce::Justification::centred);

        // znacznik granego patternu
        g.setColour (running && i == played ? colours::playhead : colours::cell.withAlpha (0.5f));
        g.fillRoundedRectangle (led, 2.0f);
    }
}

void PatternBar::mouseDown (const juce::MouseEvent& e)
{
    const int i = indexAt (e.x);
    if (e.mods.isPopupMenu())
    {
        showMenu (i);
        return;
    }
    setEdited (i);
    if (onSelect)
        onSelect (i);
}

void PatternBar::showMenu (int index)
{
    juce::PopupMenu m;
    m.addItem ("Copy pattern " + juce::String (index + 1), [this, index] { clipboard = store.getPattern (index); });
    m.addItem ("Paste to pattern " + juce::String (index + 1), clipboard.has_value(), false, [this, index]
    {
        if (clipboard)
        {
            const auto p = *clipboard;
            store.modify ([&] (Bank& b) { b.patterns[std::size_t (index)] = p; });
        }
    });
    m.addSeparator();
    m.addItem ("Clear pattern " + juce::String (index + 1), [this, index]
    {
        store.modify ([index] (Bank& b) { b.patterns[std::size_t (index)] = Pattern {}; });
    });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
}

void PatternBar::timerCallback()
{
    const bool running = playback.running.load();
    const int played = playback.pattern.load();
    if (running != lastRunning || played != lastPlayed)
    {
        lastRunning = running;
        lastPlayed = played;
        repaint();
    }
}

} // namespace ui
