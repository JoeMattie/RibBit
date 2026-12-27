# Keyboard and mouse shortcuts

This reference lists keys, mouse drags, and wheel actions. For the steps that use them, follow the links to the task pages. On a Mac, Cmd takes the place of Ctrl in shortcuts unless a row says Ctrl.

## Files and playback

| Keys | Action |
| --- | --- |
| Space | Start or stop playback. Works while the **Mixer**, Synth panel, **Sound settings**, or **About** is open. |
| Ctrl+N | Start a new song. |
| Ctrl+O | Open the **SONG** window with the keyboard in the song list or gallery. |
| Ctrl+S | Save the open song into its own file, whatever song is chosen in the list or gallery. If you have typed a new title, it still saves under the old name until you press **Rename**. |
| Ctrl+Shift+S | Save the open song under a new name. |
| Cmd+Q or Cmd+W on a Mac, Alt+F4 on Windows, or Ctrl+Q | Close RibBit. |

## Note Grid keys

| Keys | Action |
| --- | --- |
| Left arrow, Right arrow | Move the cursor one step left or right on the same track. It wraps at steps 1 and 32. |
| Up arrow, Down arrow | Move the cursor one track up or down. It stops at track 1 and track 16. |
| Shift and an arrow key | Move the selected notes one step or one track. Hold the arrow to go on. Only the place where Shift goes up is replaced; see [Move notes with Shift and the arrow keys](copy-notes.md#move-notes-with-shift-and-the-arrow-keys). |
| Backspace | Erase to the left: empty the step before the selection on its tracks, and select that step. Hold it down to go on to step 1. |
| Delete | Clear the selected slots. |
| Ctrl+X, Ctrl+C, Ctrl+V | Cut, copy, and paste the selection. |
| Ctrl+A | Select all 16 tracks of the pattern. |
| Ctrl+Z | Undo. |
| Ctrl+Y or Ctrl+Shift+Z | Redo. |
| Escape | Cancel a drag or selection box, put away **Clone**, end **Select**, or end typing in a number field. |
| Tab, Shift+Tab | Move keyboard focus. See [Keys in open windows](#keys-in-open-windows). |

While **Select** waits, the arrow keys and **Step** move the second corner and stop at the edges of the **Note Grid**. While **Clone** waits, they place the copy beside the original. See [Clone a selection with Clone](copy-notes.md#clone-a-selection-with-clone). While Shift is held to move notes, the piano and computer keys only sound and write nothing, also when Shift goes up right after them.

## Pattern Grid keys and drags

| Action | Result |
| --- | --- |
| Drag a pattern with the left button | Move it to an empty slot, swap it with the pattern in the middle of another slot, or give it a new column behind the last or between two columns where a white line shows. |
| Ctrl or Option with a left drag of a pattern | Copy the pattern instead of moving it. Ctrl can switch a drag at any time; if Option is pressed last on a Mac, it clones. |
| Shift with a left drag of a pattern | Repeat the pattern instead of cloning it. The key held when you release decides. |
| Drag a pattern to the right with the right button | Repeat the pattern in the slot where you let go, or in a new column between two columns or behind the last one. |
| Drag a pattern up or down with the right button | Change its number. Hold Shift to go in tens. |
| Drag from an empty slot, or drag left from a pattern with the right button | Draw a box around several patterns. Drag a pattern in the box to move them all; Ctrl or Option, or the middle button, clones them; Shift or a right drag to the right repeats them. **DELETE BOX** takes them out. A click in the Pattern Grid ends the box. |
| Drag with the middle button | Copy the pattern to the drop place. |
| Drag a column number with the left button | Move the whole column. |
| Drag a column number with the middle button | Clone the column with new pattern numbers. |
| Drag a column number right with the right button | Repeat the column with the same pattern numbers. |
| Drag a column number left with the right button | Select a group from that column to the column under the pointer. |
| Double-click an empty slot | Put a new empty pattern there, with the next free number, and select it. Behind the last column it gets a new column. |
| Right-click an empty slot | Place a copy of the chosen pattern there and select it. |
| Right-click a filled pattern | Take that pattern out of its slot. |
| Wheel over the column numbers | Choose the previous or next column. The music follows when the wheel rests. |
| Escape | End a drag without a change, or stop drawing a new box while keeping the old one. |

## Mouse gestures in the Note Grid

| Gesture | Result |
| --- | --- |
| Left click a slot | Move the cursor there and select that slot. A click does not create a note. |
| Left drag on an empty slot | Draw a selection box. |
| Left drag a filled slot | Move or copy it, depending on **Drag: Move** or **Drag: Copy**. Hold Ctrl (Option on a Mac) to copy. Hold Shift to draw a selection box instead. |
| Press a note again right away and drag | Clone the note to the drop place. |
| Drag with the middle button on a note or a stop | Carry a stop to the slot where you let go, on any track. It does not clone notes. |
| Drag with the middle button on an **END** mark | Copy the mark, or the whole selection it is in, to the slot where you let go. |
| Drag with the middle button on an empty slot, or on any slot with Shift | Draw a selection box. |
| Right-click a filled slot | Erase the note, stop, or pattern break. |
| Right-click an empty slot | Place a copy of the selection there and select it. |
| Right-drag up or down on a note | Change its pitch. Hold Shift for octaves. |
| Right-drag right on a note, stop, or **END** mark | Erase each slot the pointer passes, on that track only. It no longer copies a stop. |
| Right-drag left on a note, stop, or **END** mark | Draw a selection box that includes the starting slot. |
| Right-drag up or down on a stop | Turn the stop into a note. |
| Right-drag up or down on an **END** mark | Copy the mark, or the whole selection it is in, to the slot where you let go. |
| Wheel over a note | Change its pitch by a semitone per notch, or by an octave with Shift. |
| Double-click an empty slot | Place a stop there when the second click is released. |
| Escape | Cancel the drag, box, or **Clone** or **Select** that is waiting. |
| Ctrl with a click on a Mac | Counts as a right click here and in the **Pattern Grid**. |

## Sliders and numbers

| Gesture | Result |
| --- | --- |
| Drag a slider, fader, or knob | Change its value. On many controls, one drag is one undo step. |
| Escape while dragging a slider, fader, or knob | Bring back the value from before the press for every note the drag changed. There is no Undo step, and whatever is open stays open. |
| Click a slider | Jump to that value. |
| Double-click a slider or knob | Return to its default. On a track fader in the **Mixer**, the default is 60%. On **Master** and **Volume**, it is 100%. On **Velocity**, it is 127%. On **Tempo**, it is 120. On **Shuffle %**, it is 0. |
| Wheel over a slider or knob | Change its value in small steps. |
| Click the number beside a slider or knob | Type a value. |
| Up arrow, Down arrow on a focused fader | Move it one step. |

## Computer keyboard notes

Turn on **Computer** above the keys to make the computer keyboard play notes. Turn on **Write** as well to write them at the cursor.

| Keyboard layout | Keys |
| --- | --- |
| Piano | A, W, S, E, D, F, T, G, Y, H, U, J, K, O, L, and P play from a C upward. Z moves down an octave. X moves up an octave. |
| Keytar rows | Z, X, C, V, B, N, M, comma, period, slash play the bottom row from the C on. A, S, D, F, G, H, J, K, L, semicolon play the top row from the E on. Q moves down an octave. W moves up an octave. |

Only the place of a key counts, so the layout works on other keyboard languages. The number pad plays nothing. With Shift, Ctrl, Alt, or Cmd held, computer keys play nothing. MIDI keys keep working with those keys held.

## Keys in open windows

While the **SONG** window, the **Mixer**, the **Options** switches, or another panel is open, Tab and Shift+Tab go around inside it. Return stays inside it unless you click a button beside it. Escape closes it, also the **SONG** window from its text fields.

While you are dragging a slider, fader, or knob, Escape brings back the value from before the press instead and does nothing else, also when the key stays down after the mouse button is up: no panel closes, and **Clone** and **Select** go on. Whatever is open stays open.

While you type a number or a sound's name, the first Escape only ends the typing and leaves the panel open.

In the gallery of the **SONG** window, the arrow keys walk through the pictures; see [Song window and files](song-window.md#song-window-layout).

When nothing has the keyboard, Tab and Shift+Tab go into what is open over the page, or on from the **Note Grid** when nothing is open. This happens right after the start and when the button that had the keyboard has gone grey, such as **Undo** after the last step back.

When the **SONG** window, the **Mixer**, the **Options** switches, or another panel closes, the keyboard returns where it was. If that button or field is gone, hidden, off, or has turned into a question such as **Replace**, the keyboard goes to the panel that is open, or to the **Note Grid**, and not onto the question.

## Questions and answers

In **Save changes?** and every other question, the answer that Escape gives, such as **Cancel** or **OK**, counts at once. Every other answer, including **Save**, **Don't save**, and **Delete**, counts only when the press began at least half a second after the question was drawn.

- A press that comes sooner does nothing, leaves the white frame where it was, and starts the wait again for every answer that has to wait. This includes a press on another answer, a click the page refuses, or a refused Return or Escape. So Return after an early click on **Don't save** still means **Save**.
- A click beside the answers does not move the white frame, except into a list of details. That takes the keyboard and gives no answer. **Save changes?** has no such list.
- After any such press, the wait is the system's double-click time if that is longer, up to one second. With a slow setting, a press after 0.6 seconds does nothing.
- When RibBit comes back to the front after another program or window, or from being minimised, the wait starts again for a question that was already there or came while RibBit was behind. The click that brings RibBit back does not answer **Save** or **Don't save**. From then on, Return and Escape reach the question.
- In the sound panel, the click that brings RibBit back from another program or from being minimised does not count on **Replace** or **Really delete?** either.
- If **Save** or **Delete** turns into **Replace** or **Really delete?** while it has the keyboard, the keyboard moves to the name field or to **Show controls**, not onto the question, also while RibBit is minimised. Under **Options**, the keyboard is in the open panel once **Options** closes, or in the **Note Grid** without one.
- **OK** of a plain message has no wait, so a Return still held from another window can close it at once.
- If a double click or triple click brings up a question with **Cancel** or **OK** under the pointer, the extra clicks do nothing, and a quick second Return is refused too.
- In **Save changes?**, Return means **Save** once it has waited, and that saves the song over its old file. To avoid that, press Escape or click **Cancel**.
- A double click on an answer counts once. A double click on Close in the sound panel, **Sound settings**, or **About** only closes it.
- Right after a click outside the **Options** switches closes them, or a click closes the **SONG** window or a question, other clicks do nothing for the system's double-click time, up to one second. Without a question on screen, a refused click does not extend that time, and no such pause follows a key. Pressing **Options** again closes the switches without that pause.
- A second or held Return is blocked only while a question is open. After Return on **Delete** in the sound panel, the next Return presses **Show controls**, which deletes nothing.
- The system's own file window, from **Save as** or an export, is not covered in the same way. A Return held in a Windows file window can answer a question that follows, because RibBit does not see the first key press there. It still waits first, so a short press is enough.

[Back to the RibBit manual](../manual.md)
