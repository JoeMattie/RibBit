---
type: how-to
title: Write and edit notes
tags: [notes, editing]
---

# Write and edit notes

Use the **Note Grid** to enter notes and edit the chosen pattern. This page covers entering notes, selecting slots, changing note values, transposing, rotating, and adding stops or pattern breaks. For moving and copying with the mouse, see [Move, copy, and change notes](copy-notes.md).

## Choose a slot and a selection

1. Click a slot in the **Note Grid** to move the cursor there and select that slot. A click selects; it does not create a note.
2. Click a track number to choose the track where you write.
3. Click **All** to select all 16 tracks.

Left-drag from an unselected empty slot to draw a box without Shift. To start on a filled slot, hold Shift throughout the drag. In **Move**, drag a note to move it or drag inside a selection to move the group. You can also [select between two slots](copy-notes.md#select-between-two-slots).

## Enter notes

1. Select the destination slot. If the Pattern Grid has focus and the note cursor is already in place, press **Switch grid focus** instead.
2. Check that shared **Write** right of **Options** is solid red. A new song starts with **Write** on; opening, reopening at launch, or recovering a song turns **Write** off so you can play along safely.
3. Click a key on the piano, or press a key on the computer or a MIDI keyboard. On the **Keytar** rows, click a key in either row.

The note goes at the cursor with the current instrument, the current **Velocity**, and glide off. It replaces whatever was in the slot. With **Computer Keys** on, the computer keys play the on-screen keyboard. See [Play notes with the keyboard](keyboards.md) for the key layout and chords.

With **Auto Step** on above **Metro**, the cursor moves one step right after a note or a stop. It wraps from step 32 to step 1 on the same track. With **Auto Step** off, the cursor stays where it is.

Clicking a note selects it and moves the **Velocity** slider to that note's loudness. It also makes the note's instrument current, unless several notes are selected, **Tap instr.** is off behind **Options**, or the sound list or name field is open in the Synth panel. Clicking an arp note also shows its own chord in **ARPEGGIATOR**; a change there goes into the note, not into the sound. A plain click on a stop selects the instrument of the note that it ends. A selection, drag, copy, right click, wheel action, arrow key, **Step** button, or playback does not change the current instrument.

## Delay a note

**Keep a separate copy before you save. Test 77 and earlier cannot open a song with any nonzero Offset.** Set every note’s **Offset** back to **0** to remove this requirement.

1. Select a note near the start of the **Note Grid**.
2. Open **Offset** beside **Velocity** and choose **1/2**. The original cell looks recessed. The pitch label shifts right.
3. Play the pattern. The note starts halfway through the step. With **Shuffle** on, RibBit uses the length of that step after shuffle.
4. To adjust the delay, select the original cell. Drag **Offset** up or down. Release to keep the delay or press Escape to restore it. One **Undo** reverses the entire drag.

Choose **0** to start on the grid. The other choices are **1/8**, **1/4**, **1/3**, **3/8**, **1/2**, **5/8**, **2/3**, **3/4**, and **7/8** of a step.

To change several notes together, select them and turn on **Vel. to all** before you adjust **Offset**. [MIDI export](saving.md#export-wav-mp3-or-midi) keeps the delayed starts.

With **Offset** at **7/8** on steps 31 and 32, both pitch labels stay readable with or without **Glide**. If step 30 also has that delay, the labels on steps 30 and 31 can overlap ([#1712](https://github.com/JoeMattie/RibBit/issues/1712)).

![Track 13 ends with G-1 and C-1 on steps 31 and 32. Step 32 shows Glide and a 7/8 Offset.](../images/offset-step-32.png)

## Set velocity and glide

Select a note and drag **Velocity** up or down between the grids. Release to keep the value or press Escape to restore it. You can also tap the value or drag sideways. The range is 1 to 127.

- With **Vel. to all** off, changing **Velocity** changes the note at the cursor and the value for new notes.
- With **Vel. to all** on, changing **Velocity** changes every selected note and the value for new notes. For an arp note, changing one of its pitches in **ARPEGGIATOR** also changes that pitch on every selected arp note.
- **Velocity** shows the note at the cursor whenever you come to another note, such as after **Paste** or **Undo**. While you type or record notes, it stays at the number that you chose.
- A MIDI key brings its own velocity and does not change the slider for the next on-screen key.

**Glide** is beside **Velocity**. It is lit when the note at the cursor is a glide note. Click **Glide** to turn glide on or off for that note. The note slides from the note before it on the same track over the sound's glide time. On the back of a pattern it belongs to the automation note at the cursor; see [Automation](automation.md#glide-an-automation-note). See [Notes, stops, and tails](notes-and-sound.md#glide-notes).

## Change a note's instrument

**Set Notes** sits in the rightmost column of the playing panel above **Pads**, **Computer Keys**, and **Keytar**. **Instrument Edit** keeps its separate **Set** button. In both pickers, **Copy** follows the right arrow.

1. Select the notes that should change.
2. Choose the instrument with the arrows beside the instrument number, the instrument list, or the sound list in the Synth panel.
3. Click **Set Notes**.

All selected notes take the current instrument in one undo step. Pitch, velocity, and glide stay the same. Empty slots, stops, and pattern breaks do not change. Notes whose instrument the song does not have get the current instrument too. If no instrument has the current number, nothing changes and RibBit says "Choose a sound first." The button is grey when no note is selected. If every selected note already has that instrument, there is no undo step. It makes no sound. While the song plays, each changed note uses the new instrument from its next start. A glide note that takes over a held note keeps the held sound's instrument. With **Instrument Track Lock Mode** on, the instrument row shows the instrument of the cursor's track, and **Set Notes** and **Copy** are off; see [Options](controls.md#options).

## Cut, copy, paste, and delete

Use the editing bar between the grids. Unavailable commands disappear so the remaining editing buttons expand evenly. **Copy** appears for a selection with content, and **Paste** appears when a copy is available.

1. Select the slots to edit.
2. Click **Cut** or **Copy**. Cut also empties the selected slots.
3. Select the destination slot.
4. Click **Paste**.

Copy and cut keep the whole rectangle, including empty slots, stops, and pattern breaks. Paste puts the top-left slot of the copy at the cursor. With **Gaps erase** on behind **Options**, empty slots of the copy erase what is in their way. With **Gaps erase** off, empty slots change nothing. With **Wrap** off, steps beyond the right edge are left out. The cursor moves right by the width of the pasted block.

### Paste a pattern from step 9

Use a spare column. Paste can replace existing notes.

1. Select one pattern in the Pattern Grid, outside any group. Press **Copy**.
2. Click step 9 on track 1 in the Note Grid.
3. Turn **Wrap** off and press **Paste**. Only the first 24 steps fit.
4. Press **Undo**. Choose step 9 again.
5. Turn **Wrap** on and press **Paste**. The last eight steps now fill steps 1 to 8.
6. Press **Undo** to restore the column.

The red **Delete** button empties every selected slot, and forward Delete does the same with the Note Grid active. **Backspace** erases to the left instead: it empties the step before the selection and selects that step. When Backspace or **Delete** has erased something, the frame of the selection flashes red for a moment. See [Erase](copy-notes.md#erase).

## Transpose and rotate

Use the pitch buttons beside the piano for 1, 3, 5, or 12 semitones. Drum notes stay where they are. If any selected note would go above C-7 or below C-0, nothing changes and RibBit says why. One press is one undo step. The buttons are grey while no note is selected.

Select two or more steps to show **Rotate** beside **Select**. Turn **Rotate** on to wrap contents within each selected track in three ways:

- **Direction pad or arrows:** press left or right on the direction pad (or **4** and **5**).
- **Mouse wheel:** point inside the selection and scroll up to rotate right or down to rotate left. **Undo** reverses the last wheel edit. Outside the selection or with **Rotate** off, the wheel scrolls normally. Switching selections quickly during smooth scrolling can carry over a partial wheel movement ([#1811](https://github.com/JoeMattie/RibBit/issues/1811)).
- **Horizontal right-drag:** right-drag left or right inside the selection. Each cell width rotates one step left or right. Release to apply or press Escape to cancel. One **Undo** reverses the whole drag. Starting near the edge of an empty Automation cell can redraw the selection instead ([#1812](https://github.com/JoeMattie/RibBit/issues/1812)).

Leave **Rotate** on. In Notes or Automation, left-drag a new box across two or more steps. You can start on a filled slot or inside the previous selection. Release the mouse, then rotate the new selection with the same controls.

![Rotate is on beside Select. The green box spans steps 1 through 8 on tracks 6 through 13.](../images/rotate.png)

Press **Rotate** again to return to moving the cursor.

## Add stops and pattern breaks

### Stop note

**Stop note** is beside the piano. It puts a stop at the cursor on every selected track, all on the step of the cursor. This ends a whole chord at once when its tracks are selected. A stop replaces a note, another stop, or a pattern break in its slot. All stops from one press are one undo step. In a row without a pattern, **Stop note** makes a pattern for the stop. If the song cannot hold another pattern, nothing changes and RibBit says why.

To end every note of a chord, select the tracks of the chord at the step where it should end, then click **Stop note**. A single stop only ends notes on its own track.

### Pattern break

**Break** sits beside the piano (and at the left of the shelf in Automation). Press **Break** in Piano or Automation to place **END** at the selected step. It replaces any Piano note or stop there while keeping automation. The earliest **END** in any row of a column stops playback for all tracks just before that step. Slots after **END** stay in the pattern and show dimmed. **Undo** restores the previous contents. A column with **END** on step 1 is skipped during playback.

## Undo and Redo

**Undo** and **Redo** are below **Loop** and **Follow**. The keyboard shortcuts are Ctrl+Z, Ctrl+Y, and Ctrl+Shift+Z. On a Mac, use Cmd instead of Ctrl.

Undo covers the last 200 song changes. A whole drag, paste, chord, or control change counts as one step. Undo and Redo of Backspace also change which step is selected; see [Backspace erases to the left](copy-notes.md#backspace-erases-to-the-left). Preset files are separate. Undo cannot bring back a preset file that was replaced or deleted. Undo leaves out the cursor, selection, playback, and app settings. Saving does not clear the undo history.

Undo and Redo leave the same column on screen while it is still in the song, also while the song is stopped. They stay on a column that changed itself, however many other columns use the same patterns. If notes in another pattern changed, the **Note Grid** switches to that pattern, also while the screen follows the music. During playback, if Undo or Redo takes away the column on screen, the screen shows the playing column. If the playing column had left the song and Undo or Redo brings it back, the screen shows it again unless you tapped, typed, or changed something in between. When the playing column goes out of the song, the screen shows the nearest column with the same patterns, or what came back. If neither exists, as after **NEW** and Undo, it shows the column that takes the playing column's place, or the last one. Undo of a right-click pattern repeat leaves the **Pattern Grid** where it is.

[Back to the RibBit manual](../manual.md)
