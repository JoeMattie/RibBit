---
type: reference
title: Keyboard and mouse shortcuts
tags: [keyboard, mouse]
---

# Keyboard and mouse shortcuts

This reference lists keys, mouse drags, and wheel actions. For the steps that use them, follow the links to the task pages. On a Mac, Cmd takes the place of Ctrl in shortcuts unless a row says Ctrl.

## Desktop playing and editing controls

| Input | Action |
| --- | --- |
| **Switch grid focus** | The button stays the same size at the left edge. Its outline and arrow are green for the Pattern Grid and red for the Note Grid. Click to switch grids without losing either selection. |
| Wheel starting outside the single selected cell | Scroll even when the pointer crosses the selection. Leaving the cell ends a wheel edit. |
| **Previous sound** or **Next sound** | In **Instrument Edit**, hold to preview immediately. Release on the arrow to select or off it to cancel. |
| Tab or Shift+Tab in **Instruments** | Scroll the focused folder into view. Return opens it. |
| Escape in **Instrument Edit** | Close a nested panel first, then return to the previous playing mode. |
| Escape in **Options** | Close the drawer. |
| Right-click a pad with Track Lock off | Assign a song instrument. |
| Hold a sound or an **In use** entry | Preview until release or the fixed length ends. Release outside to cancel. |
| Tab through the view buttons | **Automation**, **RACK**, **Mixer**. Activate **Mixer** again to close the faders. |
| Up or Down in the pedal list | Skip headings. Return chooses the pedal. |

## Files and playback

