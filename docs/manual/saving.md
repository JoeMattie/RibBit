# Save, open, and export songs

Songs are `.rib` files. Use the **SONG** window to open or save them and to export audio. For every rule about the **SONG** window and file locations, see [Song window and files](song-window.md).

## Open a song

1. Click **Song** at the top left, or press Ctrl+O. On a Mac, press Cmd+O.
2. Go to the folder that holds the song. Double-click a folder to enter it, use the arrow beside the path to go up, or type a path and press Return.
3. Click the song, then click **Open**, press Return, or double-click the song.

A click only chooses. **Open** or a double-click opens the song and closes the **SONG** window. The **Pattern Grid** and **Note Grid** then show the song. If the song does not open, or you press **Cancel**, the window stays and the current song stays open.

A song file dropped on the window or on the app also opens. While a song is opening, the last one chosen wins.

![The SONG window from 0.1.0-test.49 over the RibBit main window. On the left are the title Pond at midnight, an empty author field, the buttons New, Save, Save as, Export project file, and Export WAV or MP3, and a square picture of the song made of pattern chips. On the right, the path shows /Users/Shared/Tester/Documents/RibBit/Songs, with folders Band and Loops, then songs Pond at midnight, Night bus, and First light, newest first. Pond at midnight is chosen in green and says Open now. Open and Delete are grey for it, and Cancel is beside Open. Behind the window, pattern 03 is chosen in the bottom row of column 5.](../images/song-window.png)

The open song says "Open now" in the list, also under another name that links to it. **Open** and **Delete** are grey for it. Opening the open song again no longer returns to its last saved state.

## Start a new song

1. Click **Song**, then click **New**. Press Ctrl+N, or Cmd+N on a Mac, from the main page.
2. If the current song has unsaved changes, answer **Save changes?** with **Save**, **Don't save**, or **Cancel**.

A new song has one column with four empty patterns, one instrument with the starting sound, 120 beats per minute, no shuffle, and track faders at 60%. **New** stops playback.

## Save a song

1. Click **Save** at the top left, click **Save** in the **SONG** window, or press Ctrl+S. On a Mac, press Cmd+S.
2. The first time, choose a place and a name. RibBit suggests the song title.
3. For later saves, RibBit writes over the song's own file without asking.

A dot beside the song title means there are unsaved changes. Undoing back to the saved song removes the dot if that state is still in the file. Saving does not interrupt playback. **Save** and Ctrl+S always save the open song into its own file, even when another song is chosen in the list.

If another program changed the file since you opened or saved it, **Save** asks before replacing it. If the file is read-only, **Save** becomes **Save as**. If the file is gone, **Save** writes it again.

### Save as

1. Click **Save as** in the **SONG** window, or press Ctrl+Shift+S. On a Mac, press Cmd+Shift+S.
2. Choose a new name and place.
3. RibBit saves the song there and continues in the new file.

Save as under another name makes no copy of the old file, and the old file stays under its own name. After you save under a name that replaces an old 8-track song file, RibBit first keeps a copy of the old file beside it, named such as `Night loop (8 tracks).rib`, and says where. If that copy cannot be made, the save stops and the old file stays as it was. A song saved with this version cannot be opened by test 30 or older.

If you press **Save** while a **Save as** is still being written, it waits for the Save as and goes into the new file with your newest changes. If the Save as fails, RibBit says so, the old file stays as it was, and the changes stay unsaved in the open song. If the drive goes away during a Save as so that the new file is not there in the end, RibBit says so and offers to try again. If **Keep trying** does not finish even after the drive is back, wait until RibBit says the song was not saved, then press **Try again**.

## Export a copy or audio

### Export project file

Click **Export project file** in the **SONG** window. RibBit writes a copy of the song as an ordinary `.rib` file that you can send to someone. You keep working in your own file, and the unsaved dot stays as it was. Test 30 or older cannot open a project file exported with this version.

### Export WAV or MP3

1. Click **Export WAV or MP3** in the **SONG** window.
2. Choose WAV with 16 or 24 bits, or MP3 in High, Medium, or Small file quality. MP3 is about 2.4, 1.4, or 1 MB per minute, against 10.6 MB per minute for 16-bit WAV.
3. Choose whether the last sounds fade out or the file stops exactly at the last step. For a loop, choose WAV and stop exactly at the last step, because an MP3 begins with a very short silence.
4. Choose the name and place.
5. Wait for the progress box. Click **Cancel** or press Escape to stop; no file is left behind.
6. Click **Show in folder** when the export finishes.

RibBit remembers your export choices, also after a restart. WAV and MP3 each keep their own quality. MP3 works on Windows with the encoder that comes with it. On a Mac so far, RibBit cannot make MP3 files yet, so MP3 is greyed out and the window says why. On Windows N editions, such as Windows 10 Pro N, MP3 is greyed out because the edition has no MP3 encoder. RibBit says so, and a button opens Microsoft's page about the Media Feature Pack. While MP3 is greyed out, an export leaves the remembered kind alone, so the window begins with MP3 again once an encoder is available.

Playback stops when an export starts. The exported file uses the track faders, **MUTE**, **SOLO**, instrument volume and pan, and the master volume. It names the tracks left out because of **MUTE** or **SOLO**. RibBit refuses an export before showing choices when the song has no notes, when every track with notes is muted or silent because of **SOLO**, when notes have no instrument, or when the master volume is at 0 or every track with notes has volume at 0. A song that renders silent for another reason, such as an instrument's own volume at 0, is refused after the name is asked. The unsaved dot does not change.

## Song picture

The **SONG** window shows the open song as a square picture under its buttons, in place of the old comment field. The picture shows every column of the song as a grid of pattern chips, arranged to fill a square. It updates as the song changes and keeps the last picture until the new one is ready. Changing the title or author does not redraw it. The picture is not saved and is not an undo step.

Comments that songs already have stay in their files, but the window does not show them.

[Back to the RibBit manual](../manual.md)
