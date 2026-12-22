# Harpagan v1.2 — manual

**English** | [Polski](harpagan_manual_pl.md)

![The Harpagan window](gui.png)

## Introduction

Harpagan is a MIDI arpeggiator for REAPER (CLAP and VST3, macOS). It takes the notes you hold on the keyboard,
or the notes playing from a MIDI item, and turns them into a rhythmic arpeggio synced to the project tempo.

At its core is the **pattern**: 2 to 32 steps, with separate settings for each step on eight **lanes**
(which note, how long, how loud, how much transposed, whether it is divided, shifted in time or played
as a chord). The plugin stores **12 patterns**, and the **pattern sequencer** can play them one after another
to build longer phrases.

Harpagan is modelled on part of the functionality of the discontinued Kirnu Cream. Scales, chords,
CC lanes and free-running rate (RATE FREE) were left out on purpose.

### Setting it up in REAPER

1. Insert Harpagan on a MIDI track **before** the instrument (synthesizer, sampler) in the FX chain.
2. Arm/monitor the track, or play a MIDI item with chords.
3. Hold a chord — Harpagan plays the arpeggio. When the transport is stopped, the arpeggio starts right away
   on the first key at the project tempo; when the transport is playing, steps are aligned to the project grid.

Harpagan passes on everything it does not process (CC, pitch bend, SysEx). The velocity and channel of
arpeggio notes come from the input notes.

## Window layout

The window has four parts, from the top:

1. **Header** — name, version, UNDO / REDO.
2. **Global parameters** — RATE, GATE, SWING, OCTAVES, TRANSPOSE, NOTE RELEASE. They apply to every pattern
   and are host parameters (they can be automated).
3. **Pattern** — choice of one of 12 patterns, its general settings and the step lane editor.
4. **Pattern sequencer** — the order in which patterns play.

---

## Header

| Control | Function |
|---|---|
| **UNDO** | Undoes the last change to the patterns or the sequencer. Shortcut: **Cmd+Z**. |
| **REDO** | Restores an undone change. Shortcuts: **Shift+Cmd+Z** or **Cmd+Y**. |

The history covers all 12 patterns and the sequencer (up to 64 steps back). Changes made less than half
a second apart — e.g. a whole mouse drag across the grid — undo as a single step. Loading a project clears
the history. UNDO does not cover the global parameters (RATE, GATE…) — REAPER undoes those.

---

## Global parameters

| Control | Range | Function |
|---|---|---|
| **RATE** | 1/1 … 1/64 (also dotted D and triplet T) | Spacing between steps. Default 1/16. |
| **GATE** | −100 … +100 | Note length relative to the step: −100 = 50 %, 0 = 100 % (legato, step to step), +100 = 150 %. If the GATE lane is enabled in the pattern, it takes precedence. |
| **SWING** | 0 … 100 | Delays every other grid step, by up to half a step. |
| **OCTAVES** | 1 … 5 | How many octaves upward the arpeggio spans. 1 = held notes only, 2 = notes + the same notes an octave higher, etc. |
| **TRANSPOSE** | −12 … +12 | Transposes the whole arpeggio in semitones. Adds to the TRANSP lane. |
| **NOTE RELEASE** | on/off | When on (default), releasing all keys restarts the pattern only if no new note arrives before the next step. This way a legato chord change (releasing the old chord and pressing the new one at the same moment, typical in MIDI items) does not start the pattern over. Off: every release of all keys restarts the pattern. |

The selected pattern (**PATTERN**, 1–12) is also a host parameter — it can be automated while the pattern
sequencer is off.

---

## Pattern

### Pattern bar 1–12

- **Click** — selects the pattern for editing and sets it as the playing one (the PATTERN parameter).
  The edited pattern is highlighted in blue.
- **Yellow line** under the number — this pattern is playing right now.
- **Right-click** — menu: *Copy pattern*, *Paste to pattern*, *Clear pattern* (copies a whole pattern
  with all its lanes between slots).

A pattern change during playback takes effect at the end of the current pattern, so the rhythm is not lost.
When the arpeggio is stopped — immediately. What counts is the selection at the moment step 1 is due, so a PATTERN
envelope point can sit exactly on the phrase line; a later change waits until the pattern has played through again.

### Pattern settings

Each of the 12 patterns has its own:

| Control | Function |
|---|---|
| **STEPS** | Pattern length: 2–32 steps. Steps beyond the length are dimmed in the grid. |
| **PLAY ORDER** | Order of notes in the list the arpeggio walks through: **Lo-Hi** (from the lowest), **Hi-Lo** (from the highest), **As Played** (in the order pressed), **Reversed** (reverse of the order pressed). Octaves from OCTAVES are appended to the list. |
| **RESET ON NEW NOTE** | Every newly pressed note restarts the pattern and the note list from the beginning. Off: added notes join the list without breaking the rhythm. |

---

## Lane editor

A pattern consists of eight lanes. Each has 32 steps, but only the steps inside the lane's loop are played
(by default: steps 1 … STEPS).

### Lane tabs

