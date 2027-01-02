# RibBit manual

## Choose a version

| Where to work | What you can do | Start here |
|---|---|---|
| [Browser window](https://joemattie.github.io/RibBit/) | Recover songs X and Y locally, exchange `.rib` files with the desktop app, and export WAV or MIDI. | [Write two notes](manual/browser-window.md) · [Manage songs and connect a MIDI keyboard](manual/browser-songs.md) |
| [Classic](https://joemattie.github.io/RibBit/classic/) | Make a four-track, 16-step loop. Load a local project or open a downloaded `.ribweb` file. | [Make a loop](manual/browser-beta.md) · [Save and reopen projects](manual/browser-projects.md) |
| Desktop app | Save `.rib` songs, export files, and connect MIDI equipment. Desktop songs and Classic projects are incompatible. | [Build your first song](manual/first-song.md) |

Desktop and the browser window share a version number. Look inside the RibBit logo at the top left to check your build.

The rest of this manual covers [RibBit 0.1.84 for desktop](https://github.com/JoeMattie/RibBit/releases/tag/0.1.84). [Help](manual/controls.md#options) opens the newest manual on `main`, which may differ from your build. See [Version notes](manual/version-notes.md) for changes in each test build.

**Keep a separate copy before you save. Test 77 and earlier cannot open a song with any nonzero Offset.** Set every note’s **Offset** back to **0** to remove this requirement. See [Delay a note](manual/write-notes.md#delay-a-note).

## Start here

Start with [Build your first song](manual/first-song.md). It is a guided tutorial with checkpoints. You write a short phrase, clone a pattern, play the song, and save a `.rib` file that you can reopen and play.

Use the [context bar](manual/controls.md#editing-bar) between the grids to switch focus. The upper miniature and up arrow turn green for the Pattern Grid. The lower miniature and down arrow turn red for the Note Grid. The inactive miniature stays white. See [shortcuts](manual/shortcuts.md) for current gestures. Older pictures show some controls in earlier positions.

## What works now

- Use [Write and edit notes](manual/write-notes.md) to enter notes, set pitch, velocity, and glide, select and copy steps, transpose, rotate, and add stops or a pattern break.
- [Move, copy, and change notes](manual/copy-notes.md) covers swaps, copies, painting, and erasing.
- [Copy and arrange patterns](manual/patterns.md) explains linked repeats, independent clones, and boxes.
- Use [Play and loop a song](manual/playback.md) to start, stop, loop, jump to a pattern, change tempo and shuffle, play at **½ Speed** or backwards with **Reverse**, keep time with **Metro**, and choose a playhead style.
- Use [Record notes while the song plays](manual/recording.md) to turn on **Follow** and **Write**, press **Play**, and play along from the screen, computer keys, or a MIDI keyboard, forwards or with **Reverse**. The cursor follows the music, held keys write chords on rows below each other, **Arp** writes them as one arp note, **Rec. wipes** deletes old notes on the rows you play, and the last note is kept at **Stop**.
- Use [Automation](manual/automation.md) to turn a pattern over, add automation events with **New**, see and remove their values in the expanded detail panel, [record an EQ sweep](manual/automation.md#record-an-eq-sweep) with **Write** and **Follow**, place **Break** (**END**), and watch controls move during playback.
- Use [Play notes with the keyboard](manual/keyboards.md) to play with the piano, **Pads**, **Keytar** rows, computer keys on the lower two rows, or MIDI keys, to play a MIDI keyboard on the **Keytar** rows, and to write chords.
- Use [Choose and shape a sound](manual/sounds.md) to choose a sound from folders including **This song**, move your own sounds between your folders and rename or delete your own folders, play up to four oscillators and make a chord from one note, use the arpeggiator and arp notes, draw and keep your own waves, edit the synth controls, see the wave and envelope beside the wave choices, choose the colour of each instrument, and save, rename, or delete your own preset.
- Use [Change the colours with skins](manual/skins.md) to choose one of five skins, make a skin of your own with eight colours, save it as a file, rename or delete it, share it with other people, and turn **Instrument colour in the notes** on or off.
- [Mix tracks](manual/mixing.md) covers volume, mute, solo, routing, and presets. See the [six pedals added in test 73](manual/test-73-pedals.md) for controls and [automation](manual/automation.md#automate-the-new-pedals) for step changes and slides.
- Use [Use two songs at once](manual/two-songs.md) to keep two songs in X and Y, switch with the buttons or the key beside **]**, let one play while you work in the other, take over on the beat, copy notes between them, and keep each file and its changes separate.
- Use [Save, open, and export songs](manual/saving.md) to work in the **SONG** window and its gallery, start from `_template.rib`, set a custom default template with **Set Default**, start an untitled copy with **New from File**, move songs into folders by dragging, choose the folder for new songs, save and rename `.rib` files, use **Save new**, **Save New Version** and **Overwrite**, group versions with **Version mode**, save a song picture, export WAV, MP3 or MIDI, read integrated LUFS and sample peak after a WAV or MP3 export, and answer open or replace prompts.
- Use [Recover unsaved or missing songs](manual/recovery.md) to recover work after a crash, with the newest copy first, and to find spare copies on Windows.
- [Assign a MIDI knob to a sound slider](manual/midi-knobs.md) to control **Pan** from your keyboard.
- Use [Set up sound and MIDI keyboards](manual/sound-and-midi.md) to open **Settings** and choose the sound device and buffer, check MIDI keyboards, choose the folders for songs, exports, sounds and presets, fix dropouts, and connect MIDI keyboards.
- [Connect a local MCP client](manual/mcp.md) to inspect and edit songs on desktop.

## Reference

- [Mixer pedal displays](manual/pedal-displays.md) describes how eight pedals respond to playback.
- [Screen and controls](manual/controls.md) maps the two rows of controls, playback controls, and view switches.
- [Song window and files](manual/song-window.md) covers folders, path entry, dragging songs between folders, save rules including **Save new**, **Save New Version** and **Overwrite**, **Version mode**, export details, file locations including skins, recovery copies, and spare copies.
- [Keyboard and mouse shortcuts](manual/shortcuts.md) lists keys, the editing shortcuts and how to show them, drag modifiers, wheel actions, and keys in open windows or questions.

## Understand how RibBit works

- [Patterns and songs](manual/patterns-and-songs.md) explains how a pattern, a column, and a song fit together, and what repeats and limits mean.
- [Notes, stops, and tails](manual/notes-and-sound.md) explains what a note stores, how stops and **Length** end notes, and what the **Note Grid** shows.
- [Tracks, sounds, and mixing](manual/tracks-and-sounds.md) explains why a track is separate from an instrument, and how instrument, track, and master volumes differ.

## About this manual

- [Version notes](manual/version-notes.md) cover 0.1.84 changes, known issues, compatibility, and picture sources.
- [RibBit README](../README.md) has the short overview and download links.
