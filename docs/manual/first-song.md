# Build your first song

In this tutorial, you write a short phrase, clone its pattern, change the clone, and save the result as a playable `.rib` file. Each part ends with a checkpoint so you can check your song before you continue.

RibBit opens with one song. If another song is open, choose **Song** and **New**. If RibBit asks whether to save changes, choose **Save** to keep them, **Don't save** to discard them, or **Cancel** to stay in the current song.

![The RibBit main window from 0.1.0-test.71. The Pattern Grid is the top area with four rows of numbered columns, with chips that show the colours of notes and instruments, and the Note Grid is the middle area with 16 tracks and 32 steps with glass-topped notes and metal arp notes. At the top left, **Song** and **Save** are narrower, with **A** and **B** beside them. **A** is lit green with a dark underline and has no triangle, because the song is stopped. The two rows of controls are under it: Record, Track, All, Drag: Move, Velocity, Glide, Automation and Playback Volume above, and the small keys field, Cut, Copy, Paste, Options, Shuffle %, Slower, Faster and Tempo below, with Mixer at the right and all four sliders equally long. The five-row left shelf is at the bottom left, with To start, Play, Loop, Undo, and Redo in its first row. The instrument row shows Lead with Metro, ½ Speed and Reverse left of Edit, and the piano keyboard is at the bottom right. The test song Pond at midnight is open, with pattern 03 in the bottom row of column 5 chosen and the E-5 note at track 13, step 1 selected.](../images/main-window.png)

## 1. Find the Pattern Grid and the Note Grid

The **Pattern Grid** is the upper grid. It has four rows, one for each group of four tracks, and numbered columns for the song. A new song has one blank pattern, 00, in the top row. It is selected, so its slot has a green frame. The rows below are empty. When you put a note on tracks 5 to 16, the pattern for it appears by itself.

![The RibBit main window from 0.1.0-test.71 with a new song. The Pattern Grid has one numbered column, with pattern 00 in the top row chosen in green; the other rows and columns are empty. The Note Grid is empty, with the cursor on track 1, step 1. The top left has **Song** and **Save** narrower, with **A** and **B** beside them. The five-row left shelf is at the bottom left, the controls to its right, the instrument row shows Instrument 1 with Metro, ½ Speed and Reverse left of Edit, and the piano keyboard is at the bottom right.](../images/new-song.png)

The **Note Grid** is below it. It shows the 32 steps and four tracks of the chosen pattern. Black lines separate tracks 1 to 4, 5 to 8, 9 to 12, and 13 to 16. The green frame marks the cursor and the selected slot. When a new song opens, the cursor is on track 1, step 1.

Under the **Note Grid** are the control rows. The left shelf is at the bottom left, with **To start**, **Play**, **Loop**, **Undo**, and **Redo** in its first row, the editing buttons in the next two rows, and the pitch buttons below. The instrument row and the piano keyboard are at the bottom right. **Write** is on at first, so a piano key that you click puts a note at the cursor. The picture shows the piano; **Keytar** replaces it with two rows of keys.

**Checkpoint.** You see one column in the **Pattern Grid** with pattern 00 chosen and framed in green, an empty **Note Grid**, and the cursor on track 1, step 1. The **Save** button is at the top left.

## 2. Write a short phrase

1. Click **Options** in the lower control row, right of **Paste**.
2. Click **Auto step** so it lights up. Turn it on before you press any key: each note or stop then moves the cursor one step to the right. Without it, every key goes into the same slot.
3. Click **Options** again to close the switches.
4. Click a piano key at the bottom right. For example, click a white key near the middle of the keyboard. A note appears at the cursor on track 1, step 1, and the selected slot moves to step 2.
5. Click three more piano keys to put notes on steps 2, 3, and 4. You hear each note as you press its key.

If a key writes nothing, check that **Write** is lit beside the piano. Check that the cursor is inside the **Note Grid** and that a sound is chosen. The new song starts with instrument 1 loaded with the starting sound.

**Checkpoint.** Track 1 shows four notes on steps 1 to 4 with coloured fills, borders, and tails. Press **Play** in the first row of the left shelf. You hear the four notes loop. Press **Stop**, which replaces **Play** while the song runs.

If a note is wrong, select its slot in the **Note Grid** and click another piano key to replace it. You can also press **Undo** directly to the right of **Loop**.

## 3. Clone the pattern into a second column

1. In the **Pattern Grid**, click pattern 00 in the top row so its green frame is on that pattern. **CLONE** copies only the chosen pattern, not the whole column. To take the whole column first, click the number at the top of the column, such as 1; that selects all its patterns.
2. Click **CLONE** beside the **Pattern Grid**.
3. Click track 1, step 1 in the **Note Grid**.
4. Click a different piano key to replace that note in the clone.

Step 2 creates pattern 01 with its own number and puts it in the top row of the next column. The new pattern is chosen, and its notes appear in the **Note Grid**. Pattern 00 in the first column keeps its old note. Pattern 01 in the second column has the changed note. Editing pattern 01 changes every place that uses pattern 01, and never changes pattern 00.

**Checkpoint.** The **Pattern Grid** has two columns. The first column shows only 00 in the top row; its other rows are empty. The second column shows 01 in the top row with the green frame. The pattern chips show the colours of their notes and instruments. Press **Play**. The song plays pattern 00, then pattern 01, and then returns to the start.

## 4. Save the song

1. Click **Save** at the top left.
2. Choose a place and a name, such as `First loop.rib`. The first save suggests the song title `New song`.
3. Click **Save** in the save window.

The dot beside the song title disappears when the save finishes. RibBit shows a message that starts with "Saved" and the file name.

**Checkpoint.** The title bar and the message show that the song is saved. Choose **Song** and **Open** the file `First loop.rib` from its folder. RibBit opens the song with both columns and pattern 01 chosen. Press **Play** to hear the saved song.

You now have a playable `.rib` file with two patterns. Continue with [Copy and arrange patterns](patterns.md), [Choose and shape a sound](sounds.md), or [Mix tracks](mixing.md).

[Back to the RibBit manual](../manual.md)