**ORDER, LENGTH, GATE, ACCENT, TRANSP, DIV, SHIFT, SEQ** — click to select the lane to edit. Dots on a tab:

- **green** on the left — the lane is on, **red** — off,
- **white** on the right — the lane has non-default values (something has been set in it).

### Lane options

| Control | Function |
|---|---|
| **ON** | Turns the lane on. A lane that is off keeps its values but plays the default value. By default all lanes are on except GATE. |
| **LOOP DIR** | Direction through the lane's loop: **Up** (forward), **Down** (backward), **Up alt** / **Down alt** (back and forth, starting up / down). On the ORDER tab the option is called **NOTE DIR** and controls the direction through the note list (see the ORDER lane). |
| **RESET ON PATTERN RESET** | The lane returns to the start of its loop when the pattern starts over. On by default; off by default on ORDER — then the note list keeps flowing independently of the pattern. |

### Tools

| Button | Shortcut | Function |
|---|---|---|
| **DRAW** | D | Draw values with the mouse (default tool). |
| **SELECT** | S | Select a range of steps by dragging. Clicking the selection again removes it. |
| **RAND** | R | Random values within moderate, musical ranges (e.g. TRANSP ±12, LENGTH 1–4, ACCENT 20–100, ORDER is Next about half the time). |
| **COPY** | Cmd+C | Copies the steps of the current lane to the clipboard. |
| **PASTE** | Cmd+V | Pastes the clipboard — only into the same lane it was copied from (otherwise the button is inactive). One selected step or no selection: the clipboard is pasted starting at that step (at step 1). A longer selection: the clipboard fills it, repeating over and over. |
| **CLEAR** | Delete | Restores default values and enables the steps. |

RAND, COPY and CLEAR work on the **selection**, and when nothing is selected — on the whole pattern
(steps 1 … STEPS) of the current lane. The selection stays after switching to DRAW, so you can select
a section and then draw or randomize only within it. **Cmd+A** selects the whole pattern, **Esc** clears the selection.

Keyboard shortcuts work after clicking in the grid.

### Loop bar

The thin bar above the grid shows the current lane's loop. Darker blue — the loop follows STEPS;
bright — the loop was set by hand. Steps outside the loop are dimmed in the grid.

- **Click / drag outside the loop** — moves the nearer end of the loop.
- **Click inside the loop** — left button sets the start, right button the end.
- **Double-click** — resets the loop to the whole pattern.

Lane loops are independent of each other. A lane with a 3-step loop in a 16-step pattern creates
a polyrhythm — it returns to its start every 3 steps while the other lanes keep going.

### Step grid

Columns are steps 1–32, bar height is the value. A darker bar colour means the default value.
The row below the bars is **step enable** (bright = enabled). A disabled step plays the lane's default value
(exception: on ORDER a disabled step is a rest). During playback the lane's current step has a yellow frame.

Mouse with the **DRAW** tool:

| Gesture | Function |
|---|---|
| Click / drag | Sets values; dragging across draws a line. |
| **Shift** + drag | Fine adjustment of a single step's value. |
| **Alt** + drag | Copies the value (and enable state) of the clicked step onto the following steps. |
| Double-click | Default value for the step. |
| Click / drag in the bottom row | Enables or disables steps (also works with SELECT). |
| Right-click | Menu: *Randomize, Copy, Paste, Clear, Copy step N to all, Reset steps, Select all, Deselect*. |

---

## Lanes

| Lane | Range (default) | Effect on the step |
|---|---|---|
| **ORDER** | Off … Rnd (Next) | Which note from the list to play. |
| **LENGTH** | 1 … 16 (1) | Note length in RATE steps. The spacing between steps does not change — a long note overlaps the following ones. |
| **GATE** | −100 … +100 (0) | Note length: −100 = very short, 0 = a whole step, +100 = two steps. When on, it replaces the global GATE. Off by default. |
| **ACCENT** | 0 … 100 (50) | Loudness: 50 = input note velocity, 0 = quietest (velocity 1), 100 = twice as loud. If accents would exceed 127, the whole pattern is scaled down proportionally to keep the differences. |
| **TRANSP** | −24 … +24 (0) | Transposes the step's note in semitones. |
| **DIV** | 1 … 8 (1) | Divides the step into N fast repeats of the same note (rolls, tremolo). |
| **SHIFT** | −50 … +50 (0) | Shifts the step in time by ±50 % of a step (forward or backward). A step never falls before the previous one. |
| **SEQ** | 8 rows (empty) | A chord from the note list: rows 1–8 are the notes of the list (with octaves) from the lowest. Marked rows play together. An empty column = the step plays according to ORDER. |

### ORDER values

| Value | Function |
|---|---|
| **Off** | Rest; the note list does not move. |
| **Next** | Next note from the list (direction set by NOTE DIR). |
| **Prev** | Repeats the previously played note. |
| **1st** / **Last** | First / last note of the list (per PLAY ORDER). |
| **Hi** / **Low** | Highest / lowest held note. |
| **Rnd** | A random note from the list. |

