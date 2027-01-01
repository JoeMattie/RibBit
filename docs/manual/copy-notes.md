---
type: how-to
title: Move, copy, and change notes
tags: [notes, selection]
---

# Move, copy, and change notes

Use a spare song for these exercises. A copy can replace a filled slot. Press **Undo** after each change to restore what was there.

## Move or copy notes by dragging

- In **Move**, left-drag a note to another slot. If both slots hold notes, they swap places.
- Left-drag from an unselected empty slot to draw a box without Shift. To start on a filled slot, hold Shift throughout the drag. Drag inside the box, even on a gap, to move the group. It can overwrite notes.
- With one cell selected, right-drag or middle-drag a note to copy it in any direction.
- To cancel before you release the button, press Escape.

## Clone a selection with Clone

Use **Clone** between the grids to place a copy with the pointer.

1. Select the notes or stops to copy.
2. Click **Clone**. A red box with a copy of the selection appears on the pointer.
3. Click the **Note Grid** where the copy should land.

On a touch screen, the copy appears where your finger touches and lands where you lift it. The copy stops at the edges of the grid, so the whole selection stays inside. Empty slots of the selection erase nothing, whatever **Gaps erase** says. Clicking the original slot ends **Clone** and changes nothing. Press Escape to put the copy away.

The button is grey while no note or stop is selected. A selection with only **END** marks does not count as something to clone.

While **Clone** waits, an arrow key places the copy beside the original. Up moves it as many tracks higher as the selection is high. Down moves it as many tracks lower. Left and right move it as many steps as the selection is wide. The copy replaces what is in its way, including **END** marks. **Gaps erase** decides whether its empty slots erase. A single note sounds for a beat. What does not fit at an edge is left out and is not part of the new selection. If no note or stop would land on that side, nothing happens and **Clone** keeps waiting. A held arrow key counts once, and an arrow held before **Clone** was pressed places nothing until it is released and pressed again. While you type a number or after you choose a fader in the **Mixer**, the arrow keys belong to that control. Shift, Ctrl, Alt, and Cmd with an arrow place nothing. After the copy lands, **Clone** is off. Without **Clone**, the arrow keys move the cursor as usual.

## Copy notes to the right with Repeat

The **Repeat** button copies the selected notes to the right.

1. Select the notes or stops to copy.
2. Click **Repeat**.
3. Click **Repeat** again to continue to the right.

The copy replaces whatever is in those slots, including stops and **END** marks on the selected tracks. An **END** mark on another track stays, so the copied part behind it is not heard. **Gaps erase** decides whether empty slots of the selection erase. The copy is selected afterward, with the cursor on its top left, so the next press continues right. At step 32, nothing wraps to step 1. What does not fit is left out and is not part of the new selection. The button is grey when no note or stop would fit, or while **Clone** or **Select** waits. A single note sounds for a beat. Each press that changes the pattern is one undo step. A press onto the same notes only moves the selection on.

## Select between two slots

Find **Select** beside **All** above the Note Grid.

1. Move the cursor to the first corner and click **Select**. The outline stays white while you select.
2. Click another slot, or move with **Step** or the arrow keys.
3. Click **Select** again. Everything between the two slots is selected in green on every track from one to the other.

The order of the corners does not matter. The cursor goes to the top-left corner of the selection. A click or drag marks a corner at the edge of the grid, so a pointer beyond the grid marks the nearest edge. **Step** and the arrow keys stop at the edges and do not wrap. Escape restores the previous selection. Pressing **Clone** ends **Select** and starts **Clone** if there is something to clone. Pressing **Select** while **Clone** waits starts **Select** instead. Selecting changes no notes and is not an undo step.

## While Clone or Select waits

While **Clone** or **Select** waits, most editing buttons turn grey. With **Select**, the arrows move the second corner. With **Clone**, an arrow key places the copy beside the original. Press Escape to cancel.

## Copy notes to the other song

