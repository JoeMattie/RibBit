# Saving, the project file and song export

This is part of the [iConsequence feature spec](feature-spec.md). It covers saving and opening songs, our own project file, and exporting a song as MP3, WAV or MIDI. All of it is for the **first version**, unless a line says Later.

**Status:** ready to build from. Everything about our own app is a **Proposal**, except one thing Louie has **Decided**: there are no samples, so a song never contains sound recordings. The [questions for Louie](#questions-for-louie) each have a suggested answer, and the spec already uses it.

## In short

- **Saving:** one song is one ordinary file. Save writes over it safely, and a crash loses at most about 10 seconds of work.
- **Project file:** the saved song *is* the project file. It holds the whole song, including every synth setting, so somebody else hears the same thing.
- **MP3 and WAV:** the whole song, sounding as it does in the app. The last sounds fade out, and a setting cuts them off instead.
- **MIDI:** a separate track for each row and instrument, with notes placed exactly where the song plays them. The synth sound cannot be included.

## How to read this

The labels, and the Keep / change / skip column for Louie, are those of the [feature spec](feature-spec.md#how-to-read-this). Two additions:

- **Observed** here means seen by the worker who drove iSequence for the feature spec, or measured in the files exported then. iSequence was not opened again for this document.
- **Read** also covers the official documentation of other programs, always with a link.

Steps are counted 1 to 32 and tracks 1 to 8. In the MIDI part, "row" means one of the grid's 8 tracks, because a MIDI file has tracks of its own.

---

# 1. Save and load

## What iSequence does

| Feature | What it does | Evidence | Keep / change / skip |
|---|---|---|---|
| Where it is | One SONG window holds everything: title, author, comment, Save, New song, Import, Export, and the list of saved songs. | Observed | |
| Save | Type a title, and an author and comment if you like, then press Save. The song goes into the app's own list. | Observed (the fields and button); Read, [manual, p. 53][m53] | |
| Save as | There is no separate button. | Observed | |
| Load | Tap a song in the list. | Read, [manual, p. 53][m53] | |
| New song | Asks you to confirm with Yes. | Read, [manual, p. 13][m13] | |
| Empty song | A message says that the song is empty. We did not note which button brought it up. | Observed | |
| After a crash | The saved songs were still in the list. | Observed once | |
| Unsaved changes, saving over a song with the same title, automatic saving | The manual does not mention them, and we have not tried them. | Not known | |
| Its own project file (HSQ) | The manual and App Store page offer it for export, and the App Store page for import. The app has no such export button, and Import crashed. | Read, [manual, p. 53][m53] and [App Store][as]; Observed; **Possible bugs B9 and B10** in the [feature spec](feature-spec.md#possible-bugs) | |

## Ours: save and load

Everything in this section is **Proposal**, for the first version.

### The SONG window

Like iSequence, one SONG window holds title, author, comment, all the buttons and a list of songs. The list shows the songs in the Songs folder, newest first. **Open other** opens a song from anywhere else.

| Action | What ours does |
|---|---|
| New (Ctrl+N) | Starts a song with one empty pattern, one instrument with the synth's starting sound, 120 BPM and no shuffle. |
| Open (Ctrl+O) | Opens a song from the list, from the system's file window, or by dropping the file on the app. |
| Save (Ctrl+S) | The first time, it asks for a name and place and suggests the title. After that it saves over the same file without asking. |
| Save as (Ctrl+Shift+S) | Asks for a new name. From then on you work in the new file. |
| Export project file | Writes a copy to send to someone. You keep working in your own file. The copy is an ordinary song file. |
| Delete, in the list | Asks first, then moves the file to the Recycle Bin. |

On a Mac the shortcuts use Cmd. There is no separate Import button for songs, because Open does the job.

### Rules

| Topic | What ours does |
|---|---|
| Where songs go | `iConsequence\Songs` in the user's Documents folder. Exports start in `iConsequence\Exports`. Both are made when first needed. Ask the system where Documents is, because it can be moved. The app remembers the last folder used for each kind of file. |
| Title and file name | Two separate things. The title is stored in the song. It only suggests the first file name. |
| Unsaved changes | A dot next to the title. Undoing back to the saved state removes it. |
| What counts as a change | Everything stored in the project file. Moving the cursor, playing, or changing an app setting does not count. |
| New, Open or closing the app with unsaved changes | "Save changes to *title*?" with **Save**, **Don't save** and **Cancel**. If saving fails, the song stays open. |
| Choosing a name that exists | The system's save window asks before replacing it. |
| The file changed on disk since it was opened | Save says so and offers **Save as** or **Replace**. This protects a song edited in two places. |
| The file is read-only or gone | Read-only: Save becomes Save as. Gone: Save writes it again. |
| Empty song | May be saved, because its sounds can be worth keeping. |
| While playing | Save does not interrupt playback. New and Open stop it. |
| Opening fails | The song that was open stays open and unchanged. |

### Writing a file safely

Used for songs and for every export:

1. Write to a temporary file in the same folder.
2. For a song, read it back and check that it matches what was written.
3. Swap it with the old file in one move. JUCE's [TemporaryFile](https://github.com/juce-framework/JUCE/blob/master/modules/juce_core/files/juce_TemporaryFile.h) does this.
4. If any step fails, delete the temporary file, leave the old file alone and tell the user.

So a crash or a full disk never leaves half a song. File work never runs on the sound thread. It works from a copy of the song, so editing can continue.

### After a crash

| Topic | What ours does |
|---|---|
| Recovery copy | Within 10 seconds of a change, the app writes a copy of the song in the background. It never touches the user's own file. |
| Where | The app's private data folder on this computer: `%LOCALAPPDATA%\iConsequence\Recovery` on Windows. |
| What | An ordinary song file, plus a small note with the original location and time. The note stays on this computer and is never part of a song. |
| When it goes | After a successful save, or when the user chooses Don't save. |
| Next start | If a copy is left over, the app shows its title and time, with **Recover**, **Delete** and **Later**. Later keeps it and asks again next time. |
| After Recover | The song opens with the unsaved dot. The first Save asks before replacing the original file. |
| Two copies of the app open | Each marks its own recovery copy as in use, so neither offers the other's. |
| The copy cannot be written | One clear message, once. Work continues. |

---

# 2. The project file

## Ours: the project file

Everything in this section is **Proposal**, for the first version, apart from one **Decided** point. Louie wants "to avoid samples completely", so a song holds only notes and settings and the format has no rules for recordings. Also not included: opening iSequence HSQ files, or importing MIDI or audio.

It follows rules R1 to R8 of [later features](later-features.md#4-what-the-first-version-must-leave-room-for). [Room for later features](#room-for-later-features) shows how.

### The file itself

| Property | Value |
|---|---|
| File ending | `.iconseq` |
| Content | One JSON object, as UTF-8 text. JSON is plain text that programs and people can both read. |
| Size limit for reading | 64 MB. A normal song is far below 1 MB. The largest possible one today is about 50 MB. |
| Never inside | Undo history, cursor, selection, app settings, file locations, computer or user names. The author's name is there only if typed in. |

The name of the app may still change, so keep the file ending and the `format` text in one place in the code. If they change after Louie has saved songs, the old ones must still open.

The reader and writer belong in the part of the code that does not use JUCE. A JSON library needs a permissive licence and a pinned version. [nlohmann/json](https://github.com/nlohmann/json) 3.12.0 (MIT) fits.

### Reading rules for every field

These apply unless a table says otherwise:

- **Missing:** use the default.
- **Outside its range:** use the nearest allowed value.
- **Wrong kind** (text where a number belongs): use the default.
- **Whole-number field with a fraction:** round it. `120.0` counts as whole.
- **Text too long:** cut it to the limit.
- **Unknown field:** ignore it, except in `settings`, which has [its own rules](#sound-settings).

A field missing from an older file, or an unknown one in a newer file, is normal. Anything else in this list is a **repair**, and the app tells the user, as described under [Newer, older and damaged files](#newer-older-and-damaged-files).

### Top level

| Field | Kind | Range | Default | Notes |
|---|---|---|---|---|
| `format` | text | exactly `iconsequence-song` | none | Missing or different: not our file, so refuse it. |
| `formatVersion` | whole number | 1 or more | none | The version of these rules the file was written with. Now 1. Missing or invalid: damaged. |
| `oldestReader` | whole number | 1 to `formatVersion` | `formatVersion` | The oldest version that can still make sense of this file. Now 1. |
| `savedBy` | text | up to 100 characters | empty | App name and version, for information only. |
| `song` | object | – | none | Missing: damaged. |
| `tracks` | list | exactly 8 | all defaults | In order, track 1 first. Extra ones are dropped. |
| `instruments` | list | 1 to 99 | one starting sound | |
| `patterns` | list | up to 999 | none | Missing: damaged. |
| `order` | list of whole numbers | 1 to 999 entries | none | The pattern number at each position. An entry that is not a valid pattern number is dropped as a repair. Missing or empty: damaged. |

The app itself may stop at fewer patterns and positions. The feature spec proposes [100 and 500](feature-spec.md#2-ours-patterns-and-songs). The file allows more, so that raising those limits later does not need a new format.

### `song` and `tracks`

| Field | Kind | Range | Default |
|---|---|---|---|
| `song.title` | text | up to 100 characters | `New song` |
| `song.author` | text | up to 100 characters | empty |
| `song.comment` | text | up to 1,000 characters, line breaks allowed | empty |
| `song.tempo` | whole number | 40 to 280 BPM | 120 |
| `song.shuffle` | whole number | 0 to 100 percent | 0 |
| `tracks[].volume` | whole number | 0 to 100 percent | 80 |

- **Shuffle** 100 makes even steps half a step late, as measured in [How shuffle moves notes](feature-spec.md#how-shuffle-moves-notes). `S` in that formula is `shuffle` ÷ 100.
- **Track volume** is how much of the signal gets through: 100 is all of it and 50 is half. It is not a fader position, so a fader can be drawn differently later without changing any song.

The mixing section of the feature spec is still being written. If the first version gets more controls there, use these names. Do not write them before the app has the control.

| Field | Kind | If missing |
|---|---|---|
| `tracks[].mute`, `tracks[].solo` | true or false | false |
| `master.volume` | whole number, 0 to 100 percent | 100 |
| `master.limiter` | true or false | as the first version sounds |

### `instruments[]`

| Field | Kind | Range | Default | Notes |
|---|---|---|---|---|
| `number` | whole number | 1 to 99 | none | The number shown on the notes. It never changes, even if another instrument is removed. Missing, invalid or used twice: drop the later entry. |
| `name` | text | up to 40 characters | `Instrument` and its number | |
| `drum` | true or false | – | false | Marks a drum sound. It changes nothing you hear. The [transpose toggle](feature-spec.md#toggles-and-edit-buttons) uses it. |
| `settings` | object | see below | all defaults | One entry for each synth control, including the instrument's own volume, pan and glide time. |

- **The full sound is always written,** even if it came unchanged from a preset, and drums are no exception. A preset can then be improved or removed without changing anyone's song.
- **A gap in the numbers** is filled with an instrument that has the starting sound. This is a repair, because the app never leaves a gap.

### Sound settings

The controls, their ranges and their defaults belong to the [synth proposal](synth-proposal.md). The file uses the names it gives in `code`, such as `wave` and `glide`. New controls need no change to the format, as long as every control has these things in one table in the code:

| Property | Meaning |
|---|---|
| Id | A fixed name, such as `cutoff` or `filter_type`: small letters, digits, `_` and `.`, up to 64 characters. It is never renamed and never reused for something else. The name on screen can change freely. |
| Kind | A number, or one choice from a list. Later also a list of values. |
| Range | For a number: limits in real units such as Hz, milliseconds, percent or steps, **not** the position of a knob. |
| Choices | For a choice: a list, where each entry has a fixed id and a name for the screen. The file holds the **id**, as text: `"square"`, never its place in the list. The rules for a control's id apply here too. |
| Starting value | Used when someone makes a new instrument. |
| Value when missing | Used when a file does not have this control. It must leave the sound as it was before the control existed. Often it equals the starting value. |

- **On and off** is a choice between `off` and `on`, as for `lfo_sync`.
- **Whole numbers,** such as `tune`, are saved as numbers.
- **`drum` is not in `settings`.** The synth proposal lists it with the controls, but it changes no sound, so it has its own field next to `name`.

When file and app do not match:

| Case | What the app does | Told to the user? |
|---|---|---|
| The file lacks a control | Uses the "value when missing". | No. This is normal for an older song. |
| The file has a control this app does not know | Plays without it, keeps it whatever it holds, and writes it back unchanged. | Yes, as a newer file |
| A known control has a choice this app does not know | Plays with the "value when missing", but keeps the unknown id and writes it back until the user changes that control. | Yes, as a newer file |
| The value is outside the range | Uses the nearest allowed value. | Yes, as a repair |
| The value is of the wrong kind | Uses the "value when missing". | Yes, as a repair |

**Improving the synth later** must not change existing songs. If a better filter is added, make it a new control, whose "value when missing" gives the old one.

**Hearing the same song also depends on the synth.** Noise, the LFO and anything random must start from the same fixed point each time a song is played from the start or exported. Otherwise the same file would sound slightly different each time.

### `patterns[]`

| Field | Kind | Range | Default | Notes |
|---|---|---|---|---|
| `number` | whole number | 0 to 999,999 | none | The number shown in the song strip. Missing, invalid or used twice: drop the later entry. |
| `cells` | list | up to 256 | empty | Only filled slots. A slot that is not listed is empty. |

- **What to write:** every pattern in `order`, and every pattern that holds anything. A pattern taken out of the song keeps its notes this way.
- **A number in `order` that is not in `patterns`** is an empty pattern of 32 steps. The reader adds it. That is not damage.

### `cells[]`

| Field | Kind | Range | Default | In which cells |
|---|---|---|---|---|
| `track` | whole number | 1 to 8 | none | All |
| `step` | whole number | 1 to 32 | none | All |
| `type` | text | `note`, `stop` or `break` | none | All |
| `pitch` | whole number | 36 to 120 (C-0 to C-7) | none | Notes |
| `instrument` | whole number | 1 to 99 | 1 | Notes |
| `velocity` | whole number | 0 to 127 | 127 | Notes |
| `glide` | true or false | – | false | Notes |

- **Pitch** is the MIDI note number. 60 is middle C, shown as `C-2`.
- **Velocity** 127 is full level and 0 is silent. The sound is multiplied by `velocity` ÷ 127.
- **Cannot be placed:** a cell without a valid `track`, `step` or `type`, or a note without a `pitch`, is dropped as a repair. If two cells share a slot, the first one stays.
- **A number with no instrument behind it:** the note stays, and is silent until that instrument exists.
- **Break:** it ends the pattern for all 8 tracks. Cells after it are kept in the file but do not play.

### Example

A complete small song. To keep it short, only some synth settings are listed and the lines are packed more tightly than the app would write them.

```json
{
  "format": "iconsequence-song",
  "formatVersion": 1,
  "oldestReader": 1,
  "savedBy": "iConsequence 0.1.0",
  "song": {
    "title": "Example",
    "author": "",
    "comment": "",
    "tempo": 120,
    "shuffle": 50
  },
  "tracks": [
    { "volume": 80 }, { "volume": 80 }, { "volume": 50 }, { "volume": 80 },
    { "volume": 80 }, { "volume": 80 }, { "volume": 80 }, { "volume": 80 }
  ],
  "instruments": [
    {
      "number": 1, "name": "Bass", "drum": false,
      "settings": { "cutoff": 800.0, "glide": 1.0, "release": 120.0, "volume": 1.0, "wave": "saw" }
    },
    {
      "number": 2, "name": "Lead", "drum": false,
      "settings": { "cutoff": 4000.0, "glide": 1.0, "release": 250.0, "volume": 0.7, "wave": "square" }
    }
  ],
  "patterns": [
    {
      "number": 0,
      "cells": [
        { "track": 1, "step": 1, "type": "note", "pitch": 48, "instrument": 1, "velocity": 127, "glide": false },
        { "track": 1, "step": 5, "type": "note", "pitch": 55, "instrument": 1, "velocity": 100, "glide": true },
        { "track": 1, "step": 9, "type": "note", "pitch": 72, "instrument": 2, "velocity": 90, "glide": false },
        { "track": 1, "step": 11, "type": "stop" },
        { "track": 2, "step": 12, "type": "break" }
      ]
    },
    {
      "number": 1,
      "cells": [
        { "track": 1, "step": 1, "type": "note", "pitch": 48, "instrument": 1, "velocity": 127, "glide": false },
        { "track": 3, "step": 2, "type": "note", "pitch": 72, "instrument": 2, "velocity": 64, "glide": false },
        { "track": 3, "step": 4, "type": "stop" }
      ]
    }
  ],
  "order": [0, 0, 1]
}
```

It plays pattern 00 twice, cut to 11 steps by the break, and then all 32 steps of pattern 01. That takes about 6.8 seconds, plus the fade-out. The [MIDI section](#worked-example) shows its notes one by one.

### Writing rules

- Write every field, even at its default. Defaults are for reading older files, not for saving space.
- Keep the order of fields used in this document. Sort instruments and patterns by number, cells by track and then step, and settings by id. The same song then always gives exactly the same file.
- Always use a point as the decimal sign, whatever the computer's language. Write numbers so that reading them gives back exactly the same value.
- Spaces and line breaks do not matter when reading. Write two spaces of indent.

### A sound on its own

A preset is one instrument in a file, with the same rules. Which screens save and open it belongs to the synth proposal.

| Part | Value |
|---|---|
| File ending | `.iconsound` |
| Where | `iConsequence\Sounds` in the user's Documents folder |
| `format` | `iconsequence-sound` |
| `formatVersion`, `oldestReader`, `savedBy` | As in a song. The two kinds of file share one version number. |
| `sound` | An object with `name`, `drum` and `settings`, exactly as in `instruments[]` but without `number` |

Loading a preset copies it into the song. Changing or deleting the preset file later has no effect on the song.

### Newer, older and damaged files

Read in this order, and stop at the first problem:

1. Larger than 64 MB, unreadable, or not valid JSON: refuse.
2. `format` missing or different: refuse.
3. Check the version, using the table below.
4. Convert an older file one version at a time, up to the current one.
5. Check every field and collect the repairs.
6. Only now replace the song that is open.

| File | What happens | Message |
|---|---|---|
| Same version | Opens. | None |
| Older | Always opens. Saving writes the current version. | None |
| Newer, or with any setting or choice this app does not know | Opens, if `oldestReader` is no newer than this app's version. | "This song was made with a newer version. Some of it will be missing or sound different." It lists the sounds and patterns concerned. |
| Newer, and `oldestReader` is newer too | Refused. | "This song needs a newer version of iConsequence." |
| Not one of our files | Refused. | "This is not an iConsequence song." |
| Cut off, unreadable, or missing a part marked "damaged" above | Refused. | "This song file is damaged and cannot be opened." |
| Readable, with some wrong values | Opens after repairs. | "Some of this song was damaged and has been repaired." A list shows what changed. |

**Protecting the original.** After opening a newer or repaired file, the first Save works as Save as and suggests a new name. The original stays exactly as it was.

**When to raise the numbers.** Any release that adds or changes something in the file, even one synth control, raises `formatVersion` by 1. It raises `oldestReader` only if an older app could no longer make sense of the file, for example because an existing field now means something else. An app always writes its own version number, even when it keeps settings it does not know.

Louie will make real songs with test builds. So from the first build that saves songs and goes to Louie, every later build must open its files.

Files may come from strangers. The app must never crash on one, and never run or fetch anything a file names.

### Room for later features

Planned next are a small step sequencer inside a sound, then drawn waveforms. Effects, such as echo and reverb, and automation curves are also planned. None of this is built now. This is how it would fit, and what the first version would make of it:

| Later feature | How a song would hold it | What an older app does |
|---|---|---|
| Step sequencer inside a sound | A new setting that is a list of steps | Plays the plain note. **Keeps** the steps when saving. |
| Drawn waveform | `wave` set to the new choice `drawn`, and a new setting with a list of points | Plays the notes with the default waveform. **Keeps** both when saving. |
| Any other new control inside a sound, such as a bitcrusher | A new setting | Plays the sound without it. **Keeps** it when saving. |
| Effect channels A to E | A new top-level part, and a destination for each track. Missing means Main. | Plays without effects. They are **not** in a copy it saves. |
| Automation curves | A new part of each pattern, next to `cells`: setting names, each with 32 entries. An entry can be `null`, for "no value", which is not the same as 0. | Plays without the movement. They are **not** in a copy it saves. |

The original file is safe in every case, because the first Save asks for a new name. When effects or curves would be missing from the copy, the app says so before saving. A song that only uses newer sounds, saved in an older app, sounds right again in the newer one.

**Permanent names.** Curves will need to point at a setting. Every setting therefore has one full name, made from its place in the file, and it never changes:

| Full name | Where it is |
|---|---|
| `song.tempo`, `song.shuffle` | The same names in the file |
| `track.3.volume` | `volume` in the third entry of `tracks` |
| `instrument.2.cutoff` | `cutoff` in the `settings` of the instrument with number 2 |
| `channel.A.delay.feedback` | Later, for effects |

**How the rules are met:**

| Rule | In this format |
|---|---|
| R1, version in every file | `formatVersion` and `oldestReader`, in songs and presets. A newer file is announced and never overwritten by accident. |
| R2, missing means off | The "value when missing" of each control, and the defaults of each field |
| R3, whole sound in the song | `settings` always holds every control |
| R4, fixed ids | Ids for controls and choices, and instrument and pattern numbers that never shift |
| R5, groups and lists | A setting may hold a list, and an older app keeps one it does not know |
| R6, permanent names | The table above |
| R7, real units | Required of every control, and used for tempo, shuffle and volume |
| R8, a pattern is more than notes | A pattern is an object, and `cells` is only one part of it |

---

# 3. MP3 and WAV

## What iSequence does

| Feature | What it does | Evidence | Keep / change / skip |
|---|---|---|---|
| WAV | 44,100 samples a second, 16-bit, stereo. No choices. | Observed | |
| MP3 | Not offered. | Observed | |
| All or Selection | Exports the whole song, or the positions selected in the song strip. | Observed (the buttons); Read, [manual, p. 53][m53] (what they do) | |
| Length | Exactly to the end of the last step. A sound still ringing is cut off. | Observed; **Possible bug B6** | |
| Limiter | Turns the sound down when its peaks reach full scale. On in a new song. | Observed (on); Read, [manual, p. 41][m41] | |
| Getting the file out | The manual describes a web page on the local Wi-Fi. The app now opens the system's Share page. | Read, [manual, p. 53][m53]; Observed | |
| Copying audio to other apps | An AudioCopy button. We did not see it in the SONG window. | Read, [manual, p. 54][m54] and [App Store][as] | |

## Ours: MP3 and WAV

Everything in this section is **Proposal**, for the first version on Windows. WAV and MIDI work the same on every system. MP3 on other systems comes later, as set out in the [decision document](../decisions/stack-and-licence.md#exporting-songs-wav-and-mp3).

### Choices in the export window

The app remembers these choices. They are not part of a song.

| Choice | Options | Default |
|---|---|---|
| MP3 quality | High (320 kbps), Medium (192 kbps), Small file (128 kbps) | High |
| WAV quality | 16-bit, or 24-bit "for editing in another program" | 16-bit, as in iSequence |
| When the song ends | **Let the last sounds fade out**, or **Stop exactly at the last step** | Let them fade out |

- Both formats are stereo at 44,100 samples a second. There is no choice for that.
- A minute takes about 2.4 MB as High MP3, 1.4 MB as Medium, 1.0 MB as Small, 10.6 MB as 16-bit WAV and 15.9 MB as 24-bit WAV.
- MP3 adds a very short silence at the start. For loops, the window recommends WAV with "Stop exactly at the last step".

### What is in the file

| Topic | What ours does |
|---|---|
| Which part | The whole song once, from position 1 to the last. LOOP and the playhead make no difference. |
| Only selected positions | Later. Build the export so that it takes a first and a last position. |
| Sound | The same path as playback, with everything the mixer does. **What you hear is what you get.** |
| Muted tracks | If the mixer has mute and solo: left out. The window says which: "Tracks 3 and 5 are muted and will be left out." |
| Timing | The sequencer's own. Export has no timing rules of its own. |
| Start | The first step starts at the first sample. Nothing is sounding before it. |
| Title and author | Written as tags into the MP3 and the WAV. Microsoft's MP3 file writer [adds its own ID3 header](https://learn.microsoft.com/en-us/windows/win32/api/mfidl/nf-mfidl-mfcreatemp3mediasink), so make sure the file ends up with only one. |

### Length

**Song length** is the sum of all steps of all positions, with patterns shortened by their breaks.

| Setting | Length of the file |
|---|---|
| Let the last sounds fade out | At the end of the last step, every note still held is let go, as if by a stop. The file goes on until the level has stayed below -80 dBFS for 0.25 seconds. It lasts 10 seconds more at most. If it gets that far, the last 2 of those fade to silence. |
| Stop exactly at the last step | Exactly the song length. The last 5 milliseconds fade to zero, so that there is no click. |

"dBFS" counts down from 0, the loudest level a file can hold. Measure the finished sound to find the end. Do not work it out from the synth's release time. Echoes added later are then not cut off. This is rule R15 of [later features](later-features.md#in-the-sound-engine).

### Loudness and clipping

| Topic | What ours does |
|---|---|
| Normal case | The level is not touched. The file is as loud as the app. |
| Too loud | If any sample goes above 0 dBFS, the whole song is turned down so that its loudest sample is at -1 dBFS. The app says by how much: "The song was 2.4 dB too loud, so it was turned down to avoid distortion." A limiter in the mixer would prevent this. |
| Making it louder | Never automatic. |
| Rounding to 16-bit | Add dither, a tiny noise that hides rounding errors, from a fixed starting point. The same song then always gives the same file. |

This needs two passes. First make the song in full precision in a temporary file and measure its loudest sample. Then write the final file.

### MP3 on Windows

- Use the [MP3 encoder built into Windows](https://learn.microsoft.com/en-us/windows/win32/medfound/mp3-audio-encoder). It takes 16-bit samples only, so round and dither first, as for WAV. All three quality choices are on its list of supported rates.
- **Windows N editions** lack it until the user adds the [Media Feature Pack](https://support.microsoft.com/en-us/windows/experience/platform-variants/media-feature-pack-for-windows-n). The app must still start there, so load the Windows media parts only when needed, for example with [delayed loading](https://learn.microsoft.com/en-us/cpp/build/reference/linker-support-for-delay-loaded-dlls).
- **How to check:** when the export window opens, [ask Windows](https://learn.microsoft.com/en-us/windows/win32/api/mfapi/nf-mfapi-mftenumex) for an encoder that makes MP3. Do not go by the name of the edition.
- **If there is none:** MP3 is greyed out and WAV is chosen. The text says: "This edition of Windows has no MP3 encoder. WAV works. To add MP3, install Microsoft's free Media Feature Pack and restart the computer." It includes a link to Microsoft's page.

### Progress and cancel

| Topic | What ours does |
|---|---|
| Start | Playback stops. The export works in the background from a copy of the song. |
| Progress | A window with a bar, a percentage and Cancel. |
| Cancel | Stops within half a second. Unfinished files are deleted. An older file with the same name stays as it was. |
| Finished | A short message with the file name and **Show in folder**. |
| Closing the app during an export | Asks whether to cancel the export. |

### File names

Used for the first save of a song and for every export:

1. Start with the title. For an export of a saved song, start with the song's file name.
2. Replace `< > : " / \ | ? *` and control characters with `-`.
3. Remove spaces and points at the end. If nothing is left, use `Untitled`.
4. If the result is a name Windows reserves, such as `CON`, `NUL` or `COM1`, add `_`.
5. Cut to 100 characters, without splitting a character.

Rules 2 to 4 come from [Microsoft's naming rules](https://learn.microsoft.com/en-us/windows/win32/fileio/naming-a-file). Letters with accents, other alphabets and emoji stay. JUCE's own name cleaner does not cover rules 3 and 4.

### When something goes wrong

Every message says what happened and what to do. No finished file is ever lost.

| Problem | What the app says or does |
|---|---|
| Nothing to export: no notes, or every position is skipped | "There are no notes to export." |
| All tracks with notes are muted | "All tracks with notes are muted." |
| Not enough space | Checked before starting, and again if writing fails: "Not enough space on this drive. This export needs about 120 MB." |
| Not allowed to write there | "Windows does not allow saving in this folder. Choose another one." The save window opens again. |
| The old file is open in another program | "This file is in use by another program. Close it there, or choose another name." |
| No MP3 encoder | See [MP3 on Windows](#mp3-on-windows). |
| The encoder fails partway | "Making the MP3 failed. Try WAV." |
| The synth produces an invalid number | The export stops: "Something went wrong while making the sound." Never write a broken file. This is a bug in our app, so log it. |

---

# 4. MIDI

A MIDI file holds notes and timing, but no sound. Louie opens it in Ableton Live or FL Studio and builds the sounds again there.

## What iSequence does

Measured in four MIDI files exported from our own test songs.

| Feature | What it does | Evidence | Keep / change / skip |
|---|---|---|---|
| Tracks in the file | One for each **instrument**, not for each row. Rows that share an instrument are mixed together. All use MIDI channel 1. | Observed; **Possible bug S1** | |
| Track name | The name of the preset. | Observed | |
| End of each track | The end marker that MIDI requires is missing. | Observed; **Possible bug S2** | |
| Tempo | Included. | Observed | |
| Shuffle | Included. Even steps are placed late, as they are played. | Observed | |
| Stops and note lengths | Right: a note ends at the next note or stop. | Observed | |
| Velocity | 0 to 127. | Observed | |
| Silent notes (velocity 0) | Written in a way that MIDI reads as "end of note". | Observed; **Possible bug S3** | |
| Pattern breaks and glides | Breaks are ignored, and glides become ordinary notes. | Observed; **Possible bug B7** | |

### Possible bugs found here

None of these should be copied. The numbers start with S so that they do not clash with the feature spec's.

| No. | What we saw | What we would expect | Could our setup be the cause? |
|---|---|---|---|
| **S1** | Two rows playing the same instrument end up in one MIDI track. | One MIDI track for each row, so that they can be worked on separately. | No. This is in the file itself. It may be the design, because iSequence does not tie instruments to rows. |
| **S2** | None of the four files has an end marker on any track. The MIDI file standard says it is ["not optional"](https://foldoc.org/pub/misc/midi_file_spec). The MIDI reader built into macOS rejects all four as invalid. After we added the marker to copies, it opened all of them. | A complete file. | No. **This may be why MIDI export seems broken to Louie.** We have not tried the files in Live or FL Studio. |
| **S3** | A note with velocity 0 is written as a start with velocity 0, which counts as an end. | Leave it out, since it is silent. | No. |

## What Ableton Live and FL Studio do with a MIDI file

From their official documentation. We have not tried either program.

| Topic | Ableton Live | FL Studio |
|---|---|---|
| Opening | Drag it into the Arrangement, or [Create > Import MIDI File][al-files]. | File > Import > MIDI file, or [drop it on the FL Studio desktop][fl-import]. |
| File ending | [`.mid` or `.smf`][al-midi] | [`.mid` only][fl-import], not `.midi`. |
| Keeping tracks apart | A "format 1" file [appears in different tracks][al-midi]. "Format 0" all lands in one. | "Create one channel per track" makes one instrument for [each **MIDI channel**, up to 16][fl-import]. |
| Tempo | [Asks whether to import it][al-tempo]. Choose Yes. | The import page does not mention tempo. |
| Time signature | [Offers to import it][al-arr]. | [An option][fl-import]. |
| Notes with velocity 0 | Not mentioned. | [Read as "end of note"][fl-import], unless an option is changed. |
| Two overlapping notes | Slide on instruments with a glide setting, such as [Drift and Wavetable][al-inst] in mono mode. | Slide in [Mono mode][fl-misc], but not for VST or AU instruments, which have their own settings. |
| Finest time step | Not mentioned for import. | [96 steps a beat][fl-ppq] in a new project, and adjustable. |

Two things follow. Live separates by track and FL Studio by channel, so our file must do **both**. And iSequence, which uses one channel for everything, probably lands in a single FL Studio instrument.

## Ours: MIDI

Everything in this section is **Proposal**, for the first version.

### The same code as playback

Playback, audio export and MIDI export must all use the sequencer's own code for the order of steps and their exact times. Breaks, repeats, shuffle and stops are then worked out in one place, and the MIDI file matches the song by design.

Times are counted from the start of the song and rounded only once. iSequence rounds every step down to a whole audio sample. In the longest song at 120 BPM, that would put audio and MIDI more than 0.3 seconds apart.

### Rules

| Topic | What ours does |
|---|---|
| Tracks | One MIDI track for each **pair of row and instrument** that is heard. A row that uses two instruments becomes two tracks, so each can get its own sound. Two rows with the same instrument stay two tracks. |
| Row with mixed instruments | Work out where each note ends **before** splitting the row. A bass note still ends where the lead note on the same row begins. |
| Names | Row, instrument number and instrument name: `T1 02 Lead`. The order is by row, then instrument number. |
| Channels | A different channel for each track, in this order: 1 to 9, 11 to 16, then 10. Channel 10 comes last because General MIDI uses it for drums. |
| More than 16 tracks | Channels are used again from the start. Live should not mind. The window says that FL Studio may join some tracks, and suggests separate files. |
| Separate files | A setting, off by default. It makes a folder with one file for each track, named like the track. FL Studio describes [dropping several files at once][fl-kb] into separate channels. |
| File name | Includes the tempo, such as `Example 120 BPM.mid`, in case the other program does not take it from the file. |
| Tempo | One tempo event at the start. |
| Time signature | One 4/4 at the start. Shortened patterns do not change it, so bar lines after them no longer match the patterns. |
| Repeated patterns | Written out in full each time, in song order. MIDI has no "play again". |
| Position markers | A text marker at the start of each position, such as `Pattern 03`. It does no harm if a program ignores it. |
| Pattern breaks | As played. Nothing after the break is written, and the next pattern follows at once. A pattern with a break on step 1 is skipped. |
| Shuffle | In the position of each note, as played. For straight notes, set shuffle to 0 before exporting. |
| Velocity | The stored number, 1 to 127. Instrument and track volume do not change it. |
| Silent notes (velocity 0) | Not written, but they still end the note before them. |
| Stops | End the note. |
| Notes held across patterns | One long note. |
| End of the song | Every note still held ends with the last step. |
| Glides | A glide [keeps the sound that is already playing](feature-spec.md#glide-and-instruments). So the glide note goes into **that** instrument's track, whatever its own instrument number is. |
| How a glide is written | The note before ends slightly **after** the glide note starts, so that they overlap. A synth in mono mode with glide turned on then slides. |
| Glide to the same pitch | No new note. The earlier one carries on, which is what is heard. A change in loudness is lost. |
| Glide to or from velocity 0 | To 0: the note before ends there. From 0: an ordinary note, in the track of the silent sound. |
| Glide with nothing held | An ordinary note, with its own instrument. |
| Note whose instrument does not exist | Silent, so it is not written. It still ends the note before it. |
| Muted tracks | As for audio. |
| Sound and mix | Not written. That includes volume and pan. |

### Exact file layout

| Item | Value |
|---|---|
| Format | Standard MIDI file, format 1 |
| Time unit | 800 ticks a beat, so 200 ticks a step. These are the sequencer's own ticks, so nothing needs rounding. |
| First track | No notes: song title (`FF 03`), tempo (`FF 51`), 4/4 (`FF 58 04 04 02 18 08`), markers (`FF 06`) |
| Tempo value | 60,000,000 ÷ BPM, rounded to the nearest whole microsecond |
| Other tracks | Name (`FF 03`), then notes |
| End | Every track ends with `FF 2F 00`, at the end of the last step |
| Text | UTF-8 |
| Even steps | Late by as many ticks as the shuffle percentage. That is 100 at full shuffle. |
| Pattern length | 200 ticks for each step. If the number of steps is odd, add the same delay once, because the pattern ends on a long step. |
| Glide overlap | 25 ticks, an eighth of a step. That is shorter than the shortest step, and exactly 3 units at FL Studio's usual 96 a beat. |
| Events at the same tick | Note ends before note starts |
| Note ends | Real note-off events (`8n`, release velocity 64), not starts with velocity 0 |

### Worked example

The [example song](#example) must give a file with 4 tracks and these notes. Shuffle 50 makes even steps 50 ticks late. Pattern 00 has 11 steps, so it lasts 11 x 200 + 50 = 2,250 ticks.

| MIDI track | Channel | Pitch | Velocity | Starts | Ends | Why |
|---|---|---|---|---|---|---|
| `T1 01 Bass` | 1 | 48 | 127 | 0 | 825 | Overlaps the glide note by 25 |
| | | 55 | 100 | 800 | 1,600 | Ended by the lead note on the same row |
| | | 48 | 127 | 2,250 | 3,075 | Pattern 00 again |
| | | 55 | 100 | 3,050 | 3,850 | |
| | | 48 | 127 | 4,500 | 10,900 | Held to the end of the song |
| `T1 02 Lead` | 2 | 72 | 90 | 1,600 | 2,000 | Ended by the stop on step 11 |
| | | 72 | 90 | 3,850 | 4,250 | |
| `T3 02 Lead` | 3 | 72 | 64 | 4,750 | 5,150 | Steps 2 and 4 are both late by 50 |

Markers are at 0, 2,250 and 4,500. Every track ends at 10,900 ticks, which is 6.8125 seconds.

These figures come from a small trial program that followed the rules above. The MIDI reader built into macOS opened its file without errors.

### What MIDI cannot carry

The export window says this in one line: "MIDI carries the notes, not the sounds."

- **The synth sound.** Every track needs an instrument in Live or FL Studio. Until then it is silent, or plays some default sound.
- **The glide itself.** The file only shows which notes are joined. Glide has to be turned on, and its time set, in the new instrument.
- **The mix:** volumes and pan.
- **What a sound does to its note.** The planned synth can shift a sound up or down (Tune) and turn one note into a chord (Chord and Roll). The file holds the note in the grid. The same goes for a step sequencer inside a sound, later.
- **The patterns.** The file is one long line of notes, not a set of patterns.
- **The same note names.** Programs number octaves differently. Middle C is `C-2` here and usually C3 in Live and C5 in FL Studio. It is the same note.

### How Louie would open it

Put these steps behind a Help link in the export window.

- **Ableton Live:** drag the file into the Arrangement, answer Yes to the tempo question, then put an instrument on each track.
- **FL Studio:** File > Import > MIDI file, turn on "Create one channel per track", set the tempo shown in the file name, then replace each instrument.

---

# 5. How to test this

No test here needs ears or a person, except the short list at the end. All run without a sound device.

## Saving and the project file

| Test | Passes when |
|---|---|
| Round trip | 1,000 random songs, from a fixed starting number, are saved and opened. Every value is the same. |
| Same bytes, any language | Saving a song twice gives identical files, also with the computer set to a language that uses decimal commas. |
| Same sound | Audio made before saving and after opening is identical, sample for sample. |
| The example in this document | Opens without repairs and gives the MIDI notes in the table above. |
| Limits | For every field: lowest, highest, just outside, missing and wrong kind each give the result in the tables. |
| Later synth features | A file with an unknown control holding a list, and an unknown waveform, opens and plays. Both are reported, and both are still there after saving. |
| Permanent ids | The ids of all controls and choices are compared with a list kept in the tests. Adding one is fine. The test fails if one is renamed or removed. |
| Versions | One sample song and preset of every version ever released stay in the tests. They must open and give the same notes, timing and levels as before. |
| Newer files | A made-up newer file is opened or refused according to `oldestReader`, with the right message. The file is unchanged afterwards. |
| Preset changed later | Save a song, change the preset it came from, and open the song. It sounds as it did. |
| Damaged files | The example, cut off at every possible length, never crashes and never replaces the open song. |
| Random damage | Randomly changed files are opened for 10 minutes with memory checks turned on. No crash, and no memory growth. |
| Failed save | With a full disk, a read-only file and a failed swap, all simulated, the old file is unchanged and an error is reported. |
| Crash | A test program changes a song and is killed after 11 seconds. The next start offers a copy with that change. |
| Unsaved dot | It appears after a change, goes after a save, and goes when undo reaches the saved state. |
| File names | `CON`, `a/b`, `...`, an empty title, an emoji and 300 letters all give names that Windows accepts. |

## MP3 and WAV

| Test | Passes when |
|---|---|
| WAV matches playback | The sequencer plays into memory. The WAV has the same samples, apart from rounding and the fade at the very end. |
| Length, stop exactly | The file has the length worked out separately from tempo, shuffle and steps, within 1 sample, also for the longest song. |
| Length, fade out | A song ending on a held note is longer than the song length, and its last 0.25 seconds are below -80 dBFS. A sound that never dies stops after 10 seconds. |
| Note positions | A short click on every step appears where expected, to the sample. |
| Too loud | For a song made too loud on purpose, the loudest sample is at -1 dBFS and the message gives the right amount. |
| Same bytes | Exporting twice gives identical WAV files. |
| Cancel | Cancelling at 1%, 50% and 99% leaves no new file, and an older file is unchanged. |
| MP3 | Read back with a separate decoder: right length within 0.1 seconds, clicks in the right places after allowing for the start gap, level within 1 dB. |
| No MP3 encoder | A switch in the tests makes Windows' answer "none". The app still starts, WAV works and the message appears. |

The MP3 tests need Windows with the encoder. It is not known whether the hosted Windows build machines have it. If it is missing, the test must report **skipped**, never passed.

## MIDI

| Test | Passes when |
|---|---|
| Example song | The file has exactly the notes, ticks, names and channels in the table above. |
| Matches playback | For 1,000 random songs, the note starts and ends in the file are exactly those the sequencer sends to the synth, apart from the glide overlap. |
| Matches audio | Clicks in a WAV of the same song fall at the times in the MIDI file, within 1 millisecond. At the end of the longest song allow 5, because MIDI stores the tempo in whole microseconds. |
| Valid file | A reader that we did not write, such as JUCE's, opens it. Every track has one end marker. Every note start has one end. |
| Rules | One small song for each row of the rules table, such as a break on step 1, a glide note with another instrument, a glide to the same pitch, velocity 0, and 17 tracks. |

## Needs a person, once

- Louie opens one test file in Live and in FL Studio and says whether the tracks are separate, the names and tempo are right, and a mono synth glides.
- Someone runs the app on a Windows N edition.
- Louie listens to one MP3 at each quality.

---

# Could not confirm

- **Live and FL Studio were not tried.** Everything about them is from their documentation. In particular we do not know whether FL Studio takes the tempo from the file, whether either shows our track names, markers or accented letters, and whether the empty first track shows up as a track.
- Whether Live or FL Studio reject iSequence's MIDI files because of the missing end marker. The macOS reader does.
- Whether FL Studio really separates by channel rather than by track. Its manual uses both words. Our file works either way, up to 16 tracks.
- Rounding in FL Studio. At its usual 96 steps a beat, shuffled notes could move by up to about 3 milliseconds at 120 BPM. That is our own estimate.
- The MIDI standard itself needs a login at midi.org, so we used a public copy of its text.
- What iSequence does with unsaved changes, with two songs of the same title, and with a selection when exporting.
- What an HSQ file contains.
- Whether hosted Windows build machines have the MP3 encoder.
- Whether another program already uses the file ending `.iconseq`. A quick web search found none.

# Questions for Louie

Building goes on with the suggested answer until you say otherwise. Questions 6 to 8 in the [feature spec](feature-spec.md#questions-for-louie) are also about export and are not repeated here.

**Saving**

1. After the first time, should Save write over the same song without asking? *Suggested: yes. Save as makes a new one.*
2. If you close iSequence without saving, is your song still there next time? Should ours do the same? *Suggested: ours asks whether to save, and brings your work back after a crash.*
3. Our song files end in `.iconseq`. Is that all right? *Suggested: yes.*

**MP3 and WAV**

4. iSequence cuts off sounds that are still ringing at the end. Do you want that, for example for loops? *Suggested: let them fade out, with a setting for the hard cut.*
5. Should the file sound exactly as loud as in the app, or be made louder automatically? *Suggested: exactly as in the app.*
6. If a track is muted, should it be left out of the export? *Suggested: yes, for MP3, WAV and MIDI. The app tells you which ones.*
7. Do you often export only part of a song? *Suggested: whole songs first, parts later.*
8. Which Windows do you have? In Settings > System > About, does the edition end in "N"? *Suggested: nothing to do unless it does. Then MP3 needs a free extra from Microsoft.*

**MIDI**

9. If one row uses two instruments, should it become two tracks in Live or FL Studio? *Suggested: yes, so each can have its own sound.*
10. Should shuffle be built into the notes, or should they sit straight on the grid so that you can add swing yourself? *Suggested: built in, so it matches what you hear.*
11. For glides, we make the two notes overlap a little, so that a mono synth slides between them. Does that suit the synths you use? *Suggested: yes. Tell us if you see something odd.*
12. If a sound turns one note into a chord, should the MIDI file hold the whole chord or only the note you typed? *Suggested: only the note you typed, because the chord belongs to the sound.*
13. Do iSequence's own MIDI files open in Live and FL Studio for you? What goes wrong? *We found that they are missing a required part, and would like to know if that is the problem you see.*

[m13]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf#page=13
[m41]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf#page=41
[m53]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf#page=53
[m54]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf#page=54
[as]: https://apps.apple.com/us/app/isequence-hd/id369873168
[al-files]: https://www.ableton.com/en/live-manual/12/managing-files-and-sets/
[al-arr]: https://www.ableton.com/en/live-manual/12/arrangement-view/
[al-inst]: https://www.ableton.com/en/live-manual/12/live-instrument-reference/
[al-midi]: https://help.ableton.com/hc/en-us/articles/209068169-Understanding-MIDI-files
[al-tempo]: https://help.ableton.com/hc/en-us/articles/360003387979-Importing-a-tempo-map
[fl-import]: https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/automation_midiimport.htm
[fl-kb]: https://support.image-line.com/action/knowledgebase?ans=482
[fl-misc]: https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/chansettings_misc.htm
[fl-ppq]: https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/songsettings_settings.htm
