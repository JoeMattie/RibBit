# Move, copy, and change notes

Use the **Note Grid** to move and copy notes and selections, change pitch, erase slots, and edit stops. For entering notes and changing their values, see [Write and edit notes](write-notes.md).

## Move or copy notes by dragging

1. Choose **Drag: Move** or **Drag: Copy** in the lower control row.
2. Drag a filled slot with the left mouse button. If the slot is part of a selection, the whole selection moves or copies.
3. Release where the notes should land.

On **Drag: Move**, the original leaves its slot. On **Drag: Copy**, the original stays. A drag that starts on an empty slot draws a selection box instead.

You can copy whatever the button says:

- Hold Ctrl during the drag. On a Mac, Option does the same. Press or release it at any time. The key state when you let go decides. With the key down, the notes clone. Without it, the **Drag: Move** or **Drag: Copy** button decides.
- Drag with the middle mouse button.
- Click a note, then press it again right away and drag. This works only for a plain press on the same note within the system double-click time.
- Hold Shift to draw a selection box instead. Shift overrides copying.

If you click a note first and then drag after a pause, the **Drag: Move** or **Drag: Copy** button decides. While you drag, the box around the landing place is white for move and red for clone. A drag that always clones is red. The frame around the place the notes came from is grey. The **Note Grid** shows where the notes will land. A drop replaces filled slots that it lands on, including stops and pattern breaks. Gaps in the block do not erase anything during a drag. The block stops at the edges of the **Note Grid**, so nothing is lost. Escape cancels the drag.

The whole drag is one undo step. The cursor lands on the dropped slot, and a dragged selection stays selected at its new place.

## Clone a selection with Clone

**Clone** is in the first row of the button grid.

1. Select the notes or stops to copy.
2. Click **Clone**. A red box with a copy of the selection appears on the pointer.
3. Click the **Note Grid** where the copy should land.

On a touch screen, the copy appears where your finger touches and lands where you lift it. The copy stops at the edges of the grid, so the whole selection stays inside. Empty slots of the selection erase nothing, whatever **Gaps erase** says. Clicking the original slot ends **Clone** and changes nothing. Escape, a right click, or a second press on **Clone** puts the copy away. The middle button and a click on a track number leave the copy on the pointer.

The button is grey while no note or stop is selected. A selection with only **END** marks does not count as something to clone.

![The RibBit main window from 0.1.0-test.48 with the **Clone** button waiting for a place. Its button at the bottom left is red, and most other editing buttons are grey. A red box with the copied E-5 note hangs over the Note Grid at track 6, step 9, while the original E-5 note stays at track 13, step 1. Track number 6 under the pointer is green. Notes have coloured tails, stops are grey, and the controls and four-row button grid match the main window picture.](../images/clone-waits.png)

> **Not in test 48.** On `main`, while **Clone** waits, an arrow key places the copy beside the original. Up moves it as many tracks higher as the selection is high. Down moves it as many tracks lower. Left and right move it as many steps as the selection is wide. The copy replaces what is in its way, including **END** marks. **Gaps erase** decides whether its empty slots erase. A single note sounds for a beat. What does not fit at an edge is left out and is not part of the new selection. If no note or stop would land on that side, nothing happens and **Clone** keeps waiting. A held arrow key counts once, and an arrow held before **Clone** was pressed places nothing until it is released and pressed again. While you type a number or after you choose a fader in the **Mixer**, the arrow keys belong to that control. Shift, Ctrl, Alt, and Cmd with an arrow place nothing. After the copy lands, **Clone** is off. Without **Clone**, the arrow keys move the cursor as usual.

## Copy notes to the right with Clone →

**Clone →** is in the first row of the button grid. It copies the selection into the slots directly to its right on the same tracks.

1. Select the notes or stops to copy.
2. Click **Clone →**.
3. Click **Clone →** again to continue to the right.

