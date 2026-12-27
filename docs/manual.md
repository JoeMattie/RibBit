# RibBit manual

RibBit is a pattern sequencer with a built-in synthesizer for Windows and Mac. This manual is organised by what you want to do. If RibBit is new to you, start with the tutorial. If you already have a song open, choose a task below.

This manual describes `main`, the current main branch. The newest test release is [RibBit 0.1.0-test.48](https://github.com/JoeMattie/RibBit/releases/tag/0.1.0-test.48). Where `main` behaves differently from test 48, the relevant page says so. [Version notes](manual/version-notes.md) collect those differences and the changes in older test builds.

> **In test 48, wait after Save as on a slow drive.** Do not save again until the message starts with "Saved" and the new name, such as "Saved Night bus.rib". If you save again too soon, the second save can go into the old file. On `main`, a Save during a Save as waits for the Save as to finish and goes into the new file. If the Save as fails, the old file stays as it was. See [Save, open, and export songs](manual/saving.md).

## Start here

Start with [Build your first song](manual/first-song.md). It is a guided tutorial with checkpoints. You write a short phrase, clone a pattern, play the song, and save a `.rib` file that you can reopen and play.

## What works now

- Use [Write and edit notes](manual/write-notes.md) to enter notes, set pitch, velocity, and glide, select and copy steps, transpose, rotate, and add stops or a pattern break.
- Use [Move, copy, and change notes](manual/copy-notes.md) to drag notes, clone selections, change pitch, erase slots, and turn a stop into a note.
- Use [Copy and arrange patterns](manual/patterns.md) to copy, clone, repeat, move, group, and delete patterns and columns in the **Pattern Grid**.
- Use [Play and loop a song](manual/playback.md) to start, stop, loop, jump to a pattern, change tempo and shuffle, and choose a playhead style.
- Use [Play notes with the keyboard](manual/keyboards.md) to play with the piano, **Keytar** rows, computer keys, or MIDI keys, and to write chords.
- Use [Choose and shape a sound](manual/sounds.md) to choose a built-in sound, edit the synth controls, and save, rename, or delete your own preset.
- Use [Mix tracks](manual/mixing.md) to set track and master volume, and to use **MUTE** and **SOLO**.
- Use [Save, open, and export songs](manual/saving.md) to work in the **SONG** window, save `.rib` files, export WAV or MP3, and answer replace prompts.
- Use [Recover unsaved or missing songs](manual/recovery.md) to recover work after a crash, and to find spare copies on Windows.
- Use [Set up sound and MIDI keyboards](manual/sound-and-midi.md) to choose the audio device and buffer, fix dropouts, and connect MIDI keyboards.

## Reference

- [Screen and controls](manual/controls.md) lists every area of the main window, the button grid, the **Options** switches, the **Mixer**, the Synth panel, **Sound settings**, and **About**.
- [Song window and files](manual/song-window.md) covers folders, path entry, save rules, export details, file locations, recovery copies, and spare copies.
- [Keyboard and mouse shortcuts](manual/shortcuts.md) lists keys, drag modifiers, wheel actions, and keys in open windows or questions.

## Understand how RibBit works

- [Patterns and songs](manual/patterns-and-songs.md) explains how a pattern, a column, and a song fit together, and what repeats and limits mean.
- [Notes, stops, and tails](manual/notes-and-sound.md) explains what a note stores, how stops and **Length** end notes, and what the **Note Grid** shows.
- [Tracks, sounds, and mixing](manual/tracks-and-sounds.md) explains why a track is separate from an instrument, and how instrument, track, and master volumes differ.

## About this manual

- [Version notes and test 48 differences](manual/version-notes.md) lists what changed between test 48 and `main`, older test build differences, and picture sources.
- [RibBit README](../README.md) has the short overview and download links.
