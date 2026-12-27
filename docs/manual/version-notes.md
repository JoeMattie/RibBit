# Version notes and test 48 differences

This manual describes `main`, the current main branch. The newest test release is [RibBit 0.1.0-test.48](https://github.com/JoeMattie/RibBit/releases/tag/0.1.0-test.48). This page collects the differences between test 48 and `main`, the older test-build changes that used to sit in the main manual text, and the sources of the pictures.

## Save during Save as

In test 48, after **Save as** on a slow drive, do not save again until the message starts with "Saved" and the new name, such as "Saved Night bus.rib". If you save again too soon, the second save can go into the old file.

On `main`, a **Save** pressed during a **Save as** waits for the Save as to finish and goes into the new file. If the Save as fails, the old file stays as it was, the changes stay unsaved, and RibBit says so. The same waiting applies when **Save** is chosen in the question at **New**, **Open**, or closing the app while a **Save as** is still running. This matters especially after a recovery, because the first save of a recovered song uses Save as. See [Save, open, and export songs](saving.md) and [Recover unsaved or missing songs](recovery.md).

## Differences between test 48 and main

These behaviours are on `main` and not in test 48.

- **Clone beside the original**: while **Clone** waits in the **Note Grid**, an arrow key places the copy beside the original in that direction. A held arrow key counts once. See [Clone a selection with Clone](copy-notes.md#clone-a-selection-with-clone).
- **Backspace and undo**: **Backspace** erases the step to the left of the selection on its tracks and moves the selection there. Undo covers 200 song changes instead of 100. The slot frame flashes red briefly after **Backspace**, **Delete**, or **Clear** erases something. See [Erase with Backspace on main](copy-notes.md#erase-with-backspace-on-main).
- **Double-click stop**: double-click an empty slot in the **Note Grid** to place a stop there. See [Place a stop with a double click on main](copy-notes.md#place-a-stop-with-a-double-click-on-main).
- **Stop into note**: right-drag up or down on a stop to turn it into a note of the current instrument and velocity, starting from the nearest earlier note on its track or C-2. See [Turn a stop into a note on main](copy-notes.md#turn-a-stop-into-a-note-on-main).
- **Chord selection and velocity**: when a played chord ends, the selection fits the chord. **Stop note** ends the whole chord, and pitch buttons, **Copy**, **Cut**, and **Delete** act on all of it. **Velocity** changes no longer end a held chord, and Undo or Redo of a velocity or no-note change keeps the chord going. While a chord is held, **Velocity** follows Undo and Redo only when they change the note at the cursor. In test 48, a change of **Velocity** while a key was down ended the chord, and so did Undo or Redo of it. In test 48, with **Auto step** on, undoing a turned control during a MIDI chord made **Velocity** jump to the hardest hit of the lowest key, and the next on-screen key got that velocity. See [Hold several keys and write chords](keyboards.md#hold-several-keys-and-write-chords).
- **MIDI keyboards**: a keyboard plugged in while RibBit runs works at once, without restarting. An unplugged keyboard is named as no longer connected until it returns. **Sound settings** has a field beside **Buffer** that names each MIDI keyboard RibBit hears, including one it cannot use and one that was unplugged. In test 48, connect a MIDI keyboard before start, and test 48 has no keyboard names field. See [Set up sound and MIDI keyboards](sound-and-midi.md#test-48-and-current-main).
- **Column numbers**: drag a column number with the middle button to clone the column, drag it right with the right button to repeat it, or drag it left with the right button to select a group. Turn the mouse wheel over column numbers to choose the previous or next column. See [Copy and arrange patterns](patterns.md#copy-and-move-columns-by-their-numbers).
- **Ctrl and Shift during a pattern drag**: while dragging a pattern in the **Pattern Grid**, Ctrl clones and Shift repeats. The keys held when you release decide, and if both are held, the last pressed decides. See [Copy, move, and swap patterns by dragging](patterns.md#copy-move-and-swap-patterns-by-dragging).
- **Dropped column in view**: a column dropped in the **Pattern Grid** comes into view as a whole, also when it is the playing column.
- **Wave display and Width pictures**: the Synth panel has a display beside the waves showing one cycle of the chosen wave at its **Width**. The wave button pictures follow **Width** for every wave that has Width. A width stored for a wave that does not use it is ignored without a message or new-name prompt. In test 48, there is no display, only the **Pulse** picture follows Width, and old wave file compatibility follows the rules under [Old waves and files](sounds.md#old-waves-and-files).
- **Song picture**: the **SONG** window shows a square picture of the open song under its buttons, in place of the comment field. Old comments stay in files but are not shown. Test 48 shows the comment field and has no song picture. See [Song picture on main](saving.md#song-picture-on-main).

## Older test builds

These changes affect test 48 and earlier builds and are kept here for readers using an older build.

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

The main window, **Mixer**, **Keytar**, **Clone** waiting, and **SONG** window pictures are from the packaged app for `0.1.0-test.48`, commit `93ede315ac8fc5b5b6a627fe2e4a9c363f0bd247`, with its window hidden and its sound off, using a temporary home folder and made-up songs, so no real songs or settings were shared. Each full window picture shows the title bar with the version. The close-up is a crop of the main window picture at the first 16 steps across all 16 tracks.

The song is the test song Pond at midnight, made with the app's built-in sounds, with 16 columns that hold patterns. The full window pictures show 18 whole numbered columns and part of the next, and pattern 03 in the bottom row of column 5 is chosen. In the **Mixer** picture the **Mixer** is open, **MUTE** is on tracks 2 and 7, and **SOLO** is on tracks 5 and 7. The test song's track faders are set to 80%; new songs start at 60%. The **Keytar** picture uses the same app, song, and pattern, taken the same way with **Keytar** on, **Root** D, and **Scale or chord** Minor. The **Clone** waiting picture uses the same app, song, and pattern, with the note at track 13, step 1 selected and the copy on the pointer at track 6, step 9. The **SONG** window picture uses the same app, with Pond at midnight open, that row chosen, and made-up folders Band and Loops and songs Night bus and First light beside it.

[Back to the RibBit manual](../manual.md)
