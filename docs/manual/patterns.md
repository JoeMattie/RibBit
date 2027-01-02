---
type: how-to
title: Copy and arrange patterns
tags: [patterns, selection]
---

# Copy and arrange patterns

Use the **Pattern Grid** to choose patterns and columns, copy or clone patterns, and arrange the song. For the concepts behind patterns and columns, see [Patterns and songs](patterns-and-songs.md).

## Copy or clear a pattern

A repeat shares its notes with every use of the same pattern number. A clone has a new number.

1. Select one pattern.
2. Right-click a filled slot without dragging to clear it on release. Other uses of a linked pattern stay intact. Clearing the last pattern in a column closes the gap, so check which slot is under the pointer before pasting.
3. Right-click an empty slot without dragging to paste the selection as a linked repeat.
4. Press **Undo** to undo each right-click separately.
5. Middle-click or Ctrl + left-click a destination (even a filled slot) to make an independent clone.
6. Press **Undo** again.

For a single pattern, **Copy** prepares its notes for [Paste in the Note Grid](write-notes.md#cut-copy-paste-and-delete). For whole columns, [copy a group](#copy-a-group-of-columns).

Look for **New**, **Clone**, **Repeat**, and **Copy** on the bar between the grids. Their icons match the editing controls in the Note Grid.

![Pattern 03 in row D of column 5. The green outline and up arrow on Switch grid focus mark the Pattern Grid as active. Part of the next column appears after column 16.](../images/patterns.png)

## Choose patterns, columns, and rows

- If you see part of a column of empty cells at the right edge, scroll right to see the rest.
- Click a pattern to choose it. Its column comes into view, but the note cursor and instrument stay where you left them.
- Click the number above a column to choose the whole column.
- Click an empty slot to choose that slot. While the song plays, the screen stays at that empty slot and the music continues elsewhere. **NEW** fills it.
- Double-click an empty slot to put a new pattern there; see [Double-click an empty slot](#double-click-an-empty-slot).
- A click in the **Note Grid** does not change what is chosen in the **Pattern Grid**.

At the left edge of the editing bar, **Switch grid focus** stays the same size. Its outline and arrow are green for the Pattern Grid and red for the Note Grid. Both grids keep their selections. Press **Switch grid focus** at the start of the editing bar to move the four rounded arrows and editing controls between grids. The active frame uses the skin’s active colour. The other uses its outline colour.

## Scroll the Pattern Grid

Select one pattern. Start the wheel over that cell to change its number. Elsewhere over the slots, the wheel scrolls. The **−1** and **+1** buttons beside the piano step through pattern numbers.

While the song plays, the **Pattern Grid** follows the playing column and the next column, until you scroll away from the playing column. At the last column, the next column is the first and is not in view. The screen follows the music again after a click on a pattern or column number, **To start**, **Stop** and **Play**, **Paste clone** or **Paste repeat**, a click in the **Note Grid** with **Tap jumps** on, or Undo or Redo that shows another column. A click on an empty slot while the song plays holds the screen and the selection frame at that slot until the slot fills, or until one of those actions or Undo or Redo shows another column. With **Loop** on and no group, a click on an empty slot in another column moves the music there when the playing column ends.

**NEW**, **CLONE**, **REPEAT**, a Paste, Undo, and Redo bring the column they lead to fully into view. After a right-click repeat while **Loop** is on and the song plays, the copy comes fully into view only when you press **Stop**, unless you have scrolled since. Undo of a right-click repeat leaves the **Pattern Grid** where it is, and a later Stop does not scroll it. The **Pattern Grid** also stays where you scrolled it when you remove or move another column, or write a note into an empty row. After you drag a column far past the edge of the **Pattern Grid**, **Undo** can put it back out of view. Scroll to see it.

A column with the selection frame that you drop somewhere else always comes into view as a whole after you let go, also when it is the playing column. Without the selection frame, it can stay cut off at the right edge; scroll to see all of it.

Over the column numbers, the mouse wheel chooses a column instead. Each notch moves the selection frame one column and keeps the selected row, or keeps the whole-column selection. The wheel scrolls far enough to show the whole chosen column. Small trackpad movements add up to one notch, and a sideways swipe or Shift with the wheel does the same. During playback the frame moves at once and the music follows when the wheel rests, at the end of the step. The wheel has not rested as long as it moves at all, also when that does not reach the next column. The wheel stops at the first and last column.

## The mouse in the Pattern Grid

### Drag with the left mouse button

In **Move**, left-drag a pattern to move it. Drop it on another pattern to swap them. Drag inside a selected box, even by a gap, to move the group. The box can overwrite patterns. Press **Undo** to restore them.

To paint linked repeats, start with a selected pattern. Click it, then press it again within the double-click interval and drag sideways. A rapid third press also paints the selected patterns. Starting on a previously unselected pattern erases a span in its row. A selected box erases the area it sweeps. Release to apply the change or press Escape to cancel.

### Drag with the right mouse button

With one cell selected, right-drag a pattern to repeat it. Middle-drag to clone it. **Undo** restores the replaced slot.

With a multi-cell selection, the starting cell determines the entire right drag. Start inside the selection, even on a gap, to repeat whole blocks to the right on the same rows. For a box spanning columns 1 to 4, entering columns 5, 9, and 13 adds three copies. Start outside to erase with a box the size of the selection. The pressed cell is the top left corner of the eraser. A red outline follows the eraser across gaps and shows where linked repeats will land. Press Escape to cancel the drag. One **Undo** restores the whole edit.

Repeats share pattern numbers. Gaps leave existing patterns in place. If an appended column would be empty, RibBit puts a silent pattern outside the selected rows to keep the next repeat on time.

With one cell selected, right-drag from empty space to erase along the path. If the path crosses a cell corner exactly, it can erase an extra cell ([#1691](https://github.com/JoeMattie/RibBit/issues/1691)). Press **Undo** once to restore the whole stroke.

### Draw a box around several patterns

Left-drag from an unselected empty slot to draw a box without Shift. To start on a filled slot, hold Shift throughout the drag. Dragging a selection box in the Pattern Grid (Shift-drag or Select-mode left-drag) uses the same 50% midpoint rule as the Note Grid on both axes, so starting past halfway toward the next cell does not grab the starting cell. The selection outline stays white while you drag and turns green when you release.

You can also select a box without dragging:

1. Press **Select** on the editing bar.
2. Use the on-screen direction pad or keyboard arrows to extend the white box.
3. Press **Select** again to confirm it in green, or press Escape to restore the previous selection. The first click in the Note Grid cancels the box.

The red **Delete** button says **Delete Box** and takes out all patterns in the box as one **Undo** step, which brings the box back too. A box ends any group. The column on screen, the music, and **Loop** stay as they are. Use **+1** and **−1** only on a single pattern. Select a single slot to leave the box. Escape while a new box is being drawn keeps the old one.

**CLONE** and **REPEAT** put the patterns of the box once more to its right. They use the slots there only when the whole box fits on empty ones, its own empty slots included, and otherwise they put the box into new columns between. They never replace a pattern, and the new box holds no pattern that was not in the old one. Afterwards the box is around the new patterns, and the **Pattern Grid** shows them. The column on screen stays. Without room, the buttons are grey and say why.

### Double-click an empty slot

Double-click an empty slot to put a new, empty pattern there. It gets the next free number and is selected. Behind the last column, it gets a new column. It comes when the second click is let go, and not when that press becomes a drag. When the **Pattern Grid** has scrolled since the first click, nothing happens. While **GROUP** waits for a column, both clicks only choose columns. Without a free number, nothing changes and a message says why. On a touch screen, a double tap does the same.

## Copy and move columns by their numbers

Drag the number above a column with the left mouse button to move the whole column. Other columns shift to make room. A left drag of a number always moves the column, also with Ctrl or **Drag: Copy**.

Drag the number above a column with the middle mouse button to clone the column. The new column gets patterns with new numbers, as with **CLONE**. Drag a column number to the right with the right mouse button to repeat it; the new column uses the same pattern numbers, as with **REPEAT**. Drag a column number to the left with the right mouse button to choose a group from that column to the column under the pointer. Release to select the group.

A clone or repeat goes where a line shows between two columns. The line is red for a clone and green for a repeat, and never lands on another column. If the column belongs to the selected group, the whole group is cloned or repeated. The last new column is selected afterward, unless **Loop** is on while the song plays with no group. The first direction of a right drag decides its action; after that you can move anywhere. Escape cancels without a change. At a limit where the song has no room for another column or pattern, no line shows and RibBit says why. Ctrl, Shift, and **Drag: Copy** do not change a drag on a column number, and a left drag of a number always moves the column.

When you clone or repeat a column by dragging its number, you can let go straight below where you began.

With a finger, you can move columns and patterns, and a double tap puts a new pattern in an empty slot. Use a mouse to draw a box or drag to clone or repeat. On Windows, a long press with a finger or a pen is no right click any more. To remove a pattern, select it and use **Delete**.

## Use the Pattern Grid buttons

Click a pattern to show its editing buttons between the grids. **GROUP** is beside **Play**.

### NEW, CLONE, REPEAT, +1, and −1

These buttons work on what has the selection frame, wherever you wrote notes last.

| Chosen item | **NEW** | **CLONE** | **REPEAT** | **+1** and **−1** |
| --- | --- | --- | --- | --- |
| One pattern | Puts an empty pattern in the slot to its right. If that slot is taken, a new column comes in between. | Same place, with a copy that has a new number. | Same place, with the same pattern number. | Shows the next higher or lower pattern number in the slot. |
| An empty slot | Fills that slot. | Greyed out. | Greyed out. | Greyed out. |
| A whole column | Adds a column with four empty patterns right after it. | Adds a column right after it with a copy of each pattern and new numbers. | Adds a column right after it with the same pattern numbers. | Greyed out. |
| A box around several patterns | Grey, and says why. | Puts the box once more to its right; see [Draw a box around several patterns](#draw-a-box-around-several-patterns). | Puts the box once more to its right; see [Draw a box around several patterns](#draw-a-box-around-several-patterns). | Grey, and says why. |

After **NEW**, **CLONE**, and **REPEAT**, the new item is selected and comes into view. A new pattern number is the lowest number that is empty and unused in the song. A pattern with notes is never overwritten. **CLONE** and **NEW** are greyed out when no pattern number is free. **REPEAT** still works with a used number.

When a pattern is cloned or repeated in a column, empty slots stay empty. A pattern that stands in two rows of the copied column keeps its shared number in the copied column. Writing a note into an empty row makes a pattern there, and Undo removes both. **+1** and **−1** show unused numbers as empty patterns.

### Copy a group of columns

1. Click **GROUP**. The button says **Tap the first**. A second press cancels it.
2. Click the first and then the last column. Both clicks choose whole columns. The button says **Tap the last** for the second click. After the group is chosen, the button names it, such as **GROUP 2-4**.
3. Click **Copy**.
4. Click the column after which the group should go.
5. Click **Paste clone** to make new patterns, or **Paste repeat** to reuse the same patterns.

![After copying columns 2 through 4 and selecting column 5, Paste clone and Paste repeat show the same clipboard icon beside Delete.](../images/pattern-copy.png)

**Paste clone** makes a new pattern number for each pattern in the group. A pattern that appears twice in the group is copied once and both places use the copy. **Paste repeat** adds the same pattern numbers, so changes to one show in both places. Paste goes after the current column. If the group would go past 500 columns or needs more new pattern numbers than are free, nothing is pasted and RibBit says why.

A click on a pattern or a column number outside the group ends the group. A click on an empty slot outside does not. A click inside keeps it. While a group is selected, a bar marks its columns above their numbers. With **Loop** on, the group repeats instead of one column.

### Delete patterns, slots, and groups

Forward Delete clears the selection in the active grid with **Computer Keys** on or off. In the Pattern Grid it runs **Delete** or **Delete Box**. Deleting placements leaves the Note Grid selection and notes in linked patterns intact. Holding Delete does not clear the next pattern. One **Undo** restores the edit.

The red **Delete** button takes out what you chose last. When a command is unavailable on the current selection, its button hides and the remaining editing buttons expand evenly across the bar.

- With a box around several patterns, **Delete** says **Delete Box** and takes out all patterns in the box as one step; **Undo** brings the box back too. See [Draw a box around several patterns](#draw-a-box-around-several-patterns).
- Right after **GROUP**, or after a click inside the group, **Delete** takes out the whole group, wherever the selection frame is. The button names the columns, such as **Delete 2-4**. If the group is the whole song, **Delete** is unavailable because a song must keep at least one pattern.
- After a click on an empty slot outside the group, or after **NEW**, **CLONE**, **REPEAT**, or a Paste puts something outside the group, **Delete** takes out what has the selection frame. The button says **Delete** only. A second **Delete** does not take out the whole group unless you click inside the group again.
- Dragging a pattern or column does not count as choosing. **Delete**, **+1**, **−1**, Undo, Redo, playback, and **To start** do not change which of the two **Delete** uses. A copy dropped outside the group is what **Delete** takes out next.
- While the song plays, the selection frame moves to each new column, so **Delete** can take out a different pattern from the one you clicked. The frame stays put with **Loop** on and no group, and while a clicked empty slot holds the screen. On that slot **Delete** is hidden unless it names a group that is not the whole song.

Deleting a pattern removes it from its slot, not from the song. **+1** and **−1** can bring it back. If the last pattern in a column is removed, the column disappears. With a whole column chosen, **Delete** removes the whole column. Undo brings back what **Delete** took.

[Back to the RibBit manual](../manual.md)