| Keys | Action |
| --- | --- |
| Space | Start or stop playback. Works while the **Mixer**, Synth panel, **Settings**, or **About** is open. |
| Escape | End or close what is open or under way, one thing for each press. When nothing else is open, open the **SONG** window with the keyboard in the songs; Escape again closes it. The song plays on, and selected notes stay. A held key counts once. |
| Ctrl+N | Start a new song. |
| Key beside `]` (usually `\`) | Switch between the songs **X** and **Y**. Works wherever the X and Y buttons can be pressed, including with a panel or the SONG window open, and while Computer is on. While typing in a field it types `\`. It does nothing with Ctrl, Alt, or Cmd held, during a drag, or on a second `\` key left of Z. A held key switches once. |
| Ctrl+S | Save the open song into its own file, whatever song is chosen in the list or gallery. If you have typed a new title, it still saves under the old name until you press **Rename**, **Save new**, or **Overwrite**. |
| Ctrl+Shift+S | Open the window of the system to save the open song under another name. In the **SONG** window, **Save new** saves under the typed title in the folder shown without that window. |
| Cmd+Q or Cmd+W on a Mac, Alt+F4 on Windows, or Ctrl+Q | Close RibBit. A message that only has to be read does not keep RibBit open, and the close button of the window works too. A question waits for your answer, and RibBit says so. |

## Note Grid keys

| Keys | Action |
| --- | --- |
| Left arrow, Right arrow | Move the cursor one step left or right on the same track. It wraps at steps 1 and 32. |
| Up arrow, Down arrow | Move the cursor one track up or down. It stops at track 1 and track 16. |
| Shift and an arrow key | Move the selected notes one step or one track. Hold the arrow to go on. Only the place where Shift goes up is replaced; see [Move notes with Shift and the arrow keys](copy-notes.md#move-notes-with-shift-and-the-arrow-keys). |
| Backspace | Erase to the left: empty the step before the selection on its tracks, and select that step. Hold it down to go on to step 1. |
| Forward Delete | Clear the selected Note Grid slots when this grid is active. |
| Ctrl+X, Ctrl+C, Ctrl+V | Cut, copy, and paste the selection. |
| Ctrl+A | Select all 16 tracks of the pattern. |
| Ctrl+Z | Undo. |
| Ctrl+Y or Ctrl+Shift+Z | Redo. |
| Escape | Cancel a drag or selection box, put away **Clone**, end **Select**, or end typing in a number field. |
| Tab, Shift+Tab | Move keyboard focus. See [Keys in open windows](#keys-in-open-windows). |

While **Select** waits, the arrow keys and **Step** move the second corner and stop at the edges of the **Note Grid**. While **Clone** waits, they place the copy beside the original. See [Clone a selection with Clone](copy-notes.md#clone-a-selection-with-clone). While Shift is held to move notes, the piano and computer keys only sound and write nothing, also when Shift goes up right after them.

## Pattern Grid keys and drags

Forward Delete clears the selection in the active grid with **Computer Keys** on or off. In the Pattern Grid it runs **Delete** or **Delete Box**. Deleting placements leaves the Note Grid selection and notes in linked patterns intact. Holding Delete does not clear the next pattern. One **Undo** restores the edit. Backspace, text fields, dialogs, and file shortcuts keep their usual behavior.

Repeats share pattern numbers. Gaps leave existing patterns in place. If an appended column would be empty, RibBit puts a silent pattern outside the selected rows to keep the next repeat on time.

| Action | Result |
| --- | --- |
| Left drag in **Move** | Move a pattern or swap it with another. Drag inside a box to move the group, even by a gap. |
| Left drag from unselected empty space | Draw a box without Shift. |
| Right drag from empty space with one cell selected | Erase the path. |
| Right drag inside a multi-cell selection, including a gap | Repeat whole blocks to the right on the same rows. |
| Right drag outside a multi-cell selection | Erase with a box the size of the selection. The pressed cell is the top left corner of the eraser. |
| Shift held throughout a left drag | Select a box from any slot using the 50% midpoint rule on both axes. Outline stays white while dragging and turns green on release. |
| **Select** + direction pad or arrow keys | Extend a white selection box in the Pattern Grid. Press **Select** again to confirm green, or Escape to restore the previous selection. First click in the Note Grid cancels the box. |
| Right-click a filled slot without dragging | Clear that slot on release. Linked uses stay intact; clearing the last pattern in a column closes the gap. Undo each click separately. |
| Right-click an empty slot without dragging | Paste the selection as a linked repeat. Undo each click separately. |
| Middle-click or Ctrl + left-click | Clone with a new number, even over a filled slot. |
| Right drag from a pattern with one cell selected | Repeat the pattern at the destination. |
| Middle drag | Clone one pattern. |
| Click, then press again and drag sideways | Paint linked repeats of a previously selected pattern. An unselected pattern erases a row span. A selected box erases its path. |
| **Undo** | Restore replaced cells. |
| Drag a column number with the left button | Move the whole column. |
| Drag a column number with the middle button | Clone the column with new pattern numbers. |
| Drag a column number right with the right button | Repeat the column with the same pattern numbers. |
| Drag a column number left with the right button | Select a group from that column to the column under the pointer. |
| Double-click an empty slot | Put a new empty pattern there, with the next free number, and select it. Behind the last column it gets a new column. |
| Start the wheel over the single selected pattern | Change its number. Elsewhere over the slots, scroll. |
| Wheel over the column numbers | Choose the previous or next column. The music follows when the wheel rests. |
| Escape | End a drag without a change, or stop drawing a new box while keeping the old one. |

## Mouse gestures in the Note Grid

| Gesture | Result |
| --- | --- |
| Left click a slot | Move the cursor there and select that slot. A click does not create a note. |
| Left drag in **Move** | Move a note or swap it with another. Drag inside a box to move the group, even by a gap. |
| Left drag from unselected empty space | Draw a box without Shift. |
| Right drag from empty space with one cell selected | Erase the path. |
| Right drag inside a multi-cell selection, including a gap | Repeat whole blocks to the right on the same rows (red outline shows where copies land). |
| Right drag outside a multi-cell selection | Erase with a box the size of the selection (red outline follows the eraser across gaps). The pressed cell is the top left corner of the eraser. |
| Shift held throughout a left drag | Draw a box from any slot (white outline while dragging, green on release). |
| Right-click a filled slot without dragging | Clear that slot on release. Drag or press Escape to cancel. Undo each click separately. |
| Right-click an empty slot without dragging | Paste the selection there. Drag or press Escape to cancel. Undo each click separately. |
| Middle-click or Ctrl + left-click | Clone notes, including over a filled destination. |
| Right or middle drag from a note with one cell selected | Copy the note to the destination. |
| Hold the second press of a double-click and drag sideways | Paint the pressed note. From an empty slot, paint the single note selected beforehand. |
| Double-click a note | Delete on the second release. **Hear tap** previews once. **Undo** restores it. |
| **Undo** | Restore overwritten notes. |
| Start the wheel over the single selected note (with **Rotate** off) | Change its pitch by a semitone per notch, or by an octave with Shift. Scroll down through C-0, Stop, and Pattern Break. |
| Left-drag with **Rotate** on in Notes or Automation | Draw the next selection, even from a filled slot or inside the previous box. When you release the mouse, **Rotate** stays on for the new selection. |
| Wheel over a Notes or Automation selection with **Rotate** on | Scroll up to rotate right or down to rotate left, wrapping within each selected track. Outside the selection, scrolls normally ([#1811](https://github.com/JoeMattie/RibBit/issues/1811)). |
| Horizontal right-drag inside a Notes or Automation selection with **Rotate** on | Each cell width rotates one step left or right, wrapping within the selection. Release to apply or Escape to cancel; one **Undo** reverses the drag ([#1812](https://github.com/JoeMattie/RibBit/issues/1812)). |
| Double-click an empty slot | Place a stop there when the second click is released. |
| Escape | Cancel the drag, box, or **Clone** or **Select** that is waiting. |

In either grid, the starting cell fixes a drag gesture. A red outline follows the eraser across gaps and previews copy or repeat landings. Escape cancels a drag. One **Undo** restores the whole edit. An erase drag exactly through a corner can erase an extra cell ([#1691](https://github.com/JoeMattie/RibBit/issues/1691)). **Undo** restores the stroke.

With **Rotate** on, use 4 and 5, the left and right pad buttons, the mouse wheel, or a horizontal right-drag inside a Notes or Automation selection to cycle selected steps. Q switches back to cursor movement.

## Sliders and numbers

| Gesture | Result |
| --- | --- |
| Drag a point in the [automation graph](automation.md#edit-automation-points) | Drag vertically to change the value or horizontally to snap to a step. |
| Double-click in the automation graph | Add a point for the highlighted control. |
| Tap **Tempo**, **Shuffle**, or a selected note’s **Velocity** or **Offset** | Leave the slider open. |
| Drag one of those values up or down | Raise or lower the value on a temporary vertical slider. [Close Tempo first on touchscreens](playback.md#change-tempo-and-shuffle). |
| Drag sideways | Show a temporary horizontal slider. |
| Release or press Escape during a slider drag | Release keeps the change. Escape restores the previous value. |
| Drag a slider, fader, or knob | Change its value. On many controls, one drag is one undo step. |
| Escape while dragging a slider, fader, or knob | Bring back the value from before the press for every note the drag changed. There is no Undo step, and whatever is open stays open. |
| Click a slider | Jump to that value. On **Playback Volume**, a click alone moves nothing; a drag moves it from where it stands. |
| Drag **Mix** or output **Volume** beside an FX Shelf preset | Left or down decreases the value. Right or up increases it. Click **Mix** to type a percentage. |
| Double-click a slider or knob | Return to its default. On the dial of **Dolphin Jumper** (Pumper), double-click its key or number at the top right instead. On a track fader in the **Mixer**, the default is 60%. On the fader of four tracks, it is 100%. On a send box in the **Mixer**, it is 0%. On **Master**, it is 100%. On **Playback Volume**, a double click mutes and another brings back the volume from before; a drag, a wheel or a key to another volume forgets it, and at 0% turning further down changes nothing. The tooltip shows its number. On **Velocity**, it is 127%. On **Tempo**, it is 120. On **Shuffle %**, it is 0. |
| Right-drag a point in the **Voodoo FX 3000** (EQ) spectrum or on its small screen | Change **Q** of its band. With the right button, drag to the right or up for more **Q**, and to the left or down for less. The wheel over a point changes **Q** too. |
| Right-click a purple control | Take that control out of the selected automation note. This includes the oscillator buttons **1** to **4** when they have a purple edge, the points on the small screen and in the spectrum of **Voodoo FX 3000** (EQ), its **Type** slider on any band when purple, its **Slope** and **Shift** sliders when purple, its sliders when purple, and its purple **Edit**. A right click on a purple point takes its band out; a right click on a purple **Type**, **Freq**, **Gain**, **Q**, **Slope** or **Shift** slider takes only that setting out. **Band** only chooses the band the pedal shows, so it is never purple. If a selected note changes a band that the pedal does not show, **Edit** has a purple edge, and a right click on **Edit** takes those changes out of the note. One **Undo** brings them back. In the Synth panel a purple **Sync** also takes the **Length** or **Speed** that no longer counts with it; for an effect in the **Mixer**, both stay and the list says which **Sync** they need. |
| Click **1-4**, **5-8**, **9-12**, **13-16** or **Master** above the columns in the **Mixer**, or the heading or a free part of a column | Choose that rack of effects, as the matching button at the left does. |
| Drag an effect in the **Mixer** | Take it by its pedal, by its used place above a fader, or by its name **FX 1** to **FX 8** at the left of the sends. Drop it on an empty place to move it, or on an occupied place to change places. Hold it over a rack button for a moment to open that rack. With a finger, hold a pedal for a moment first. **Escape** stops the drag. With a mouse, dragging a pedal no longer slides the row of pedals; use the wheel, the bar below, or drag between two pedals. A place among the pedals that can take it says both names, where there is room. |
| Click the dial of **Dolphin Jumper** (Pumper) | Switch the effect on or off. Off, the dial is pushed in and its ring is dark. |
| Click **View** on **Dolphin Jumper** (Pumper) | Switch the screen between the pump view and the frogs. RibBit remembers the choice for all of them on this computer. |
| Double-click a key or its number on **Dolphin Jumper** (Pumper) | Bring back the start value of that setting. A double click on the dial does not do that any more. |
| Wheel over a slider or knob | Change its value by 1 for each notch. Over **Speed** in the **Edit** panel, it moves to the next speed. Times, frequencies and volumes in dB go in steps of their own. On a pedal, the wheel and the arrow keys both go by 1; only over **Gap** does the wheel go by 5 ms. |
| Click the number beside a slider or knob | Type a value. |
| Up arrow, Down arrow on a focused fader | Move it one step. |

One notch of the wheel over a number or its bar changes an ordinary value by exactly 1. That goes for **Velocity**, **Tempo**, **Shuffle %**, **Playback Volume**, **Master**, the faders and send boxes of the **Mixer**, including the faders of four tracks, and the percents, pitches and **Pan** of the **Edit** panel. Over **Speed** in the **Edit** panel, one notch moves to the next of its 21 speeds. Times, frequencies and volumes in dB go in steps of their own, such as 0.8 dB for **ALL FOUR** **Volume**. On a pedal, the wheel and arrow keys go by one for every value, except that the wheel over **Gap** goes by 5 ms. A pedal has no place to type a value. Shift changes nothing over a value. On a Mac, a trackpad needs a swipe of 48 points for each step of 1, and a mouse with a touch surface counts as a trackpad; for a long way, drag the control or type the number. One run of the wheel is one step for **Undo**, except for **Playback Volume**, which **Undo** does not know.

## Editing and playback hotkeys

Hover over the RibBit logo at the top left to open the **Hotkey Hover Guide**. Badges follow the current controls. The direction pad has no **4** or **5** badges. Both keys still work. **Undo** (F3) sits below **Follow**. **Redo** (F4) sits below **WRITE**. The table groups shortcuts by keyboard position.

| | 1 | 2 | 3 | 4 | 5 |
| --- | --- | --- | --- | --- | --- |
| **Row 1** | **To start**: the key left of 1, with or without Shift | **Play**: F1 or Space | **Loop**: F2 | **Undo**: F3 or Ctrl+Z | **Redo**: F4 or Ctrl+Y |
| **Row 2** | **Delete**: 1 | **Clone**: 2 | **Repeat**: 3 | **Step** left: 4 | **Step** right: 5 |
| **Row 3** | Toggle **Rotate** with Q | Unassigned | **Select**: E | **Break**: R | **Stop note**: T (in Automation, click **New** if T does nothing after leaving Piano, [#1799](https://github.com/JoeMattie/RibBit/issues/1799)) |
| **Row 4** | **+1**: A | **+2**: S | **+3**: D | **+5**: F | **+12**: G |
| **Row 5** | **-1**: Z | **-2**: X | **-3**: C | **-5**: V | **-12**: B |

- **To start** is the key at the place of the key left of 1, on every keyboard, and works with or without Shift. The guide shows the sign on it, such as ~ on a US keyboard, ^ on a German one, or ² on a French one.
- A key does what a click on its button would do now. It does nothing while the button is grey or a panel covers it. A held key counts once. Only the two **Step** keys repeat while held.
- While **Computer Keys** is on, the playing keys follow the selected keyboard layout. The pitch buttons do not turn grey; they still work with the mouse.
- On some computers you have to hold Fn for F1 to F4. Ctrl+Z and Ctrl+Y (Cmd on a Mac) do the same as **Undo** and **Redo**.
- After you type a number, such as a tempo, click into the notes before you use 1 to 5. The number pad plays nothing and presses no button.
- With Ctrl, Alt, or Cmd held, no editing hotkey does anything. Shift only applies to **To start**.

![The 0.1.83 guide shows the key badges before WRITE moved to the top row.](../images/hotkeys.png)

## Computer keyboard notes

Turn on **Computer Keys** in the rightmost column of the playing panel to make the computer keyboard play notes. Turn on **WRITE** beside **Follow** as well to write them at the cursor.

| Keyboard layout | Keys |
| --- | --- |
| [Piano](keyboards.md#use-the-piano) | With the standard layout, Z, X, C, V, B, N, M, comma, period, and slash play the white keys from the C upward. S, D, G, H, J, L, and semicolon play the black keys between them. Other scales keep the same pitch sequence from C. A, F, and K play nothing. |
| Pads | Play pads 1 to 8 with `ZXCVBNM,` and 9 to 16 with `ASDFGHJK`. |
| Keytar with **Scale only** on | Computer and MIDI keys follow the visible rows of the [selected scale](keyboards.md). |
| Keytar rows with **Scale only** off | Z, X, C, V, B, N, M, comma, period, and slash play the bottom row from the C on. A, S, D, F, G, H, J, K, L, and semicolon play the top row from the E on. |

Only the place of a key counts, so the layout works on other keyboard languages. The letters on the piano show what stands there. The key at the place of `[` moves down an octave, and the key at the place of `]` moves up an octave, with and without **Keytar**, and also while **Computer Keys** is off. The number pad plays nothing. With Shift, Ctrl, Alt, or Cmd held, computer keys play nothing. MIDI keys keep working with those keys held. After a shortcut such as Ctrl+Z, a letter that is still held does nothing until it has gone up and is pressed again.

## Keys in open windows

While the **SONG** window, the **Options** switches, or another panel is open, Tab and Shift+Tab go around inside it. Return stays inside it unless you click a button beside it. Escape closes it, also the **SONG** window from its text fields. When nothing else is open or under way, Escape opens the **SONG** window with the keyboard in the songs. Selected notes stay, and the song plays on. A held Escape counts once, and it opens nothing while a mouse button or a finger is down. The active grid stays editable above the Mixer faders.

While you are dragging a slider, fader, or knob, Escape brings back the value from before the press instead and does nothing else, also when the key stays down after the mouse button is up: no panel closes, and **Clone** and **Select** go on. Whatever is open stays open.

While you type a number or a sound's name, the first Escape only ends the typing and leaves the panel open.

In the gallery of the **SONG** window, the arrow keys walk through the pictures; see [Song window and files](song-window.md#song-window-layout).

When nothing has the keyboard, Tab and Shift+Tab go into what is open over the page, or on from the **Note Grid** when nothing is open. This happens right after the start and when the button that had the keyboard has gone grey, such as **Undo** after the last step back.

Closing Mixer returns focus to the grid. When another panel closes, focus returns to the previous control if available.

## Questions and answers

In **Save changes?** and every other question, the answer that Escape gives, such as **Cancel** or **OK**, counts at once. Every other answer, including **Save**, **Don't save**, and **Delete**, counts only when the press began at least half a second after the question was drawn.

- A press that comes sooner does nothing, leaves the white frame where it was, and starts the wait again for every answer that has to wait. This includes a press on another answer, a click the page refuses, or a refused Return or Escape. So Return after an early click on **Don't save** still means **Save**.
- A click beside the answers does not move the white frame, except into a list of details. That takes the keyboard and gives no answer. **Save changes?** has no such list.
- After any such press, the wait is the system's double-click time if that is longer, up to one second. With a slow setting, a press after 0.6 seconds does nothing.
- When RibBit comes back to the front after another program or window, or from being minimised, the wait starts again for a question that was already there or came while RibBit was behind. The click that brings RibBit back does not answer **Save** or **Don't save**. From then on, Return and Escape reach the question.
- In the sound panel, the click that brings RibBit back from another program or from being minimised does not count on **Replace** or **Really delete?** either.
- If **Save** or **Delete** turns into **Replace** or **Really delete?**, focus moves to the name field or **Edit** when visible. A minimized window skips hidden controls. Return cannot confirm deletion. Under **Options**, the keyboard is in the open panel once **Options** closes, or in the **Note Grid** without one.
- **OK** of a plain message has no wait, so a Return still held from another window can close it at once. A plain message such as "Exported..." also goes when the window is closed with its close button; a question with a choice stays and says that RibBit can only close after the answer.
- If a double click or triple click brings up a question with **Cancel** or **OK** under the pointer, the extra clicks do nothing, and a quick second Return is refused too.
- In **Save changes?**, Return means **Save** once it has waited, and that saves the song over its old file. To avoid that, press Escape or click **Cancel**.
- A double click on an answer counts once. A double click on Close in **Settings** or **About** only closes it.
- Right after a click outside the **Options** switches closes them, or a click closes the **SONG** window or a question, other clicks do nothing for the system's double-click time, up to one second. Without a question on screen, a refused click does not extend that time, and no such pause follows a key. Pressing **Options** again closes the switches without that pause.
- A second or held Return is blocked only while a question is open. After Return on **Delete** in the sound panel, the next Return presses **Edit**, which deletes nothing.
- The system's own file window, from Ctrl+Shift+S or an export, is not covered in the same way. A Return held in a Windows file window can answer a question that follows, because RibBit does not see the first key press there. It still waits first, so a short press is enough.

[Back to the RibBit manual](../manual.md)
