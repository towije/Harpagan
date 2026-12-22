#include "PatternView.h"

using namespace harpagan;

namespace ui
{

namespace
{
    constexpr int kSeqRows = 8;

    // Dół skali: dla ścieżek z minimum > 0 trochę poniżej minimum, żeby wartość minimalna
    // też miała widoczny słupek (np. LENGTH = 1).
    int scaleLow (const LaneSpec& s) noexcept { return s.min > 0 ? s.min - 1 : s.min; }

    // Skąd rośnie słupek: od zera dla ścieżek dwubiegunowych, od dołu skali dla pozostałych.
    int barBase (const LaneSpec& s) noexcept { return s.min < 0 ? 0 : scaleLow (s); }

    juce::String valueText (Lane l, int v)
    {
        switch (l)
        {
            case Lane::Order:  return kOrderNames[std::size_t (juce::jlimit (0, 7, v))];
            case Lane::Shift:
            case Lane::Transp:
            case Lane::Gate:   return v > 0 ? "+" + juce::String (v) : juce::String (v);
            case Lane::Length:
            case Lane::Div:
            case Lane::Accent: return juce::String (v);
            case Lane::Seq:    return {};
        }
        return {};
    }

    void styleToolButton (juce::TextButton& b, bool toggle)
    {
        b.setColour (juce::TextButton::buttonColourId, colours::cell);
        b.setColour (juce::TextButton::buttonOnColourId, colours::accent);
        b.setColour (juce::TextButton::textColourOffId, colours::text);
        b.setColour (juce::TextButton::textColourOnId, colours::background);
        b.setClickingTogglesState (toggle);
        if (toggle)
            b.setRadioGroupId (2002);
    }
}

// ═════════════════════════════════════════════════════════════════════════════
// Zakładka ścieżki ze znacznikami: wł./wył. (zielony/czerwony) i „ma wartości” (biały)
// ═════════════════════════════════════════════════════════════════════════════

class PatternView::LaneTab final : public juce::TextButton
{
public:
    LaneTab (PatternView& o, int laneIndex)
        : juce::TextButton (kLaneSpecs[std::size_t (laneIndex)].name), owner (o), index (laneIndex) {}

    void paintButton (juce::Graphics& g, bool highlighted, bool down) override
    {
        juce::TextButton::paintButton (g, highlighted, down);

        // obwódka: widać, do której zakładki należą kropki
        g.setColour (getToggleState() ? colours::accent : colours::textDim.withAlpha (0.45f));
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 6.0f, 1.0f);

        const auto p = owner.pattern();
        const auto l = Lane (index);
        const auto& lane = p.lane (l);
        const float d = 6.0f;
        auto r = getLocalBounds().toFloat().reduced (6.0f, 5.0f);

        g.setColour (lane.on ? colours::laneOn : colours::laneOff);
        g.fillEllipse (r.getX(), r.getY(), d, d);

        if (edit::hasNonDefaultValues (lane, l))
        {
            g.setColour (getToggleState() ? colours::background : colours::text);
            g.fillEllipse (r.getRight() - d, r.getY(), d, d);
        }
    }

private:
    PatternView& owner;
    int index;
};

// ═════════════════════════════════════════════════════════════════════════════
// Pasek pętli ścieżki
// ═════════════════════════════════════════════════════════════════════════════

class PatternView::LoopBar final : public juce::Component
{
public:
    explicit LoopBar (PatternView& o) : owner (o) {}

    void paint (juce::Graphics& g) override
    {
        const auto p = owner.pattern();
        const auto& lane = p.lane (owner.lane());
        const int start = lane.resolvedStart();
        const int end = lane.resolvedEnd (owner.patternSteps());
        const float colW = float (getWidth()) / float (kMaxSteps);

        g.setColour (colours::cell);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 3.0f);

        auto r = juce::Rectangle<float> (float (start) * colW, 0.0f, float (end - start + 1) * colW, float (getHeight())).reduced (1.0f, 2.0f);
        g.setColour (lane.loopEnd == kLoopFollowsLength ? colours::accentDim : colours::accent);
        g.fillRoundedRectangle (r, 3.0f);

        // uchwyty
        g.setColour (colours::text);
        g.fillRect (r.removeFromLeft (3.0f));
        g.fillRect (r.removeFromRight (3.0f));
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto p = owner.pattern();
        const auto& lane = p.lane (owner.lane());
        const int col = column (e.x);
        const int start = lane.resolvedStart();
        const int end = lane.resolvedEnd (owner.patternSteps());