Select the notes or a whole column in one song, press **Copy**, switch to the other song with **X**, **Y**, or the key beside **]**, and press **Paste**. **All**, **Copy**, and **Paste** carry the notes and automation notes of all 16 tracks of a column. The first paste lands where the copy was taken until you move the cursor or the selection, and **Paste** makes any patterns that are missing in the other song. A group of columns stays in its own song. If the notes use an instrument number that has no sound in the other song, they paste silent, and a short message names those numbers. See [Use two songs at once](two-songs.md#copy-notes-between-the-songs).

## Move notes with Shift and the arrow keys

Select some notes in the **Note Grid**, hold Shift, and press an arrow key. The selected notes move one step left or right, or one track up or down. Hold the arrow key to go on. The move is written at once.

What the notes only pass over comes back while Shift is held, and only the place where Shift goes up is replaced. The notes stop at the edges of the **Note Grid**. It moves also when the drag button is on **Drag: Copy**. With a selection that holds only empty slots, and while **Clone** or **Select** waits, it does nothing.

While Shift is held, keys only sound and write nothing, also when Shift goes up right after them. A key pressed after Shift goes up writes as usual. One **Undo** takes back the whole way, and also selects the notes where they were. Escape puts everything back while Shift is still held. If the window loses the keyboard, the notes stay where they are. Before test 50, Shift with the arrow keys did nothing.

## Erase

### Paint or erase a span

Click a note, then hold the second press of the double-click. Drag left or right to paint copies of that note, even if it was unselected. To start elsewhere, select one note first. Double-click an empty slot and hold the second press. Drag sideways to paint copies of the selected note from that slot.

With a multi-cell selection, the starting cell determines the entire right drag. Start inside the selection, even on a gap, to repeat whole blocks to the right on the same rows. For a box spanning steps 1 to 4, entering steps 5, 9, and 13 adds three copies. Start outside to erase with a box the size of the selection. The pressed cell is the top left corner of the eraser. A red outline follows the eraser across gaps and shows where copies will land. Press Escape to cancel the drag. One **Undo** restores the whole edit.

In the Note Grid, **Gaps erase** controls whether gaps clear the notes underneath.

With one cell selected, right-drag from empty space to erase along the path. If the path crosses a cell corner exactly, it can erase an extra cell ([#1691](https://github.com/JoeMattie/RibBit/issues/1691)). Press **Undo** once to restore the whole stroke.

Release to commit or press Escape to cancel.

Double-click a note to delete it on the second release. With **Hear tap** on, you hear one preview. **Undo** restores the note.

If you hold the right button on a note and press Delete before dragging, the next note you drag over stays intact. One **Undo** restores the deleted note.

### Backspace erases to the left

**Backspace** erases to the left, like in a text. It empties the step right before the selection, one step wide, on the selected tracks, and then selects that step, so you can press it again or hold it down until step 1. What was selected stays. A stop and an **END** mark go like a note. Where nothing is to the left, only the selection moves one step for each press. At step 1 nothing happens, also when **Auto step** has just gone back there from step 32; **Undo** takes that note back.

After a chord, the selection is as tall as the chord. With **Auto step** on, one Backspace takes the whole chord. With it off, **Delete** takes the chord, and Backspace takes what is before it. The keys' chord is over first, as if their keys had gone up.

### Delete

With the Note Grid active, forward Delete and the red **Delete** button empty the selected slots. With the Pattern Grid active, [forward Delete and **Delete** remove placements](patterns.md#delete-patterns-slots-and-groups). The selection stays where it is.

On a MacBook the key called delete is Backspace. For Delete, hold Fn with it, or press **Delete** on the toolbar.

When Backspace or **Delete** has erased something, the frame of the selection turns red at once, with the tint of the slots inside it. It stays red for 0.2 seconds and then fades until it is green 1 second after the erasing. Each time something is erased, this begins anew. Where nothing was to erase, the frame stays green or goes on fading. Another selection, **Undo**, or a new note makes it green at once. **Cut** does not do this.

Each step that Backspace erases is one step for **Undo**, also while Backspace is held. **Undo** also selects what was selected before that press, and **Redo** selects what it erased. Neither does so when something else has been selected since. A press that has only moved the selection is no step for **Undo**, and does not count as selecting something else. Undo covers the last 200 song changes; see [Undo and Redo](write-notes.md#undo-and-redo).

## Clear or paste with right-click

1. Select a note or a block of notes.
2. Right-click a filled slot without dragging to clear that slot on release.
3. Right-click an empty slot without dragging to paste the selection there.
4. Press **Undo** to undo each right-click separately.

Dragging cancels the click and starts a drag. Press Escape before release to cancel.

Middle-click or Ctrl + left-click also clones notes, including over a filled slot. On a Mac, use Control for this gesture. With an empty slot selected, Ctrl + left-click a note to clone it there. The destination stays selected. With **Tap instr.** on, tap the original without modifiers to choose its instrument.

## Place a stop with a double click

Double-click an empty slot in the **Note Grid** to place a stop there. The stop appears when you release the second click. The cursor stays where it was and the slot is selected. This is one undo step. If you click an empty slot with Shift held and right after that without Shift, RibBit places a stop; **Undo** takes it away.

Use two plain clicks within the double-click interval. Release the second press without dragging.

## Change pitch with the mouse

### Mouse wheel

Select one note. Start the wheel over that cell for semitones. Hold Shift for octaves. Leaving the cell ends the edit. Scrolling across the selection keeps scrolling. Scroll down through **C-0**, **Stop**, and **Pattern Break**. Check the result when you reverse direction near **Stop**.

Each new pitch sounds, also during playback and with **Hear tap** off, unless the track is silent. During playback it sounds beside the song. The preview lasts about a second after a turn and stops when the pointer leaves the note or the sound's **Length** ends. One wheel run is one undo step. The run ends when the pointer leaves the note, the wheel rests for a second, you press the **Note Grid**, another selection changes which notes move, or anything else changes the song. If the song moves to another pattern under the pointer, the run ends and the wheel does nothing until it rests for a second.

[Back to the RibBit manual](../manual.md)
