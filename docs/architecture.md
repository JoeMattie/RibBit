# How RibBit fits together

Four libraries do the work, and none of them knows about screens or JUCE. The app puts a window and a sound card around them.

```
              app  (JUCE: screens, sound card, files dialogs)
        ______/ |  \________________
       /        |                   \
  songfile    export  ----------->  synth
       \        |                   /
        \______ | _________________/
               core
```

An arrow or line downwards means "uses". After `cmake --preset dev`, `ctest --preset dev -L layers` checks it.

| Library | Folder | What it does |
|---|---|---|
| core | `support` | Bounded numbers, `Result`, progress and cancel |
| | `model` | `Song`, `Pattern`, `Slot`, `Note`, `Instrument` |
| | `edit` | `Editor`, commands, selection |
| | `playback` | Playing order, timing, `Sequencer` |
| synth | `instruments` | The table of controls |
| | `voices` | The sound of a note |
| | `mix` | Track volumes, adding up, levels |
| | `engine` | `SongPlayer`, and `LiveEngine` for the app |
| songfile | `format`, `storage` | Song to text and back, and safe writing to disk |
| export | `render`, `wav`, `mp3`, `midi` | Song to sound, and each kind of file |

## The path of an edit

```
tap -> Editor::apply(command) -> new Song -> onChange -> LiveEngine::setSong(snapshot)
                                                              |  screen's thread
------------------------------------------------------------- | --------------------
                                                              v  sound thread
                      Sequencer -> note events -> Synth -> 16 tracks -> Mixer -> sound card
```

**Changing the song.** `Editor` holds the open song and is the only way to change it. A command is a label and a function that changes a copy. When it succeeds and the result passes `findProblem()`, the copy becomes the song and the old one goes on the undo list. Undo therefore covers every command without code of its own. Everything between `beginGroup()` and `endGroup()` is one undo step, for a drag or a turn of a knob.

**Options stay out of the song.** The app's toggles, such as whether pasted gaps erase, are passed to the commands that use them.

**Playing it.** `Sequencer` takes a song and a number of samples, and lists the note events due in that stretch. It has no clock, so the same code runs live and in an export. `SongPlayer` joins it to the synth and the mixer. `LiveEngine` wraps that for the app. On the live engine, `Metronome` adds a click on steps 1, 5, 9 and so on after the track mix and before the master volume, so **Volume** changes it and track faders, **MUTE** and **SOLO** do not. Exports never turn the click on.

**Editing while it plays.** Changed notes, breaks, tempo, shuffle, faders, MUTE and SOLO count at once. Edits to the playing order wait until the column that plays has ended: until then each row goes on with its own copy, even if the pattern was deleted or its number was given to another one. Only a row that was empty takes up a new pattern at once. The sequencer follows its place through edits by `Identity`, which each pattern and each column has. An identity stays through moves and undo and is not saved. The sound of an instrument has one too, `Instrument::sound`, which stays when a setting changes, so the synth can tell a turned knob from another sound in the same place. Code that copies a pattern, a place or an instrument to make a second one gives it an `Identity()` of its own, and `findProblem()` refuses a song where that was forgotten.

**Instrument Track Lock Mode.** While `Song::trackLock` is on, a note plays the instrument with the number of its track. The number in the note does not count, so code that wants the instrument of a note asks `instrumentOn()` or reads `slotsOf()`. Commands need no rule of their own: after each one, `Editor` runs `storeTrackInstruments()`, which writes the instruments of the topmost row of each pattern into its notes. When the mode goes off, a pattern that stands in several rows gets a copy for each further row. A switch while the song plays counts from the next column on, and so does Undo or Redo of one: the sequencer sees another `Song::trackLockSwitch`. The rest of the column follows three rules, which stand at `Sequencer`. The last of them ends every held note with the column, because the pattern with its stop may be gone. So no note can ring on, whatever was edited, undone or replaced in between, and the sequencer need not know what it was.

