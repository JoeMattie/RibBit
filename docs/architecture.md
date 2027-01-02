---
type: Architecture
title: How RibBit fits together
description: Where to change RibBit and how a song edit reaches the speakers and the project file.
---

# How RibBit fits together

RibBit edits a song on the UI thread. Playback, saving, and export each read a snapshot of the song. That lets the musician keep editing while the sound device asks for samples or a save finishes.

The app connects four C++ libraries. Only the app uses JUCE. The [specifications](spec/) describe the intended behaviour. This page explains the implementation, with [a tempo edit](#the-path-of-an-edit) as an example.

## Where to make a change

| If you want to change | Start here |
|---|---|
| What a song can contain | [core/model](../core/model/) defines songs, patterns, instruments, and automation. [core/support](../core/support/) supplies bounded values, errors, progress, and cancellation. |
| What an edit does and what Undo restores | [core/edit](../core/edit/) defines commands, selection, recording, and history. [app/controls](../app/controls/) decides which command a gesture invokes. |
| When a note starts or a column ends | [core/playback](../core/playback/) turns musical time and the playing order into events. |
| How a control affects a sound | [synth/instruments](../synth/instruments/) defines the controls. [synth/voices](../synth/voices/) generates the samples. [app/synth](../app/synth/) displays the controls. |
| How tracks and effects combine | [synth/mix](../synth/mix/) processes audio. [app/mixer](../app/mixer/) handles gestures and displays levels. |
| Live playback or the audio device | [synth/engine](../synth/engine/) runs the player and exchanges data with the UI. [app/sound](../app/sound/) connects the player to the device. |
| What a project stores or how it reaches disk | [songfile/format](../songfile/format/) reads and writes the format. [songfile/storage](../songfile/storage/) manages files and recovery. [app/files](../app/files/) handles user choices. |
| Exported audio or MIDI | [export/render](../export/render/) supplies audio to [WAV](../export/wav/) and [MP3](../export/mp3/). [export/midi](../export/midi/) turns events into MIDI. |
| The page, input, or colours | [app/shell](../app/shell/) connects the panels. See the [app folder guide](../app/README.md) for the grids, keyboards, MIDI, skins, and desktop tools. |

The [layer check](../cmake/CheckLayers.cmake) enforces the library boundaries. Within the project, `core` stands alone. Both `synth` and `songfile` can use `core`. Only `export` can use both `core` and `synth`. After configuring the dev preset, `ctest --preset dev -L layers` checks the includes.

For example, the file reader needs to know which sound settings are valid. The app supplies [rules derived from the synth](../app/files/SynthRules.h). That keeps the reader independent of the synth.

## The path of an edit

Suppose a musician raises the tempo from 120 to 121 BPM during playback, then saves the song on desktop.

1. [ControlsArea](../app/controls/ControlsArea.cpp) clamps the new value to the range of `Tempo`. Its `changeSpeed` checks whether the workspace allows the change while automation is armed.
2. [Workspace::change](../app/controls/Workspace.cpp) passes the command through `changeDuringChord` and `edit` to [Editor::apply](../core/edit/Editor.cpp). The [setTempo command](../core/edit/SongCommands.cpp) sets `song.tempo` on a copy.
3. The editor checks the result with `findProblem()`. A failed command leaves the current song intact. An unchanged copy adds no history. For a change, the editor retains the previous snapshot for Undo, replaces the current song, and calls `onChange`.
4. [AppModel](../app/shell/AppModel.cpp) sends `editor.snapshot()` to `engine.setSong()`, calls `desk.songChanged()`, and posts a change message for the views.

Playback and saving now proceed independently.

- **Playback.** [LiveEngine::setSong](../synth/engine/LiveEngine.cpp) publishes a prepared song. On the audio thread, [SongPlayer](../synth/engine/SongPlayer.cpp) asks the sequencer for events and the synth for samples. [Sequencer](../core/playback/Sequencer.cpp) advances the clock at 121 BPM from the position already reached. It need not restart the pattern.
- **Saving.** [SongDesk::tellKeeper](../app/files/SongDesk.cpp) gives the song to its keeper, adjusting the title to match the file if needed. **Save** captures the current state in [FileSongKeeper::save](../songfile/storage/SongKeeper.cpp). [FileWriter](../songfile/format/FileWriter.cpp) writes the integer `tempo` into the `.rib` file. [SongReader](../songfile/format/SongReader.cpp) checks its bounds on open.

If the musician changes the tempo again during the save, that save still writes 121. The keeper tracks the newer edit separately.

## Who owns the state

[AppModel](../app/shell/AppModel.h) owns the editor, workspace, engine, and sound output. Panels borrow references through [AppContext](../app/shell/AppContext.h). The shell outlives the panels. At shutdown, the desktop server stops before the objects it uses, and sound output stops before the engine goes away.

| Lifetime | Owner and contents |
|---|---|
| Across saves and opens | [Song](../core/model/Song.h) holds the arrangement, notes, instruments, pad assignments, mixer settings, and automation. The file stores the musical data. Some fields, such as runtime identities, exist only in memory. |
| While a song is open | [Editor](../core/edit/Editor.h) holds the current snapshot and history in `EditedSong`. Opening a file clears that history. Switching between **X** and **Y** swaps the edited state, so each song keeps its history. On desktop each has its own [SongKeeper](../songfile/storage/SongKeeper.h). |
| During interaction | [Workspace](../app/controls/Workspace.h) coordinates the cursor, selections, held keys, and recording. An option such as whether pasted gaps erase goes into the command that needs it. |
| During playback | [SongPlayer](../synth/engine/SongPlayer.h) runs the sequencer, synth, and mixer. Voices, effect tails, and the current values of automated controls belong to playback. |
| Across desktop sessions | [SharedSettings](../app/files/SharedSettings.cpp) writes changed preferences so separate instances can keep each other's settings. Device, buffer, and mode travel together. |

A drawing worker keeps an immutable [Palette](../app/look/Palette.h). It can finish a song picture even if the UI switches skins. A note's fill shows pitch and its border shows the instrument. The song stores custom instrument colours.

The [browser app](../app/browser/) shares `AppModel` and `PageView` with desktop. Its [song menu](../app/browser/desktop/song.cpp) handles native files and its [local recovery](../app/browser/site/recovery.js) keeps the two songs in the browser. [Classic](../web/) has a separate editor and uses `.ribweb` projects.

### Gestures and recording

A command supplies a label and a change to apply. The editor can restore the earlier snapshot without an inverse command. Between `beginGroup()` and `endGroup()`, the UI can publish each change of a drag while keeping one undo step.

[MidiKeyboards](../app/midi/MidiKeyboards.cpp) delivers system MIDI messages to listeners on the UI thread. The [keyboard](../app/keyboard/) shares the rules for on-screen and MIDI notes. [InstrumentKnobs](../app/synth/InstrumentKnobs.cpp) keeps controller assignments in settings and waits for [pickup](manual/midi-knobs.md#pick-up-the-slider-value).

During live recording, keys sound immediately. The workspace uses step crossings from the engine to place notes and stops in a [Take](../core/edit/Take.h). The take groups the writes and any notes erased by **Rec. wipes** into one undo step. Undo ends the take and turns off **Record** while leaving **Write** on.

## Two threads

The UI and audio threads meet at [LiveEngine](../synth/engine/LiveEngine.h). The device sets the deadline for each block of samples. Code on the audio thread must never allocate, lock, wait, access files, or log.

[EngineSource](../app/sound/EngineSource.cpp) calls `prepare()` while `process()` is idle. Preparation allocates playback storage. A sample rate change restarts the current step and preserves pending commands. On each audio callback, `process()` fills the stereo buffers. The app applies listening volume afterwards.

### What crosses the boundary

| Direction | Data and guarantee |
|---|---|
| UI to audio | [PlayableSong](../synth/engine/PlayableSong.h) holds an immutable snapshot with prepared instruments and automation. [Handover](../synth/engine/Handover.h) lets audio take the newest version. The UI can reclaim a skipped version on the next publication. It retains a version in use until audio moves on. |
| UI to audio | [Inbox](../synth/engine/Inbox.h) orders song publications with queued commands. A song sent before **Play** is available to that command. A song opened after **Stop** cannot sound before the stop. A full command queue returns `false` and drops the command. |
| Audio to UI | The playhead reports a consistent state and position. `settled()` tells the UI whether pending commands still make it stale. [Step crossings](../synth/engine/StepTimes.h) let the playhead, recording, and mixer follow the same timing. [AppModel](../app/shell/AppModel.cpp) accounts for device delay when it updates the display. |

Commands wait for a song and a nonempty block. A jump takes effect at a step boundary. A later jump replaces it and **Stop** cancels it. [SongNames](../core/playback/SongNames.h) identifies the requested place in the song the UI last sent. If an edit moves the place, playback follows it. If the place disappears, the engine refuses the jump and continues in order.

Switching views leaves the other song audible. Only one song advances at a time. When the other song is playing, **Play** requests a handoff at the end of its current step. The incoming song uses its own tempo.

### Work outside the callback

Playing recorded audio backwards differs from sequencing notes in reverse. [KeptSound](../synth/engine/KeptSound.h) retains recent audio. For missing audio, [SoundAhead](../synth/engine/SoundAhead.h) renders columns forwards on a [worker thread](../app/sound/SoundAheadThread.cpp). It includes the preceding column for held notes and echoes. The callback reads prepared results without waiting. Missing audio stays silent until the worker supplies it.

On desktop, [FolderReader](../songfile/storage/FolderReader.h) and [LatestAnswer](../app/files/LatestAnswer.h) isolate requests that a stalled drive might never answer. The UI can move on to another folder. The UI calls the keeper, which does file work on other threads and delivers answers on the UI thread. Keep the keeper alive until the callback returns. Settings and recovery folder setup still involve file access on the UI thread.

## Timing

[Timing](../core/playback/Timing.h) assigns 200 ticks to a step and four steps to a beat. Each percentage point of shuffle delays every second step by one tick. A note's `offset24` delays it by twenty-fourths of the interval to the next step, including shuffle.

At 120 BPM and 44,100 samples per second, a straight step lasts 5,512.5 samples. Rounding every step down would lose 64 samples in 128 steps. [MusicClock](../core/playback/MusicClock.h) accumulates integer fractions of a tick and rounds each boundary to the nearest frame. Ties go to the later frame. [MIDI export](../export/midi/MidiFile.cpp) uses 800 ticks per beat.

[Sequencer::render](../core/playback/Sequencer.h) advances by the requested number of frames. It needs no wall clock, so an [offline render](../export/render/SongRender.cpp) can use the same player at whatever speed the computer allows. Half speed and reverse are live choices. Neither rewrites the tempo or changes export.

## Decisions that others rely on

### Positions and identities

[Pattern](../core/model/Pattern.h) defines the file shape. Each column of `Song::order` can reference one pattern per row. Four rows of four tracks make 16 tracks, each with 32 steps. A different file shape is invalid.

- Use `OrderSlot` for the arrangement and `SlotPosition` for a track and step. `rowOf()` and `inPattern()` map the latter to a pattern. Track and step indices start at zero in code and one on screen. Instrument numbers start at one in both.
- A slot holds nothing, a note, a stop, or a pattern break. A break ends all patterns in the column before that step. Automation has separate storage.
- Use `from()` for external values and `clamped()` for controls. Operations that can fail return `Result` or `Status` with an error kind and a message.
- Preserve [Identity](../core/model/Identity.h) across moves and Undo. Give a new pattern, column, or instrument sound its own identity when duplicating it. Reusing a number must never redirect a pending jump or retune a ringing voice.

### Edits during playback

Notes, breaks, tempo, and shuffle can change between blocks. The sequencer normally keeps the current column's patterns until the column ends, even if an edit removes them. A pattern added to an empty row can join immediately. Undo can remove a pattern that began empty there.

With **Instrument Track Lock Mode** on, use `instrumentOn()` or `slotsOf()` to resolve a note's instrument. The track determines it. The editor stores the instruments for the topmost occurrence of each pattern. Unlocking can create copies for other rows. Pad overrides survive the lock.

A switch, including Undo or Redo, takes effect for playback at the next column. [Sequencer](../core/playback/Sequencer.h) documents how rows follow copies until then. At that boundary the sequencer ends every held note because the pattern containing its stop may have disappeared.

### What still sounds after a change

A note has no stored duration. The next note or stop on its track can release it. The sound can also die away or reach its **Length**. Glide continues a held sound and restarts its length timer. [Tails](../synth/voices/Tails.h) derives the grid display from the song.

A held or fading note follows changes to its own sound, track and master levels, mute, and solo. Replacing the sound in its slot leaves the old voice with its original sound. Opening a different song changes `Song::identity`. Existing voices retain their sound, levels, mute, and solo while the new song starts beside them. The [sounding note tests](../tests/sound/SoundingNotesTest.cpp) check this distinction.

A grid preview during playback uses separate voices on the same mixer channel. A live keyboard note takes over its track until the next sequenced note or stop. One event can start several voices. Only the synth needs to count them.

### Controls and automation

The [control list](../synth/instruments/ControlTable.h) and [table](../synth/instruments/ControlTable.cpp) share an order. Instruments store settings by name. A new sound control needs its range, unit, default, and implementation in the synth. An arp note can supply its own pitches while taking speed from the instrument. [Arpeggio](../synth/voices/Arpeggio.h) uses straight steps even when shuffle moves the notes.

[SongAutomation](../synth/engine/SongAutomation.h) prepares changes and slides off the audio thread. [HeardSettings](../synth/engine/HeardSettings.h) applies them over saved values. Mixer changes apply before notes on the step. A value holds through a loop until another change or a manual adjustment. Starting partway through a song reconstructs prior changes.

The UI can show a moving control without editing the song. Editing a selected automation point or [recording a control change](manual/automation.md#record-a-control-change) writes into the pattern. The selected track supplies the target row. With **Follow** during playback, the playhead supplies the step.

### Mixer routing

[SilentTracks](../core/playback/SilentTracks.h) defines the rule shared by playback and the grid. A track inherits both mute and solo from its group. Mute wins. If any track or group has solo on, only unmuted tracks with solo can sound.

- [EffectRack](../synth/mix/EffectRack.h) processes shared inserts in slot order. Sends take copies after track and group level, mute, and solo. A send can feed the master, a group, or another send. [canGoTo](../core/model/EffectGoals.h) guards against cycles.
- [GroupEffects](../synth/mix/GroupEffects.h) processes each group of four tracks together before its fader. [EffectChain](../synth/mix/EffectChain.h) runs the master effects before master volume and limiting. A Maximizer belongs in a group or the master rack.
- [Moving an effect](../core/edit/MoveEffect.cpp) also moves its settings and automation. Moves within the shared rack preserve track amounts and routing. Routing belongs to the song and stays out of presets and automation.
- The live [metronome](../synth/engine/Metronome.h) clicks every fourth step starting on step one. It uses the saved master level and follows Maximizer latency so master automation cannot hide it or put it out of time. Exports omit the click.

## Files and export

The [file version rules](spec/saving-and-export.md#versions-of-the-files) depend on the data a song uses. Check both effect slots and automation targets. Group slots five through eight require version 34. Custom pad assignments require 35 even during track lock. A nonzero note offset requires 36. The highest of these requirements sets both the format and the oldest reader. The writer omits zero offsets.

A song can contain its own saved sounds. `Song::originOf()` tracks the source of an instrument so the app can tell whether a kept sound changed. Desktop files include songs in `.rib`, sounds and waves in `.bit`, effect presets in `.pedal`, and skins in `.skin`. [AppFolders](../app/files/AppFolders.cpp) defines the default locations.

**Export project file** uses `SongKeeper::saveCopy`. [SoundExport](../app/files/SoundExport.cpp) renders a snapshot and [ExportSaver](../app/files/ExportSaver.h) handles output separately from project saves. Even if a shortcut opens another song, the export finishes with the original snapshot. [MIDI export](../export/midi/MidiNotes.cpp) collects note events. It can account for tracks opened by automation without writing RibBit automation into the MIDI file.

## Not built yet

The [MP3 build rules](../export/mp3/sources.cmake) select the system encoder on Windows and `NoMp3Encoder.cpp` elsewhere. Mac MP3 encoding remains planned in the [export specification](spec/saving-and-export.md#ours-mp3-and-wav). See the [platform and licence decision](decisions/stack-and-licence.md#exporting-songs-wav-and-mp3) for the constraints on encoder choice.