The copy replaces whatever is in those slots, including stops and **END** marks on the selected tracks. An **END** mark on another track stays, so the copied part behind it is not heard. **Gaps erase** decides whether empty slots of the selection erase. The copy is selected afterward, with the cursor on its top left, so the next press continues right. At step 32, nothing wraps to step 1. What does not fit is left out and is not part of the new selection. The button is grey when no note or stop would fit, or while **Clone** or **Select** waits. A single note sounds for a beat. Each press that changes the pattern is one undo step. A press onto the same notes only moves the selection on.

## Select between two slots

**Select** is in the second row of the button grid.

1. Move the cursor to the first corner and click **Select**. The box turns red.
2. Click another slot, or move with **Step** or the arrow keys.
3. Click **Select** again. Everything between the two slots is selected on every track from one to the other.

The order of the corners does not matter. The cursor goes to the top-left corner of the selection. A click or drag marks a corner at the edge of the grid, so a pointer beyond the grid marks the nearest edge. **Step** and the arrow keys stop at the edges and do not wrap. The middle button and a click beside the slots, such as on a track number, mark no corner. Escape or a right click restores the previous selection. Pressing **Clone** ends **Select** and starts **Clone** if there is something to clone. Pressing **Select** while **Clone** waits starts **Select** instead. Selecting changes no notes and is not an undo step.

## While Clone or Select waits

While **Clone** or **Select** waits, its button is red. Most controls that would change notes or the selection are grey, including **Undo**, **Redo**, **Cut**, **Copy**, **Paste**, **Track**, **All**, **Glide**, **Velocity** and its number, both **Rotate** buttons, the pitch buttons, **Set notes**, and the **Pattern Grid** buttons except **GROUP** and the two scroll buttons.

**Step** and the arrow keys still work while **Select** waits. While **Clone** waits, **Step** is grey. On `main`, an arrow key places the copy instead, as described above. The piano still sounds but writes nothing, and **Play** works. **MUTE**, **SOLO**, and the **Mixer** faders, **Tempo**, **Slower**, **Faster**, **Shuffle %**, **Volume**, and **Copy** beside the instrument still work because they touch no note. A screen reader cannot open the number of the grey **Velocity** while either waits. While you hold the copy or the second corner in the **Note Grid**, **MUTE** and **SOLO** do nothing. The song keeps playing, and the **Note Grid** stays on the same column until you finish, then catches up with the song.

Escape ends both. If you are typing a number, the first Escape only ends the typing. Choosing another pattern, column, or row, pressing **GROUP**, opening another song, or opening a panel, the **SONG** window, or **Options** also ends them. If a file window opens and you cancel it, **Clone** or **Select** keeps waiting. The first row of the button grid works while the **Mixer** is open. Escape then ends **Clone** or **Select** first and closes the **Mixer** after that.

## Right click to erase or place a copy

- **Right-click a filled slot** to erase its note, stop, or pattern break. A right click counts only when you let go in the same slot without dragging. The selection and cursor stay where they are.
- **Right-click an empty slot** to place a copy of the entire selection with its top-left corner there. **Gaps erase** decides whether its empty slots erase. What does not fit at the right or bottom edge is left out and is not selected.

The placed copy is selected afterward, with the cursor on its top-left slot. You can change it at once with the mouse wheel, a right drag, or the pitch buttons. The next right click on an empty slot copies the copy as it is now, so you can right click, change pitch, right click, and change pitch without a left click in between.

A copy that changes nothing adds no undo step, so **Undo** afterward takes back the previous edit. A copy of a single note sounds for one beat at most, even with **Hear tap** off. If the sound's **Length** is shorter, it ends earlier. While the song plays, the copy sounds beside the song and leaves the song unchanged. A copy of several slots or a stop makes no sound. Erasing makes no sound.

Undo restores the previous selection unless you have selected something else since. A second right click on the same slot erases the copy again, and Undo brings it back. A selection with no note or stop, such as one holding only **END** marks, copies nothing. With **Gaps erase** off, notes already under the empty slots of the copy become part of the selection, so the next right click copies them too.

## Erase with Backspace on main

> **Not in test 48.** On `main`, Backspace erases the step immediately to the left of the selection on the selected tracks and moves the selection there. Each press moves one step left. At step 1 it does nothing. It also does nothing when a whole track or the whole pattern is selected.