Only **Next** advances the list; the other values play a note without advancing it. A disabled ORDER step
(bottom row) gives a rest, but the list keeps advancing — as if the note had played silently.

---

## Pattern sequencer

The sequencer plays patterns one after another instead of a single selected one. It is **switched on** with the
**PATTERN SEQUENCER** toggle.

16 slots, each with three fields:

| Field | Range | Function |
|---|---|---|
| **PATTERN** | 1–12 or “–” | Which pattern plays in the slot. “–” = empty slot, skipped. |
| **LENGTH** | 1–128 (16) | How long the slot plays, in RATE steps. A shorter pattern loops within the slot; a longer one is cut off. |
| **REPEAT** | 1–16 (1) | How many times to repeat the slot. |

Every slot and every repeat starts the pattern from step 1. After the last used slot the sequencer returns
to the first one. The playing slot has a yellow frame.

Editing fields:

- **Drag up/down** or **mouse wheel** — changes the value.
- **Click** — selects the field; then **+** / **−** or **↑** / **↓** change the value, **←** / **→** move
  to the neighbouring slot, **Esc** deselects.
- **Double-click**, **Enter** or typing a digit — enter the value from the keyboard (an empty PATTERN field = empty slot).
- **Delete** — the field's default value.

While the sequencer is on, the PATTERN parameter does not change the playing pattern, and the pattern bar
only selects which pattern to edit.

---

## Example: a 4-bar bass phrase

Goal: a sixteenth-note arpeggio with accents and an octave jump, with a variation every fourth bar.

1. **Preparation.** In REAPER, insert Harpagan on a MIDI track with a synthesizer after it. Create a MIDI item
   with one chord (e.g. C minor: C, E♭, G) lasting 4 bars, and further chords in the following bars.
2. **The basics.** RATE = **1/16**, GATE = **−40** (short, bouncy notes), OCTAVES = **2**.
   In pattern 1: STEPS = **16**, PLAY ORDER = **Lo-Hi**. Play — you hear an even arpeggio rising over two octaves.
3. **Accents.** **ACCENT** tab: with DRAW, draw high bars (≈90) on steps 1, 5, 9, 13 and low ones (≈30)
   on the rest. The arpeggio starts “pumping” on the quarter notes.
4. **Octave jump.** **TRANSP** tab: set **+12** on steps 8 and 16 (Shift + drag helps you hit it exactly).
   **ORDER** tab: set **Off** on step 4 — a breath in the rhythm.
5. **Roll.** **DIV** tab: set **2** on step 15 — two thirty-second notes before the downbeat.
6. **Polyrhythm.** **LENGTH** tab: set **3** on step 1 and narrow the loop to steps 1–3 on the loop bar.
   The longer note comes back every 3 steps and shifts against the bar.
7. **Variation.** Right-click pattern **1** → *Copy pattern 1*, right-click **2** → *Paste to pattern 2*.
   Click **2**, on the TRANSP tab select (SELECT) steps 9–16 and press **RAND** — the second half gets random
   transpositions. If you don't like the result, press **R** again or **Cmd+Z**.
8. **Phrase.** In the sequencer: slot 1 = pattern **1**, LENGTH **16**, REPEAT **3**; slot 2 = pattern **2**, LENGTH **16**,
   REPEAT **1**. Turn on **PATTERN SEQUENCER**. Now pattern 1 plays for three bars and the variation on the fourth.
9. **Saving.** Save the REAPER project — all patterns, the sequencer and the parameters are saved with it.
   Settings can also be kept as an FX preset in REAPER.

---

## Saving and automation

- Patterns and the sequencer are saved in the plugin state (REAPER project, FX presets).
- Host parameters available for automation: **Rate, Gate, Swing, Octaves, Transpose, Pattern, Note Release**.
- Step lanes are not host parameters — they are edited only in the plugin window.

## Tips for REAPER

- **Keyboard shortcuts don't work?** In the FX window enable *Send all keyboard input to plug-in*; otherwise REAPER
  intercepts the keys (e.g. Cmd+Z then undoes a change in the project instead of in Harpagan — use the UNDO / REDO buttons).
- **The yellow step highlight runs ahead of the sound?** That is the effect of *Anticipative FX processing* (REAPER
  processes FX ahead of time). It does not affect the sound.
- Jumping or looping the transport and stopping silence playing notes immediately; CC 120/123 (All Sound/Notes Off)
  also clears held notes.

## Shortcuts — summary

| Shortcut | Where | Function |
|---|---|---|
| Cmd+Z | window | Undo |
| Shift+Cmd+Z, Cmd+Y | window | Redo |
| D / S | grid | DRAW / SELECT tool |
| R | grid | Randomize |
| Cmd+C / Cmd+V | grid | Copy / paste steps |
| Cmd+A | grid | Select the whole pattern |
| Delete | grid | Clear (default values) |
| Esc | grid | Clear the selection |
| + / − / ↑ / ↓ | sequencer | Change field value |
| ← / → | sequencer | Neighbouring slot |
| Enter, digit | sequencer | Type a value |
| Delete | sequencer | Field default value |