**Recording live.** With the song playing and **Record** and **Write** on, `Workspace` starts a `Take`. Each key sounds at once and writes its note in the step where it is heard, using the step crossings from `LiveEngine`; `HeldSteps` works out which step a key or its release counts for. All that changes the song during the take is one undo step. `Workspace::undo` ends the take, turns **Record** off, and takes the whole take back; **Write** stays on. A take writes one key at a time on the cursor's track. It does not replace a note from the same take on a later pass, and chords, a key on another track while one is held, and a stop that meets a glide are still to come.

**What still sounds after a change.** A note, held or fading, follows the controls of its own sound, the faders of its track and the master, and whether MUTE or SOLO silences its track. A glide note on a held note carries that sound on instead of releasing it and starts its Length time again. When another sound takes the slot, the note keeps the old one to its end. When another song is opened, which `Song::identity` shows, everything that sounds keeps its sound, the faders and the MUTE and SOLO settings of that moment, and the new song starts beside it.

**Trying notes out.** With **Hear tap** on, a note you press in the grid is heard on that note's track, provided the track is not silent; with **Hear tap** off, the press is silent. A new pitch you drag a note to, or turn the wheel to, is heard, also with **Hear tap** off, provided the track is not silent. A turn of the mouse wheel over a note puts the new pitch into the song at once and sounds it. If that note is one of several selected notes, it moves all selected notes, drums too. The turn ends when the pointer leaves the note, the wheel rests for a second, a press lands on the grid, another selection changes which notes move with the note under the pointer, or anything else changes the song. When the song goes on to another column with a different pattern under the pointer, or the same pattern there but another one in a different row, the turn ends too, and the wheel then does nothing until it has rested for a second. The whole turn is one undo step. MUTE silences all of these, and so does another track's SOLO unless this track is on SOLO as well; with two unmuted tracks on SOLO, both still preview. A pressed note with **Hear tap** on, a dragged pitch, a wheel turn and a placed copy each sound immediately, also while the song plays. While it is stopped, the engine gets them as a key on the track. While it plays, it gets them as a preview: each track has a second set of voices for these (`Layer::preview`), which goes into the same channel of the mixer. So a preview takes nothing away from the song, and no note, stop or end of the song ends it. Stop, a new Play and the Length of its sound do. A key on the piano or on the Keytar's two rows does take over its track, until the song's next note or stop there; for a glide note there, the held sound slides to the glide note's pitch and keeps its own instrument. Keys held together sound together, whether **Write** is on or off: `ChordTracks` gives each held pitch a track of its own, starting at the cursor's track and going round the 4 tracks of the row the cursor is in, and the engine hears each as a key on that track. With **Write** on, `WrittenChord` writes the held keys on one step, by pitch from the cursor's track, while its undo group is open. `WaitingKeys` decides from press times whether a newer key is part of the chord or the next note of a melody, so the song never holds a note on the wrong step or replaces another track for a moment. Keys still sound at once on their tracks. While something is dragged in the grid, keys sound together and write nothing. `HeldNotes` keeps a note sounding until the last key that holds its pitch is up. While a note's pitch is dragged, the engine gets a temporary copy of the song with the new pitches of every note that moves, so the song plays them at those pitches without changing the open song; the edit is applied only when you let go, as one undo step, and Escape cancels it.

## Timing

Musical time is counted in whole ticks, 200 to a step, so 1% of shuffle is exactly 1 tick and nothing is lost by adding. `MusicClock` counts how far the music has got in whole numbers too, in parts of a tick so small that every tempo moves it on by a whole number of them for each sample. So a step starts on the sample nearest to its exact time, and on the later one when two are as near, however long the song plays and however often the tempo changes. MIDI export can use the same ticks, at 800 to a beat.

## Two threads