        // jak w Cream: poza pętlą rusza się bliższy uchwyt;
        // wewnątrz (i na jednokrokowej pętli) lewy przycisk = początek, prawy = koniec
        if (col < start)                        draggingEnd = false;
        else if (col > end)                     draggingEnd = true;
        else if (col == start && start != end)  draggingEnd = false;
        else if (col == end && start != end)    draggingEnd = true;
        else                                    draggingEnd = e.mods.isRightButtonDown();

        apply (col);
    }

    void mouseDrag (const juce::MouseEvent& e) override { apply (column (e.x)); }

    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        owner.modifyLane ([] (LaneData& l)
        {
            l.loopStart = 0;
            l.loopEnd = kLoopFollowsLength;
        });
    }

private:
    int column (int x) const { return juce::jlimit (0, kMaxSteps - 1, int (x * kMaxSteps / std::max (1, getWidth()))); }

    void apply (int col)
    {
        const int numSteps = owner.patternSteps();
        owner.modifyLane ([&] (LaneData& l)
        {
            const int end = l.resolvedEnd (numSteps);
            if (draggingEnd)
                l.loopEnd = std::max (col, l.loopStart);
            else
            {
                l.loopStart = std::min (col, end);
                if (l.loopEnd == kLoopFollowsLength && l.loopStart > numSteps - 1)
                    l.loopEnd = l.loopStart;
            }
        });
    }

    PatternView& owner;
    bool draggingEnd = true;
};

// ═════════════════════════════════════════════════════════════════════════════
// Siatka kroków
// ═════════════════════════════════════════════════════════════════════════════

class PatternView::StepGrid final : public juce::Component
{
public:
    explicit StepGrid (PatternView& o) : owner (o) { setWantsKeyboardFocus (true); }

    void paint (juce::Graphics& g) override
    {
        const auto p = owner.pattern();
        const auto l = owner.lane();
        const auto& lane = p.lane (l);
        const auto& sp = spec (l);
        const int numSteps = owner.patternSteps();
        const int loopStart = lane.resolvedStart();
        const int loopEnd = lane.resolvedEnd (numSteps);
        const bool running = owner.playback.running.load() && owner.showsPlayingPattern();
        const int playPos = owner.playback.lanePos[std::size_t (owner.currentLane)].load();

        for (int i = 0; i < kMaxSteps; ++i)
        {
            const auto col = columnBounds (i);
            const auto valueArea = valueBounds (col);
            const auto muteArea = muteBounds (col);
            const bool enabled = lane.enabled[std::size_t (i)];
            const int v = lane.values[std::size_t (i)];
            const float alpha = enabled && lane.on ? 1.0f : 0.35f;

            g.setColour (colours::cell);
            g.fillRect (valueArea);

            if (l == Lane::Seq)
            {
                const float rowH = valueArea.getHeight() / float (kSeqRows);
                for (int r = 0; r < kSeqRows; ++r)
                {
                    auto cell = juce::Rectangle<float> (valueArea.getX(), valueArea.getBottom() - float (r + 1) * rowH,
                                                        valueArea.getWidth(), rowH).reduced (1.5f);
                    if (v & (1 << r))
                    {
                        g.setColour (colours::accent.withAlpha (alpha));
                        g.fillRect (cell);
                        g.setColour (colours::background);
                        g.setFont (juce::FontOptions (10.0f));
                        g.drawText (juce::String (r + 1), cell, juce::Justification::centred);
                    }
                    else
                    {
                        g.setColour (colours::background.withAlpha (0.35f));
                        g.drawRect (cell, 0.5f);
                    }
                }
            }
            else if (l == Lane::Order)
            {
                const float rowH = valueArea.getHeight() / float (sp.max + 1);
                auto cell = juce::Rectangle<float> (valueArea.getX(), valueArea.getBottom() - float (v + 1) * rowH,
                                                    valueArea.getWidth(), rowH).reduced (1.5f, 1.0f);
                g.setColour ((v == sp.def ? colours::accentDim : colours::accent).withAlpha (alpha));
                g.fillRect (cell);
                g.setColour (colours::text.withAlpha (alpha));
                g.setFont (juce::FontOptions (10.0f));
                g.drawText (valueText (l, v), cell, juce::Justification::centred);
            }
            else
            {
                const float yv = valueToY (valueArea, sp, v);
                const float yb = valueToY (valueArea, sp, barBase (sp));
                auto bar = juce::Rectangle<float>::leftTopRightBottom (valueArea.getX() + 2.0f, std::min (yv, yb),
                                                                       valueArea.getRight() - 2.0f, std::max (yv, yb));
                g.setColour ((v == sp.def ? colours::accentDim : colours::accent).withAlpha (alpha));
                g.fillRect (bar.withHeight (std::max (bar.getHeight(), 2.0f)));

                if (sp.min < 0) // linia zera
                {
                    g.setColour (colours::textDim.withAlpha (0.4f));
                    g.drawHorizontalLine (int (yb), valueArea.getX(), valueArea.getRight());
                }

                g.setColour (colours::text.withAlpha (alpha));
                g.setFont (juce::FontOptions (10.0f));
                g.drawText (valueText (l, v), valueArea.withHeight (14.0f), juce::Justification::centred);
            }

            // rząd włączenia kroku
            g.setColour (enabled ? colours::accent.withAlpha (lane.on ? 1.0f : 0.4f) : colours::cell);
            g.fillRect (muteArea);
            g.setColour (colours::background);
            g.setFont (juce::FontOptions (10.0f));
            if ((i + 1) % 4 == 0)
                g.drawText (juce::String (i + 1), muteArea, juce::Justification::centred);

            // poza patternem / poza pętlą ścieżki
            if (i >= numSteps)
            {
                g.setColour (colours::background.withAlpha (0.65f));
                g.fillRect (col);
            }
            else if (i < loopStart || i > loopEnd)
            {
                g.setColour (colours::background.withAlpha (0.4f));
                g.fillRect (valueArea);
            }

            if (running && i == playPos)
            {
                g.setColour (colours::playhead);
                g.drawRect (col, 1.5f);
            }
        }

        // zaznaczenie
        if (owner.selection)
        {
            const auto a = columnBounds (owner.selection->from);
            const auto b = columnBounds (owner.selection->to);
            auto sel = a.getUnion (b).expanded (1.0f, 0.0f);
            g.setColour (colours::accent.withAlpha (0.12f));
            g.fillRect (sel);
            g.setColour (colours::accent.withAlpha (hasKeyboardFocus (false) ? 0.9f : 0.5f));
            g.drawRect (sel, 1.5f);
        }
    }

