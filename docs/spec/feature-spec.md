# iConsequence feature spec

iConsequence is a free, open-source pattern sequencer with a built-in synthesizer. It works like the iPad app iSequence HD. This spec describes how iSequence HD behaves, in enough detail to build our version without looking at iSequence again. The tables describe what iSequence does. What **ours** will do is kept apart, under headings that start with "Ours". The last column of each table is where Louie decides.

**Settled already (Louie):**

- The pattern is one fixed page that never scrolls. A playhead moves across it from left to right.
- Rows are tracks, not pitches. Each slot holds a note value. All 8 tracks are visible at once.
- Patterns and pages, not a full music workstation. Simplicity and constraints are the point.
- No samples of any kind. All sounds come from the synth, and drums are ordinary synth presets that you can open and edit. See [synth-proposal.md](synth-proposal.md).
- Louie has also answered questions about the playhead, play, undo, pattern length, chords, the cursor, pasting, moving, loudness, how long notes last and live recording. The answers are in [Ours: the grid](#7-ours-the-grid). Those about MUTE and SOLO, instruments and the master volume are in [Ours: tracks, instruments and mixing](#2-ours-tracks-instruments-and-mixing).

**Status:** all three parts of this file can be built from: the grid, patterns and song arrangement, and tracks, instruments and mixing.

## How to read this

| Label | Meaning |
|---|---|
| **Observed** | Done in the installed app, and seen on screen or measured in a file exported from our own test song. |
| **Read** | Taken from the maker's manual or App Store page, with a link. Not confirmed in the app. |
| **Guess** | Our best explanation, with the reason. Not a fact. |
| **Possible bug** | Added next to a label when something looks broken, missing or inconsistent. It may not be the intended design. Each one has a number (B1, B2…) and is listed in [Possible bugs](#possible-bugs). |

Labels for our own app:

| Label | Meaning |
|---|---|
| **Decided** | Louie has answered. It needs no further approval. |
| **Proposal** | Our suggestion for our app. Louie can still change it. |
| **First version** / **Later** | When we build it. The first version is: the fixed 8 by 32 grid, a synth, multiple patterns, song arrangement, save and load, volume, MUTE and SOLO for each track, the project file, and MP3, WAV and MIDI export. |

- **Keep / change / skip** is empty for Louie to fill in.
- Steps are counted 1 to 32 and tracks 1 to 8, from the top left.
- "Manual" means the maker's [iSequence for iPad 2.1 user manual (PDF)][m]. It is older than the installed app. The app's own Help has the same chapters.
- The app was tested as an iPad app running on a Mac, using simulated single-finger touches. Two-finger actions, such as chords, could not be tested. Sound was checked by measuring exported files, not by ear.

## Where the rest is

| Topic | File |
|---|---|
| The grid | [This file](#the-grid) |
| Patterns and song arrangement | [This file](#patterns-and-song-arrangement) |
| Tracks, instruments and mixing | [This file](#tracks-instruments-and-mixing) |
| Saving, the project file, and MP3, WAV and MIDI export | [saving-and-export.md](saving-and-export.md), written separately |
| Effects, automation, and iSequence's sampler | [later-features.md](later-features.md), written separately |
| The synth | [synth-proposal.md](synth-proposal.md), written separately |

A link works once that file has been added to the project.

---

# The grid

## In short

- A pattern is 8 tracks by 32 steps. Four steps make a beat, so a full pattern is 8 beats, or two bars of 4/4.
- A slot is empty, or holds one of three things: a **note**, a **stop** or a **pattern break**.
- A note has no length setting. It sounds until the next note or stop on the same track, or until the sound itself dies away.
- A note stores four things: pitch, instrument number, velocity and whether it glides.
- Any track can play any instrument, and one track can mix instruments.

## 1. Layout

```
+--------------------------------------------------------------------------+
| SONG STRIP: pattern boxes, song name, clock | screens | |<<  REC  PLAY   |
| song buttons, SONG                | SHOP OPTS HELP | SLOW METRO LOOP     |
+--------------------------------------------------------------------------+
| ==  <- playhead: a short yellow dash above track 1, one step wide        |
|       1 . . .  5 . . .  9 . . .  13 . . .| 17 . . .  21 . . .  25 . . .  |
| tr 1  # . . .  # . . .  # . . .  #  . . .| #  . . .  #  . . .  #  . . .  |
| tr 2                                     |                               |
| tr 3                                     |                               |
| tr 4                                     |                               |
| -----------------------------------------+------- heavier line --------- |
| tr 5                                     |                               |
| tr 6-8                                   |                               |
+--------------------------------------------------------------------------+
| NOTE: velocity, GLISS | SELECT: track, all | EDIT: cut copy paste clear  |
|                       |                    |       transpose MORE        |
|                       |                    | MODE: move, AUTOMATION      |
+--------------------------------------------------------------------------+
| SET  [1: instrument]  v  ^  EDIT  (VOL)(PAN)(GLIDE)   GLISS  POLY  REC   |
| keyboard scroll bar                                                      |
| piano keyboard, 14 white keys   (or 12 drum pads)                        |
+--------------------------------------------------------------------------+
| < STEP  |  STEP >  |  STOP NOTE  |  PATTERN BREAK  |  CLEAR              |
+--------------------------------------------------------------------------+
#  = lighter column on the first step of each beat (the diagram stops at 28)
```

| Feature | What it does, with exact values | Evidence | Keep / change / skip |
|---|---|---|---|
| Grid size | 8 rows (tracks) by 32 columns (steps). It fills the full width, with square slots. It never scrolls or zooms. | Observed | |
| Track and step labels | None. There are no track names, track numbers or step numbers on the grid. | Observed | |
| Beat shading | The first column of every 4 is lighter: steps 1, 5, 9, 13, 17, 21, 25 and 29. | Observed | |
| Heavier lines | One vertical line in the middle, between steps 16 and 17 (the bar line). One horizontal line between tracks 4 and 5. | Observed | |
| Cursor | One slot has a pale blue outline. It marks where typed notes go, and its track is the current track. | Observed | |
| Selection | Selected slots get a pale tint. The cursor sits on the top left slot of a dragged selection. | Observed | |
| Playhead | A thin yellow dash, one step wide, on the top edge of the grid above track 1. It jumps from step to step rather than gliding. It is not a full-height bar. Ours will differ: see [section 7](#7-ours-the-grid). | Observed; the [manual, p. 9][m9] also describes a thin mark over track 1 | |
| Always visible | The top panel stays put on the screens tried here: the song strip, screen buttons and transport. The grid, note tools, instrument strip, keyboard and bottom buttons share one screen. | Observed | |
| What hides the lower half | AUTOMATION replaces the note tools, keyboard and bottom buttons with a value display. The grid stays visible above it. | Observed | |
| What hides the grid | The mixer and Help cover everything below the top panel. | Observed | |

### Controls around the grid

| Control | What it does | Evidence | Keep / change / skip |
|---|---|---|---|
| VEL slider | Velocity of new notes, and of the note under the cursor. See section 3. | Observed | |
| GLISS (left, by VEL) | Turns glide on or off for the note under the cursor. | Observed | |
| SELECT: button with one line lit | Selects the cursor's whole track. | Observed | |
| SELECT: button with all lines lit | Selects the whole pattern. | Observed | |
| EDIT: five icons | Left to right: cut, copy, paste, clear, transpose. | Observed | |
| EDIT: MORE | A menu with more actions on the selection. It did not open here. See section 4. | Read, [manual, pp. 16–17][m16]; **Possible bug B1** | |
| MODE: four-way arrow | Move mode on or off. | Observed | |
| MODE: AUTOMATION | Opens the per-step value display. The bar-graph button in the top panel opens the same display. | Observed | |
| SET, arrows, EDIT, instrument name | Load, choose and edit the current instrument. See [Tracks, instruments and mixing](#tracks-instruments-and-mixing). | Observed (SET and arrows); Read, [manual, p. 46][m46] (EDIT) | |
| VOL, PAN, GLIDE knobs | Settings of the current instrument, not of a note. See section 3. | Observed (GLIDE); Read, [manual, p. 6][m6] (VOL and PAN) | |
| REC (by the keyboard) | Blue: keys write into the grid. Off: keys only play. | Observed | |
| Keyboard scroll bar | Drag to reach other octaves. | Observed | |

## 2. Entering notes

### How a slot looks

| Slot | Look | Evidence | Keep / change / skip |
|---|---|---|---|
| Empty | Just the background. | Observed | |
| Note | A solid coloured box with two lines of white text. The top line is the note name, such as `C-2` or `C#2`. The bottom line is the two-digit instrument number, such as `01`. | Observed | |
| Colour | Set by instrument number, not by track. Five colours, then they repeat. See [Instruments](#instruments). | Observed | |
| Velocity line | A white horizontal line between the two lines of text. It is full width at top velocity, shorter below that, and gone at zero. | Observed | |
| Glide note | The instrument number is replaced by a small peak shape, like `/\`. | Observed | |
| Stop | No box. A white vertical bar, broken in the middle. | Observed | |
| Pattern break | No box. A white "back to start" symbol (bar and left arrow), drawn twice, one above the other. | Observed | |

### Actions and where the cursor goes

"Auto advance" is an option, off by default. See the options table below.

| Action | What it does | Cursor afterwards | Evidence | Keep / change / skip |
|---|---|---|---|---|
| Tap a slot | Moves the cursor there and selects that one slot. It never creates a note. | On the tapped slot | Observed | |
| Hear a note by tapping it | Plays the note in the tapped slot, if the option is on. | – | Read, [manual, p. 18][m18] | |
| Press a key, REC on, stopped | Writes the note at the cursor with the current instrument and the VEL value. It replaces whatever was there, including velocity and glide. | Stays. With auto advance, moves 1 step right and wraps from 32 to 1 on the same track. | Observed | |
| Press a key, REC off | Writes nothing. | Stays | Observed | |
| Slide a finger along the keys | Each key touched counts as a new press. A slide from C-2 to A-2 wrote six notes, with auto advance on. | As above | Observed | |
| < STEP and STEP > | Move the cursor 1 step on the same track. They wrap at both ends: 1 back goes to 32. | Moves 1 step | Observed, in both directions | |
| Hear the row on STEP | STEP also plays the notes in that step, if the option is on. | – | Read, [manual, p. 18][m18] | |
| STOP NOTE | Writes a stop at the cursor, replacing what was there. Only the cursor slot changes, even with a larger selection. | Stays, even with auto advance on | Observed | |
| PATTERN BREAK | Writes a pattern break at the cursor. See section 5. | Stays, even with auto advance on | Observed | |
| CLEAR (bottom right) | Empties every selected slot. With nothing extra selected, that is the cursor slot. | Stays | Observed | |

### Entering notes while playing

| Situation | What happens | Evidence | Keep / change / skip |
|---|---|---|---|
| Playing, keyboard REC on, round record button off | The same as when stopped. Notes go in at the cursor, not at the playhead. | Observed | |
| Playing, keyboard REC on, round record button on ("live") | Notes go in at the playhead, on the cursor's track. The cursor follows the playhead. | Observed | |
| Live timing | A note snaps to the **nearest** step, so a slightly early press still lands on the beat. | Observed: 8 taps at known times, with steps 0.75 s long. Rounding down would not fit them. | |
| Live key release | Letting go writes a stop at the step nearest the release. | Observed | |
| Live short taps | If press and release round to the same step, no stop is written. The note then rings until the next event on that track. | Observed; **Possible bug B2** | |
| Live chords | With POLY on, keys held together are written to several tracks at once. | Read, [manual, p. 7][m7] and [p. 21][m21] | |
| Which tracks a chord uses, and what happens past track 8 | Probably the cursor's track and those below it. | Guess: the manual's chord example starts by putting the cursor on track 3. Needs two fingers to test. | |

### Keyboard and pads

| Feature | Values | Evidence | Keep / change / skip |
|---|---|---|---|
| Range | C-0 to C-7, 85 notes. `C-2` is middle C (261.6 Hz, MIDI note 60). C-0 is MIDI 36 and C-7 is MIDI 120. | Observed, on screen and from exported MIDI and audio | |
| Shown at once | 14 white keys, just under 2 octaves. It starts at F-1 to E-3. Every C is labelled. | Observed | |
| Drum kits | The piano becomes 12 pads in 2 rows of 6. Top row: C, D, E, F#, G#, A#. Bottom row: C#, D#, F, G, A, B. They write notes in octave 0. | Observed | |
| POLY | Off by default. On: several keys can sound together. In our single-key tests it changed nothing in the grid, so one key at a time still writes to one track. | Observed (single keys); Read, [manual, p. 7][m7] (chords) | |
| GLISS (by POLY) | Lights up, but notes entered with it on looked the same as notes without it, both stopped and live. | Observed; **Possible bug B3** | |
| Overlapping keys, POLY off | Pressing a second key while holding the first glides between them, and this can be recorded. | Read, [manual, p. 7][m7]. Needs two fingers to test. | |

### Options that affect the grid (OPTS)

| Option | Default | What it does | Evidence | Keep / change / skip |
|---|---|---|---|---|
| Auto advance on note enter | Off | Moves the cursor 1 step after each note. | Observed | |
| Play note on block touch | On | Tapping a note plays it. | Default Observed; effect Read, [manual, p. 18][m18] | |
| Play row on step | On | STEP plays the notes in that step. | Default Observed; effect Read, [manual, p. 18][m18] | |
| Change instrument on block touch | Off | Tapping a note makes its instrument the current one. | Observed | |
| Set velocity for selection | Off | VEL changes every selected note, not just the cursor's. | Observed | |
| Change playback position on touch | Off | Tapping a slot during playback moves the playhead to that step. | Observed | |
| Transpose drum instruments | Off | Lets transpose change drum-kit notes. When off, drum notes are left alone with no message. | Observed | |
| Low latency | Off | Not in the manual, and not tested. | Default Observed | |

## 3. What a slot stores

### Stored in each note

| Value | Range and step | Default | How it is edited | Evidence | Keep / change / skip |
|---|---|---|---|---|---|
| Pitch | C-0 to C-7, in semitones | The key pressed | Enter it again, or transpose | Observed | |
| Instrument number | 1 upwards. Highest number not checked. | The current instrument | Enter the note again, or MORE > Set instrument | Observed (stored per note); Read, [manual, p. 16][m16] (Set instrument) | |
| Velocity | 0 to 100% on a smooth slider with no number shown. Exports to MIDI as 0 to 127. | The slider's position, which starts at 100% | Put the cursor on the note and move VEL | Observed | |
| Glide on or off | On or off | Off | GLISS next to VEL | Observed | |

**Velocity details.** Loudness follows the slider almost in a straight line: slider positions of 76%, 52% and 28% gave 78%, 54% and 30% of full level. The slider does not move to show the velocity of the note you tap. It keeps its last position, and the next note you enter uses it. (Observed)

### Not stored in the note

| Value | Belongs to | What we know | Evidence | Keep / change / skip |
|---|---|---|---|---|
| Length | Nothing | There is no length value. See "When a note stops". The [App Store page][as] mentions adjusting note duration, but no such control was found on the grid. | Observed | |
| Instrument volume (VOL) | Instrument | Changes every note using that instrument. No number shown. | Observed | |
| Pan (PAN) | Instrument | Left to right, centre by default. The App Store page lists panning as a note edit, but no per-note pan was found. | Default Observed; the rest Read, [manual, p. 6][m6] | |
| Glide time (GLIDE) | Instrument | See "Glide". No number shown. | Observed | |
| Track volume | Track | Set by the mixer fader. | Read, [manual, p. 30][m30] | |
| Volume by step | Pattern, for each track and step | Drawn in AUTOMATION. See section 4. | Observed | |
| Tempo and shuffle | Song | See section 6. | Observed | |

### When a note stops

A note starts exactly on its step. It is let go at the first of these on the **same track**:

1. The next note, whatever its instrument, unless it is a glide note.
2. The next stop.

A **glide note** does not let the sounding note go. It bends it to a new pitch instead. See [Glide](#glide).

"Let go" means the instrument's own fade-out begins. The sound is not chopped off.

| Case | Result | Evidence | Keep / change / skip |
|---|---|---|---|
| Note, then a stop 4 steps later | Full sound until the stop, then the fade-out. | Observed | |
| Note, then another note | The first note fades exactly as it would after a stop, while the second starts. The two fades matched closely at every point measured. | Observed | |
| Next note uses a different instrument, without glide | The first note is still let go. | Observed | |
| Notes on other tracks | No effect. Tracks are independent. | Observed | |
| Nothing follows | The note keeps sounding, unless the sound ends on its own, as drums do. | Observed | |
| End of the pattern | The note carries on into the next pattern until a note or stop there. | Observed | |
| Note right after a note, with no gap | No stop is needed between them. | Observed | |
| POLY on or off | Affects live playing and recording only. Playback always has one note per track, so a 3-note chord needs 3 tracks. | One note per track: Observed. No effect on playback: Guess, because POLY is a keyboard button and nothing about it shows in the slots. | |

**Example at 120 BPM:** a note on step 1 and a stop on step 5 sounds for 4 steps, which is 0.5 seconds, plus the fade-out. The shortest length is 1 step.

### Glide

| Feature | Exact behaviour | Evidence | Keep / change / skip |
|---|---|---|---|
| What a glide note does | The sound already playing on the track slides to the new pitch. It does not start again from its attack. | Observed | |
| Slide shape | A straight line in frequency (Hz). It starts on the glide note's step. | Observed: C-2 to G-2 passed 277, 309, 342 and 374 Hz at even intervals | |
| Slide time, default knob position | 1 step | Observed, with the preset we used | |
| Slide time, knob at minimum | About ¼ step (about 30 ms at 120 BPM) | Observed | |
| Slide time, knob at maximum | About 16 steps (about 2 s at 120 BPM and 4 s at 60 BPM), estimated from the first part of the slide | Observed | |
| Follows tempo | Yes. The time is a number of steps, not of seconds. | Observed at 60 and 120 BPM | |
| Glide note with a different instrument | The sound already playing slides, and **keeps its own instrument**. The glide note's instrument is not heard. | Observed: a glide note of instrument 2 after a sounding note of instrument 1 gave almost the same audio as one of instrument 1 | |
| Whose glide time is used then | Not known. Both instruments had the same setting in our test. | – | |
| Glide note with nothing sounding before it | Plays as a normal note at its own pitch. | Observed | |

## 4. Selection and editing

### Selecting

| Feature | Exact behaviour | Evidence | Keep / change / skip |
|---|---|---|---|
| Drag | Selects a rectangle across steps and tracks, starting from the first slot touched. | Observed | |
| Drag left or up | Does not work. The selection only grows right and down from where you start. A straight drag left or up selects one slot. | Observed; **Possible bug B4** | |
| Track button | Selects all 32 steps of the cursor's track. | Observed | |
| All button | Selects the whole pattern. | Observed | |
| Deselect | Tap any slot. | Observed | |

### Cut, copy, paste, clear

| Feature | Exact behaviour | Evidence | Keep / change / skip |
|---|---|---|---|
| Copy and cut | Keep the whole rectangle, including empty slots, stops and breaks. Cut also empties it. | Observed (copy); Read, [manual, p. 15][m15] (cut with notes in it) | |
| Paste position | The top left of the copied block goes to the cursor. | Observed | |
| Paste over existing notes | Replaces everything in the rectangle. Empty slots in the block **erase** what was under them. | Observed | |
| Cursor after paste | Moves right by the width of the block, so pressing paste again repeats it. Past step 32 it wraps: a 3-wide paste at step 31 leaves it on step 2. | Observed | |
| Paste past the right edge | The extra steps are dropped. They do not wrap round. | Observed | |
| Paste past the bottom | The extra tracks are dropped. | Observed | |
| Paste into another pattern | Works. | Observed | |
| Clear icon | Empties the selection. The bottom CLEAR button does the same. | Observed | |
| Confirmation | None for cut, paste or clear. | Observed | |
| Undo | None found anywhere on the main screen. | Observed | |

### Transpose

| Feature | Exact behaviour | Evidence | Keep / change / skip |
|---|---|---|---|
| Choices | A small panel with -5, -3, -2, -1, +1, +2, +3 and +5 semitones. It stays open, so you can press again. | Observed | |
| Out of range | If any selected note would leave C-0 to C-7, nothing changes at all and a message appears. | Observed | |
| Drum notes | Skipped, unless the "Transpose drum instruments" option is on. | Observed | |

### MORE menu

MORE did nothing here (**Possible bug B1**), so everything in this table comes from the manual. Louie remembers the menu differently, as a set of editing toggles like those in OPTS, and will check on an iPad.

| Command | What it should do | Evidence | Keep / change / skip |
|---|---|---|---|
| Set instrument | Gives every selected note the current instrument number. | Read, [manual, p. 16][m16] | |
| Rotate right | Moves everything in the selection 1 step right. The last note event comes back at the start of the selection. The manual speaks only of note events, and shows one track. What happens to empty slots, stops and breaks is not said. | Read, [manual, p. 17][m17] | |
| Rotate left | The same, to the left. | Read, [manual, p. 17][m17] | |
| Bounce selection | Asks for a name, then records the selection as one audio sample for use in an instrument. | Read, [manual, p. 17][m17] | |

### Move mode (four-way arrow)

| Feature | Exact behaviour | Evidence | Keep / change / skip |
|---|---|---|---|
| Turning it on | The button lights blue and stays on until pressed again. | Observed | |
| Drag inside the selection | Moves the whole block across steps and tracks, keeping your finger on the same slot of the block. | Observed | |
| Start outside the selection | Selects the slot you touched and moves that one instead. | Observed | |
| Dropping on existing notes | Moved notes replace what they land on. Empty slots in the block do **not** erase, unlike paste. | Observed | |
| Passing over notes on the way | Leaves them unharmed. | Observed | |
| Dragging past the right edge | Slots pushed off the edge are lost when you let go. | Observed | |

Ours has no move mode. See [Dragging notes: move or copy](#dragging-notes-move-or-copy).

### AUTOMATION

This covers only what touches the grid. Effect settings come in a later section.

| Feature | Exact behaviour | Evidence | Keep / change / skip |
|---|---|---|---|
| Display | One bar for each of the 32 steps, lined up under the grid. | Observed | |
| What can be drawn | The current track's volume, plus settings of effects A to E. | Observed (volume); Read, [manual, p. 42][m42] (effects) | |
| Current track | Tapping a slot on another track switches the display to that track. | Observed | |
| Drawing | Drag across the bars to set values. | Observed | |
| Steps with no value | Shown dimmer. They hold the last value set before them. | Observed | |
| Removing a value | Tap or drag along the dark strip under the bars. | Observed | |

## 5. Playhead and transport

| Control or event | Exact behaviour | Evidence | Keep / change / skip |
|---|---|---|---|
| Play | Starts from **step 1 of the pattern on screen**, not from where it stopped. Button lights blue. | Observed | |
| Stop | Press play again. The playhead stays where it was. | Observed | |
| Rewind | Goes to step 1 of the first pattern in the song. During playback it keeps playing from there. | Observed | |
| Clock | Shows minutes, seconds and hundredths from the start of the song. | Observed | |
| Clock after rewind while stopped | Keeps the old time until you press play, though the playhead has moved to step 1. | Observed, repeated 3 times; **Possible bug B5** | |
| End of a pattern | Goes straight to the next pattern in the song with no gap. The grid switches to show it. | Observed | |
| End of the song | Goes back to the first pattern and keeps playing. | Observed. The [manual, p. 22][m22] says the song ends there, but its own example on [p. 24][m24] describes a jump back. | |
| LOOP | Repeats the current pattern. It can be switched during playback. | Observed | |
| LOOP on several patterns | Repeats a selected group of patterns. | Read, [manual, p. 27][m27] | |
| SLOW | Exactly half speed. Steps go from 0.125 s to 0.25 s at 120 BPM. | Observed on the clock | |
| METRO | A click every 4 steps. | Read, [manual, p. 19][m19] | |
| Record (round button) | Turns on live recording. It does not start playback, and it stays on after you stop. The keyboard REC must also be on. | Observed; the need for REC is Read, [manual, p. 20][m20] | |
| Recording knob moves | Live recording also records effect knob moves. | Read, [manual, p. 43][m43] | |
| Editing during playback | These work without stopping: entering notes and stops, pattern breaks, selecting, copy, cut, paste, clear and move. Transpose does too. | Observed; Read, [manual, p. 16][m16] (transpose) | |
| Tapping past a pattern break, with "Change playback position on touch" on | Playback jumps there and plays the steps after the break. | Observed: with a break on step 12, a tap on step 20 played steps 20 to 28 and on | |
| Adding a break behind the playhead | Nothing changes this time round. The pattern is shorter from the next round on. | Observed: a break put on step 4 while step 8 or 9 played | |
| Edits heard during playback | Changes are heard while it plays. | Read, [manual, p. 16][m16] (shown for transpose only) | |
| When an edit is first heard | Probably the next time the playhead reaches that step. | Guess: each slot is simply an event on a step | |

### Patterns shorter than 32 steps

There is no pattern-length setting. A pattern break does the job.

| Feature | Exact behaviour | Evidence | Keep / change / skip |
|---|---|---|---|
| Break on step N | The pattern is N − 1 steps long, for **all 8 tracks**, whichever track holds the break. The next pattern starts where step N would have been. | Observed: a break on step 12 gave 11 steps, and one on step 6 gave 5 | |
| Notes on or after the break step | Do not play, on any track, unless you jump past the break during playback (see the transport table above). | Observed | |
| Break on step 1 | The pattern is skipped completely. | Observed in an export, with another pattern after it | |
| Longer than 32 steps | Not possible in one pattern. Put patterns one after another. | Observed | |

## 6. Tempo and shuffle

| Feature | Exact values | Evidence | Keep / change / skip |
|---|---|---|---|
| Where | On the mixer screen, top left: a tempo knob with + and − buttons, and a shuffle knob. | Observed | |
| Tempo range | 40 to 280 BPM in whole numbers | Observed | |
| Tempo default | 120 BPM | Observed | |
| Tempo steps | + and − change it by 1. Dragging the knob up or down changes it by about 2 for each point of movement in the window size tested. Sideways movement does nothing. | Observed | |
| Tempo belongs to | The song. All patterns share it. | Observed | |
| Steps per beat | 4, so each step is a 16th note | Observed | |
| Step length | 60 ÷ BPM ÷ 4 seconds, rounded **down** to a whole audio sample at 44,100 per second | Observed | |
| Shuffle range | No number shown. The knob starts at minimum, which is no shuffle. | Observed | |
| Shuffle belongs to | The song | Observed | |

### How shuffle moves notes

- Odd steps (1, 3, 5…) never move.
- Even steps (2, 4, 6…) play **late**.
- At maximum, an even step is late by half a step. In between, the delay rises evenly with the knob.
- Each pair of steps keeps its total length, so the tempo does not change.

With `S` as the knob position from 0 to 1:

```
odd step length  = step x (1 + S/2)
even step length = step x (1 - S/2)
```

Odd and even are counted from step 1 of each pattern. After a 5-step pattern, the next pattern still starts with a long step.

### Timing measurements

**Method.** Every figure in the tables below comes from WAV files exported by the app. A song with the same short, sharp drum sound on every step of track 1 was exported as WAV (44,100 samples per second, 16-bit stereo). Each note's start was found by matching the drum's attack against a clean copy of itself.

**Error.** Note starts are accurate to about 1 sample (0.02 ms). The shuffle knob shows no number, so its position is accurate only to about 2% of its travel.

**Were the exports sound?** Louie says iOS updates broke file export, so every WAV was checked before use. All 15 files existed and played at the expected length. None was silent or distorted, and no note we expected to hear was missing. One fault showed up: a sound still ringing at the end of the song is cut off there (**Possible bug B6**). That does not affect note starts.

**Check without export.** Live playback was also timed, by watching the playhead for 23 seconds against the Mac's clock, at 40 BPM with SLOW on and shuffle at maximum. The tempo matched to within 0.4%. Odd steps took 73% of the time, against 75% in the export. This check is much rougher than the export, but it shows that live playback and export agree.

**Step length, shuffle at zero** (from exports)

| Tempo | Expected step | Measured step | Notes measured |
|---|---|---|---|
| 60 BPM | 250.000 ms | 250.000 ms (11,025 samples) | From total length: 43 steps |
| 75 BPM | 200.000 ms | 200.000 ms (8,820 samples) | 32 notes, all identical |
| 120 BPM | 125.000 ms | 124.989 ms (5,512 samples) | 32 notes, all identical |
| 124 BPM | 120.968 ms | 120.952 ms (5,334 samples) | From total length: 32 steps |

The first note starts at the very first sample of the file. Rounding down makes 120 BPM about 0.01% fast, which nobody will hear.

**Shuffle at 120 BPM** (from exports)

| Knob position | Odd step | Even step | Even steps are late by | Split of each pair |
|---|---|---|---|---|
| 0 (minimum) | 124.99 ms | 124.99 ms | 0 ms | 50 / 50 |
| About 1/8 | 132.59 ms | 117.37 ms | 7.6 ms | 53 / 47 |
| About 3/8 | 147.80 ms | 102.15 ms | 22.8 ms | 59 / 41 |
| About 1/2 | 155.42 ms | 94.54 ms | 30.4 ms | 62 / 38 |
| Maximum | 187.48 ms | 62.49 ms | 62.5 ms | 75 / 25 |

A setting of about 2/3 would give a true triplet swing (67 / 33). That figure is worked out from the formula, not measured.

**Note length at 120 BPM** (from exports). With a sustained synth sound, the fade-out began on the step holding the stop or the next note. Lengths were checked in quarter-step windows, so they are accurate to about 30 ms.

## 7. Ours: the grid

This section says what **our app** will do. Everything above it describes iSequence. Where this section is silent, build what iSequence does, except for anything marked Possible bug.

### Decided by Louie

| Topic | iSequence | Ours (**Decided**) | When |
|---|---|---|---|
| Playhead look | A short dash above track 1, which jumps from step to step | **A thin vertical line over all 8 rows, which glides with the tempo.** It is at the left edge of a step exactly when the notes of that step are heard, and it takes exactly as long as the step to cross it. A button switches between three styles: the line, a box around the whole column, and the dash above. The line is the default. The box and the dash jump one step at a time, because they mark a whole step. | First version |
| Colours of the playhead and the selection | A yellow dash, a pale tint | **The playhead is white. The selection is aqua**, and so is the frame of the one selected slot. | First version |
| Line in the middle | Between steps 16 and 17 | **None.** The two greys that change every 4 steps already show where the middle is. | First version |
| Where play starts | Step 1 of the pattern on screen | The same by default. Switching a simple toggle off makes play **carry on from where it stopped** instead. | First version |
| Undo | None found | **Wanted.** What it covers and how far back it goes are proposed below. | First version (Proposal) |
| Pattern length | Always 32 steps, ended early with a pattern break | The same. There is **no separate length setting**. | First version |
| Notes per slot | One | **One note per slot, and one note per row at a time, always.** No chords inside a slot. A chord uses several rows, or a synth sound that makes a chord from one note. | First version |
| How long a note lasts | Until the next note or stop | **One step.** An empty slot after it is silence. Hold marks after it make it longer: three marks make four steps. There is no stop note. See [How long notes last](#how-long-notes-last). | First version |
| STOP NOTE button | Writes a stop | **A Hold button** in its place, which adds a mark, one step at a time. | First version |
| Setting the length or the pitch with the mouse or a finger | Not possible | **Click a note, press it again right away, hold, and drag:** sideways for the length, up or down for the pitch. See [How long notes last](#how-long-notes-last). | First version |
| Glide | Slides from whatever is still sounding | Needs **two notes that touch**, and glide switched on for the second one. | First version |
| Cursor after typing a note | Stays put. An option makes it move on. | The same: it **stays put by default**, and a toggle makes it move on. | First version |
| Gaps when pasting | Empty slots in the copied block erase what is under them | The same **by default**. A toggle makes the gaps leave existing notes alone. | First version |
| Editing toggles | A list under OPTS | **A small grid of square buttons** that show their current state, not a list with checkmarks. The ten toggles and their defaults are listed [below](#toggles-and-edit-buttons). | First version |
| Dragging a note | Selects. To move notes, you turn on move mode first. No way to copy by dragging was found. | **Grabs the note at once.** There is no selecting first and no move mode. | First version |
| Move or copy | – | **One Move/Copy button** decides whether a drag moves the note, or leaves the original and drops a copy. It stays as set until it is pressed again. See [Dragging notes: move or copy](#dragging-notes-move-or-copy). | First version |
| Set instrument, rotate left, rotate right | In the MORE menu, according to the manual | **Normal buttons**, not hidden in a menu. | First version |
| Bounce a selection to a sample | In the MORE menu, according to the manual | **Dropped.** Ours uses no samples. | – |
| Drum kits and drum pads | An instrument can be a drum kit, played from 12 pads | **None.** Drums are ordinary synth presets, such as kick, snare, hat, clap and cymbal, played from the piano keys like any other sound. | First version |
| Right click | Not possible | **Erases what is in the slot. On an empty slot, places a copy of the selected note.** See [Right click](#right-click-erase-or-place-a-copy). | First version |
| Tapping a note | The velocity slider stays where it was | **The slider moves to that note's loudness.** | First version |
| Dragging notes towards the right edge | Notes pushed off the edge are lost | **The block stops at the edge**, so nothing is lost. | First version |
| Numbers | None shown for shuffle or velocity | **Both show a number.** | First version |
| Recording live over existing notes | Not known | **The old notes stay.** A toggle wipes them instead. A new note recorded exactly on an old one replaces it. See [Live recording](#live-recording). | First version, after the first build Louie plays |

Louie's words:

- **Playhead:** "it needs to just be a vertical line and not be moving per note grid, but just smoothly with the actual tempo so that it exactly aligns to the start of the grid space when those notes play, and it exactly takes the tempo note length to cross it"
- **Play:** "play from beginning of pattern, but also a simple toggle to change that behavior should be easy"
- **Undo:** "undo would be very useful, yes"
- **Pattern length:** "i like the pattern break system, where all patterns are 32 notes, and if you want a shorter pattern you can end it early with the pattern end."
- **One note per row:** "no chords in a single note. defeats the simple that makes it so elegant. if they really want to make chords with a single note they can make a synth patch that makes chords. so one note per row."
- **Cursor and the panel:** "off by default, but with a toggle. im thinking a small toggle panel with several editing option toggles like this."
- **Paste:** "gaps count as notes by default overwriting, but again can be a toggle."
- **Dragging:** "i meant a toggle that changed how the basic note drag functions, and it stays that way until toggled back. a drag select box thing is a more advanced feature. i was thinking of how to speed up the writing process where you often quickly need to copy just a few notes, then move them around. i can see just cloning and moving single notes that way being the main used functions in the app"
- **Moving a note without its tail:** "otherwise there can be problems when you try to paste and it doesnt fit"
- **The full list of toggles and buttons:** "ok yes those are good"
- **Drums and samples:** "minibit just has a noise waveform for making drum type sounds. could use something like that, maybe have some default snare, kick, hat, clap, cymbal sounds which are presets on the synth, but then allow user to edit or change the envelope and the synth basically. want to avoid samples completely"

### Toggles and edit buttons

The toggles, their defaults, their square shape and the buttons are **Decided**, for the first version. The app shows them in this order.

| Toggle | Default | When on | When off | In the first grid build? |
|---|---|---|---|---|
| Move the cursor on after each note | Off | The cursor moves 1 step right after a note is typed. | It stays put. | Yes |
| Pasted gaps erase what is underneath | On | Empty slots in the copied block empty the slots they land on. | Empty slots in the block change nothing. | Yes |
| Play from the start of the pattern | On | Play starts at step 1 of the pattern on screen. | Play carries on from where it stopped. | Yes |
| Hear a note when you tap it | On | Tapping a slot with a note plays that note. | Tapping is silent. | Yes |
| Hear the whole step when you move with STEP | On | < STEP and STEP > play every note in the step they land on. | Moving is silent. | Yes |
| Tapping a note switches to its instrument | Off | The tapped note's instrument becomes the current one. If the song has no instrument with that number, the current one stays. | The current instrument stays. | No. Add it when there is more than one instrument. |
| Velocity slider changes all selected notes | Off | The slider sets every selected note. | It sets only the note under the cursor. | Yes |
| Tapping the grid moves the playhead | Off | Tapping a slot during playback makes playback jump to that step of the pattern **on screen**. If that pattern has a break on that step or an earlier one, on any track, there is no jump and playback carries on in order. The rest of the tap still happens. See [Jumping by tapping the grid](#jumping-by-tapping-the-grid). | Tapping does not affect playback. | Yes |
| Transpose also affects drums | Off | Transpose changes drum notes too. | Drum notes are left alone. | No. Add it when there are drum presets. The [synth proposal](synth-proposal.md) says how the app knows that a sound is a drum. |
| Recording live wipes old notes | Off | Old notes on the row are wiped as you record over them. | Old notes stay. | No. Add it with live recording. |

| Button | What it does | In the first grid build? |
|---|---|---|
| Set instrument | All selected notes take the current instrument. Pitch, velocity and glide stay the same. Empty slots, hold marks and breaks do not change. If no instrument has the current number, as in the empty "new" slot, nothing changes at all, and a message says: "Choose a sound first." | No. Add it when there is more than one instrument. |
| Rotate left | Moves the selection's contents 1 step left. | Yes |
| Rotate right | Moves the selection's contents 1 step right. | Yes |

**How rotate works.** That there are two rotate buttons is decided. These details are **Proposal**, because Louie has not been asked about them.

- **Each track rotates by itself.** Nothing moves to another track.
- **At the ends:** with rotate right, the slot in the last selected step goes to the first selected step of the same track. With rotate left, the first goes to the last. So nothing is lost, and nothing outside the selection changes.
- **Everything in a slot moves:** notes with their instrument, velocity and glide, and also hold marks, breaks and empty slots. Rotating never adds or removes a mark, so a note can become longer or shorter by it. If a pattern break moves, the pattern's length changes with it.
- **The selection stays where it is,** so pressing again moves the contents another step. After as many presses as the selection has steps, everything is back where it began.
- **With only one step selected,** the buttons do nothing.

Example, rotate right on steps 1 to 4 of one track (`.` is empty):

```
before   C-2  .    D-2  E-2
after    E-2  C-2  .    D-2
```

**What was under MORE in iSequence is still unknown.** The manual lists four commands (see [MORE menu](#more-menu)), while Louie remembers toggles: "im pretty sure it was exactly these type of toggle buttons that were under the more". Louie will check on an iPad. This does not hold up our app, because ours has no MORE menu.

### How long notes last

Words used here: a **mark** is a hold mark, which fills one slot. The **tail** of a note is the unbroken run of marks right after it.

**Decided** by Louie, for the first version:

- **A note lasts one step.** An empty slot after it is silence. Three marks after it make a note of four steps.
- **The Hold button** takes the place of STOP NOTE. It adds to the tail one step at a time.
- **Setting the length or the pitch by dragging:** click a note, press it again right away, hold, and drag. The first movement decides. Sideways sets the length. Up or down changes the pitch, and the note keeps its tail. The press itself clears nothing. Letting go without moving leaves a note of one step.
- **Dragging the pitch:** one semitone for each small step of the way, and an octave with Shift. Up is higher. It stops at the lowest and the highest note. While playback is stopped, the note is heard as it changes.
- **A tail stops at the next note** and can never be dragged into it. A new note on a tail ends the old note there, and the rest of the old tail goes away.
- **A tail can carry on into the next pattern.**
- **Moving or copying a note by dragging does not take its tail along.** Only a [right click](#right-click-erase-or-place-a-copy) does. A selection moves or copies exactly the slots in it. To move a note with its tail, select both.
- **A glide needs two notes that touch,** and glide switched on for the second one.
- **Live recording** sets the length from how long the key is held, in whole steps, and at least one.
- **The look:** one normal note block, then a separate mark in each extra slot, like `[ ] = = =`, in a lighter shade of the colour of the note. It is not one stretched block, and never a copy of the note.
- **How it is stored:** as marks in slots, not as a length on the note.

Everything else in this section is **Proposal**, for the first version.

**Suggested to Louie, and used until they answer.** Keep these easy to change.

| Topic | Rule |
|---|---|
| Dragging a note away from its tail | The marks stay behind. They are silent and drawn dimmed. |
| Deleting or cutting a note | Removes its tail too. |
| Changing the pitch, velocity or instrument | Keeps the length. Typing a note on a slot that already holds a note counts as changing it. |
| Dragging a tail to the edge of the pattern | It stops there. To go further, put a mark on step 1 of the next pattern. |
| Pattern break | Ends the note, unless the next step to play holds a mark or a glide note on its track. |

**Playback**

> **For each step that plays, on each track: a note starts, a glide note slides the sound that is still going, a mark lets it go on, and an empty slot lets it go.**

- Only the order in which steps play counts. So the rule is the same inside a pattern, at the change to another pattern, and after a jump.
- If nothing sounds, a mark is silent, and a glide note starts like a normal note. More about glides is in [Glide and instruments](#glide-and-instruments).
- **A key you hold is not the song.** While the song plays, with or without recording, its note goes on over empty slots and marks until you let go. A note of the song on that track takes over, and a glide note slides the sound, which then belongs to the song. While recording, [ending the take, or a jump into the middle of a pattern](#live-recording), counts as letting go.
- A note ends exactly where the next step starts as played. So with shuffle, notes on odd and even steps have different lengths, also in the MIDI file.
- When a sound is let go, its release still fades out after the last step.
- Example at 120 BPM without shuffle: a note on step 1 with marks on steps 2, 3 and 4 is let go when step 5 starts. That is 0.5 seconds, plus the fade-out.

**What an edit does to tails**

> **A mark that the edit did not write stays only if it still follows the same thing as before. Otherwise it is removed.**

A mark follows the note whose tail it is in. A run of marks from step 1 follows the pattern before. Any other mark follows nothing. A note that is typed on an empty slot or on a mark, moved, copied, pasted or recorded counts as a new note. A note that is only changed counts as the same one.

| Edit | What the rule gives |
|---|---|
| A new note on a tail | The old note ends there. The marks after the new note go. |
| A note dropped just before leftover marks | They go, so the note is one step long. |
| Copying a note with two of its three marks | Three steps long wherever it lands. |
| Clearing a mark, or putting a break or an erasing gap on it | The note ends there. The marks after it go. |
| Moving a mark out of a tail | The same as clearing it. The marks after it go. |
| Deleting a note, or putting a break on it | Its whole tail goes. |
| Filling the gap between a note and leftover marks with Hold | The note becomes one step longer. The leftover marks go. |

There are two exceptions:

- **Moving** leaves behind the marks of the moved note that were not moved with it, silent and dimmed. They stay only if they follow nothing after the move. If they would now make another note longer, they go. So if the note lands on its own old tail, the marks it passed stay behind, and those after it go. The same happens when a selection over two tracks moves down one track, and a note lands right in front of marks left on the lower track.
- **Rotate** only shifts what is in the selection. It never adds or removes a mark, so pressing it often enough still brings everything back.

An edit never changes marks in another pattern. So a run from step 1 of the next pattern stays when you delete the note before it. The other half of this: **a new note on the last step goes on into such a run**, even if the run belonged to an older note. A break on another track does not remove marks either. Marks after it are kept, like the notes there.

**The Hold button**

| The cursor is on | What Hold does |
|---|---|
| A note or a mark | Puts a mark in the first free slot after that run of marks. If a note, a break or the edge of the pattern is there, nothing changes, and a message says why. |
| An empty slot | Puts a mark there. This is how a tail goes on at step 1 of the next pattern. |
| A break | Nothing changes, and a message says why. |

With "Move the cursor on after each note" on, the cursor then goes to the step after the new mark, and from step 32 to step 1. With it off, the cursor stays, and pressing Hold again adds the next mark.

**Setting the length or the pitch by dragging**

| Topic | Rule |
|---|---|
| Which presses count | The second press on the same note, within the double-click time of the system. Only a plain left press or a finger. With Shift, Ctrl, Option or the right button, it works like any other press. Shift can be pressed after it, for octaves. |
| Which movement decides | The first one that is longer than the shaking of a hand, about a tenth of a slot. If it goes more to the side than up or down, it sets the length. After that, only this counts until you let go. |
| Without the click before it | A press and drag moves or copies the note at once, as in [Dragging notes](#dragging-notes-move-or-copy). |
| Length | From the note to the step under the pointer. Only steps count, not rows. It is always at least one step, and stops before a note, a break or the edge. |
| Pitch | One semitone for each fifth of a slot, so that the pointer stays near the note. Pressing or letting go of Shift changes only what comes after it. Octaves stay whole: they stop at the last one that still fits. |
| While you drag | The song stays as it is, and only the screen shows the new length or pitch. While the song plays, the old one is heard until you let go. |
| Hearing it | The second press sounds the note, like any press on a note. A movement to the side ends the sound. Each new pitch sounds until the next one or until you let go, whatever the toggle for tapped notes says, but only while playback is stopped. |
| Letting go | One command makes the change, and it is one undo step. The command gets the pattern, the slot of the note and the number of steps, and itself stops before a note, a break or the edge. The preview on screen uses the same function. |
| Cancelling | Escape brings the old tail or pitch back. So does the pattern going off the screen, as with any other drag. |

**Marks in the other tools**

| Tool | What it does with marks |
|---|---|
| Copy, cut and paste | Marks are contents, not gaps. They are pasted whatever the toggle for pasted gaps says. |
| Transpose, velocity, Set instrument | Skip them. |
| Rotate | Moves them like the contents of any slot. |
| Tapping a mark, or reaching it with STEP | Makes no sound for that track. The cursor goes there, and the velocity slider stays where it was. |

**Look:** marks in a tail, and a run from step 1, are drawn as normal marks. Other marks follow no note, and are drawn dimmed.

How marks are saved and exported is in [saving-and-export.md](saving-and-export.md).

### Dragging notes: move or copy

**Decided** by Louie, for the first version:

- **Dragging a note grabs that note at once.** There is no selecting first, and no separate move mode.
- **One Move/Copy button** decides what a drag does. On **Move**, the note goes to the new slot. On **Copy**, the original stays and a copy is dropped. The button stays as set until it is pressed again.

Everything else in this section is **Proposal**, for the first version, unless it says **Decided**. These are our defaults, and Louie may still change them.

**What a drag does**

| You drag | Result |
|---|---|
| A note or a pattern break | That slot is moved or copied, as the button says. If something else was selected, that selection ends. A note [leaves its tail behind](#how-long-notes-last). If you clicked the note just before, the drag [sets its length or its pitch](#how-long-notes-last) instead. |
| A filled slot inside a selection | The whole selection is moved or copied. |
| An empty slot, also inside a selection, or a mark outside one | Draws a selection box, in any direction. What it selects is described below. Louie is being asked whether dragging from a mark should change the length instead. |
| Any slot with Shift held | Always draws a selection box, even from a note, because some tracks have no empty slot. |
| A note or a break, or a selection, with Ctrl, with Option on a Mac, or with the right button | Always copies, whatever the Move/Copy button says. |

The key or mouse button held when the drag starts decides. If Shift is held together with one of the others, Shift wins.

**What a selection box selects**

**Decided** by Louie, for the first version:

> **A row or a step is selected only if the box covers the middle of it.**

- The box is the exact rectangle between the point where you pressed and the point where the pointer is now. It ends at the edge of the grid if the pointer goes further.
- So it matters in which half of a slot you start. A drag from a note moves that note, so a box around notes often starts on an empty slot beside them. Start in the half nearest the notes, and that empty row or step is left out. Start in the far half, and it is included.
- The same holds for rows and for steps, in all four directions, and at both ends of the drag.
- The slots light up while you drag, so you see what will be selected before you let go.

**Decided** by Louie, after trying test release 0.1.0-test.2:

> **A drag with Shift that starts on a filled slot always selects that slot.**

- It makes no difference where in the slot you press, or which way you drag. The box that is drawn holds the whole slot, so its row and its step are always selected.
- Everything that can fill a slot counts like a note here, also a hold mark and the END mark.
- All other rows and steps keep the rule about the middle. A box that starts on an empty slot does not change, with or without Shift.

**Proposal:** if the box covers the middle of no row, the row where the pointer is now is selected. The same goes for steps. So a flat drag along one row, or straight up or down one step, always selects something. The box itself is also drawn while you drag, as a thin dashed line.

**What a drop does to the grid**

> **Every filled slot of the original block, whether note, mark or break, replaces whatever is in the slot it lands on. Gaps do nothing.** The whole block is read before anything is written, so a block that lands partly on its own original follows the same rule.

A single note is a block of one slot. Copying and moving differ in one thing: when moving, the original slots are emptied after the block has been read, and before it is written in the new place. What happens to tails is in [How long notes last](#how-long-notes-last).

**Details**

| Topic | Rule |
|---|---|
| Move/Copy button | On Move when the app starts. It sits by the edit tools and shows its state with an icon and a short word. It is not one of the ten toggles. |
| Drag or tap | It counts as a drag once the pointer reaches another slot, and it stays one even if the pointer comes back. If you let go before that, it was a tap. A tap never moves or copies anything. |
| What a tap does, and when | **Only the sound of the note starts when you press. Everything else waits until you let go:** moving the cursor, selecting just that slot, setting the velocity slider, switching the instrument and moving the playhead. So a selection is still there to be dragged. A drag never switches the instrument or moves the playhead. After a drop, the cursor is on the dropped note, so the velocity slider shows that note. |
| The song moves on to another pattern before you let go | While a finger or the mouse button is down on the grid, **the grid keeps showing the pattern where you started**. The tap, drop or selection box goes into that pattern, the one on screen, even if another one is sounding. Then the grid catches up with the song. A tap that moves the playhead still [jumps to the slot you tapped](#jumping-by-tapping-the-grid). |
| The pattern goes off the screen for another reason, such as undo or a key | Only then is the tap, drag or selection box cancelled, and nothing changes: not the notes, the cursor or the selection. A sounding note is let go. The rest of that press does nothing, so press again to start over. |
| Hearing the note | Pressing a note sounds it, if that toggle is on and playback is stopped. It is let go when the drag begins, or when you let go. |
| Letting go where the drag started | Nothing changes. Only after the second press on a note, unless its pitch was dragged, does the note become one step long. |
| Notes | Keep their instrument, velocity and glide. |
| Gaps | Do nothing, whatever the toggle for pasted gaps says. |
| Breaks | A copied, moved or replaced break changes the pattern's length, by the usual rule that the [earliest break counts](#pattern-breaks-and-the-playhead). |
| Edges | The block stops at all four edges, as Louie **decided** for the right edge, so nothing is lost. It is the whole selected rectangle that stops, including its empty slots. It can still slide along the edge it is touching. |
| Passing over filled slots on the way | Leaves them unharmed. Only the place where you let go counts. |
| Afterwards | The cursor is on the dropped note. A dragged selection stays selected at its new place, with the cursor on its top left slot, as in iSequence. |
| Undo | The whole drag is one undo step. |
| What the Copy command holds | Is kept. Copying by dragging does not replace it. |

**Example 1: notes and a gap.** Steps 1 to 3 of one track are selected and dragged 2 steps to the right (`.` is empty):

```
step     1    2    3    4    5
before   C-2  .    D-2  E-2  F-2
copied   C-2  .    C-2  E-2  D-2
moved    .    .    C-2  E-2  D-2
```

The C-2 replaces the D-2 on step 3, and the D-2 replaces the F-2 on step 5. The gap lands on step 4 and does nothing, so E-2 stays.

**Example 2: a mark and a break.** Steps 3 and 4 are selected and dragged 1 step to the right. The break is the only one in the pattern, and `=` is a mark:

```
step     1    2    3    4      5
before   C-2  =    =    break  .
copied   C-2  =    =    =      break
moved    C-2  =    .    =      break
```

In the copy, a mark replaces the break on step 4, and the break is now on step 5. So the note is one step longer. When moving, step 3 is empty, so the note ends there, and the mark on step 4 is silent and dimmed. Before, 3 steps played. Now 4 steps play, whether copied or moved.

**Example 3: a note without its tail.** The note on step 1 is dragged to step 3:

```
step     1    2    3    4    5
before   C-2  =    =    =    .
copied   C-2  =    C-2  .    .
moved    .    =    C-2  .    .
```

The dropped note is one step long. The mark on step 4 goes, because it would now follow another note. In the copy, the original keeps the mark on step 2. When moving, that mark stays behind, dimmed.

### Right click: erase or place a copy

> **A right click is about the one slot under the pointer. If something is in it, it is erased. If it is empty, a copy of the selected note is put there.**

**Decided** by Louie, for the first version:

- A right click on a note erases it. A right click on an empty slot places the copy. A left click on an empty slot stays as it is.
- What is copied is **the note that is shown as selected**, never one from before: "it isnt some invisible last thing, it is the shown selected note that is being copied." If the selected slot holds no note, also because it was just erased, a right click on an empty slot does nothing.
- The copy is exact: the same pitch, instrument, velocity, glide and tail. The tail is cut off at the first note to its right, and at the edge of the pattern. This is the only copy that takes the tail along by itself.
- The selection stays on the original, so several copies can be placed one after the other.

All of these are **Proposal**, for the first version:

| Topic | Rule |
|---|---|
| Several slots selected | The note under the cursor is copied. |
| Hold marks and breaks | Are erased like a note. Erasing a mark ends the note there. With one of them selected, there is nothing to copy. |
| A break to the right of the copy | Cuts the tail off, like a note. |
| What stays where it is | The selection, the cursor and the playhead, also when the click is inside a selection and when "Tapping the grid moves the playhead" is on. |
| Hearing it | A placed copy sounds for a beat, whatever its length, also while the song plays, as a typed note would. Erasing makes no sound, and neither does the press itself. |
| When it counts | When the button is let go in the slot where it was pressed. If the pointer has reached another slot in between, it was a drag, which copies or draws a selection box and does nothing else. |
| Ctrl with a click | On a Mac it is a right click. On Windows it stays a normal click. |
| Undo | Each click is one undo step. |

### Details that follow from those decisions

All of these are **Proposal**, for the first version.

| Topic | Proposal |
|---|---|
| Toggle panel | One button by the edit tools opens it. Each square has an icon and a short word. Each toggle works at once, also during playback. The panel stays open until closed, and does not cover the grid. |
| Remembering the toggles | The app remembers them. They are not part of a song. |
| Cursor toggle on: when it moves | After a note and after a mark, so that a rhythm can be typed in one go. Not after a pattern break. It moves 1 step right and wraps from 32 to 1 on the same track. After a mark, it goes to the step after that mark. |
| Cursor after pasting | Moves right by the width of the block, as in iSequence, whatever the toggle says. |
| Gaps toggle off | Only slots holding a note, a mark or a break are pasted. |
| Pasting past an edge | The part that does not fit is left out, as in iSequence. The copy is kept, so nothing is lost. |
| Slider after tapping or dropping a note | The slider shows the note under the cursor. New notes use the slider's value, so a note typed next gets the tapped or dropped note's loudness. If the cursor lands on an empty slot, a mark or a break, the slider stays where it was. With several slots selected, only the note under the cursor counts. |
| Velocity number | **1 to 127**, in whole numbers, starting at 127. This is the scale MIDI uses, so the same number appears in Ableton Live or FL Studio. The level is the number divided by 127. |
| Shuffle number | **0 to 100%**, in whole numbers, starting at 0. It is `S` in [How shuffle moves notes](#how-shuffle-moves-notes) times 100, so 100% makes even steps half a step late, and 67% gives a triplet swing. |
| Hearing a tapped note or a step | The notes sound for as long as the slot or button is held. A note you start to drag is let go when the drag begins. Only while playback is stopped, so that taps do not disturb a song that is playing. |
| Tapping the grid while stopped, playhead toggle on | The playhead moves to that step. Play uses it only if "Play from the start of the pattern" is off. |
| Changing the playhead style | **Decided:** the button goes from the line to the box, then to the dash, and back to the line. It takes effect at once, also during playback. The app remembers it. It is not part of a song. |
| How the line moves | **Decided:** it follows what you hear, so it allows for the sound delay. With shuffle it crosses the long steps more slowly and the short ones faster. A new tempo changes its speed at once, also in the middle of a step. After a pattern break, a loop, a jump or the end of a pattern, it goes on at the left edge of the step that is heard next. It lies in front of the notes. |
| Other marks in the grid | Quieter than the playhead, so that nobody mistakes them for it: the line and END mark where the pattern ends. The row number of the cursor is dark on aqua, the colour of the cursor. |
| Playhead when stopped | Stays visible where it stopped. The line stands at the left edge of that step. |
| Play from the start is off: which step | The step that was playing when it stopped is played again from its beginning. Notes from earlier steps are not restarted, so a mark there is silent. |
| Play from the start is off: after choosing another pattern | Play starts at step 1 of the pattern now on screen, because the old position belongs to a different one. |
| Play from the start is off: after rewind | Play starts at the beginning of the song. |
| Steps after the break | Keep their notes and show them dimmed, so that it is clear they will not play. Removing the break brings them back. |

### Live recording

It is part of the first version, but comes after the first build Louie plays.

**Decided** by Louie:

- Old notes stay by default, and a toggle wipes them.
- A new note exactly on an old one replaces it.
- How long you hold the key sets the length of the note, in whole steps, and at least one.

The rest is **Proposal**. A **take** runs while three things are on at once: playback, the round record button and the keyboard's REC. **Old** means put there before this take. Only wiping asks whether something is old. What you hear depends only on what is in the grid after wiping, no matter when it was written.

**The rules**

1. **The note is rounded to the nearest step start.** Exactly halfway goes to the next step. Shuffled steps count at their shuffled times.
2. **What rounds to the next step waits until that step really starts, and is written there,** whatever pattern it is in. So the app never guesses where the song will go, and NEW, LOOP, a deletion or a jump in the meantime need no rules of their own.
3. **Each later step gets a mark if the key is still down at the middle of that step.** This rounds the end of the note to the nearest step start too.
4. **The tail ends when the playhead reaches a note that is still there after wiping.** The key is then done, and that note plays, or glides, with its own length. In a loop it can be the note you are holding, which then starts again. With wiping on, an old note is deleted first, so the held note goes on.

**What you hear.** The note sounds as soon as you press the key, and goes on while you hold it. After you let go, the grid decides, as for any other note: the sound lasts at least to the end of the step where the note is written, and then as long as marks follow. If you let go in the first half of a later step, you add no mark there. If the step holds no mark after wiping, the sound ends at once. If it does hold one, the sound goes on as long as marks follow, during the take and on later passes alike. It makes no difference when those marks were written.

| Topic | What ours does |
|---|---|
| Sound delay | Times are compared with what is coming out of the speakers. So allow for the whole delay, from the app and the sound device together. A sound already on its way to the speakers cannot be taken back. |
| When the step of a waiting note starts | You are already hearing the note, so playback does not start it again, and does not play what the slot held before. Later passes play it as normal. |
| What a new note stores | The key's pitch, the current instrument and the velocity slider's value. No glide. You can add that afterwards. |
| Which row | The row the cursor is on when you press the key, until you let go. The cursor follows the playhead along its row, and the grid follows the song. |
| A second key while you hold the first | Counts as letting go of the first one. On the same row, the new note also ends its sound. If two notes wait for the same step, only the later one is written. |
| Recording onto a tail | The new note ends the note before it there, and the marks after it go, as with [any edit](#how-long-notes-last). |
| The song goes on to another pattern | The note goes on, and marks are written there from step 1. Marks that are there from step 1 after wiping [stay](#how-long-notes-last), so the note lasts at least to the end of that run. |
| Playback jumps into the middle of a pattern | For a note that is already written, the jump counts as letting go of the key, because a new mark there would make the note before it longer. The step you jump to then decides, as in the [playback rule](#how-long-notes-last): an empty slot ends the sound. |
| Chords | Only one key is held at a time. Spreading a chord over several rows comes later. |
| Ending the take | Counts as letting go. If you only switch off the round record button or REC, a waiting note is still written when its step starts, and the take stays open until then. If you stop the music, all sound is let go, and a waiting note is written where the song would have gone, by [What plays next](#what-plays-next). If nothing could play next, it is not written. |
| Undo | A whole take is one change. |

**The toggle: "Recording live wipes old notes"**

- **Off:** old notes play and stay, except where a new note lands on them.
- **On:** after the first key press, each old note or mark on the row is deleted when the playhead reaches it, before it can sound and before a held note meets it. The marks right after it in that pattern go at the same moment, by the [rule for edits](#how-long-notes-last). They stay gone if the take ends before the playhead gets to them. Wiping goes on between your notes too, until you end the take. The row is that of the last key you pressed.
- New notes and marks are never wiped, also when a loop comes round again. Other rows and pattern breaks never change.

**Worked examples**

All are at 120 BPM with no shuffle and no sound delay, so a step lasts 125 ms. One row is used, and the slots start empty unless the example says otherwise. Times are in milliseconds. Tests can use these as they are.

| | A. One-step loop | B. Two-step loop | C. Held across the loop point |
|---|---|---|---|
| Break on | Step 2 | Step 3 | Step 9 |
| Steps start at | Step 1 at 0, 125, 250… | Step 1 at 0, 250…, step 2 at 125, 375… | Step 7 at 750, step 8 at 875, step 1 at 1000, step 2 at 1125 |
| Key pressed | 30 | 80 | 760 |
| Note written | Step 1, at once | Step 2, when it starts at 125 | Step 7, at once |
| Key let go | 90 | 110 | 1150 |
| Marks | None | None | Steps 8 and 1. Not step 2, because its middle is at 1187.5. |
| Heard during the take | From 30. It starts again at 125, 250 and so on. | From 80 to 250, with no second start at 125 | From 760 to 1150 |
| Heard on the next pass | From 125 to 250, then again on every pass | From 375 to 500 | From 1750 to 2125 |

**D. NEW while a note waits.** LOOP is on, no group is selected, and step 32 of A starts at 0.

| Time | What happens |
|---|---|
| 80 | You press a key and hear the note. It is nearer to the next step, so it waits. |
| 90 | You press NEW. The empty pattern B is on screen. |
| 100 | You let go. |
| 125 | Step 1 of **B** starts, and the note is written there. A has not changed. |
| 250 | Step 2 of B starts. It is empty, so the note ends. |

**E. Held through a jump.** Pattern A is playing, and its step 1 starts at 0. Pattern B is empty.

| Time | What happens |
|---|---|
| 10 | You press a key. The note is written on step 1 of A. |
| 100 | You make playback jump to step 1 of B. |
| 125 | Step 1 of B starts. You still hold the key, so the note goes on. |
| 187.5 | The middle of that step. It gets a mark. |
| 300 | You let go, in the first half of step 2 of B. The note ends, and step 2 stays empty. |

**F. Wiping an old note with a tail.** Wiping is on. Step 2 holds an old note, with marks on steps 3 and 4. Step 1 starts at 0.

| Time | What happens |
|---|---|
| 10 | You press a key. The note is written on step 1. |
| 125 | Step 2 starts. The old note and both its marks are deleted. Your note goes on. |
| 187.5 | The middle of step 2. It gets a mark. |
| 200 | You switch off REC, which counts as letting go. |
| 250 | Step 3 starts. It is empty, so the note ends. Step 1 holds your note, step 2 its mark, and steps 3 and 4 stay empty. |

**G. Marks that are already in the next pattern.** Wiping is off. Pattern B plays after A. Step 32 of A starts at 0. B has old marks on steps 1 and 2.

| Time | What happens |
|---|---|
| 10 | You press a key. The note is written on step 32 of A. |
| 125 | Step 1 of B starts. |
| 150 | You let go, in the first half of that step. It holds a mark, so the note goes on. |
| 375 | Step 3 of B starts. It is empty, so the note ends. B has not changed, and the note lasts 3 steps on later passes too. |

It is the same if the marks were recorded in this take. Now B is empty at first, and A and B loop as a group. Both passes are one take, and each pass counts from the start of step 32 of A:

| Pass | Time | What happens |
|---|---|---|
| 1 | 10 | You press a key. The note is written on step 32 of A. |
| 1 | 187.5 and 312.5 | The middles of steps 1 and 2 of B. Both get a mark. |
| 1 | 340 | You let go. The note goes on to the end of step 2. |
| 1 | 375 | Step 3 of B starts. It is empty, so the note ends. |
| 2 | 10 | You press a key again. The new note replaces the one on step 32 of A. The marks in B stay. |
| 2 | 150 | You let go, in the first half of step 1 of B. It holds a mark, so the note goes on. |
| 2 | 375 | Step 3 of B starts, and the note ends, as it will on later passes. |

### Pattern breaks and the playhead

All of this is **Proposal**, for the first version. iSequence obeys a break only when the playhead reaches it, so it can play steps that lie after a break. Ours follows one simple rule instead:

> **A step on or after the pattern's break never starts playing.** The break that counts is the earliest one on any of the 8 tracks. A break on step N leaves N − 1 steps.

The app checks this each time a step ends, using the pattern as it is at that moment.

| Situation | What ours does |
|---|---|
| The next step is on or after the break | The pattern ends. The [next playable position](#what-plays-next) starts at step 1 with no gap. |
| You put a break on or before the step now playing | That step plays to its end, and then the pattern ends as above. |
| You remove a break that is still ahead | Playback goes on past it, to the next break or to step 32. |
| "Play from the start" is off, and the saved step is now on or after the break | Play starts at step 1 of that pattern. |

**When there is nothing to play.** A pattern with a break on step 1 has no steps.

| Situation | What ours does |
|---|---|
| Such a pattern in a song or in a looped group | It is skipped. See [What plays next](#what-plays-next). |
| Pressing play when nothing can play | Play does not start. A message says: "Nothing to play. There is a pattern break on step 1." |
| Nothing can play any more, because of an edit while playing | The pattern now playing ends. Then playback stops, notes still sounding are let go and fade out, and the same message appears. |

### Jumping by tapping the grid

This applies while playing, with "Tapping the grid moves the playhead" on. The pattern on screen may differ from the one you hear, for example just after NEW, or when the song moves on while you hold a slot. **A tap always means the pattern on screen**, at the position highlighted in the song strip. A break in the pattern you hear plays no part. The tap counts when you let go, so a drag never causes a jump.

| Question | Answer |
|---|---|
| What does the app remember? | The song position, pattern and step you tapped, as they were when you let go. What the screen shows after that does not change where the jump goes. The app remembers this for the jump and for the pattern it starts, but not for what comes after that pattern. |
| When does it jump? | When the step that is playing as you let go ends. The tapped step comes next, before anything else that was due. |
| When is the break checked? | At that same moment, using the earliest break in the **remembered** pattern as it is then. If the tapped step is on or after that break, there is no jump, and playback goes on as if you had not tapped. |
| What does a break block? | **Only the jump.** The rest of the tap still happens when you let go: the cursor moves, the slot is selected, the velocity slider follows, and the instrument switches if that toggle is on. |
| What if you tap twice before the step ends? | The last tap counts, whether it was on the grid or on a box in the song strip. |
| What happens to notes still sounding? | The tapped step decides, as [any step does](#how-long-notes-last). A mark there lets the sound go on, a glide note slides it, and an empty slot lets it go. For a key you are holding, see [Live recording](#live-recording). |
| Where does the song go afterwards? | The pattern plays from the tapped step to its end. What follows comes from [What plays next](#what-plays-next), as after any other pattern. With LOOP off, that is the position after the tapped one. With LOOP on and no group, it is the position **on screen at that moment**. With a looping group, it is the next position in the group, or the first one if the tapped position is not in it. |

**Example 1: another pattern on screen.** LOOP is off. Pattern A plays and has a break on step 6. You press NEW, so the empty pattern B is on screen. You tap step 8. When the current step of A ends, step 8 of B plays, then steps 9 to 32, and then the position after B. If B had a break on step 8 or earlier, there would be no jump, and A would play on to its end. The cursor would still move to step 8.

**Example 2: the song moves on while you hold.** LOOP is off, and the song is A, B, C. A has no break, and B has a break on step 6. A plays, and you press step 8 of A. While you hold it, the song moves on to B, but the grid still shows A. You let go while step 2 of B is playing, and the grid catches up and shows B. When step 2 of B ends, step 8 of A plays, then steps 9 to 32, and then B from step 1. The break in B does not block the jump, because the tap was in A.

**Example 3: LOOP on.** LOOP is on, no group is selected, and A has no break. You tap step 8 of A. When the current step ends, A plays from step 8. You press NEW while A plays on to its end, so the empty pattern B is on screen. When A ends, B plays from step 1 and loops. If you had not pressed NEW, A would still be on screen, and would loop from step 1.

### SLOW and METRO

All of this is **Proposal**, for the first version, together with live recording.

| Button | What ours does |
|---|---|
| SLOW | Every step takes twice as long. |
| METRO | A click every 4 steps, counted from step 1 of each pattern: steps 1, 5, 9 and so on. |

**Both work in live playback only.** An export always has the normal speed and no click, even if the buttons are on.

### Glide and instruments

All of this is **Proposal**, for the first version. It follows what we heard in iSequence, and settles what we could not test.

| Situation | What ours does |
|---|---|
| The next step that plays holds a glide note while a sound is still going on the track, so the two touch | The same inside a pattern, at a change of pattern and after a jump. The sounding note is **not** let go, and no new note starts. It slides to the glide note's pitch. |
| The glide note has a different instrument | The same. The sound keeps the instrument it started with, and the glide note's instrument is ignored. |
| Glide time | Taken from the instrument that is sounding. |
| Velocity | The loudness moves to the glide note's velocity during the slide. |
| Several glide notes in a row | All of them bend the same sound, which keeps its first instrument, as long as each one touches the next. |
| Marks after a glide note | The sound goes on at the pitch of that glide note. |
| Nothing is sounding, for example because the step that played before is empty | The glide note plays as a normal note, with its own instrument and pitch. |
| The next note without glide | Lets the sound go and starts a new note with its own instrument, as usual. |

### Undo

All of this is **Proposal**, for the first version.

| Topic | Proposal |
|---|---|
| Buttons | Undo and redo, always visible. On a computer also Ctrl+Z and Ctrl+Y (Cmd on a Mac). |
| How far back | The last 100 changes. |
| What it covers | Everything that changes the song: notes, hold marks, breaks, velocity, glide, clear, cut, paste, moving or copying by dragging, and transpose; adding, copying, reordering and deleting patterns; instruments and synth settings; volume and the rest of the mix; tempo and shuffle. |
| What it leaves out | Things that are not part of the song: the cursor, the selection, play and stop, and app settings. Saving and exporting cannot be undone. |
| What counts as one change | One action by the person. A whole drag, one paste, one turn of a knob or one live recording is one change, however many slots or values it touches. |
| Showing what changed | If the change was in another pattern, the grid switches to that pattern. |
| During playback | Works without stopping playback. |
| A new change after undoing | Clears the redo list, as in most programs. |
| Saving | Does not clear the list, so you can still undo after a save. |
| Opening or starting another song | Clears the list. It is not stored in the project file. |

### What goes in the first version

This split is **Proposal**, except the items marked Decided and those in the first version's own list.

| Grid feature | When |
|---|---|
| The 8 by 32 grid, cursor, selecting, notes, hold marks, pattern breaks, clear | First version |
| Piano keys for entering notes, step buttons, the toggle panel | First version |
| Velocity and glide for each note | First version |
| Cut, copy, paste, transpose | First version |
| The Hold button, and setting the length by dragging | First version (Decided) |
| Dragging notes, with the Move/Copy button | First version (Decided) |
| Rotate left and right | First version (Decided) |
| Set instrument on the selected notes | First version (Decided), once there is more than one instrument |
| Play, stop, rewind, clock, LOOP on the current pattern | First version |
| Tempo and shuffle | First version |
| Live recording on one row | First version (Decided), after the first build Louie plays. Until then, notes can still be entered while the song plays. |
| Metronome and SLOW | First version, together with live recording |
| Recording a chord over several rows (POLY) | Later |
| AUTOMATION | Later, with the effects |

---

# Patterns and song arrangement

## In short

- A song is a row of numbered **positions**. Each position plays one **pattern**.
- Patterns have their own numbers, starting at 00. The same pattern can sit in several positions. Editing it changes it everywhere.
- The song plays its positions from left to right. Every pattern lasts 32 steps, or fewer if it has a pattern break.

```
position      1    2    3    4    5
pattern       00   00   01   02   01      <- 00 plays twice, 01 comes back at the end
```

## 1. What iSequence does

### Song strip and its buttons

"Current position" means the highlighted box. The grid shows its pattern.

| Feature | Exact behaviour | Evidence | Keep / change / skip |
|---|---|---|---|
| Song strip | One box for each position. The small number is the position, counted from 1. The large two-digit number is the pattern, counted from 00. The song name and clock are on the right. | Observed | |
| Tap a box | Makes it the current position and shows its pattern. | Observed | |
| New song | One position, holding pattern 00, which is empty. | Observed | |
| NEW | Adds a new empty pattern after the current position and moves to it. It gets a number not used before, even if a lower one is no longer in the song. | Observed: from 00 01 01, NEW gave 00 01 01 02. With 02 and 03 taken out of the song, NEW gave 04 | |
| CLONE | Copies the current pattern to a new number, chosen the same way, adds it after the current position and moves to it. | Observed: 00 became 00 01 | |
| REPEAT | Adds the **same** pattern again after the current position and moves to it. No copy is made. | Observed: 00 01 became 00 01 01 | |
| Editing a repeated pattern | Changes every position that uses it. | Read, [manual, p. 25][m25] | |
| ▲ | Shows the next higher pattern number in the current position. Numbers that are not used yet appear as empty patterns. | Observed, up to 269 | |
| ▼ | Shows the next lower number. It stops at 00. | Observed | |
| DELETE | Removes the current position, with no confirmation. The next position moves into its place and becomes the current one. If there is none, the one before it does. | Observed | |
| DELETE and the notes | The pattern keeps its notes. ▲ and ▼ can bring it back. | Observed | |
| DELETE on the only position | Nothing happens. | Observed | |
| Moving a position | No way to drag or move a position was found. You change the numbers with ▲ and ▼ instead. | Observed | |

### GROUP

GROUP did nothing here (**Possible bug B1**), so this table comes from the manual.

| Command | What it should do | Evidence | Keep / change / skip |
|---|---|---|---|
| Select | Tap the first position, then the last. Everything between them is selected. | Read, [manual, p. 27][m27] | |
| Copy | Remembers the selected positions. | Read, [manual, p. 27][m27] | |
| Paste (clone) | Adds them after the current position as **new** patterns with new numbers. | Read, [manual, p. 27][m27] | |
| Paste (repeat) | Adds them after the current position with the **same** numbers. | Read, [manual, p. 28][m28] | |
| LOOP with a selection | Repeats the selected positions instead of one pattern. | Read, [manual, p. 27][m27] | |

### SONG window

It opens over the grid. This lists what is in it. Saving, loading and export are described in [saving-and-export.md](saving-and-export.md).

| Part | What it does | Evidence | Keep / change / skip |
|---|---|---|---|
| TITLE, AUTHOR, COMMENT | Text about the song. | Observed | |
| Save, New song, Import | Import crashed the app (**Possible bug B9**). | Observed | |
| Export | All or Selection, then MIDI or WAV. No setting for how the file ends was seen here or under OPTS. | Observed, with All chosen | |
| List of saved songs | Tap one to load it. Each has a delete action. | Observed (the list); Read, [manual, p. 53][m53] (loading) | |

### How a song plays through

| Event | Exact behaviour | Evidence | Keep / change / skip |
|---|---|---|---|
| From one position to the next | No gap. The highlight and the grid follow the music. | Observed | |
| Notes still sounding | Carry on into the next pattern until a note or stop on the same track. | Observed | |
| Pattern with a break | Plays its shorter length each time. | Observed | |
| Tapping a box while playing | Playback moves to that pattern **at once and keeps its place**. If step 9 was playing, step 10 of the tapped pattern comes next. | Observed on screen | |
| DELETE on the position that is playing | The next position takes its place and playback carries on at the same step. | Observed on screen | |
| Break on step 1 | The position is skipped. | Observed in an export | |
| End of the song | Goes back to position 1 and keeps playing. | Observed | |
| Tempo and shuffle | One setting for the whole song. | Observed | |

### Limits

| Limit | What we know | Evidence |
|---|---|---|
| Number of patterns | No limit reached. We went up to pattern 269. | Observed |
| Number of positions | No limit reached. We went up to 133. The strip scrolls sideways. | Observed |

## 2. Ours: patterns and songs

Everything here is **Proposal**. The first version includes multiple patterns and song arrangement.

### Rules

- A song is a list of positions. Each position holds only a pattern number. The notes belong to the pattern.
- A song always has at least one position.
- Limits: **100 patterns** (00 to 99) and **500 positions**. At 120 BPM, 500 full patterns last about 33 minutes. At a limit, the button is greyed out and says why.
- Every change here can be undone.
- An action happens completely or not at all. If it would leave no positions, or go past a limit, nothing changes and a message says why.

### Actions

| Action | What ours does | When |
|---|---|---|
| Strip, NEW, CLONE, REPEAT, ▲ and ▼ | As in iSequence, except that ▲ stops at 99. | First version |
| New number for NEW and CLONE | The lowest number that is empty **and** not used anywhere in the song. A pattern with notes in it is never overwritten. iSequence does not reuse numbers. Ours does, because it has a limit. | First version |
| No free number left | NEW and CLONE are greyed out. REPEAT still works. | First version |
| Repeated patterns | When the current pattern is used more than once, the strip marks its other positions. This warns you that an edit changes them all. | First version |
| Move a position | Drag its box to a new place. The others shift to make room. | First version |
| DELETE | Removes the position, not the pattern. No confirmation, because undo brings it back. | First version |
| DELETE on the only position, or on a group that is the whole song | Greyed out. In iSequence, DELETE on the only position does nothing. | First version |
| A pattern no longer in the song | Keeps its notes, as in iSequence, and is saved with the song. ▲ and ▼ can bring it back. | First version |
| Selecting a group | GROUP, then tap the first and last positions. Tapping a box outside the group ends the selection. Tapping one inside keeps it. | First version |
| Copy, Paste (clone), Paste (repeat), Delete on a group | As in iSequence, plus delete. Paste goes after the current position. | First version |
| Paste (clone) when a pattern appears twice in the group | It is copied once, and both places use the copy. So 01 01 02 becomes 03 03 04. | First version |
| Pasting a group that does not fit | If the song would go past 500 positions, or Paste (clone) needs more free pattern numbers than there are, nothing is pasted. For example, 2 positions cannot be pasted into a song of 499. | First version |
| Naming patterns or sections | Not included. | Later, if Louie wants it |

### What plays next

Playing, looping and skipping all follow the same two steps.

**1. The playing order** is the list of positions that can come up:

| LOOP | Group selected? | Playing order |
|---|---|---|
| Off | Either | Every position in the song |
| On | No | The position on screen only |
| On | Yes | The positions in the group |

**2. The search.** Given a position to start from, look at it first, then at the ones after it in the playing order. After the last, go on from the first. Stop after one full round. The first position whose pattern has at least one step is the **next playable position**. If there is none, nothing can play: playback stops, or does not start, and a message says why. Because each position is looked at once at most, the search always ends.

**With LOOP on and no group selected, the position on screen loops.** (**Proposal**) NEW, CLONE and REPEAT bring a new position to the screen. So the pattern that is playing goes on to its end, and then the new position plays and loops. It makes no difference how the playing pattern was started, for example by a [tap on the grid](#jumping-by-tapping-the-grid).

This is the only rule for what plays next. Only the starting point differs:

| When | The search starts from |
|---|---|
| A pattern ends | With LOOP on and no group selected: the position on screen at that moment. Otherwise: the position after the one that just played. |
| You press play | The position on screen |
| You tap a box while playing | The tapped position |
| The position that was playing has been deleted | The position that took its place, or position 1 if it was the last |
| The starting point is not in the playing order, for example because you selected a group elsewhere | The first position in the playing order |

### Playing

| Topic | What ours does | When |
|---|---|---|
| No gaps between patterns | As in iSequence. This includes going back to the start of the song, a group or a single pattern. A note carries over only if step 1 of the next pattern holds a mark or a glide note on its track. | First version |
| Changing the song while it plays | NEW, CLONE, REPEAT, ▲, ▼, DELETE, moving, pasting, LOOP and undo show at once in the strip and grid. For the sound, they count **when the pattern now playing ends**. Until then it plays on, even if it was deleted. This is simpler than iSequence, where a deletion is heard at once. | First version |
| Changing notes and breaks while it plays | Notes are heard the next time the playhead reaches them. Breaks count from the next step, as in [Pattern breaks and the playhead](#pattern-breaks-and-the-playhead). | First version |
| Playhead while another pattern is on screen | Hidden. It shows only when the pattern on screen is the one playing. | First version |
| Tapping a box while playing | As in iSequence, playback moves there as soon as the step now playing ends. It keeps its place: after step 9 comes step 10 of the tapped pattern. If that pattern has no step 10 to play, or is skipped, playback starts at step 1 of the next playable position. Notes still sounding go on only if that step holds a mark or a glide note on their track. | First version |
| Tapping a box while a group is looping | Inside the group, the group keeps looping. Outside it, the selection ends and LOOP repeats the tapped position. | First version |
| Pressing stop | Notes still sounding are let go and fade out. | First version |

---

# Tracks, instruments and mixing

## In short

- **Tracks and instruments are separate.** A track is a row in the grid. An instrument is a sound with a number. Any note on any track can use any instrument.
- Volume and pan belong to the **instrument**, so they follow it to every track. The mixer fader belongs to the **track**, so it covers every instrument played there.

```
note -> instrument (its sound, volume, pan) -> track fader -> all 8 tracks added -> master -> limiter -> speakers
```

## 1. What iSequence does

### Instruments

| Feature | Exact behaviour | Evidence | Keep / change / skip |
|---|---|---|---|
| Instrument slots | Numbered from 1. A new song has slot 1 empty. When the app starts, slot 1 already holds a sound. | Observed | |
| ▼ and ▲ | Go to the previous or next slot. ▲ stops at the first empty slot after the last one in use. | Observed | |
| Number of slots | Limited by sample memory, which is shown as percent free. The highest number is not known. | Observed (the display); Guess (the limit) | |
| Typing a note with an empty slot chosen | Writes nothing. | Observed | |
| SET | Opens a list of ready-made sounds, sorted into banks. The Internal bank has 55. Tap one, then SET in the list to load it, then × to close. | Observed | |
| Loading a sound into a slot in use | Replaces it for every note with that number. It works while playing. | Read, [manual, p. 10][m10] | |
| Sounds that make a chord | Several ready-made sounds have "chord" in their name. One note then plays a whole chord. | Observed (the names); Guess (what they do) | |
| EDIT | Opens the instrument editor: name, type (Keys, Drums or Loop), samples, and an attack, decay, sustain and release envelope. EDIT on an empty slot makes a new instrument called "Untitled". The keyboard REC is off there. | Observed | |
| Colours in the grid | Five, in this order: dark red, olive green, green, blue, purple. Instrument 6 is dark red again. | Observed | |

### Instrument knobs

No knob shows a number. The positions below run from 0 (minimum) to 1 (maximum).

| Knob | Exact behaviour | Evidence | Keep / change / skip |
|---|---|---|---|
| VOL | Loudness is the position squared. It starts at about 70% of the most it can give. | Observed: at positions 0.2, 0.4, 0.6, 0.8 and 1, the loudness was 1, 4.0, 9.1, 16.1 and 26.1 times the first. A square gives 1, 4, 9, 16 and 25. | |
| VOL starting position | About 0.84 of the way up. | Guess: worked out from the 70% and the square, because the knob shows no number | |
| PAN | Starts in the centre. Fully to one side, the other side is silent and the chosen side is about 1.4 times as loud (+3 dB). Halfway, the two sides are about 1.2 and 0.7. So the total power stays the same. | Observed | |
| GLIDE | See [Glide](#glide). | Observed | |

### Mixer

The mixer covers everything below the top panel. It also holds tempo and shuffle, described in [Tempo and shuffle](#6-tempo-and-shuffle).

| Feature | Exact behaviour | Evidence | Keep / change / skip |
|---|---|---|---|
| Track faders | One for each track. Loudness is the position squared, and silent at the bottom. | Observed at 8 positions, matching to within about 2% | |
| Fader default | 0.894 of the way up, which is 80% loudness. | Observed | |
| Level meter | One beside each fader, and one for the whole song. | Observed | |
| Current track | A small dot is lit on its strip. | Observed | |
| MUTE | Silences the track. | Observed | |
| SOLO | Silences every track that is not on solo. Several can be on together. | Observed (one track); Read, [manual, p. 30][m30] (several) | |
| MUTE and SOLO on the same track | Not tested. | – | |
| SET at the bottom of a strip | Sends the track to one of five effect slots, A to E, or straight to Main. Main is the default. See [later-features.md](later-features.md). | Observed | |
| VOLUME | Loudness of the whole song in live playback. | Read, [manual, p. 41][m41] | |
| LIMITER | Turns the sound down when peaks reach full scale. On in a new song. | Observed (on); Read, [manual, p. 41][m41] | |
| What export obeys | Faders, MUTE, SOLO, VOL, PAN and effects. **Not** the master VOLUME: a file made with it at minimum was as loud as one made with it at maximum. | Observed; **Possible bug B11** | |
| New song | Faders go back to their default. The master VOLUME stays where it was. | Observed | |

**Method.** One long synth note was played on each track in turn, 4 steps apart, with a different setting on each. The song was exported as WAV and the notes compared. A little of each note rings into the next, which makes quiet settings look slightly louder than they are.

## 2. Ours: tracks, instruments and mixing

Everything here is **Proposal**, unless it says Decided. Volume per track is part of the first version.

### Instruments

| Topic | What ours does | When |
|---|---|---|
| How they relate to tracks | As in iSequence. Two tracks can play the same instrument at the same time without cutting each other off. | First version |
| Number of instruments | 1 to 99 in a song. | First version |
| New song | One instrument, with a ready-made starting sound. | First version |
| ▼ and ▲ | As in iSequence. ▲ goes one step past the last instrument, to an empty slot marked "new". At 99 it stops. | First version |
| Choosing a sound | SET opens the list of ready-made synth sounds. Tapping one puts it in the slot at once, and plays it for a moment, but **only while playback is stopped** (**Decided** by Louie, 2026-12-23). While the song plays, choosing an instrument or a sound is silent. The list stays open so that you can try others. Undo brings the old sound back. | First version |
| Replacing a sound that is in use | Every note with that number uses the new sound from its next start. A note already sounding finishes with the old one. | First version |
| Giving a note an instrument | **Typing, live recording and Set instrument only ever give a note an instrument that exists in the song.** If no instrument has the current number, as in the empty "new" slot, they change nothing, and a message says: "Choose a sound first." Selected notes keep their instrument. EDIT and Copy are greyed out. | First version |
| A note in an opened song whose instrument does not exist | It is kept as it is, with its number, and is silent, as [saving-and-export.md](saving-and-export.md) says. Moving or copying it keeps the number too. Tapping it selects the slot as usual, but makes no sound and never changes the current instrument. A message says, for example: "This song has no instrument 04." To make it sound, choose an instrument that exists and press Set instrument. If an instrument with its number is added later, the note plays with that one. | First version |
| Editing a sound | EDIT opens the synth panel, described in [synth-proposal.md](synth-proposal.md). Changes are heard at once, also during playback, and belong to this song only. | First version |
| Copying | A Copy button puts a copy in the next empty slot and goes there, so you can change it without losing the first. | First version |
| Drums | **Decided:** ordinary synth sounds, with no kits and no pads. Each drum is its own instrument, so a kick and a snare can share a track. | First version |
| Colours | Set by instrument number, as in iSequence, but with 8 colours before they repeat. The number is always shown too, so nobody has to rely on colour. | First version |
| Removing an instrument | **Decided:** not possible in the first version. You can give the instrument another sound, and its notes stay. One that no note uses does no harm. | First version |

### Mixer

| Topic | What ours does | When |
|---|---|---|
| Where | A mixer button opens a panel over the lower part of the window. The grid stays visible above it. It holds the 8 track faders, with MUTE and SOLO under each, and the master. | First version |
| Track volume | A fader for each track, shown as **0 to 100%** in whole numbers. 100% lets all of the sound through, 50% half of it, and 0% is silent. It starts at **80%**, as in iSequence. | First version |
| How the fader feels | The amount is the position squared, as in iSequence. So 80% sits 89% of the way up, 50% sits 71% up, and halfway up is 25%. The song stores the percentage, not the position. | First version |
| Setting it exactly | Double-click or double-tap puts it back to 80%. Tapping the number lets you type one. | First version |
| Volume changes during playback | Smoothed over 20 ms, so there are no clicks. | First version |
| Instrument volume and pan | Knobs in the synth panel. Their ranges are in [synth-proposal.md](synth-proposal.md). Pan keeps the total power the same, as in iSequence. | First version |
| Master volume | One fader, 0 to 100%, starting at 100%. It works like a track fader and is saved with the song. | First version |
| Master volume and export | **Decided:** it does count, so the file is as loud as the song you hear. To listen more quietly without changing the song, use the computer's own volume. | First version |
| Limiter | Always on, with no button. Eight tracks together can easily go past full scale, which would sound harsh. It keeps every sample at or below -1 dBFS, looks 2 ms ahead, and recovers over 100 ms. It works the same in playback and export. | First version |
| Limiter delay | Looking ahead makes everything come out 2 ms later, rounded to whole samples: 88 at 44,100 a second and 96 at 48,000. That is the same for every sound, so notes stay in time with each other. | First version |
| Limiter delay in playback | Counted as part of the total sound delay, together with the sound device's. The playhead on screen, and the timing of live recording, both allow for the total. | First version |
| Limiter delay in export | Removed. Throw away the first 88 samples that come out, and at the end feed in 88 samples of silence to push the last ones through. So step 1 starts at the first sample of the file, nothing at the end is lost, and a loop has exactly the right length. | First version |
| MUTE and SOLO | **Decided:** every track has both, under its fader in the mixer. A muted track is silent. If any track is on solo, only solo tracks that are not muted are heard, so mute wins over solo. Playback carries on underneath, so a track comes back in time. Both are saved with the song. | First version |
| Seeing which tracks are silent | **Decided:** the grid marks every silent track with a sign, not by colour alone. That includes tracks that are silent because another one is on solo. | First version |
| Muted tracks and export | **Decided:** they are left out of the file, and the app says which. The details are in [saving-and-export.md](saving-and-export.md). | First version |
| Level meters | Not in the first version. | Later |
| Pan for each track | Not included. Pan belongs to the instrument. | Later, if Louie wants it |
| Effects | Described in [later-features.md](later-features.md). | Later |

Changes in the mixer and to instruments can be undone. One turn of a knob or fader is one change.

**A loud song is not an error.** The limiter holds it at -1 dBFS, in playback and in the file alike, and no message appears. Export has its own check for samples above 0 dBFS, which no song can trigger through the mixer. It is only a safety net against a fault after the limiter. The two need separate tests:

| Test | How | Passes when |
|---|---|---|
| Limiter | Play 8 loud tracks at 100% through the mixer | The loudest sample is at or below -1 dBFS, and export shows no warning |
| Limiter delay | Export a loop with a click on step 1 and on the last step | Both clicks are at the exact sample, and the length is exact |
| Export safety net | Put a signal above 0 dBFS in **after** the limiter | The file is turned down and the warning appears |

---

# Possible bugs

Louie reports that iOS updates broke some features and that they were never fixed. These items looked broken, missing or inconsistent. None should be copied into our app before Louie has answered. That includes how export behaves now.

Instant simulated clicks did not register on the grid or keys, so we used short held touches there, which worked every time. Other buttons took both kinds. MORE was tried with both, and by hand.

| No. | What we saw | What we would expect | Could our setup be the cause? |
|---|---|---|---|
| **B1** | MORE does nothing. We tried it with simulated touches, with one slot and with several slots selected, in the background and with the app in front. The project owner then clicked it by hand on the same Mac, and nothing happened either. The song strip's GROUP button also did nothing, but that was tried only with a simulated touch. | A menu with Set instrument, Rotate left, Rotate right and Bounce selection ([manual, pp. 16–17][m16]). | Simulated touches are not the cause for MORE. Either it is broken in version 3.1, or it does not work when the iPad app runs on a Mac. Pressing it on an iPad would settle which. For GROUP we cannot tell. |
| **B2** | In live recording, a quick tap writes a note with no stop, so a sustained sound rings on. | A stop on the next step. The [manual, p. 20][m20] says stops are recorded when no pad is pressed. | Unlikely. The same taps did write a stop whenever the release rounded to the next step. |
| **B3** | GLISS by the keyboard lights up but had no visible effect on entered notes. | Entered notes marked as glide notes. The manual names the button but never explains it. | Partly. It may need two overlapping keys, which we could not press. |
| **B4** | Dragging left or up does not extend a selection. | The rectangle should follow the finger in any direction. The [manual, p. 14][m14] mentions no limit. | Unlikely. Dragging right and down worked every time. It may simply be the design. |
| **B5** | After stop then rewind, the clock keeps the old time. | 00:00:00 | Unlikely. The playhead moved correctly at the same moment. |
| **B6** | WAV export stops exactly at the end of the last step, so sounds still ringing are cut off. | The last sounds should fade out. | Unlikely. The file is complete up to that point. It may simply be the design, so that loops join up. |
| **B7** | MIDI export ignores pattern breaks: a pattern cut to 11 steps exported as 32 steps, with the notes after the break included. Glide notes come out as ordinary notes. | The file should match what the song plays. | No. This is in the file itself. |
| **B8** | After an export, the SONG window kept reopening on the old Share page. The Back button closed the window instead of going back. | Back should return to the song manager. | Quite likely. The Share page looks different on a Mac. |
| **B9** | We pressed Import in the SONG window and the app crashed, on 23 December 2026 at 17:49. macOS logged it as a crash. Seen once, and deliberately not repeated. | Import should bring in HSQ songs (Read, [App Store page][as]). The manual does not explain song import. | Cannot tell. Running an iPad app on a Mac may be the cause, or our background press. We cannot say that it also fails on an iPad. |
| **B10** | The SONG window offers only MIDI and WAV export. There is no button for the app's own HSQ project file. | An HSQ choice next to WAV and MIDI. The [manual, p. 53][m53] and the [App Store page][as] both list it. | Unlikely. The other two buttons are there and work. |
| **B11** | WAV export ignores the master VOLUME knob. Files made with it at minimum and at maximum were equally loud. | A file as loud as the song sounds in the app. The [manual, p. 41][m41] calls it the volume of the master output and does not mention export. | Unlikely. The other mixer settings did change the file. It may be the design, so that a quiet listening level does not spoil the export. |

# Could not confirm

- What MORE really does. It did not open for a hand click either, and the two accounts of it differ: the manual lists four commands, while Louie remembers editing toggles. We also cannot say whether rotate wraps separately on each track, or whether MORE works on an iPad.
- Whether GROUP works when clicked by hand.
- Chords: which tracks they use, and what happens when there are not enough tracks.
- Holding one key while pressing another, including recorded glides.
- Whether live recording in iSequence erases old notes that the playhead passes while a key is held. Ours is decided either way.
- What iSequence does when LOOP repeats a pattern that has a break on step 1, or when every pattern has one. We did not try it, because it might freeze the app.
- The METRO click, and the sound made by tapping a slot or using STEP. We did not listen to live sound.
- What "Low latency" changes.
- Whether iSequence has a limit on patterns or positions beyond the numbers we reached.
- The highest instrument number.
- Whether MUTE or SOLO wins in iSequence when both are on for one track. In ours, MUTE wins.
- The keyboard REC button was found switched off once, for no reason we could find. It may have been a stray click of ours.
- What an HSQ project file holds, and whether one can be imported. We could not make one.
- Whether there is a setting for a hard cut or a tail at the end of an export. Louie remembers one. We saw none in the installed version 3.1, and every WAV we made was cut hard. The manual does not mention one. We did not look with Selection chosen.
- What SLOW does to an export.
- Exporting only part of a song, or copying audio to other apps. Only full-song WAV and MIDI were tried.
- Whether anything differs on a real iPad.

# Questions for Louie

**Is it broken, or is it meant to be like that?**

1. On your iPad, what is under MORE below the grid? The manual lists four commands: Set instrument, Rotate left, Rotate right and Bounce selection. You remember editing toggles. For us it does not open at all on a Mac. Ours will have both the toggles and the buttons, so this is only to check that we have not missed anything. Does the GROUP button at the top do anything for you?
2. What does the GLISS button next to POLY do for you? There is another GLISS by the velocity slider, and that one works.
3. Can you select notes by dragging left or up? For us it only works dragging right and down.
4. If you stop and then press rewind, does the clock go back to zero? For us it keeps the old time until you press play.
5. Which kinds of export are broken for you, and which ones matter to you? We see only MIDI and WAV, with no MP3 and no project file. Where were those two? Full-song WAV files came out right for us, except that the last sound is cut off at the end. You remember a setting for a hard cut or a tail. Where was it? We did not find it.
6. When you export MIDI, are shortened patterns and gliding notes wrong for you too?
7. After you export, does the SONG window get stuck on the Share page? Does the Import button work for you? For us the app crashed when we pressed it, but we were running it on a Mac.
8. Which other features on the main screen used to work and no longer do?

**How does it behave with real fingers?**

9. When you record a chord, which rows do the notes land on? What happens if you start on the bottom row?

[m]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf
[m6]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf#page=6
[m7]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf#page=7
[m9]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf#page=9
[m10]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf#page=10
[m14]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf#page=14
[m15]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf#page=15
[m16]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf#page=16
[m17]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf#page=17
[m18]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf#page=18
[m19]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf#page=19
[m20]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf#page=20
[m21]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf#page=21
[m22]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf#page=22
[m24]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf#page=24
[m25]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf#page=25
[m27]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf#page=27
[m28]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf#page=28
[m30]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf#page=30
[m41]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf#page=41
[m42]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf#page=42
[m43]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf#page=43
[m46]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf#page=46
[m53]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf#page=53
[as]: https://apps.apple.com/us/app/isequence-hd/id369873168