Stops and **END** marks erase like notes. Empty steps are passed over without an undo step. Each step that erases is one undo step. Undo restores the erased step and the previous selection, and Redo moves back. If you select something else in between, Undo and Redo leave that selection alone. The selection frame flashes red after **Backspace**, **Delete**, or **Clear** and returns to green. Test 48 has no Backspace erase-left command and keeps the earlier limit of 100 undo steps. On `main`, Undo covers 200 steps.

## Place a stop with a double click on main

> **Not in test 48.** On `main`, double-click an empty slot in the **Note Grid** to place a stop there. The stop appears when you release the second click. The cursor stays where it was and the slot is selected. This is one undo step.

Only two plain clicks on the same empty slot, one after the other within the system double-click time, count. A filled slot does not change. A third click on the new stop leaves it alone. A second press that drags draws a selection box. A small shake still counts as a click. Escape during the second press cancels it. In a row without a pattern, the double click makes a pattern with the stop, and Undo removes both. If **Tap jumps** is on while the song plays, only the first click moves the playhead.

## Change pitch with the mouse

### Right drag

Start a right drag on a note and move up or down. Each step of movement changes the pitch by a semitone. Hold Shift to move by octaves. If the note is part of a selection, every selected note moves by the same number of semitones, including drum notes, and they all stop when the first reaches the lowest or highest note.

Each new pitch sounds as you drag, also during playback and with **Hear tap** off, unless the track is silent. During playback the preview sounds beside the song and the song keeps its notes, so changing the pitch of the sounding note lets you hear the old and new pitch together. **MUTE** silences the preview, and so does **SOLO** on another track unless this track is also on **SOLO**. With two unmuted tracks on **SOLO**, both still preview. The song changes only when you release. One drag is one undo step. Escape cancels it.

### Mouse wheel

Turn the mouse wheel over a note to change its pitch by a semitone per notch, or by an octave with Shift. The note does not have to be selected. If it is part of a selection, every selected note moves with it, including drum notes, and they stop at the lowest or highest note.

Each new pitch sounds, also during playback and with **Hear tap** off, unless the track is silent. During playback it sounds beside the song. The preview lasts about a second after a turn and stops when the pointer leaves the note or the sound's **Length** ends. One wheel run is one undo step. The run ends when the pointer leaves the note, the wheel rests for a second, you press the **Note Grid**, another selection changes which notes move, or anything else changes the song. If the song moves to another pattern under the pointer, the run ends and the wheel does nothing until it rests for a second.

## Edit stops

### Carry a stop out of a note

1. Start a right drag on the note to the right of the place where the stop should come from. Drag to the right.
2. Move the pointer to the slot where the stop should land. A stop follows the pointer.
3. Release.

The stop can land on another track. It replaces a note or pattern break there. The note where you started stays as it is. Dropping the stop is one undo step when it changes something. Dropping it on another stop changes nothing and adds no undo step, so pressing **Undo** afterward takes back the previous edit. Escape, releasing outside the **Note Grid**, or releasing on the starting slot changes nothing.

### Turn a stop into a note on main

> **Not in test 48.** On `main`, right-drag up or down on a stop to turn it into a note. The new note uses the current instrument and **Velocity**. It starts at the pitch of the nearest note before the stop on its track, or C-2 if there is no earlier note. Moving one step up or down changes the pitch by a semitone. Hold Shift to move by octaves. The new note sounds while you drag, including during playback, and the song changes when you release in one undo step. Escape restores the stop. Only the stop under the pointer changes, even when several slots are selected. If no instrument has the current number, the stop stays and RibBit says "Choose a sound first." A movement smaller than the drag threshold still counts as a right click and erases the stop.

## Draw a selection box or copy an END mark with a right drag

Start a right drag to the left from a note, a stop, or an **END** mark to draw a selection box that includes the starting slot. After the first movement, the box can go in any direction.

Start a right drag on a stop or an **END** mark in another direction and leave its slot to copy it to the slot where you let go. The mark in the starting slot stays when the drag reverses or leaves the first step for the track labels and returns. A plain right click on a filled slot still erases it, and Undo restores what it erased.

[Back to the RibBit manual](../manual.md)
