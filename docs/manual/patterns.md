# Copy and arrange patterns

Use the **Pattern Grid** to choose patterns and columns, copy or clone patterns, and arrange the song. For the concepts behind patterns and columns, see [Patterns and songs](patterns-and-songs.md).

## Copy a pattern

1. Click the pattern that has the green frame in the **Pattern Grid**. Its notes appear in the **Note Grid**.
2. Right-click an empty slot in the **Pattern Grid** where the copy should go.

RibBit puts a copy of the chosen pattern there and selects the copy. The copy has a new pattern number, so changing it leaves the original alone. Behind the last column, the copy goes into a new column in the row that you clicked.

To keep copying the copy with your changes, right-click another empty slot. The copy stays selected and its notes stay open while the song plays. The next right click copies that copy. A right click on a filled pattern takes out that pattern and leaves the choice as it was.

If a whole column or an empty slot is selected instead of a single pattern, a right click on an empty slot does nothing and RibBit says "Tap one pattern in the song first."

## Choose patterns, columns, and rows

- Click a pattern to choose it. Its column comes into view, and the cursor moves into its row so that keys write there.
- Click the number above a column to choose the whole column.
- Click an empty slot to choose that slot. While the song plays, the screen stays at that empty slot and the music continues elsewhere. **NEW** fills it.
- Double-click an empty slot to put a new pattern there; see [Double-click an empty slot](#double-click-an-empty-slot).
- A click in the **Note Grid** does not change what is chosen in the **Pattern Grid**.

The green frame marks the chosen pattern, column, or slot. Only what is selected has a green frame, also while the song plays.

## Scroll the Pattern Grid

Scroll over the patterns with the two arrow buttons beside the **Pattern Grid**, the mouse wheel, or a finger. A drag at the edge also scrolls. The **Pattern Grid** stays where you leave it, even when a column is cut off at either edge. A click on a cut column brings the whole column into view.

While the song plays, the **Pattern Grid** follows the playing column and the next column, until you scroll away from the playing column. At the last column, the next column is the first and is not in view. The screen follows the music again after a click on a pattern or column number, **To start**, **Stop** and **Play**, **Paste clone** or **Paste repeat**, a click in the **Note Grid** with **Tap jumps** on, or Undo or Redo that shows another column. A click on an empty slot while the song plays holds the screen and the green frame at that slot until the slot fills, or until one of those actions or Undo or Redo shows another column. With **Loop** on and no group, a click on an empty slot in another column moves the music there when the playing column ends.

**NEW**, **CLONE**, **REPEAT**, a Paste, Undo, and Redo bring the column they lead to fully into view. After a right-click copy while **Loop** is on and the song plays, the copy comes fully into view only when you press **Stop**, unless you have scrolled since. Undo of a right-click copy leaves the **Pattern Grid** where it is, and a later Stop does not scroll it. The **Pattern Grid** also stays where you scrolled it when you remove or move another column, or write a note into an empty row. After you drag a column far past the edge of the **Pattern Grid**, **Undo** can put it back out of view. Scroll to see it.

A column with the green frame that you drop somewhere else always comes into view as a whole after you let go, also when it is the playing column. Without the green frame, it can stay cut off at the right edge; scroll to see all of it.

Over the column numbers, the mouse wheel chooses a column instead. Each notch moves the green frame one column and keeps the selected row, or keeps the whole-column selection. The wheel scrolls far enough to show the whole chosen column. Small trackpad movements add up to one notch, and a sideways swipe or Shift with the wheel does the same. During playback the frame moves at once and the music follows when the wheel rests, at the end of the step. The wheel has not rested as long as it moves at all, also when that does not reach the next column. The wheel stops at the first and last column.

## The mouse in the Pattern Grid

### Drag with the left mouse button

Drag a pattern in its slot with the left mouse button:

- Onto an empty slot, the pattern moves there.
- In the middle of another pattern, the two patterns swap places.
- Behind the last column, the pattern gets a column of its own.
- Between two columns, let go where a white line shows for a move, or a red or green line for a copy or repeat, and the pattern gets a new column there. The line shows in the outer fifth of a slot on either side of the edge between two columns, and before the first column. A pattern that is alone in its column and is dropped right beside it in the same row changes nothing.

To copy a pattern instead of moving it, hold Ctrl while you drag, or Option on a Mac. Hold Shift to repeat it, which puts the same pattern number in the new place. You can press or let go of Ctrl, Shift, or Option at any moment of the drag, and what you hold when you let go decides. If both Ctrl or Option and Shift are held, the one pressed last decides; if both were down before the drag began, it copies. The box around the landing place and the pattern in hand change colour with the choice: white for a move, red for a clone, and green for a repeat. The middle button, and a drag right after clicking the pattern, always clone. You can also set **Drag: Copy** in the upper control row; Shift still repeats. On a Mac, if you hold Ctrl and Shift during a drag and then press Option too, the pattern clones because Option was pressed last. A drag from an empty slot copies nothing. On a Mac, Ctrl with a click counts as a right click, and a Ctrl drag of a pattern copies it. On Windows, Ctrl with a click is a plain click. While the middle button is down, the wheel does not scroll.

On touch screens, hold a pattern or a column number for 0.3 seconds before dragging.

A drag begins after the pointer moves more than 4 pixels. A very quick drag still lands where you let go, even when no movement has been reported before; it is a click only up to 4 units from where it began. Letting go where the drag started, less than 9 units away in any direction, changes nothing, also for a clone or a repeat. Escape ends a drag without a change, also while a panel is open. While you drag, the pattern in hand shows a plus when it will copy, two arrows when it will swap, and no sign when it moves. Other slots already show what will be there after the drop. The slot or insertion line under the pointer shows where a dragged copy will land. If the **Pattern Grid** scrolls during a drag, the highlighted slot or insertion line shows where the dragged copy will land.

What you drop is selected, except when **Loop** is on while the song plays with no group and you drop in another column. In that case the screen stays where it is and the drop is not selected, unless the column on screen went with the drag. In that case the column with the drop is shown. A dropped column with the green frame comes fully into view, also when it is the playing column.

Each drag that changes the song is one undo step. At a limit, nothing changes and RibBit says why: the last pattern of the song, 500 columns, or no free pattern number.

### Drag with the right mouse button

With one pattern:

- Drag a pattern to the right with the right button to repeat it in the slot where you let go. The first movement decides, and after that you can go anywhere. It lands like a copy: it replaces a pattern in that slot, and between two columns or behind the last one it gets a new column. Ctrl, Shift, and the **Drag: Move** or **Drag: Copy** button make no difference. Letting go where it began changes nothing. A right drag is never a right click.
- Drag a pattern up or down with the right button to change its number. Up is higher, and 8 units of movement change the number by one. Hold Shift to go in tens from the moment it is pressed. It stops at 0 and 999. The slot shows the number and its picture at once, and the song and notes follow when you let go, when the pattern is selected. While **Loop** repeats the column on screen, the screen stays where it is. A number that is not used yet appears as an empty pattern, as with **▲** and **▼**.
- Drag a pattern to the left with the right button to draw a box around several patterns; see [Draw a box around several patterns](#draw-a-box-around-several-patterns).

### Draw a box around several patterns

Drag from an empty slot, with the left or the right button, or drag from a pattern to the left with the right button. After the first movement, the box can go in any direction. It is a rectangle of slots, some of which can be empty, and it ends at the last column. It is red while you draw it and green when you let go. A box without a pattern is none. A finger draws none, because it scrolls.

**DELETE** says **DELETE BOX** and takes out all patterns in the box as one **Undo** step, which brings the box back too. A box ends any group. The column on screen, the music, and **Loop** stay as they are. **NEW**, **▲**, and **▼** are grey and say why. A click anywhere in the **Pattern Grid**, a right click (also on the number of a column), selecting a group, drawing a new box around nothing, or any other change to the order ends the box. Escape while a new box is being drawn keeps the old one.

![The RibBit main window from 0.1.0-test.66 with a green box around the patterns in the top two rows of columns 1 to 5. The Pattern Grid button says DELETE BOX. The Pattern Grid has four rows and 18 whole numbered columns, 16 with patterns, and its chips show the colours of notes and instruments. The Note Grid below shows pattern 00 with solid black lines after tracks 4, 8, and 12, glass-topped notes and coloured tails, and grey stops. The five-row left shelf is at the bottom left; the controls are to its right, with Record, Track, All, Drag: Move, Velocity, Glide, Automation and Playback Volume above, and Cut, Copy, Paste, Options, Shuffle %, Slower, Faster and Tempo below. The instrument row shows Kick with Metro, ½ Speed and Reverse left of Edit and the piano at the bottom right.](../images/multi-box.png)

Drag one of the patterns in the box to move them all. They keep their places to each other, replace what they land on, and the empty slots of the box change nothing. Between two columns, or behind the last one, they get new columns; columns that are empty then go. A white frame shows where the box lands, or a white line shows between two columns. The box stops at the edges as a whole, with its empty slots. Afterwards the box is around the patterns at their new place. The column on screen stays, or goes along when all its patterns move. A drag from an empty slot in the box draws a new box. A pattern that is alone in its box changes places with another one.

With **Ctrl** (or **Option** on a Mac), the middle button, or **Drag: Copy**, dragging a pattern in the box clones all patterns in the box. With **Shift**, or with a right drag to the right, it repeats them. The frame is red for a clone and green for a repeat. The copies replace what they land on, and the empty slots of the box do nothing. A pattern that is in the box twice becomes one new pattern. Without enough free numbers, or past 500 columns, no frame shows, nothing changes, and a message says why.

**CLONE** and **REPEAT** put the patterns of the box once more to its right. They use the slots there only when the whole box fits on empty ones, its own empty slots included, and otherwise they put the box into new columns between. They never replace a pattern, and the new box holds no pattern that was not in the old one. Afterwards the box is around the new patterns, and the **Pattern Grid** shows them. The column on screen stays. Without room, the buttons are grey and say why.

### Double-click an empty slot

Double-click an empty slot to put a new, empty pattern there. It gets the next free number and is selected. Behind the last column, it gets a new column. It comes when the second click is let go, and not when that press becomes a drag. When the **Pattern Grid** has scrolled since the first click, nothing happens. While **GROUP** waits for a column, both clicks only choose columns. Without a free number, nothing changes and a message says why. On a touch screen, a double tap does the same.

## Copy and move columns by their numbers

Drag the number above a column with the left mouse button to move the whole column. Other columns shift to make room. A left drag of a number always moves the column, also with Ctrl or **Drag: Copy**.

Drag the number above a column with the middle mouse button to clone the column. The new column gets patterns with new numbers, as with **CLONE**. Drag a column number to the right with the right mouse button to repeat it; the new column uses the same pattern numbers, as with **REPEAT**. Drag a column number to the left with the right mouse button to choose a group from that column to the column under the pointer. Release to select the group.

A clone or repeat goes where a line shows between two columns. The line is red for a clone and green for a repeat, and never lands on another column. If the column belongs to the selected group, the whole group is cloned or repeated. The last new column is selected afterward, unless **Loop** is on while the song plays with no group. The first direction of a right drag decides its action; after that you can move anywhere. Escape cancels without a change. At a limit where the song has no room for another column or pattern, no line shows and RibBit says why. Ctrl, Shift, and **Drag: Copy** do not change a drag on a column number, and a left drag of a number always moves the column.

When you clone or repeat a column by dragging its number, you can let go straight below where you began.

With a finger, you can move columns and patterns, and a double tap puts a new pattern in an empty slot. The box, and cloning, repeating, or changing a number by dragging, need a mouse. On Windows, a long press with a finger or a pen is no right click any more. To remove a pattern, select it and use **DELETE**.

## Use the Pattern Grid buttons

The buttons beside the **Pattern Grid** are **NEW**, **CLONE**, **REPEAT**, **DELETE**, the two scroll buttons, **▼**, **▲**, **GROUP**, **Copy**, **Paste clone**, and **Paste repeat**.

### NEW, CLONE, REPEAT, ▲, and ▼

These buttons work on what has the green frame, wherever you wrote notes last.

| Chosen item | **NEW** | **CLONE** | **REPEAT** | **▲** and **▼** |
| --- | --- | --- | --- | --- |
| One pattern | Puts an empty pattern in the slot to its right. If that slot is taken, a new column comes in between. | Same place, with a copy that has a new number. | Same place, with the same pattern number. | Shows the next higher or lower pattern number in the slot. |
| An empty slot | Fills that slot. | Greyed out. | Greyed out. | Greyed out. |
| A whole column | Adds a column with four empty patterns right after it. | Adds a column right after it with a copy of each pattern and new numbers. | Adds a column right after it with the same pattern numbers. | Greyed out. |
| A box around several patterns | Grey, and says why. | Puts the box once more to its right; see [Draw a box around several patterns](#draw-a-box-around-several-patterns). | Puts the box once more to its right; see [Draw a box around several patterns](#draw-a-box-around-several-patterns). | Grey, and says why. |

After **NEW**, **CLONE**, and **REPEAT**, the new item is selected and comes into view. A new pattern number is the lowest number that is empty and unused in the song. A pattern with notes is never overwritten. **CLONE** and **NEW** are greyed out when no pattern number is free. **REPEAT** still works with a used number.

When a pattern is cloned or repeated in a column, empty slots stay empty. A pattern that stands in two rows of the copied column keeps its shared number in the copied column. Writing a note into an empty row makes a pattern there, and Undo removes both. **▲** and **▼** show unused numbers as empty patterns.

### Copy a group of columns

1. Click **GROUP**. The button says **Tap the first**. A second press cancels it.
2. Click the first and then the last column. Both clicks choose whole columns. The button says **Tap the last** for the second click. After the group is chosen, the button names it, such as **GROUP 2-4**.
3. Click **Copy**.
4. Click the column after which the group should go.
5. Click **Paste clone** to make new patterns, or **Paste repeat** to reuse the same patterns.

**Paste clone** makes a new pattern number for each pattern in the group. A pattern that appears twice in the group is copied once and both places use the copy. **Paste repeat** adds the same pattern numbers, so changes to one show in both places. Paste goes after the current column. If the group would go past 500 columns or needs more new pattern numbers than are free, nothing is pasted and RibBit says why.

A click on a pattern or a column number outside the group ends the group. A click on an empty slot outside does not. A click inside keeps it. While a group is selected, a bar marks its columns above their numbers. With **Loop** on, the group repeats instead of one column.

### Delete patterns, slots, and groups

**DELETE** takes out what you chose last.

- With a box around several patterns, **DELETE** says **DELETE BOX** and takes out all patterns in the box as one step; **Undo** brings the box back too. See [Draw a box around several patterns](#draw-a-box-around-several-patterns).
- Right after **GROUP**, or after a click inside the group, **DELETE** takes out the whole group, wherever the green frame is. The button names the columns, such as **DELETE 2-4**. If the group is the whole song, **DELETE** is greyed out because a song must keep at least one pattern.
- After a click on an empty slot outside the group, or after **NEW**, **CLONE**, **REPEAT**, or a Paste puts something outside the group, **DELETE** takes out what has the green frame. The button says **DELETE** only. A second **DELETE** does not take out the whole group unless you click inside the group again.
- Dragging a pattern or column does not count as choosing. **DELETE**, **▲**, **▼**, Undo, Redo, playback, and **To start** do not change which of the two **DELETE** uses. A copy dropped outside the group is what **DELETE** takes out next.
- While the song plays, the green frame moves to each new column, so **DELETE** can take out a different pattern from the one you clicked. The frame stays put with **Loop** on and no group, and while a clicked empty slot holds the screen. On that slot **DELETE** is greyed out unless it names a group that is not the whole song.

Deleting a pattern removes it from its slot, not from the song. **▲** and **▼** can bring it back. If the last pattern in a column is removed, the column disappears. With a whole column chosen, **DELETE** removes the whole column. Undo brings back what **DELETE** took.

## Remove a pattern with a right click

Right-click a pattern to take it out of its slot. It works wherever the green frame is, also when a group is selected, and never takes out the group. A right click also ends a box around several patterns, including on the number of a column. The pattern stays in the song, as after **DELETE**. If it was the last pattern in its column, the column disappears and later columns move left.

The pattern that had the green frame when you pressed is copied by a right click on an empty slot, even if playback moves the frame before you release. A right click creates a new pattern number, as **CLONE** does. Only when you take out the copy you just made, with a right click or **DELETE**, and have not selected anything else since, does the source pattern become selected again.

After a right click removes a pattern, a second right click at the same place within the double-click time does nothing. A right click after Undo counts at once. A right click elsewhere counts at once, except when a column disappears: a click on a later column that moved left does nothing for half a second at most. A right click counts only when you release without dragging in the slot where you pressed. A right-drag with the right button is never a right click, even if it comes back. After you remove the last column, a right click in the blank space behind the remaining columns appends a copy at once. A pattern copy makes no sound, and playback continues where it is.

[Back to the RibBit manual](../manual.md)