| Thread | May do |
|---|---|
| Screen | Use `Editor`, send songs and commands to `LiveEngine`, read the playhead and levels |
| Sound | Only `LiveEngine::process()`. It never allocates, locks or waits |
| Any, while `process()` is not running | Call `LiveEngine::prepare()`. It allocates the memory for playing |
| MIDI, one or more of the system | Only hand a message to `MidiKeyboards`, which brings it to the screen's thread |

- **Songs go across whole.** `Handover` passes a finished, unchanging song. The screen's thread frees it once the sound thread has moved on to a newer one.
- **Play, stop, keys, jumps and play options** go through a queue, which the engine reads in the order they were sent. Play, stop, keys and play options act at the start of the next block; a jump waits for the step that plays now to end. Another tap replaces a waiting jump, and Stop cancels it. A block with no samples leaves commands waiting. A new sample rate starts the current step again, and the waiting commands follow.
- **Songs and commands keep their order.** They go through one `Inbox`. A song sent before Play is there when Play arrives, and a song that is opened after Stop is never heard before that Stop.
- **Commands mean what was on screen.** `LiveEngine` gives a command the identity of its place, from the song that the screen sent last. An edit in between can move them, but the engine never takes another one instead. What is gone is refused once, and playback goes on in order. See `core/playback/SongNames.h`.
- **The playhead** is one 64-bit number, so pattern and step always belong together. It is out of date while a command waits. `LiveEngine::settled()` says when it is not.
- **When each step plays** goes to the screen as a `StepCrossing` for each step, and another for the rest of the step when a change, such as a new tempo or an edit, alters its way. They go through a queue of their own, so only the sound thread works out tempo and shuffle. `LiveEngine::soundClock()` says which moment a second of sound belongs to, so a gliding playhead can go on between two blocks.
- **The folders and songs in the SONG window** come from `FolderReader` in `songfile/storage`, which has a thread for each folder that it reads. `LatestAnswer` in `app/files` starts one more for each question about a single song, such as whether it is still there before it opens. A drive that never answers would hold up whoever waits for it, so nobody does: not the screen, not the next folder and not the end of the app. These threads share only the disk and a flag that says whether somebody still wants the answer, and their answers go to the screen's thread.
- Saving takes a snapshot, so it can run on a third thread while the person goes on editing. Exporting as sound also takes a snapshot and runs on a third thread. Its box covers the page, so edits and the Save button cannot be used until it ends, but the file shortcuts still work, so Ctrl or Cmd with N can put another song on screen; the export is safe because it writes the song as it was when it began.

**Files and saving.** `SongKeeper` in `songfile/storage` saves the open song safely, writes recovery copies and decides when the dot for unsaved changes shows. `SongDesk` in `app/files` decides what happens next, such as New, Open, Save, Save as, Export project file and Export WAV or MP3, and asks the questions; its own file work runs through `BackgroundWork` rather than on the screen's thread. `SongBrowser` holds what the SONG window shows of the disk, including its first **..** row, and moves a song into a folder through `SongKeeper::moveFile` as one rename step of the disk. `SongIcons` reads the songs of a folder one after the other, away from the screen's thread, and draws their small pictures. It keeps them in memory only. `SongKeeper` has its own two threads and does not use `BackgroundWork`. `SoundExport` makes the WAV or MP3 file, and `ExportSaver` saves it, as it does the picture of a song. It has a thread and a `FileSaver` of its own. While it runs, `ExportBox` covers the whole page, so the Save button and editing cannot be used, but the file shortcuts (New, Save and Save as) and the close shortcuts pass, a save already under way goes on, and so do the recovery copies. Another song can be on screen by the time the export ends; the export keeps the song it began with. File work on the screen's thread includes reading settings at start and writing them about a second after a change through `SharedSettings`, which writes only what this copy has changed, so open copies keep each other's settings. The sound device, its buffer and its mode are always written together. That file work also includes making this run's own subfolder in the Recovery folder at start, trying again there when the folder could not be made (including from the once-a-second screen timer), and removing that subfolder at close if it is empty, not the Recovery folder. Check runs such as `--picture` do none of this: they do not read or write settings and get no `SongFiles`. Songs are `.rib` files and the person's own sounds are `.bit` files. On Windows, songs are kept in `Songs`, own sounds in `Sounds` and exports in `Exports` beside `RibBit.exe`, or in `RibBit` inside their Documents folder when the app cannot keep them beside itself; on a Mac they are always in `RibBit` inside Documents. The first export starts in `Exports`; later exports start in the last folder used for an export. Recovery copies and settings are in the app's private `PatternSequencer` folders; on Windows, recovery copies are in Local AppData and settings in Roaming AppData. Export project file writes an ordinary copy of the song through `SongKeeper::saveCopy`.

