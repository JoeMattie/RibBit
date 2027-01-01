# Songs and sounds on the disk

This library writes and reads our files, and keeps a person's work safe while that happens. It knows nothing about the screen or the synth: the app passes in the list of controls. The rules are in [docs/spec/saving-and-export.md](../docs/spec/saving-and-export.md).

Test 79 keeps the file formats from test 78. It writes the lowest version the song needs. For formats 34 to 36, the highest requirement sets both the format and the oldest reader. Group FX 5 to FX 8 or their automation require 34. Custom pad assignments require 35, even with Track Lock on. Any nonzero note offset requires 36. Saved sounds still use up to version 8. The writer omits `offset24` for notes with no delay. See [song file versions](../docs/spec/saving-and-export.md#versions-of-the-files).

Test 74 keeps [MIDI knob assignments](../docs/manual/midi-knobs.md) in local settings. Song and sound files omit them.

The [pedal displays](../docs/manual/pedal-displays.md) in test 75 add no song or sound settings. Test 74 can open songs saved in test 75.

Test 76 keeps the test 75 formats. The context bar, grid gestures, and automation recording add no fields.

Tests 73 to 76 write version 33 for [six new effects](../docs/spec/saving-and-export.md#version-33-effects) or their automation. Test 72 and older skip unknown parts and ask for a new name on save. A song without these additions keeps the lowest version its contents need. Test 72 introduced version 32 for a song or effect preset with a **Dolphin Jumper** (Pumper) `custom_curve`. Own sounds stay at version 8. See [file versions](../docs/spec/saving-and-export.md#versions-of-the-files).

| Folder | Holds |
|---|---|
| `format/` | The text of a song or a sound, and what to do about newer and damaged files. Start with `SongText.h` and `SoundText.h`. |
| `storage/` | Everything that touches files. |

## Which part to use

| To | Use |
|---|---|
| Save and open the song in the window, write recovery copies, and show the dot for unsaved changes | `SongKeeper.h` |
| Save an export or any other file | `FileSaver.h` |
| List, save, rename and delete a person's own sounds | `OwnSounds.h` |
| List songs | `SongFile.h` |
| Show what is in a folder, without waiting for its drive | `FolderReader.h` |
| Make a file name from a title, or check one that a person types | `FileNames.h` |

Below these are `SafeSave`, which holds the steps of one save, `RecoveryFolder` for the recovery copies, `OldSongCopy`, which keeps a song with 8 tracks, or one from before Instrument Track Lock Mode, before a save replaces it, and `Disk`, the only part that calls the system. Tests put a `FakeDisk` in its place that fails or stops the app at any call.

## Longer tests

The tests take these from the environment:

| Name | What it does |
|---|---|
| `ICONSEQUENCE_DAMAGE_SECONDS`, `ICONSEQUENCE_DAMAGE_START` | How long to try damaged files, and which ones |
| `ICONSEQUENCE_KILLED_RUNS`, `ICONSEQUENCE_KILLED_FIRST` | How many random runs are killed instead of 200, and the first of them. Try many thousands after a change to the storage. |
| `ICONSEQUENCE_PROGRESS=1` | Writes the name and the time of each test case, and the number of each random run before it starts, as Windows always does |
| `ICONSEQUENCE_CRASH_SPEED=1` | Kills a real process after the real 11 seconds |
| `ICONSEQUENCE_CRASH_RUNS` | How many times a real process is killed while it saves. Without it, 40 times or for 12 seconds. |
| `ICONSEQUENCE_EXFAT_FOLDER` | A folder on a drive that cannot rename safely. Without it, that test does nothing. |

The tests that kill a real process take long, so `ctest` runs them on their own as `songfile_tests_crash`. By hand, `songfile_tests` leaves them out. To run only them, add `--no-skip -tc="crash:*"`.

On a Mac, a small disk image gives such a drive:

```sh
hdiutil create -size 8m -fs ExFAT -volname SMALL small.dmg
hdiutil attach -nobrowse -mountpoint small small.dmg
ICONSEQUENCE_EXFAT_FOLDER="$PWD/small" build/dev/songfile/songfile_tests -tc="*cannot rename safely"
hdiutil detach small
```