    // ── mysz ──
    //  Draw:   rysowanie; Shift = drobna zmiana jednego kroku; Alt = kopiowanie kroku na kolejne
    //  Select: zaznaczanie zakresu
    //  rząd na dole (oba narzędzia): włączanie/wyłączanie kroków

    void mouseDown (const juce::MouseEvent& e) override
    {
        grabKeyboardFocus();
        const int col = column (e.x);
        lastCol = col;
        lastY = e.y;
        const auto p = owner.pattern();
        const auto& lane = p.lane (owner.lane());

        if (e.mods.isPopupMenu())
        {
            showMenu (col);
            mode = Mode::None;
            return;
        }

        if (inMuteRow (e.y))
        {
            mode = Mode::Enable;
            paintFlag = ! lane.enabled[std::size_t (col)];
            setEnabled (col, col);
        }
        else if (owner.tool == Tool::Select)
        {
            mode = Mode::Select;
            selectAnchor = col;
            // klik w już zaznaczony krok: odznaczenie po puszczeniu (chyba że to początek przeciągania)
            pendingDeselect = owner.selection && col >= owner.selection->from && col <= owner.selection->to;
            if (! pendingDeselect)
                owner.setSelection (col, col);
        }
        else if (e.mods.isAltDown())
        {
            mode = Mode::CopyStep;
            copiedValue = lane.values[std::size_t (col)];
            copiedEnabled = lane.enabled[std::size_t (col)];
        }
        else if (owner.lane() == Lane::Seq)
        {
            mode = Mode::SeqBit;
            seqRow = rowAt (e.y);
            paintFlag = (lane.values[std::size_t (col)] & (1 << seqRow)) == 0;
            setSeqBit (col, col);
        }
        else if (e.mods.isShiftDown())
        {
            mode = Mode::Fine;
            fineColumn = col;
            fineStartValue = lane.values[std::size_t (col)];
        }
        else
        {
            mode = Mode::Value;
            setValue (col, col, e.y, e.y);
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        const int col = column (e.x);
        switch (mode)
        {
            case Mode::Enable:   setEnabled (lastCol, col); break;
            case Mode::SeqBit:   setSeqBit (lastCol, col); break;
            case Mode::Value:    setValue (lastCol, col, lastY, e.y); break;
            case Mode::Select:
                if (pendingDeselect && col == selectAnchor)
                    break;
                pendingDeselect = false;
                owner.setSelection (selectAnchor, col);
                break;
            case Mode::CopyStep: copyStepTo (lastCol, col); break;
            case Mode::Fine:     setFine (e.getDistanceFromDragStartY()); break;
            case Mode::None:     break;
        }
        lastCol = col;
        lastY = e.y;
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (mode == Mode::Select && pendingDeselect)
            owner.clearSelection();
        pendingDeselect = false;
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (inMuteRow (e.y) || e.mods.isPopupMenu() || owner.tool != Tool::Draw)
            return;
        const int col = column (e.x);
        const auto l = owner.lane();
        owner.modifyLane ([&] (LaneData& lane) { lane.values[std::size_t (col)] = std::int16_t (spec (l).def); });
    }

    // ── klawiatura ──
    bool keyPressed (const juce::KeyPress& key) override
    {
        const auto cmd = juce::ModifierKeys::commandModifier;
        const int code = key.getKeyCode();
        const auto ch = juce::CharacterFunctions::toLowerCase (key.getTextCharacter());

        if (key == juce::KeyPress ('c', cmd, 0))             owner.copySteps();
        else if (key == juce::KeyPress ('v', cmd, 0))        owner.pasteSteps();
        else if (key == juce::KeyPress ('a', cmd, 0))        owner.selectAll();
        else if (code == juce::KeyPress::deleteKey || code == juce::KeyPress::backspaceKey) owner.clearSteps();
        else if (code == juce::KeyPress::escapeKey)          owner.clearSelection();
        else if (key.getModifiers().isAnyModifierKeyDown())  return false; // np. Cmd+Z — do edytora
        else if (ch == 'r')                                  owner.randomize();
        else if (ch == 'd')                                  owner.setTool (Tool::Draw);
        else if (ch == 's')                                  owner.setTool (Tool::Select);
        else return false;
        return true;
    }

    void focusLost (FocusChangeType) override { repaint(); }
    void focusGained (FocusChangeType) override { repaint(); }

private:
    enum class Mode { None, Value, Enable, SeqBit, Select, CopyStep, Fine };

    static constexpr int kMuteRowHeight = 16;
    static constexpr int kGap = 4;

    juce::Rectangle<float> columnBounds (int i) const
    {
        const float colW = float (getWidth()) / float (kMaxSteps);
        return { float (i) * colW + 1.0f, 0.0f, colW - 2.0f, float (getHeight()) };
    }
    juce::Rectangle<float> valueBounds (juce::Rectangle<float> col) const
    {
        return col.withTrimmedBottom (float (kMuteRowHeight + kGap));
    }
    juce::Rectangle<float> muteBounds (juce::Rectangle<float> col) const
    {
        return col.withTop (col.getBottom() - kMuteRowHeight);
    }
    bool inMuteRow (int y) const { return y >= getHeight() - kMuteRowHeight - kGap / 2; }
    int column (int x) const { return juce::jlimit (0, kMaxSteps - 1, int (x * kMaxSteps / std::max (1, getWidth()))); }
    float valueAreaHeight() const { return float (getHeight() - kMuteRowHeight - kGap); }

    int rowAt (int y) const
    {
        return juce::jlimit (0, kSeqRows - 1, int ((valueAreaHeight() - float (y)) / (valueAreaHeight() / float (kSeqRows))));
    }

    static float valueToY (juce::Rectangle<float> area, const LaneSpec& sp, int v)
    {
        const int lo = scaleLow (sp);
        return area.getBottom() - float (v - lo) / float (sp.max - lo) * area.getHeight();
    }

    int yToValue (int y) const
    {
        const auto& sp = spec (owner.lane());
        const float h = valueAreaHeight();
        const float norm = juce::jlimit (0.0f, 1.0f, (h - float (y)) / h);
        if (owner.lane() == Lane::Order)
            return juce::jlimit (sp.min, sp.max, int (norm * float (sp.max + 1)));
        const int lo = scaleLow (sp);
        return juce::jlimit (sp.min, sp.max, juce::roundToInt (float (lo) + norm * float (sp.max - lo)));
    }

    void setValue (int c0, int c1, int y0, int y1)
    {
        // szybkie przeciągnięcie: wartości pośrednie dla pominiętych kolumn
        owner.modifyLane ([&] (LaneData& lane)
        {
            const int n = std::abs (c1 - c0);
            for (int k = 0; k <= n; ++k)
            {
                const int c = c0 + (c1 >= c0 ? k : -k);
                const int y = n == 0 ? y1 : y0 + (y1 - y0) * k / n;
                lane.values[std::size_t (c)] = std::int16_t (yToValue (y));
            }
        });
    }

    // Shift: drobne zmiany — stała liczba pikseli na jednostkę, niezależnie od wysokości słupka
    void setFine (int dragDistanceY)
    {
        const auto& sp = spec (owner.lane());
        const int pixelsPerUnit = juce::jlimit (2, 12, 150 / std::max (1, sp.max - sp.min));
        const int v = juce::jlimit (sp.min, sp.max, fineStartValue - dragDistanceY / pixelsPerUnit);
        owner.modifyLane ([&] (LaneData& lane) { lane.values[std::size_t (fineColumn)] = std::int16_t (v); });
    }

    void copyStepTo (int c0, int c1)
    {
        owner.modifyLane ([&] (LaneData& lane)
        {
            for (int c = std::min (c0, c1); c <= std::max (c0, c1); ++c)
            {
                lane.values[std::size_t (c)] = copiedValue;
                lane.enabled[std::size_t (c)] = copiedEnabled;
            }
        });
    }

    void setEnabled (int c0, int c1)
    {
        owner.modifyLane ([&] (LaneData& lane)
        {
            for (int c = std::min (c0, c1); c <= std::max (c0, c1); ++c)
                lane.enabled[std::size_t (c)] = paintFlag;
        });
    }

    void setSeqBit (int c0, int c1)
    {
        owner.modifyLane ([&] (LaneData& lane)
        {
            for (int c = std::min (c0, c1); c <= std::max (c0, c1); ++c)
            {
                auto& v = lane.values[std::size_t (c)];
                v = std::int16_t (paintFlag ? (v | (1 << seqRow)) : (v & ~(1 << seqRow)));
            }
        });
    }

    void showMenu (int col)
    {
        const auto cmdName = juce::String (juce::CharPointer_UTF8 ("\xe2\x8c\x98")); // ⌘
        juce::PopupMenu m;
        m.addItem ("Randomize", [this] { owner.randomize(); });
        m.addItem ("Copy\t" + cmdName + "C", [this] { owner.copySteps(); });
        m.addItem ("Paste\t" + cmdName + "V", owner.clipboard && owner.clipboard->lane == owner.lane(), false,
                   [this] { owner.pasteSteps(); });
        m.addItem ("Clear", [this] { owner.clearSteps(); });
        m.addSeparator();
        m.addItem ("Copy step " + juce::String (col + 1) + " to all", [this, col]
        {
            owner.modifyLane ([col] (LaneData& lane)
            {
                lane.values.fill (lane.values[std::size_t (col)]);
                lane.enabled.fill (lane.enabled[std::size_t (col)]);
            });
        });
        m.addItem ("Reset steps", [this]
        {
            const auto l = owner.lane();
            owner.modifyLane ([l] (LaneData& lane) { lane.resetValues (l); });
        });
        m.addSeparator();
        m.addItem ("Select all\t" + cmdName + "A", [this] { owner.selectAll(); });
        m.addItem ("Deselect", owner.selection.has_value(), false, [this] { owner.clearSelection(); });
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
    }

    PatternView& owner;
    Mode mode = Mode::None;
    int lastCol = 0, lastY = 0, seqRow = 0;
    int selectAnchor = 0;
    bool pendingDeselect = false;
    int fineColumn = 0, fineStartValue = 0;
    std::int16_t copiedValue = 0;
    bool copiedEnabled = true;
    bool paintFlag = true;
};

// ═════════════════════════════════════════════════════════════════════════════
// PatternView
// ═════════════════════════════════════════════════════════════════════════════

PatternView::PatternView (BankStore& s, const HarpaganProcessor::Playback& pb)
    : store (s), playback (pb), rng (std::uint32_t (juce::Random::getSystemRandom().nextInt()) | 1u)
{
    for (int i = 0; i < kNumLanes; ++i)
    {
        auto* b = laneTabs.add (new LaneTab (*this, i));
        b->setClickingTogglesState (true);
        b->setRadioGroupId (1001);
        b->setColour (juce::TextButton::buttonColourId, colours::panel);
        b->setColour (juce::TextButton::buttonOnColourId, colours::accent);
        b->setColour (juce::TextButton::textColourOffId, colours::textDim);
        b->setColour (juce::TextButton::textColourOnId, colours::background);
        b->onClick = [this, i] { if (laneTabs[i]->getToggleState()) selectLane (i); };
        addAndMakeVisible (b);
    }

    dirBox.addItemList ({ "Up", "Down", "Up alt", "Down alt" }, 1);
    dirBox.onChange = [this]
    {
        const auto d = LoopDir (dirBox.getSelectedItemIndex());
        modifyLane ([d] (LaneData& l) { l.dir = d; });
    };
    laneOn.onClick = [this]
    {
        const bool on = laneOn.getToggleState();
        modifyLane ([on] (LaneData& l) { l.on = on; });
    };
    resetToggle.onClick = [this]
    {
        const bool r = resetToggle.getToggleState();
        modifyLane ([r] (LaneData& l) { l.resetOnPatternReset = r; });
    };
    dirLabel.setColour (juce::Label::textColourId, colours::textDim);
    dirLabel.setJustificationType (juce::Justification::centredRight);
    dirLabel.setFont (juce::FontOptions (12.0f));

    addAndMakeVisible (laneOn);
    addAndMakeVisible (dirLabel);
    addAndMakeVisible (dirBox);
    addAndMakeVisible (resetToggle);

    // narzędzia
    styleToolButton (drawButton, true);
    styleToolButton (selectButton, true);
    for (auto* b : { &randButton, &copyButton, &pasteButton, &clearButton })
        styleToolButton (*b, false);
    drawButton.setToggleState (true, juce::dontSendNotification);
    drawButton.onClick = [this] { if (drawButton.getToggleState()) setTool (Tool::Draw); };
    selectButton.onClick = [this] { if (selectButton.getToggleState()) setTool (Tool::Select); };
    randButton.onClick = [this] { randomize(); };
    copyButton.onClick = [this] { copySteps(); };
    pasteButton.onClick = [this] { pasteSteps(); };
    clearButton.onClick = [this] { clearSteps(); };

    drawButton.setTooltip ("Draw (D): draw values; Shift = fine adjustment, Alt = copy step");
    selectButton.setTooltip ("Select (S): select a range of steps");
    randButton.setTooltip ("Randomize the selection or the whole pattern (R)");
    copyButton.setTooltip ("Copy steps (Cmd+C)");
    pasteButton.setTooltip ("Paste steps into the same lane (Cmd+V)");
    clearButton.setTooltip ("Reset to default values (Delete)");

    for (auto* b : { &drawButton, &selectButton, &randButton, &copyButton, &pasteButton, &clearButton })
        addAndMakeVisible (b);

    loopBar = std::make_unique<LoopBar> (*this);
    grid = std::make_unique<StepGrid> (*this);
    addAndMakeVisible (*loopBar);
    addAndMakeVisible (*grid);

    laneTabs[0]->setToggleState (true, juce::dontSendNotification);
    selectLane (0);
    startTimerHz (30);
}

PatternView::~PatternView() = default;

int PatternView::patternSteps() const
{
    return juce::jlimit (2, kMaxSteps, pattern().steps);
}

bool PatternView::showsPlayingPattern() const noexcept
{
    return playback.pattern.load() == editIndex;
}

void PatternView::setEditPattern (int index)
{
    editIndex = juce::jlimit (0, kNumPatterns - 1, index);
    refreshAll();
}

template <typename Fn>
void PatternView::modifyLane (Fn&& fn)
{
    const auto l = lane();
    const int idx = editIndex;
    store.modify ([&] (Bank& b) { fn (b.patterns[std::size_t (idx)].lane (l)); });
    seenVersion = store.getVersion();
    refreshAll();
}

void PatternView::refreshAll()
{
    refreshLaneOptions();
    for (auto* t : laneTabs)
        t->repaint();
    loopBar->repaint();
    grid->repaint();
}

void PatternView::selectLane (int l)
{
    currentLane = l;
    refreshAll();
}

void PatternView::refreshLaneOptions()
{
    const auto p = pattern();
    const auto& l = p.lane (lane());
    laneOn.setToggleState (l.on, juce::dontSendNotification);
    dirBox.setSelectedItemIndex (int (l.dir), juce::dontSendNotification);
    resetToggle.setToggleState (l.resetOnPatternReset, juce::dontSendNotification);
    dirLabel.setText (lane() == Lane::Order ? "NOTE DIR" : "LOOP DIR", juce::dontSendNotification);
    pasteButton.setEnabled (clipboard.has_value() && clipboard->lane == lane());
}

// ─── Narzędzia ───────────────────────────────────────────────────────────────

void PatternView::setTool (Tool t)
{
    tool = t;
    drawButton.setToggleState (t == Tool::Draw, juce::dontSendNotification);
    selectButton.setToggleState (t == Tool::Select, juce::dontSendNotification);
    grid->repaint();
}

edit::Range PatternView::operationRange() const
{
    return selection ? *selection : edit::Range::of (0, patternSteps() - 1);
}

void PatternView::setSelection (int from, int to)
{
    selection = edit::Range::of (from, to);
    grid->repaint();
}

void PatternView::clearSelection()
{
    selection.reset();
    grid->repaint();
}

void PatternView::selectAll()
{
    setSelection (0, patternSteps() - 1);
}

void PatternView::randomize()
{
    const auto r = operationRange();
    const auto l = lane();
    modifyLane ([&] (LaneData& d) { edit::randomizeSteps (d, l, r, rng); });
}

void PatternView::copySteps()
{
    clipboard = edit::copySteps (pattern().lane (lane()), lane(), operationRange());
    refreshLaneOptions();
}

void PatternView::pasteSteps()
{
    if (! clipboard || clipboard->lane != lane())
        return;
    const auto r = selection ? *selection : edit::Range::of (0, 0);
    const auto l = lane();
    const auto clip = *clipboard;
    modifyLane ([&] (LaneData& d) { edit::pasteSteps (d, l, clip, r); });
}

void PatternView::clearSteps()
{
    const auto r = operationRange();
    const auto l = lane();
    modifyLane ([&] (LaneData& d) { edit::clearSteps (d, l, r); });
}

// ─── Odświeżanie ─────────────────────────────────────────────────────────────

void PatternView::timerCallback()
{
    // zmiany z zewnątrz (wczytanie projektu, undo) i ruch odtwarzania
    const auto v = store.getVersion();
    if (v != seenVersion)
    {
        seenVersion = v;
        refreshAll();
    }

    const bool running = playback.running.load() && showsPlayingPattern();
    const int pos = playback.lanePos[std::size_t (currentLane)].load();
    const int st = patternSteps();
    if (running != lastRunning || pos != lastPlayPos || st != lastSteps)
    {
        lastRunning = running;
        lastPlayPos = pos;
        lastSteps = st;
        loopBar->repaint();
        grid->repaint();
    }
}

void PatternView::paint (juce::Graphics& g)
{
    g.setColour (colours::panel);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);
}

void PatternView::resized()
{
    auto r = getLocalBounds().reduced (10);

    auto tabs = r.removeFromTop (28);
    const int tabW = tabs.getWidth() / kNumLanes;
    for (auto* b : laneTabs)
        b->setBounds (tabs.removeFromLeft (tabW).reduced (2, 0));

    r.removeFromTop (8);
    auto options = r.removeFromTop (24);

    // narzędzia z prawej
    for (auto* b : { &clearButton, &pasteButton, &copyButton, &randButton })
    {
        b->setBounds (options.removeFromRight (58));
        options.removeFromRight (4);
    }
    options.removeFromRight (10);
    selectButton.setBounds (options.removeFromRight (64));
    options.removeFromRight (4);
    drawButton.setBounds (options.removeFromRight (58));

    laneOn.setBounds (options.removeFromLeft (60));
    options.removeFromLeft (6);
    dirLabel.setBounds (options.removeFromLeft (72));
    dirBox.setBounds (options.removeFromLeft (100));
    options.removeFromLeft (12);
    resetToggle.setBounds (options.removeFromLeft (210));

    r.removeFromTop (8);
    loopBar->setBounds (r.removeFromTop (14));
    r.removeFromTop (4);
    grid->setBounds (r);
}

} // namespace ui
