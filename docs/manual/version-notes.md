# Version notes and test 49 changes

This manual describes the released build, [RibBit 0.1.0-test.49](https://github.com/JoeMattie/RibBit/releases/tag/0.1.0-test.49). This page collects what changed in test 49, notes for older test builds, and the sources of the pictures.

## Changes in test 49

- **Column numbers and pattern drags:** drag a column number with the middle button to clone it, drag it right with the right button to repeat it, or drag it left with the right button to select a group. While dragging a pattern, Ctrl clones and Shift repeats. The keys held when you release decide. See [Copy and arrange patterns](patterns.md#copy-move-and-swap-patterns-by-dragging) and [Copy and move columns by their numbers](patterns.md#copy-and-move-columns-by-their-numbers).
- **Mouse wheel over column numbers:** turn the wheel over the numbers to choose a column. During playback the music follows when the wheel rests. See [Scroll the Pattern Grid](patterns.md#scroll-the-pattern-grid).
- **Stops and notes with the mouse:** double-click an empty slot in the **Note Grid** to place a stop. Right-drag up or down on a stop to turn it into a note. See [Move, copy, and change notes](copy-notes.md#place-a-stop-with-a-double-click) and [Turn a stop into a note](copy-notes.md#turn-a-stop-into-a-note).
- **Clone beside the original:** while **Clone** waits in the **Note Grid**, an arrow key places the copy beside the original in that direction. A held arrow key counts once. See [Clone a selection with Clone](copy-notes.md#clone-a-selection-with-clone).
- **Chord selection and velocity:** after you play a chord with **Write** on, the selection is as tall as the chord. **Stop note** ends the whole chord, and pitch buttons, **Copy**, **Cut**, and **Delete** act on all of it. **Velocity** changes no longer end a held chord, and Undo or Redo of a velocity or no-note change keeps the chord going. See [Hold several keys and write chords](keyboards.md#hold-several-keys-and-write-chords).
- **MIDI keyboards:** a keyboard plugged in while RibBit runs works at once, without restarting. An unplugged keyboard is named as no longer connected until it returns. **Sound settings** has a field beside **Buffer** that names each MIDI keyboard RibBit hears, including one it cannot use and one that was unplugged. See [Set up sound and MIDI keyboards](sound-and-midi.md).
- **Song picture:** the **SONG** window shows a square picture of the open song under its buttons, in place of the comment field. Old comments stay in files but are not shown. See [Song picture](saving.md#song-picture).
- **Save during Save as:** a **Save** pressed while a **Save as** is still being written waits for it and goes into the new file with the newest changes. If the Save as fails, the old file stays as it was and the changes stay unsaved. See [Save, open, and export songs](saving.md#save-as).
- **Undo:** Undo now covers the last 200 song changes instead of 100. See [Undo and Redo](write-notes.md#undo-and-redo).
- **Fixed:** a column dropped in the **Pattern Grid** comes into view as a whole, also when it is the playing column. A drive that goes away during a **Save as** now has a message and offers to try again.

## Older test builds

These changes affect test 48 and earlier builds and are kept here for readers using an older build.

- **Test 48:** after **Save as** on a slow drive, wait for the message that starts with "Saved" and the new name before saving again; a quick second save could go into the old file.
- **Test 22 and earlier**: each release folder had the version in its name, so it stays beside newer release folders.
- **Test 47 and earlier**: the **SONG** window had an old list with the songs of all folders and **Open other**, and **Delete** could delete the open song. Only **Pulse** had **Width**. The title bar showed only RibBit and no version. Choosing a sound while the song played was silent in test 46 and earlier.
- **Test 46 and earlier**: **MUTE**, **SOLO**, and **Velocity** did nothing while **Clone** or **Select** waited, although they were not grey. Changing **Volume**, **Tempo**, **Shuffle %**, a fader, **MUTE**, or **SOLO** ended a held chord, and so did Undo or Redo of such a change. The **Pattern Grid** could jump to the chosen column when you removed or moved another column or wrote a note into an empty row. Choosing a sound while the song played was always silent.
- **Test 45 and earlier**: the **Pattern Grid** slid on by itself until the columns fit. There was no **Volume** in the upper control row, only **Master** in the **Mixer**. Undo or Redo of a synth turn while a chord was held ended the chord.
- **Test 44 and earlier**: **Shuffle %** was in the upper control row, **Tempo** in the lower row, and **Cut**, **Copy**, and **Paste** were at the left end of the lower row.
- **Tests 26 to 44**: the button grid had three rows, without **Clone**, **Clone →**, and **Select**, and **Rotate** was in the lower row of controls.
- **Test 30 and older**: cannot open a song saved with this version or a project file exported with this version. They can still open the old-file copy kept when an 8-track song file is replaced, such as `Night loop (8 tracks).rib`.
- **Tests 45 to 47 and wave widths**: only **Pulse** had Width in test 47 and earlier. Tests 45 to 47 can open a song or sound with Width on another wave, but they say it came from a newer version, play that wave at 50%, and ask for a new name when you save. They keep Width in the file, so test 48 opens it with Width again. If you choose another wave for such a sound in tests 44 to 47 and save, those versions still say the song is newer. Test 48 opens it without a message. Versions before 0.1.0-test.44 warn about any Width other than the four old pulse widths, play the nearest old wave, and ask for a new name at the first Save.
- **Test 34 and earlier**: **Keytar** was called **Two rows**.

## Picture sources

The main window and **SONG** window pictures are from the packaged app for `0.1.0-test.49`, commit `e1f4cce829fdc3874c3927c6717792f21c63e8a8`, with its window hidden and its sound off, using a temporary home folder and invented songs, so no real songs or settings were shared. Each full window picture shows the title bar with the version.

The **Mixer**, **Keytar**, **Clone** waiting, and close-up pictures remain from the packaged app for `0.1.0-test.48`, commit `93ede315ac8fc5b5b6a627fe2e4a9c363f0bd247`, taken the same way. The close-up is a crop of that test 48 main window picture at the first 16 steps across all 16 tracks.

The song is the test song Pond at midnight, made with the app's built-in sounds, with 16 columns that hold patterns. The full window pictures show 18 whole numbered columns and part of the next, and pattern 03 in the bottom row of column 5 is chosen. In the **Mixer** picture the **Mixer** is open, **MUTE** is on tracks 2 and 7, and **SOLO** is on tracks 5 and 7. The test song's track faders are set to 80%; new songs start at 60%. The **Keytar** picture uses the same app, song, and pattern, taken the same way with **Keytar** on, **Root** D, and **Scale or chord** Minor. The **Clone** waiting picture uses the same app, song, and pattern, with the note at track 13, step 1 selected and the copy on the pointer at track 6, step 9. The **SONG** window picture uses the same app, with Pond at midnight open, that row chosen, the song picture under the buttons, and made-up folders Band and Loops and songs Night bus and First light beside it.

[Back to the RibBit manual](../manual.md)
