---
type: how-to
title: Record notes while the song plays
tags: [recording, pads]
---

# Record notes while the song plays

Use **Follow** to write the notes and chords you play on the steps where you hear them while the song plays. Keys that you hold together go on rows below each other, up to four, beginning at the row of the cursor, with the lowest pitch on the cursor's row. With **Arp** on for the instrument, keys that you hold together become one arp note on the row of the cursor. The lowest key is the note itself and comes first; up to four keys above it become Pitch 1 to Pitch 4. A melody without gaps stays on one row. For the keys themselves, see [Play notes with the keyboard](keyboards.md). For playback and the click that keeps time, see [Play and loop a song](playback.md).

## Record a take

1. Choose the row where the notes should go by clicking a slot on it in the **Note Grid**. The cursor follows the music along that row while you record. For a chord, the first key goes on that row and the others on the rows below it. With **Arp** on, the keys of a chord go into one arp note on that row.
2. Turn on **Follow** beside **Loop** at the top right. **Follow** moves the cursor with playback in either grid even with **Write** off, catches up mid-loop, and stays on when you switch grids. Playback stays stopped until you press **Play**.
3. Check that shared **Write** right of **Options** is solid red. A new song starts with **Write** on; opening, reopening at launch, or recovering a song turns **Write** off so you can play along safely.
4. Press **Play**, or the space bar. Play the keys: the piano on the screen, the **Keytar** rows, the computer keys with **Computer Keys** on, or a MIDI keyboard.
5. Play a note or hold several keys together, and let them go where the stops should be. Each note goes on the step where you hear it, and each gets its own stop where you let it go. With **Arp** on, keys held together are one arp note and its stop, with the whole chord in it. The lowest key is the note itself and comes first.
6. Press **Stop** to end both the song and the take. The last note is kept, with its stop, even when you press **Stop** right after it. Turning **Follow** or **Write** off ends the take first, and the song plays on.

The song loops or plays through its columns as usual while you record. After a recording, the grid can show the next column; the new notes are in the one before. **Metro** below **Auto Step** can click time for you, and it is never written into the song or an export. To record a hard part slowly, click **½ Speed**. The song plays at half the tempo until you click it again. **Play ½** says that half speed is on. Exported files are always at full speed. You can also record with **Reverse** on; see [Record backwards with Reverse](#record-backwards-with-reverse).

## Record backwards with Reverse

With **Reverse** on, **Follow** works too. It writes each note on the step that you hear, and writes no **Stop note** when you let go of a key. This holds for the piano, the **Keytar** rows, the computer keys and a MIDI keyboard. Turning **Reverse** on or off during a take turns it around, and the whole take is still one **Undo** step. With **Rec. wipes** on, old notes on the rows you play are deleted from your first key on, and are not heard. See [Play backwards](playback.md#play-backwards).

### Transpose a live arpeggio

Turn on **Arp** and play a chord. Release every key before you play one key to transpose the chord. Overlapping presses can recall an older chord.

## While you record

- **The cursor follows the music** along its row. Click another row to record there. A key belongs to the row of the cursor when you press it, until you let go. A key that stays down keeps its row when other keys change.
- **With Arp off, hold several keys while you record, and each one gets a row of its own, up to four.** They begin at the row of the cursor and go on rows below it in that pattern row. A fifth key is silent until one of the four is let go. Each key gets its own stop when you let it go. With **Arp** on, keys that you hold together are recorded as one arp note on the row of the cursor. The lowest key is the note itself and comes first, and up to four keys above it become Pitch 1 to Pitch 4. A key that you add later begins a new note with the whole chord. More than five keys: the five lowest count. A key alone writes a plain note, and a melody without gaps stays a row of plain notes.
- **A melody without gaps stays on one row.** If two keys overlap for more than a tenth of a second, they count as a chord and use rows below each other, with the lowest pitch on the cursor's row.
- **The last note is kept** when you press **Stop** right after it, and it gets its stop.
- **Replaying a step replaces your note from the same take.** If the pattern comes round again and you play on one of your new notes, the new note takes its place. Old notes that were already in the song stay, unless **Rec. wipes** is on. A new note that lands exactly on an old one replaces it. With **Arp** on, a chord that you record is heard to its end, also if you switch **Follow** or **Write** off right after it; what is recorded is right.
- **Notes on the rows below are replaced where you play a chord.** The chord takes those slots, and **Undo** brings back what it replaced.
- **Velocity** sets the loudness of the next key. It does not change the notes that the cursor passes. A tap on a note still shows its loudness.
- **Paste**, **Break**, and **Stop note** work at the cursor. Tools for selected notes and the cursor, such as **Cut**, **Copy**, **Delete**, **Clone**, **Repeat**, **Select**, **Step**, the pitch buttons, **Glide**, **All**, **Set Notes**, and forward Delete, wait until the recording ends. Unavailable context bar buttons hide while the cursor follows the music, and their keys do nothing. Backspace and Shift with an arrow also wait.
- If you open another song (including in the other slot, **X** or **Y**), **Write** turns off because both slots share **Write**, while playback and **Follow** continue. Choosing **New** ends a recording and keeps the last note in the song you save.
- For control movements on the automation side, see [Record a control change](automation.md#record-a-control-change).
- After a short dropout of the sound, recorded notes can land one step beside where you heard them for about a second.

Nobody has tried chords or **Arp** notes in **Follow**, or **Rec. wipes**, by hand on Windows, with a touch screen or with a real MIDI keyboard. Nobody has tried **Rec. wipes** or **½ Speed** with arp notes. Please tell us if something does not work as you expect.

## Record over old notes with Rec. wipes

Turn on **Rec. wipes** in **Options** to play a part anew: from your first key on, the old notes on the rows that you play are deleted as the song reaches them. One **Undo** brings them back.

The rows are those of the last note or chord that you play. After a chord, the rows of all its notes are wiped until the next key, and no others. Then the next key decides again, a single note or a chord. Before the first key of a recording, nothing is wiped. Moving the cursor changes nothing until you press a key on the new row. New notes and stops stay, and other rows and pattern breaks stay as they are. With slow sound, such as over Bluetooth, RibBit can delete old notes a step or two before you hear that place. Switch **Rec. wipes** off a little earlier. See [Options](controls.md#options).

## Undo a recording

One **Undo** takes back the whole recording, and anything else that you changed by hand while it was running. If the song still plays, **Undo** also turns **Follow** off. **Write** stays on, so you can play or write notes again. If you had not recorded or changed anything yet, **Undo** only turns **Follow** off and leaves the song as it was.

[Back to the RibBit manual](../manual.md)

## Record pads

After you [set up the pads](keyboards.md#play-and-save-a-pad-setup), check the take before you save it. With **Track Lock** off, another hit on the same step uses a free track when one is available. Check for two problems with stops.

- [Replacing the second pad in a full chord](https://github.com/JoeMattie/RibBit/issues/1573) can put the stop at the cursor.
- [Releasing a pad while you hold a keyboard Arp](https://github.com/JoeMattie/RibBit/issues/1575) can leave out the stop.
