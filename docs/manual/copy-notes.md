# Move, copy, and change notes

Use the **Note Grid** to move and copy notes and selections, change pitch, erase slots, and edit stops. For entering notes and changing their values, see [Write and edit notes](write-notes.md).

## Move or copy notes by dragging

1. Choose **Drag: Move** or **Drag: Copy** in the upper control row.
2. Drag a filled slot with the left mouse button. If the slot is part of a selection, the whole selection moves or copies.
3. Release where the notes should land.

On **Drag: Move**, the original leaves its slot. On **Drag: Copy**, the original stays. A drag that starts on an empty slot draws a selection box instead.

To copy whatever the button says:

- Hold Ctrl during the drag. On a Mac, Option does the same. Press or release it at any time. The key state when you let go decides. With the key down, the notes clone. Without it, the **Drag: Move** or **Drag: Copy** button decides.
- Click a note, then press it again right away and drag. This works only for a plain press on the same note within the system double-click time.
- Hold Shift to draw a selection box instead. Shift overrides copying.

The middle button no longer clones notes. Dragging a note or a stop with the middle button carries a stop instead, and dragging an **END** mark copies the mark or the selection it is in; see [Carry a stop with the middle button](#carry-a-stop-with-the-middle-button) and [Draw a selection box or copy an END mark with a right drag](#draw-a-selection-box-or-copy-an-end-mark-with-a-right-drag).

If you click a note first and then drag after a pause, the **Drag: Move** or **Drag: Copy** button decides. While you drag, the box around the landing place is white for move and red for clone. A drag that always clones is red. The frame around the place the notes came from is grey. The **Note Grid** shows where the notes will land. A drop replaces filled slots that it lands on, including stops and pattern breaks. Gaps in the block do not erase anything during a drag. The block stops at the edges of the **Note Grid**, so nothing is lost. Escape cancels the drag.

The whole drag is one undo step. The cursor lands on the dropped slot, and a dragged selection stays selected at its new place.

## Clone a selection with Clone

**Clone** is in the second row of the left shelf.

1. Select the notes or stops to copy.
2. Click **Clone**. A red box with a copy of the selection appears on the pointer.
3. Click the **Note Grid** where the copy should land.

On a touch screen, the copy appears where your finger touches and lands where you lift it. The copy stops at the edges of the grid, so the whole selection stays inside. Empty slots of the selection erase nothing, whatever **Gaps erase** says. Clicking the original slot ends **Clone** and changes nothing. Escape, a right click, or a second press on **Clone** puts the copy away. The middle button and a click on a track number leave the copy on the pointer.

The button is grey while no note or stop is selected. A selection with only **END** marks does not count as something to clone.

![The RibBit main window from 0.1.0-test.70 with the **Clone** button waiting for a place. Its button in the left shelf is red, and most other editing buttons are grey. A red box with the copied E-5 note hangs over the Note Grid at track 6, step 9, while the original E-5 note stays at track 13, step 1. Track number 6 under the pointer is green. Plain notes have glass tops and coloured tails, track 15 has metal arp notes with interval marks, stops are grey, and the Pattern Grid chips show the colours of notes and instruments. The controls and five-row left shelf match the main window picture, with Record, Track, All, Drag: Move, Velocity, Glide, Automation and Playback Volume above, and Cut, Copy, Paste, Options, Shuffle %, Slower, Faster and Tempo below. Metro, ½ Speed and Reverse stand left of Edit in the instrument row Lead.](../images/clone-waits.png)

While **Clone** waits, an arrow key places the copy beside the original. Up moves it as many tracks higher as the selection is high. Down moves it as many tracks lower. Left and right move it as many steps as the selection is wide. The copy replaces what is in its way, including **END** marks. **Gaps erase** decides whether its empty slots erase. A single note sounds for a beat. What does not fit at an edge is left out and is not part of the new selection. If no note or stop would land on that side, nothing happens and **Clone** keeps waiting. A held arrow key counts once, and an arrow held before **Clone** was pressed places nothing until it is released and pressed again. While you type a number or after you choose a fader in the **Mixer**, the arrow keys belong to that control. Shift, Ctrl, Alt, and Cmd with an arrow place nothing. After the copy lands, **Clone** is off. Without **Clone**, the arrow keys move the cursor as usual.

## Copy notes to the right with Clone →

**Clone →** is in the second row of the left shelf. It copies the selection into the slots directly to its right on the same tracks.

1. Select the notes or stops to copy.
2. Click **Clone →**.
3. Click **Clone →** again to continue to the right.

The copy replaces whatever is in those slots, including stops and **END** marks on the selected tracks. An **END** mark on another track stays, so the copied part behind it is not heard. **Gaps erase** decides whether empty slots of the selection erase. The copy is selected afterward, with the cursor on its top left, so the next press continues right. At step 32, nothing wraps to step 1. What does not fit is left out and is not part of the new selection. The button is grey when no note or stop would fit, or while **Clone** or **Select** waits. A single note sounds for a beat. Each press that changes the pattern is one undo step. A press onto the same notes only moves the selection on.

## Select between two slots

**Select** is in the third row of the left shelf.

1. Move the cursor to the first corner and click **Select**. The box turns red.
2. Click another slot, or move with **Step** or the arrow keys.
3. Click **Select** again. Everything between the two slots is selected on every track from one to the other.

The order of the corners does not matter. The cursor goes to the top-left corner of the selection. A click or drag marks a corner at the edge of the grid, so a pointer beyond the grid marks the nearest edge. **Step** and the arrow keys stop at the edges and do not wrap. The middle button and a click beside the slots, such as on a track number, mark no corner. Escape or a right click restores the previous selection. Pressing **Clone** ends **Select** and starts **Clone** if there is something to clone. Pressing **Select** while **Clone** waits starts **Select** instead. Selecting changes no notes and is not an undo step.

## While Clone or Select waits

While **Clone** or **Select** waits, its button is red. Most controls that would change notes or the selection are grey, including **Undo**, **Redo**, **Cut**, **Copy**, **Paste**, **Track**, **All**, **Glide**, **Velocity** and its number, both **Rotate** buttons, the pitch buttons, **Set notes**, and the **Pattern Grid** buttons except **GROUP** and the two scroll buttons.

**Step** and the arrow keys still work while **Select** waits. While **Clone** waits, **Step** is grey; an arrow key places the copy instead, as described above. The piano still sounds but writes nothing, and **Play** works. **MUTE**, **SOLO**, and the **Mixer** faders, **Tempo**, **Slower**, **Faster**, **Shuffle %**, **Volume**, and **Copy** beside the instrument still work because they touch no note. A screen reader cannot open the number of the grey **Velocity** while either waits. While you hold the copy or the second corner in the **Note Grid**, **MUTE** and **SOLO** do nothing. The song keeps playing, and the **Note Grid** stays on the same column until you finish, then catches up with the song.

Escape ends both. If you are typing a number, the first Escape only ends the typing. Choosing another pattern, column, or row, pressing **GROUP**, opening another song, or opening a panel, the **SONG** window, or **Options** also ends them. If a file window opens and you cancel it, **Clone** or **Select** keeps waiting. The first two rows of the left shelf work while the **Mixer** is open. Escape then ends **Clone** or **Select** first and closes the **Mixer** after that.

## Copy notes to the other song

Select the notes or a whole column in one song, press **Copy**, switch to the other song with **A**, **B**, or the key beside **]**, and press **Paste**. **All**, **Copy**, and **Paste** carry the notes and automation notes of all 16 tracks of a column. The first paste lands where the copy was taken until you move the cursor or the selection, and **Paste** makes any patterns that are missing in the other song. A group of columns stays in its own song. If the notes use an instrument number that has no sound in the other song, they paste silent, and a short message names those numbers. See [Use two songs at once](two-songs.md#copy-notes-between-the-songs).

## Move notes with Shift and the arrow keys

Select some notes in the **Note Grid**, hold Shift, and press an arrow key. The selected notes move one step left or right, or one track up or down. Hold the arrow key to go on. The move is written at once.

What the notes only pass over comes back while Shift is held, and only the place where Shift goes up is replaced. The notes stop at the edges of the **Note Grid**. It moves also when the drag button is on **Drag: Copy**. With a selection that holds only empty slots, and while **Clone** or **Select** waits, it does nothing.

While Shift is held, keys only sound and write nothing, also when Shift goes up right after them. A key pressed after Shift goes up writes as usual. One **Undo** takes back the whole way, and also selects the notes where they were. Escape puts everything back while Shift is still held. If the window loses the keyboard, the notes stay where they are. Before test 50, Shift with the arrow keys did nothing.

## Erase

### Erase by dragging to the right

Start a right drag to the right on a note, a stop, or an **END** mark. As soon as the pointer is over the middle of the next slot, the starting slot and that slot are empty, and each further slot is emptied when the pointer passes its middle. It stays on that track, and nothing comes back if you go back. Letting go makes it one undo step, and Escape brings everything back while you still hold the button. While the song plays, the erased slots are silent at once. A finger or a pen does not erase by dragging.

If you let go before the middle of the next slot, a note stays; a stop or an **END** mark goes only if the pointer is still in its slot. From the last slot of a track, a right drag to the right does nothing. A right drag to the right no longer copies a stop; use the middle button to carry one instead. A right drag up or down on a note still changes its pitch, and one to the left draws a selection box.

### Backspace erases to the left

**Backspace** erases to the left, like in a text. It empties the step right before the selection, one step wide, on the selected tracks, and then selects that step, so you can press it again or hold it down until step 1. What was selected stays. A stop and an **END** mark go like a note. Where nothing is to the left, only the selection moves one step for each press. At step 1 nothing happens, also when **Auto step** has just gone back there from step 32; **Undo** takes that note back.

After a chord, the selection is as tall as the chord. With **Auto step** on, one Backspace takes the whole chord. With it off, **Delete** takes the chord, and Backspace takes what is before it. The keys' chord is over first, as if their keys had gone up.

### Delete and Clear

**Delete** and the button **Clear** empty what is selected. The selection stays where it is.

On a MacBook the key called delete is Backspace. For Delete, hold Fn with it, or press **Clear**.

When Backspace, Delete, or **Clear** has erased something, the frame of the selection turns red at once, with the tint of the slots inside it. It stays red for 0.2 seconds and then fades until it is green 1 second after the erasing. Each time something is erased, this begins anew. Where nothing was to erase, the frame stays green or goes on fading. Another selection, **Undo**, or a new note makes it green at once. **Cut** does not do this.

Each step that Backspace erases is one step for **Undo**, also while Backspace is held. **Undo** also selects what was selected before that press, and **Redo** selects what it erased. Neither does so when something else has been selected since. A press that has only moved the selection is no step for **Undo**, and does not count as selecting something else. Undo covers the last 200 song changes; see [Undo and Redo](write-notes.md#undo-and-redo).

## Right click to erase or place a copy

- **Right-click a filled slot** to erase its note, stop, or pattern break. A right click counts only when you let go in the same slot without dragging. The selection and cursor stay where they are.
- **Right-click an empty slot** to place a copy of the entire selection with its top-left corner there. **Gaps erase** decides whether its empty slots erase. What does not fit at the right or bottom edge is left out and is not selected.

The placed copy is selected afterward, with the cursor on its top-left slot. You can change it at once with the mouse wheel, a right drag, or the pitch buttons. The next right click on an empty slot copies the copy as it is now, so you can right click, change pitch, right click, and change pitch without a left click in between.

A copy that changes nothing adds no undo step, so **Undo** afterward takes back the previous edit. A copy of a single note sounds for one beat at most, even with **Hear tap** off. If the sound's **Length** is shorter, it ends earlier. While the song plays, the copy sounds beside the song and leaves the song unchanged. A copy of several slots or a stop makes no sound. Erasing makes no sound.

Undo restores the previous selection unless you have selected something else since. A second right click on the same slot erases the copy again, and Undo brings it back. A selection with no note or stop, such as one holding only **END** marks, copies nothing. With **Gaps erase** off, notes already under the empty slots of the copy become part of the selection, so the next right click copies them too.

## Place a stop with a double click

Double-click an empty slot in the **Note Grid** to place a stop there. The stop appears when you release the second click. The cursor stays where it was and the slot is selected. This is one undo step. If you click an empty slot with Shift held and right after that without Shift, RibBit places a stop; **Undo** takes it away.

Only two plain clicks on the same empty slot, one after the other within the system double-click time, count. A filled slot does not change. A third click on the new stop leaves it alone. A second press that drags draws a selection box. A small shake still counts as a click. Escape during the second press cancels it. In a row without a pattern, the double click makes a pattern with the stop, and Undo removes both. If **Tap jumps** is on while the song plays, only the first click moves the playhead.

## Change pitch with the mouse

### Right drag

Start a right drag on a note and move up or down. Each step of movement changes the pitch by a semitone. Hold Shift to move by octaves. If the note is part of a selection, every selected note moves by the same number of semitones, including drum notes, and they all stop when the first reaches the lowest or highest note.

Each new pitch sounds as you drag, also during playback and with **Hear tap** off, unless the track is silent. During playback the preview sounds beside the song and the song keeps its notes, so changing the pitch of the sounding note lets you hear the old and new pitch together. **MUTE** silences the preview, and so does **SOLO** on another track unless this track is also on **SOLO**. With two unmuted tracks on **SOLO**, both still preview. The song changes only when you release. One drag is one undo step. Escape cancels it.

A right drag to the right erases instead, and one to the left draws a selection box; see [Erase by dragging to the right](#erase-by-dragging-to-the-right) and [Draw a selection box or copy an END mark with a right drag](#draw-a-selection-box-or-copy-an-end-mark-with-a-right-drag).

### Mouse wheel

Turn the mouse wheel over a note to change its pitch by a semitone per notch, or by an octave with Shift. The note does not have to be selected. If it is part of a selection, every selected note moves with it, including drum notes, and they stop at the lowest or highest note.

Each new pitch sounds, also during playback and with **Hear tap** off, unless the track is silent. During playback it sounds beside the song. The preview lasts about a second after a turn and stops when the pointer leaves the note or the sound's **Length** ends. One wheel run is one undo step. The run ends when the pointer leaves the note, the wheel rests for a second, you press the **Note Grid**, another selection changes which notes move, or anything else changes the song. If the song moves to another pattern under the pointer, the run ends and the wheel does nothing until it rests for a second.

## Edit stops

### Carry a stop with the middle button

Drag a note, or a stop, with the middle mouse button, in any direction. A stop follows the pointer and lands on the slot where you let go, also on another track. If there is a note or a pattern break there, the stop replaces it. The note you started from stays as it is. Dropping it on another stop changes nothing and adds no undo step.

The drag is one undo step when it changes something. Escape, or letting go outside the **Note Grid** or on the slot where you started, changes nothing. The middle button no longer clones notes: to clone notes by dragging, hold Ctrl or Option, or use **Drag: Copy**.

### Turn a stop into a note

Right-drag up or down on a stop to turn it into a note. The new note uses the current instrument and **Velocity**. It starts at the pitch of the nearest note before the stop on its track, or C-2 if there is no earlier note. Moving one step up or down changes the pitch by a semitone. Hold Shift to move by octaves. The new note sounds while you drag, including during playback, and the song changes when you release in one undo step. Escape restores the stop. Only the stop under the pointer changes, even when several slots are selected. If no instrument has the current number, the stop stays and RibBit says "Choose a sound first." A movement smaller than the drag threshold still counts as a right click and erases the stop.

## Draw a selection box or copy an END mark with a right drag

Start a right drag to the left from a note, a stop, or an **END** mark to draw a selection box that includes the starting slot. After the first movement, the box can go in any direction.

Start a right drag up or down on an **END** mark, or drag it with the middle button, and leave its slot. The drag copies the mark, or the whole selection it is in, to the slot where you let go. The mark in the starting slot stays when the drag reverses or leaves the first step for the track labels and returns. A plain right click on a filled slot still erases it, and Undo restores what it erased.

[Back to the RibBit manual](../manual.md)
