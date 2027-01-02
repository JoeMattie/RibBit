---
type: tutorial
title: Build your first song
tags: [notes, patterns]
---

# Build your first song

In this tutorial, you write a short phrase, clone its pattern, change the clone, and save the result as a playable `.rib` file. Each part ends with a checkpoint so you can check your song before you continue.

RibBit starts with **X** active and a second song in **Y**. If another song is open, choose **Song** and **New**. If RibBit asks whether to save changes, choose **Save** to keep them, **Don't save** to discard them, or **Cancel** to stay in the current song.

![Pond at midnight with the red arrow pointing down to the Note Grid, WRITE beside Follow in the top row, and the four-column playing panel at lower left.](../images/main-window.png)

## 1. Find the Pattern Grid and the Note Grid

The **Pattern Grid** is the upper grid. It has four rows, one for each group of four tracks, and numbered columns for the song. A new song has one blank pattern, 00, in the top row. It is selected, so its slot has a selection frame. The rows below are empty. When you put a note on tracks 5 to 16, the pattern for it appears by itself.

![A new song has pattern 00 in row A and the cursor at the first step on track 1.](../images/new-song.png)

The **Note Grid** is below it. It shows the 32 steps across all 16 tracks of the chosen column. Black lines separate tracks 1 to 4, 5 to 8, 9 to 12, and 13 to 16. The active frame marks the selection that the direction pad moves. When a new song opens, the cursor is on track 1, step 1.

Find **Play** at the top right. The red arrow between the grids points down to the Note Grid.

**Checkpoint.** You see one column in the **Pattern Grid** with pattern 00 chosen and framed, an empty **Note Grid**, and the cursor on track 1, step 1.

## 2. Write a short phrase

1. Turn off **Keytar** and **Pads** if either is on. The piano appears. Turn on **Auto Step**.
2. Use the right arrow beside instrument 1 to reach the green slot 5, **Chiptune Pulse**. If your [template](saving.md#start-a-new-song-or-use-a-template) differs, choose a lead sound instead.
3. Click a white key near the middle of the piano. A note appears on step 1.
4. Click three more keys. Track 1 now has four notes.

If a key writes nothing, check that **WRITE** beside **Follow** is solid red. Opening a saved song turns **WRITE** off so you can play along safely. Check that the cursor is inside the **Note Grid** and that a sound is chosen. In the built-in template, instrument 1 starts with **Iron Heel**, a kick drum.

**Checkpoint.** Track 1 shows four notes on steps 1 to 4 with coloured fills, borders, and tails. Press **Play** at the top right. You hear the four notes loop. Press **Stop**, which replaces **Play** while the song runs.

If a note is wrong, select its slot in the **Note Grid** and click another piano key to replace it. You can also press **Undo** below **Follow**.

### Repeat four steps

1. Hold Shift and left-drag across steps 1 to 4 on track 1. A box surrounds the notes.
2. Right-drag from inside the box to step 9. Release to see copies on steps 5 to 8 and 9 to 12.
3. Press **Undo** once. Only the first four notes remain.

### Move the phrase and put it back

1. Click the first note. Left-drag from the left half of step 5 past the centre of step 1 on track 1. A box surrounds the phrase.
2. In **Move**, drag inside the box two steps to the right. The four notes start on step 3.
3. Press **Undo**. The first note returns to step 1.

## 3. Clone the pattern into a second column

1. In the **Pattern Grid**, click pattern 00 in the top row so its selection frame is on that pattern. **CLONE** copies only the chosen pattern, not the whole column. To take the whole column first, click the number at the top of the column, such as 1; that selects all its patterns.
2. Check that the arrow between the grids points up in green. Click **CLONE** on that bar.
3. Click track 1, step 1 in the **Note Grid**. The arrow turns red and points down.
4. Click a different piano key to replace that note in the clone.

Step 2 creates pattern 01 with its own number and puts it in the top row of the next column. The new pattern is chosen, and its notes appear in the **Note Grid**. Pattern 00 in the first column keeps its old note. Pattern 01 in the second column has the changed note. Editing pattern 01 changes every place that uses pattern 01, and never changes pattern 00.

**Checkpoint.** The **Pattern Grid** has two columns. The first column shows only 00 in the top row; its other rows are empty. The second column shows 01 in the top row with the selection frame. The pattern chips show the colours of their notes and instruments. Press **Play**. The song plays pattern 00, then pattern 01, and then returns to the start.

## 4. Move the first note to the end

1. Stop playback. Select pattern 01 in column 2. Click its first note.
2. Press **Select** beside **All**. Click step 4 on the same track.
3. Press **Select** again. The frame includes all four notes.
4. Turn on **Rotate**. Press left on the direction pad. The first note moves to step 4.
5. Turn off **Rotate**. The arrows move the cursor again.
6. Open **Mixer**. Click track 1 above its fader. The grid stays open for edits.
7. Press **RACK**. Send amounts replace the notes.
8. Close **Mixer**. The notes return below the rack. Press the stacked units icon for **RACK** to see the full grid.

## 5. Save the song

1. Press Ctrl+S on Windows or Cmd+S on a Mac.
2. Choose a place and a name, such as `First loop.rib`. The first save suggests the song title `New song`.
3. Click **Save** in the save window.

The dot on the active song button disappears when the save finishes. RibBit shows a message that starts with "Saved" and the file name.

**Checkpoint.** The title bar and the message show that the song is saved. Choose **Song** and **Open** the file `First loop.rib` from its folder. RibBit opens the song with both columns and pattern 01 chosen. Press **Play** to hear the saved song.

You now have a playable `.rib` file with two patterns. Continue with [Copy and arrange patterns](patterns.md), [Choose and shape a sound](sounds.md), or [Mix tracks](mixing.md).

[Back to the RibBit manual](../manual.md)
