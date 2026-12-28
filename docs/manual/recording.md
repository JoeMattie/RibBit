# Record notes while the song plays

Use **Record** to write the notes and chords you play on the steps where you hear them while the song plays. Keys that you hold together go on rows below each other, up to four, beginning at the row of the cursor, with the lowest pitch on the cursor's row. A melody without gaps stays on one row. For the keys themselves, see [Play notes with the keyboard](keyboards.md). For playback and the click that keeps time, see [Play and loop a song](playback.md).

## Record a take

1. Choose the row where the notes should go by clicking a slot on it in the **Note Grid**. The cursor follows the music along that row while you record. For a chord, the first key goes on that row and the others on the rows below it.
2. Turn on the round **Record** button at the left of the upper control row. It lights red. **Record** does not start the song.
3. Check that **Write** is on above the keys. It is on at first.
4. Press **Play**, or the space bar. Play the keys: the piano on the screen, the **Keytar** rows, the computer keys with **Computer** on, or a MIDI keyboard.
5. Play a note or hold several keys together, and let them go where the stops should be. Each note goes on the step where you hear it, and each gets its own stop where you let it go.
6. Press **Stop** to end both the song and the take. The last note is kept, with its stop, even when you press **Stop** right after it. Turning **Record** or **Write** off ends the take first, and the song plays on.

The song loops or plays through its columns as usual while you record. **Metro** can click time for you, and it is never written into the song or an export. To record a hard part slowly, click **½ Speed**. The song plays at half the tempo until you click it again. **Play ½** says that half speed is on. Exported files are always at full speed.

## While you record

- **The cursor follows the music** along its row. Click another row to record there. A key belongs to the row of the cursor when you press it, until you let go. A key that stays down keeps its row when other keys change.
- **Hold several keys while you record, and each one gets a row of its own, up to four.** They begin at the row of the cursor and go on rows below it in that pattern row. A fifth key is silent until one of the four is let go. Each key gets its own stop when you let it go.
- **A melody without gaps stays on one row.** If two keys overlap for more than a tenth of a second, they count as a chord and use rows below each other, with the lowest pitch on the cursor's row.
- **The last note is kept** when you press **Stop** right after it, and it gets its stop.
- **Replaying a step replaces your note from the same take.** If the pattern comes round again and you play on one of your new notes, the new note takes its place. Old notes that were already in the song stay, unless a new note lands exactly on one; then the new note replaces it.
- **Notes on the rows below are replaced where you play a chord.** The chord takes those slots, and **Undo** brings back what it replaced.
- **Velocity** sets the loudness of the next key. It does not change the notes that the cursor passes. A tap on a note still shows its loudness.
- **Paste**, **Break**, and **Stop note** work at the cursor. Tools for selected notes and the cursor, such as **Cut**, **Copy**, **Clear**, **Clone**, **Clone →**, **Select**, **Step**, the pitch buttons, **Glide**, **Track**, **All**, **Set notes**, and Delete, wait until the recording ends. Their buttons are grey while the cursor follows the music, and their keys do nothing. Backspace and Shift with an arrow also wait.
- If you choose **New** or open another song while you record, the recording ends, and the last note is in the song that you save. **Record** turns off, and it is off in the next song too. That is so even if you have not played a key, if you press **Cancel**, or if the other file does not open.
- **Automation notes stay on their steps** while you record, and they change the sound of what you play. Turning the pattern over ends the recording. See [Automation](automation.md).
- After a short dropout of the sound, recorded notes can land one step beside where you heard them for about a second.

Nobody has tried chords in **Record** by hand on Windows, with a touch screen or with a real MIDI keyboard. Please tell us if something does not work as you expect.

## Undo a recording

One **Undo** takes back the whole recording, and anything else that you changed by hand while it was running. If the song still plays, **Undo** also turns **Record** off. **Write** stays on, so you can play or write notes again. If you had not recorded or changed anything yet, **Undo** only turns **Record** off and leaves the song as it was.

[Back to the RibBit manual](../manual.md)
