# How iConsequence fits together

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
                      Sequencer -> note events -> Synth -> 8 tracks -> Mixer -> sound card
```

**Changing the song.** `Editor` holds the open song and is the only way to change it. A command is a label and a function that changes a copy. When it succeeds and the result passes `findProblem()`, the copy becomes the song and the old one goes on the undo list. Undo therefore covers every command without code of its own. Everything between `beginGroup()` and `endGroup()` is one undo step, for a drag or a turn of a knob.

**Options stay out of the song.** The app's toggles, such as whether pasted gaps erase, are passed to the commands that use them.

**Playing it.** `Sequencer` takes a song and a number of samples, and lists the note events due in that stretch. It has no clock, so the same code runs live and in an export. `SongPlayer` joins it to the synth and the mixer. `LiveEngine` wraps that for the app.

## Timing

Musical time is counted in whole ticks, 200 to a step, so 1% of shuffle is exactly 1 tick and nothing is lost by adding. A step's start is its tick turned into samples and rounded once, to the nearest. It is always worked out from the last tempo change, never from the step before, so rounding errors cannot add up. MIDI export can use the same ticks, at 800 to a beat.

## Two threads

| Thread | May do |
|---|---|
| Screen | Use `Editor`, send songs and commands to `LiveEngine`, read the playhead and levels |
| Sound | Only `LiveEngine::process()`. It never allocates, locks or waits |
| Any, while `process()` is not running | Call `LiveEngine::prepare()`. It allocates the memory for playing |

- **Songs go across whole.** `Handover` passes a finished, unchanging song. The screen's thread frees it once the sound thread has moved on to a newer one.
- **Play, stop and keys** go through a queue and take effect at the start of the next block, in the order they were sent. A block with no samples leaves them waiting. A song sent before Play is always there when Play arrives. A new sample rate starts the current step again, and the waiting commands follow.
- **The playhead** is one 64-bit number, so pattern and step always belong together. It is out of date while a command waits. `LiveEngine::settled()` says when it is not.
- **When each step plays** goes to the screen as one `StepCrossing` per step, through a queue of its own, so only the sound thread works out tempo and shuffle. `LiveEngine::soundClock()` says which moment a second of sound belongs to, so a gliding playhead can go on between two blocks.
- Saving and exporting take a snapshot, so they can run on a third thread while the person goes on editing.

## Decisions that others rely on

- **A slot holds one thing:** nothing, one note, a stop or a pattern break. `Slot` cannot hold anything else.
- **Values cannot be out of range.** `Pitch`, `Tempo` and the others check once, when they are made. Use `from()` for data read from a file and `clamped()` for a knob.
- **Tracks and steps count from 0** in code, and from 1 on screen. Instrument numbers count from 1 in both.
- **One note event may start several voices.** Nothing outside the synth counts voices.
- **Instruments store settings by name.** The names, ranges, units and defaults are in `synth/instruments/ControlTable.cpp`. A new control needs an entry in the `Control` list in `ControlTable.h`, a line in that table in the same order, and code in a voice.
- **Errors are values.** Work that can fail returns `Result` or `Status`, with a kind for code and a message for the person.

## Not built yet

Files that start with `STUB` say what they lack. The largest gaps are the real synth, live recording, the project file, and WAV, MP3 and MIDI export. Playback works, with a few rare cases still to fix, such as taking a pattern out of the order while it plays.