**MIDI keyboards.** `MidiInputs` in `app/midi` is all that the app knows of the system's MIDI, so tests bring keyboards of their own and never touch a real one. `MidiKeyboards` keeps them open and gives every message to its listeners on the screen's thread, with the keyboard that it came from. It leaves nothing out, because later a knob can move a slider. `KeyboardArea` is one listener. It takes each MIDI key as one more finger on the keys of the screen, so Write, chords, Undo and the green keys have one set of rules. `KeyboardArea::keyOfMidi` is the only place that says which note a key plays. Sound settings is another listener and shows the last message. A key waits for the screen's thread, as a click does.

## Decisions that others rely on

- **The shape of a song** is in `core/model/Pattern.h`: `rowCount` rows of patterns with `tracksInPattern` tracks and `stepCount` steps. `Song::order` is a list of `Column`, which holds a pattern or nothing for each row. A place in the grid is a `SlotPosition` with one of the 16 tracks; `rowOf()` and `inPattern()` say which row and which slot of the pattern that is. A place in the arranger is an `OrderSlot`. The file names the shape, and another one is refused.
- **A slot holds one thing:** nothing, one note, a stop or a pattern break. `Slot` cannot hold anything else.
- **Values cannot be out of range.** `Pitch`, `Tempo` and the others check once, when they are made. Use `from()` for data read from a file and `clamped()` for a knob.
- **Tracks and steps count from 0** in code, and from 1 on screen. Instrument numbers count from 1 in both.
- **A note has no length of its own.** It rings until the next note or stop on its track (a glide note on a held note carries the sound on instead and starts its Length time again), or until its sound dies away, or until the Length of its sound is over (Length is off by default).
- **MUTE and SOLO decide what sounds.** `silentTracks()` in `core/playback/SilentTracks.h` holds the rule: mute wins over solo, and while any track is on solo the others are silent. The mixer, the grid's silent-track sign and the mixer's sign all go by it.
- **A note has two colours.** Its fill shows the pitch and its border shows the instrument. The instrument's number in the synth strip has the same colour. Its tail has the colour of the fill and shows how long the note rings and how it fades. `synth/voices/Tails.h` works the tails out from the pattern, the sounds, the tempo and the shuffle whenever one of them changes, and they are not saved. Every stop is grey.
- **One note event may start several voices.** Nothing outside the synth counts voices.
- **Instruments store settings by name.** The names, ranges, units and defaults are in `synth/instruments/ControlTable.cpp`; Fine (`fine_tune`) is one of them, in hundredths of a semitone. A new control needs an entry in the `Control` list in `ControlTable.h`, a line in that table in the same order, and code in a voice.
- **Errors are values.** Work that can fail returns `Result` or `Status`, with a kind for code and a message for the person.

## Not built yet

Files that start with `STUB` say what they lack. In test 51, the largest gaps are MIDI export and MP3 export on a Mac. Live recording is part built: the round **Record** button writes notes and stops while the song plays, one key at a time on the cursor's track. The SONG window has Export WAV or MP3 and Export project file. It has no control for MIDI export yet.
