# Write and edit notes

Use the **Note Grid** to enter notes and edit the chosen pattern. This page covers entering notes, selecting slots, changing note values, transposing, rotating, and adding stops or pattern breaks. For moving and copying with the mouse, see [Move, copy, and change notes](copy-notes.md).

## Choose a slot and a selection

1. Click a slot in the **Note Grid** to move the cursor there and select that slot. A click selects; it does not create a note.
2. Click a track number at the left to select the whole track. A click on a black line counts for the track above it.
3. Click **Track** in the upper control row to select the track at the cursor.
4. Click **All** in the upper control row to select all 16 tracks of the chosen pattern.

To select a rectangle, drag across slots. A drag that begins on an empty slot draws a box. Hold Shift to draw a box that begins on a filled slot. The box has one outline: red while you draw it and green when you let go. A row or step is selected when the box covers its middle. A box that begins on a filled slot with Shift held always includes that slot. The box stops at the edges of the **Note Grid**. Escape cancels the box and restores the previous selection. To move selected notes with the arrow keys instead, see [Move notes with Shift and the arrow keys](copy-notes.md#move-notes-with-shift-and-the-arrow-keys).

## Enter notes

1. Select the slot where the note should go.
2. Check that **Write** beside the keyboard is lit. It is on at first.
3. Click a key on the piano, or press a key on the computer or a MIDI keyboard. On the **Keytar** rows, click a key in either row.

The note goes at the cursor with the current instrument, the current **Velocity**, and glide off. It replaces whatever was in the slot. With **Computer** on, the computer keys play the on-screen keyboard. See [Play notes with the keyboard](keyboards.md) for the key layout and chords.

With **Auto step** on behind **Options**, the cursor moves one step right after a note or a stop. It wraps from step 32 to step 1 on the same track. With **Auto step** off, the cursor stays where it is.

Clicking a note selects it and moves the **Velocity** slider to that note's loudness. It also makes the note's instrument current, unless several notes are selected, **Tap instr.** is off behind **Options**, or the sound list or name field is open in the Synth panel. Clicking an arp note also shows its own chord in **ARPEGGIATOR**; a change there goes into the note, not into the sound. A plain click on a stop selects the instrument of the note that it ends. A selection, drag, copy, right click, wheel action, arrow key, **Step** button, or playback does not change the current instrument.

## Set velocity and glide

**Velocity** is in the upper control row. Its value runs from 1 to 127. Drag the slider, click the slider to jump to a value, turn the mouse wheel over it to change it by 1 for each notch, or click its number to type a value. A double click returns it to 127. A new note uses the slider value.

- With **Vel. to all** off, changing **Velocity** changes the note at the cursor and the value for new notes.
- With **Vel. to all** on, changing **Velocity** changes every selected note and the value for new notes. For an arp note, changing one of its pitches in **ARPEGGIATOR** also changes that pitch on every selected arp note.
- **Velocity** shows the note at the cursor whenever you come to another note, such as after **Paste** or **Undo**. While you type or record notes, it stays at the number that you chose.
- A MIDI key brings its own velocity and does not change the slider for the next on-screen key.

**Glide** is beside **Velocity**. It is lit when the note at the cursor is a glide note. Click **Glide** to turn glide on or off for that note. The note slides from the note before it on the same track over the sound's glide time. On the back of a pattern it belongs to the automation note at the cursor; see [Automation](automation.md#glide-an-automation-note). See [Notes, stops, and tails](notes-and-sound.md#glide-notes).

## Change a note's instrument

**Set notes** is in the instrument row, between the right arrow and **Copy**. Each instrument slot has a number and a sound.

1. Select the notes that should change.
2. Choose the instrument with the arrows beside the instrument number, the instrument list, or the sound list in the Synth panel.
3. Click **Set notes**.

All selected notes take the current instrument in one undo step. Pitch, velocity, and glide stay the same. Empty slots, stops, and pattern breaks do not change. Notes whose instrument the song does not have get the current instrument too. If no instrument has the current number, nothing changes and RibBit says "Choose a sound first." The button is grey when no note is selected. If every selected note already has that instrument, there is no undo step. It makes no sound. While the song plays, each changed note uses the new instrument from its next start. A glide note that takes over a held note keeps the held sound's instrument. With **Instrument Track Lock Mode** on, the instrument row shows the instrument of the cursor's track, and **Set notes** and **Copy** are off; see [Options](controls.md#options).

## Cut, copy, paste, and clear

The edit buttons are in the lower control row, to the right of the left shelf.

1. Select the slots to edit.
2. Click **Cut** or **Copy**. Cut also empties the selected slots.
3. Select the destination slot.
4. Click **Paste**.

Copy and cut keep the whole rectangle, including empty slots, stops, and pattern breaks. Paste puts the top-left slot of the copy at the cursor. With **Gaps erase** on behind **Options**, empty slots of the copy erase what is in their way. With **Gaps erase** off, empty slots change nothing. Anything that does not fit at the right or bottom edge is left out. The cursor moves right by the width of the pasted block.

**Clear** empties every selected slot, and the Delete key clears the selection too. **Backspace** erases to the left instead: it empties the step before the selection and selects that step. When Backspace, Delete, or **Clear** has erased something, the frame of the selection flashes red for a moment. See [Erase](copy-notes.md#erase).

## Transpose and rotate

The ten pitch buttons are in the bottom two rows of the left shelf. They move every selected note up or down by 1, 2, 3, 5, or 12 semitones. Drum notes stay where they are. If any selected note would go above C-7 or below C-0, nothing changes and RibBit says why. One press is one undo step. The buttons are grey while no note is selected.

**Rotate left** and **Rotate right** are in the third row of the left shelf. They move the contents of the selection one step left or right on each selected track. The contents wrap around within the selection, including notes, stops, pattern breaks, and empty slots. The selection stays in place, so pressing again moves the contents another step. With only one step selected, the buttons are grey.

## Add stops and pattern breaks

### Stop note

**Stop note** is in the third row of the left shelf. It puts a stop at the cursor on every selected track, all on the step of the cursor. This ends a whole chord at once when its tracks are selected. A stop replaces a note, another stop, or a pattern break in its slot. All stops from one press are one undo step. In a row without a pattern, **Stop note** makes a pattern for the stop. If the song cannot hold another pattern, nothing changes and RibBit says why.

To end every note of a chord, select the tracks of the chord at the step where it should end, then click **Stop note**. A single stop only ends notes on its own track.

### Pattern break

**Break** is in the third row of the left shelf. It puts a pattern break, shown as **END**, at the cursor on all 16 tracks. A pattern break ends the column before the step where it stands. The earliest pattern break in any row ends the whole column. The break replaces a note or stop in its slots. Slots after the break stay in the pattern and show dimmed. One undo brings back what the break replaced. A column with a pattern break on step 1 is skipped during playback.

## Undo and Redo

**Undo** and **Redo** are directly to the right of **Loop**. The keyboard shortcuts are Ctrl+Z, Ctrl+Y, and Ctrl+Shift+Z. On a Mac, use Cmd instead of Ctrl.

Undo covers the last 200 song changes. A whole drag, paste, chord, or control change counts as one step. Undo and Redo of Backspace also change which step is selected; see [Backspace erases to the left](copy-notes.md#backspace-erases-to-the-left). Preset files are separate. Undo cannot bring back a preset file that was replaced or deleted. Undo leaves out the cursor, selection, playback, and app settings. Saving does not clear the undo history.

Undo and Redo leave the same column on screen while it is still in the song, also while the song is stopped. They stay on a column that changed itself, however many other columns use the same patterns. If notes in another pattern changed, the **Note Grid** switches to that pattern, also while the screen follows the music. During playback, if Undo or Redo takes away the column on screen, the screen shows the playing column. If the playing column had left the song and Undo or Redo brings it back, the screen shows it again unless you tapped, typed, or changed something in between. When the playing column goes out of the song, the screen shows the nearest column with the same patterns, or what came back. If neither exists, as after **NEW** and Undo, it shows the column that takes the playing column's place, or the last one. Undo of a right-click copy leaves the **Pattern Grid** where it is.

[Back to the RibBit manual](../manual.md)
