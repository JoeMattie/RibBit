# Use two songs at once

RibBit can keep two songs open, one in **A** and one in **B**. Use the buttons **A** and **B** beside **Save**, or press the key beside **]** (the `\` key on most keyboards), to change which song is in view. **B** starts as a new, empty song. Each song keeps its own file, its own **Undo**, and its own place in the song.

## Switch between the two songs

Click **A** or **B** at the top left, or press the `\` key. The song in view is outlined in green. A small triangle on **A** or **B** shows which song plays, and a dot shows changes that are not saved.

![The RibBit main window from 0.1.0-test.60 with two songs open. At the top left, Song and Save are narrower, with A and B beside them; the triangle on A shows that A is playing in the background, and B is in view on the page. The Note Grid shows the invented song Night bus in B, and Play in the left shelf is stopped for B.](../images/two-songs.png)

The `\` key works wherever the **A** and **B** buttons can be pressed, including with the **Mixer**, the **Edit** panel, or the **SONG** window open, and while **Computer** is on. While you type in a field, it types `\`. It also does nothing while a drag is in progress, with Ctrl, Alt, or Cmd held, or when it is the second `\` key left of `Z`. A held key switches once. The key guide shows the sign of this key once, on the letter that is not in view, and covers neither the triangle nor the dot.

Switching ends any held button or key, **Clone** or **Select** that is waiting, **Record**, and an armed automation note. The music goes on.

## Play one song while you work in the other

Only one song plays at a time. Press **Play** in the song in view to start it. When you switch to the other song, the music keeps playing in the background while you edit or open another song there. The playhead line moves over the pattern in view at the step that is heard.

Press **Play** in the other song to take over on the beat. The step that is heard ends, and the new song starts at the next step in time, at its own tempo. A late press brings the new song in one step later, still on the beat. If the other song has nothing to play, the first song continues. Press **Play** again before the step ends to take the takeover back. To stop the song in the background without starting the other, switch back to it and press **Stop**.

Edits in one song never change the sound of the other. **Metro** and **½ Speed** count for the song that plays. **From start** counts only when no song plays.

## Open and save in the two songs

Each song has its own file and its own unsaved changes. Open a song in **B** from the **SONG** window, or drop a song file on the window while **B** is in view. A file cannot be open in both **A** and **B** at the same time, by any way: the **SONG** window, a double-click, a drop, recovery after a crash, another path, or another spelling of its name. RibBit says where the song is open and offers **Show A** or **Show B** beside **OK**.

The file that is open in the other song is safe. **Save as**, **Save new**, **Overwrite**, **Save New Version**, **Rename**, **Export project file**, moving, and deleting cannot write over, move, or delete it. RibBit says where it is open. In **Version mode**, two versions of a song are different files, so both can be open. When several songs are renamed, moved, or deleted together, the one open in the other song is left out and the message names it.

When RibBit closes, it asks about both songs. After a crash, recovery covers both songs and each returns to its own place. Unsaved work whose file is open in the other song comes back without a file, and **Save** asks for a new name. After a normal close, RibBit starts with one song.

## Copy notes between the songs

**All**, **Copy**, and **Paste** carry the notes and automation notes of all 16 tracks of a column from one song to the other. Select a column or work with **All** in one song, press **Copy**, switch songs, and press **Paste**. The first paste lands where the copy was taken until you move the cursor or the selection. **Paste** makes any patterns that are missing in the other song. A group of columns stays in its own song, so its copy is forgotten as soon as you switch; both group paste buttons are grey then. If another song opens in **A** after you have copied columns there, **Paste** in **B** now says that nothing is copied yet. Before, it still said that they wait in **A**. It is the same the other way round.

If the notes use an instrument number that has no sound in the other song, the notes are pasted but remain silent. A short message names the instrument numbers. They become audible when that song has a sound with those numbers.

## What is shared and what belongs to each song

| Shared by both songs | Kept by each song |
| --- | --- |
| Options, except **Instrument Track Lock Mode** | **Instrument Track Lock Mode** |
| Playhead style, **Metro**, **½ Speed**, and listening **Volume** | Tempo and **Shuffle %** |
| **Computer**, **Write**, **Keytar**, the octave, root, and scale | Instruments and the current instrument |
| Drag choice, the selection box and cursor in the **Note Grid**, and the playhead | The **Mixer**, **Master**, **MUTE**, **SOLO**, and effects |
| Settings, skins, and folders | The column on screen, the **Pattern Grid** selection, **GROUP**, and **Loop** |
| MIDI keyboard settings | Front or back of the pattern, and **Undo** |
| An open panel shows the other song's values | The file and its unsaved changes |

Own sounds and own waves are shared. A tap, key, or preview belongs to the song in view. A song file dropped on the window or opened from outside belongs to the song in view.

The **A** and **B** buttons are small for a finger, and **Save** is beside them. Look at which one you touch.

See [Save, open, and export songs](saving.md), [Recover unsaved or missing songs](recovery.md), and [Move, copy, and change notes](copy-notes.md#copy-notes-to-the-other-song).

[Back to the RibBit manual](../manual.md)
