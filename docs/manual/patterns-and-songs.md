# Patterns and songs

This page explains how RibBit stores music. It covers patterns, columns, songs, repeats, and limits. For the steps to arrange a song, see [Copy and arrange patterns](patterns.md).

## Patterns

A pattern holds 4 tracks and 32 steps. Each slot holds one note, one stop, one pattern break, or nothing. A note stores its pitch, instrument, velocity, and glide setting. An arp note also stores a chord of its own. A pattern has a plain number with at least two digits, such as 00 or 27.

The **Note Grid** edits the chosen pattern. The **Pattern Grid** shows where patterns stand in the song.

## Columns and rows

At 1280 × 800, scroll all the way left to see 16 whole columns in the **Pattern Grid**. If the song has a column 17, about a quarter of it shows at the right edge. An empty drop target alone adds no such hint. As you scroll, you can see parts of columns at either edge.

A song is a row of numbered columns. Each column has four rows. The four rows play together, and each row plays one pattern on its four tracks:

| Row in the **Pattern Grid** | Tracks in the **Note Grid** |
| --- | --- |
| Top row | Tracks 1 to 4 |
| Second row | Tracks 5 to 8 |
| Third row | Tracks 9 to 12 |
| Bottom row | Tracks 13 to 16 |

So all four patterns in a column play together as 16 tracks. A row can hold an empty slot. A column with no patterns at all is removed. A song always keeps at least one pattern.

Any pattern can stand in any row and in any column. The same pattern can stand in several slots. Editing it changes it everywhere that it appears. Use **CLONE** or **REPEAT** when you want different behaviour:

- **CLONE** makes a new pattern with a new number. Changes to the clone stay separate from the original.
- **REPEAT** puts the same pattern number in another slot. Changes to either place change both.

## How a song plays

The song plays from left to right. Each column plays its four patterns together for 32 steps, or until its earliest pattern break. Then the next column plays. After the last column, playback returns to the first playable column.

Notes carry over between columns. A note keeps ringing until the next note or stop on its track, or until its sound's **Length** ends it. A pattern break in any row ends the whole column at that step.

With **Loop** off, playback visits every column. With **Loop** on and no group chosen, the column on screen repeats. With **Loop** on and a group chosen, the group repeats. The **Pattern Grid** marks the looped columns above their numbers.

When you tap a pattern or a column number while the song plays, playback moves there when the current step ends. It keeps its place in the pattern.

## Repeats, slots, and saved patterns

**DELETE** takes a pattern out of its slot. The pattern itself stays in the song. **+1** and **−1** can bring it back into a slot. A pattern that stands nowhere still keeps its notes and is saved with the song.

When a [right-drag repeat](patterns.md#drag-with-the-right-mouse-button) adds a column with no patterns, RibBit fills a row outside the selection with a silent pattern. The column keeps its place in time.

When you take out the last pattern in a column, the column disappears and the columns after it move left. The last remaining pattern of the song cannot be deleted.

## Limits

A song keeps at most 1,000 patterns, numbered 00 to 999, and at most 500 columns. At a limit, the action does nothing and RibBit says why. At 500 columns, a pattern can still go into an existing empty slot. At 1,000 patterns, **REPEAT** still works because it reuses a pattern number.

A song has one tempo and one shuffle setting. Tempo and shuffle belong to the song, not to a pattern.

## Two songs at once

RibBit can keep two songs open, in **X** and **Y**. Each has its own file, **Undo**, place in the song, and unsaved changes. The **Mixer**, effects, tempo, shuffle, [pad assignments](keyboards.md#play-and-save-a-pad-setup), and instruments belong to each song. **Options** (except **Instrument Track Lock Mode**), settings, skins, folders, **Playback Volume**, **Metro**, **½ Speed**, the playhead style, **Computer Keys**, **Write**, **Keytar**, the octave, root, scale, the **Note Grid** selection box and cursor, and any open panel are shared. See [Use two songs at once](two-songs.md).

## What is saved

The `.rib` song file stores the patterns with their notes, stops, breaks, automation notes and arp note chords, the column order, the instruments including the colour chosen for each number, each sound's oscillators, arpeggiator settings and drawn waves, the sounds saved in the song under **This song**, the shared effects and what each track sends, the eight effect places of each four-track group, custom pad assignments, the song settings, whether **Instrument Track Lock Mode** is on, and the track volumes, mute states, and solo states. It does not store the pattern chip colours, note tails, the chosen skin or the app's settings. RibBit draws the chips and tails from the notes, sounds and skin each time. Each version of a song is a file of its own; **Version mode** only groups the files.

[Back to the RibBit manual](../manual.md)
