# RibBit feature spec

RibBit is a free, open-source pattern sequencer with a built-in synthesizer. It works like the iPad app iSequence HD. This spec describes how RibBit behaves, and how iSequence HD behaves where that explains a choice. The tables show what iSequence does, and what **ours** will do is kept apart, under headings that start with "Ours". The last column of each table is where the decision is recorded.

**Settled already:**

- The pattern is one fixed page that never scrolls. A playhead moves across it from left to right.
- Rows are tracks, not pitches. Each slot holds a note value. All 16 tracks are visible at once. In iSequence, there are 8.
- Patterns and pages, not a full music workstation. Simplicity and constraints are the point.
- No samples of any kind. All sounds come from the synth, and drums are ordinary synth presets that you can open and edit. See [synth-proposal.md](synth-proposal.md).
- Questions about the playhead, play, undo, pattern length, chords, the cursor, pasting, moving, loudness, how long notes ring and live recording are answered in [Ours: the grid](#7-ours-the-grid). Those about MUTE and SOLO, instruments and the master volume are in [Ours: tracks, instruments and mixing](#2-ours-tracks-instruments-and-mixing).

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
| **Decided** | Settled. It needs no further approval. |
| **Proposal** | Our suggestion for our app. It can still change. |
| **First version** / **Later** | When we build it. The first version is: the fixed grid of 16 tracks by 32 steps, a synth, multiple patterns, song arrangement, save and load, volume, MUTE and SOLO for each track, the project file, and MP3, WAV and MIDI export. |

- **Keep / change / skip** is left empty to fill in.
- Steps are counted 1 to 32 from the left. Tracks are counted from the top: 1 to 16 in ours, and 1 to 8 in iSequence.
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

- A pattern is 4 tracks by 32 steps. Four patterns play together, on 16 tracks. In iSequence, a pattern is 8 tracks by 32 steps and plays alone. Four steps make a beat, so a full pattern is 8 beats, or two bars of 4/4.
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
| Change instrument on block touch | Off | Tapping a note makes its instrument the current one. | Observed | Change: ours is [on by default](#a-tap-shows-the-instrument). |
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

MORE did nothing here (**Possible bug B1**), so everything in this table comes from the manual. Another memory of the menu is a set of editing toggles like those in OPTS, which needs checking on an iPad.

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
| Break on step N | The pattern is N − 1 steps long, for **all 8 tracks**, whichever track holds the break. The next pattern starts where step N would have been. In ours, the earliest break in a column counts, and it ends all four patterns on all 16 tracks: see [Pattern breaks and the playhead](#pattern-breaks-and-the-playhead). | Observed: a break on step 12 gave 11 steps, and one on step 6 gave 5 | |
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

**Were the exports sound?** iOS updates broke file export, so every WAV was checked before use. All 15 files existed and played at the expected length. None was silent or distorted, and no note we expected to hear was missing. One fault showed up: a sound still ringing at the end of the song is cut off there (**Possible bug B6**). That does not affect note starts.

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

### Decided

| Topic | iSequence | Ours (**Decided**) | When |
|---|---|---|---|
| Playhead look | A short dash above track 1, which jumps from step to step | **A thin vertical line over all 16 tracks, which glides with the tempo.** It is at the left edge of a step exactly when the notes of that step are heard, and it takes exactly as long as the step to cross it. A button switches between three styles: the line, a box around the whole column, and the dash above. The line is the default. The box and the dash jump one step at a time, because they mark a whole step. | First version |
| Colours of the playhead and the selection | A yellow dash, a pale tint | **The playhead is white. The selection is RibBit green** (#37c971, the green of the frog), and so is the frame of the one selected slot. The same green marks everything in the app that is on, chosen or filled, such as lit switches and sliders. A selection box is [red until you let go](#dragging-notes-move-or-copy). While you drag notes, the box around the place where they will land is white for Move and red for Clone (both decided). | First version |
| Colours of a note | The box has one of five colours, by instrument | **The fill shows the pitch, and the border shows the instrument,** so that you can see a run of notes and still tell the instruments apart. **Low notes are dark and high notes are light,** in steps of two octaves, and neighbouring notes have different hues. At first the fill is the same with every instrument; the switch **Instrument colour in the notes** moves the hue of each note a quarter of the way to that of its instrument, and is off at first for every skin. [How it is worked out](#the-fill-of-a-note) is below. **A note looks like a small raised key** and shows only its name. **The louder it is, the higher it stands.** [Its sizes](#the-shape-of-a-note) are below too. The border touches the fill. The name, the glide line and the square of a stop are **white on every note**, plain, with no outline or shadow. This was chosen from pictures. Notes after END lie under a dark cover of 60%, a default that is easy to change. | First version |
| Frame of the selected slot | A pale blue outline | **A thin dark line around the note's border, then the green frame outside the slot,** so that it hides nothing of the note and stands out in a full pattern. A block of slots has the same frame. | First version |
| Line in the middle | Between steps 16 and 17 | **None.** The two greys that change every 4 steps already show where the middle is. | First version |
| Where play starts | Step 1 of the pattern on screen | The same by default. Switching a simple toggle off makes play **carry on from where it stopped** instead. | First version |
| Undo | None found | **Wanted.** What it covers and how far back it goes are proposed below. | First version (Proposal) |
| Tracks | 8, and one pattern has them all | **16 in 4 rows.** A pattern has 4 tracks, and 4 patterns play together. See [patterns and songs](#2-ours-patterns-and-songs). | First version |
| Pattern length | Always 32 steps, ended early with a pattern break | The same. There is **no separate length setting**. | First version |
| Notes per slot | One | **One note per slot, and one note per row at a time, always.** No chords inside a slot. A chord uses several rows, or a synth sound that makes a chord from one note. | First version |
| How long a note rings | Until the next note or stop on its track | **The same,** decided for good after trying hold marks. There are none, but a tail shows how long each note rings, and how loud it is on the way. See [How long notes ring](#how-long-notes-ring). | First version |
| STOP NOTE button | Writes a stop at the cursor, also when more is selected | **One stop on each selected track,** so that it [ends a whole chord](#how-long-notes-ring). It is in [the left shelf](#the-left-shelf), in the third row. | First version |
| Cutting, clearing or undoing a note while it sounds | Not known | **It rings on** until the next note or stop. | First version |
| Dragging a note with the right button | Not possible | **Up or down changes the pitch, and to the right erases** (decided). **To the left draws a selection box** (decided). On one of several selected notes, up or down changes all of them. See [How long notes ring](#how-long-notes-ring). | First version |
| Clicking a note, pressing it again right away and dragging | Not possible | **Clones the note** to the slot where you let go. See [Dragging notes](#dragging-notes-move-or-copy). | First version |
| Mouse wheel over a note | Not possible | **Changes its pitch** a semitone for each notch, or an octave with Shift. Over one of several selected notes, it changes all of them. See [How long notes ring](#how-long-notes-ring). | First version |
| Cursor after typing a note | Stays put. An option makes it move on. | The same: it **stays put by default**, and a toggle makes it move on. | First version |
| Gaps when pasting | Empty slots in the copied block erase what is under them | The same **by default**. A toggle makes the gaps leave existing notes alone. | First version |
| Editing toggles | A list under OPTS | **A small grid of square buttons** that show their current state, not a list with checkmarks. They are in a drawer behind one **Options** button. The eleven toggles and their defaults are listed [below](#toggles-and-edit-buttons). | First version |
| Dragging a note | Selects. To move notes, you turn on move mode first. No way to copy by dragging was found. | **Grabs the note at once.** There is no selecting first and no move mode. | First version |
| Drag: move or copy | – | **One button, which says Drag: Move or Drag: Copy,** decides whether a drag moves the note, or leaves the original and drops a copy. It stays as set until it is pressed again. See [Dragging notes: move or copy](#dragging-notes-move-or-copy). | First version |
| Set instrument, rotate left, rotate right | In the MORE menu, according to the manual | **Normal buttons**, not hidden in a menu. | First version |
| Bounce a selection to a sample | In the MORE menu, according to the manual | **Dropped.** Ours uses no samples. | – |
| Drum kits and drum pads | An instrument can be a drum kit, played from 12 pads | **None.** Drums are ordinary synth presets, such as kick, snare, hat, clap and cymbal, played from the piano keys like any other sound. | First version |
| Right click | Not possible | **Erases what is in the slot. On an empty slot, places a copy of everything that is selected, and selects the copy.** See [Right click](#right-click-erase-or-place-a-copy). | First version |
| Tapping a note | The velocity slider stays where it was, and so does the instrument unless an option is on | **The slider moves to that note's loudness, and its instrument becomes the current one.** A toggle leaves the instrument alone. See [A tap shows the instrument](#a-tap-shows-the-instrument). | First version |
| Dragging notes towards the right edge | Notes pushed off the edge are lost | **The block stops at the edge**, so nothing is lost. | First version |
| Numbers | None shown for shuffle or velocity | **Both show a number.** | First version |
| Recording live over existing notes | Not known | **The old notes stay.** A toggle, **Rec. wipes**, wipes them instead. A new note recorded exactly on an old one replaces it. See [Live recording](#live-recording). | First version |

The rule:

- **Playhead:** "it needs to just be a vertical line and not be moving per note grid, but just smoothly with the actual tempo so that it exactly aligns to the start of the grid space when those notes play, and it exactly takes the tempo note length to cross it"
- **Play:** "play from beginning of pattern, but also a simple toggle to change that behavior should be easy"
- **Undo:** "undo would be very useful, yes"
- **Pattern length:** "i like the pattern break system, where all patterns are 32 notes, and if you want a shorter pattern you can end it early with the pattern end."
- **One note per row:** "no chords in a single note. defeats the simple that makes it so elegant. if they really want to make chords with a single note they can make a synth patch that makes chords. so one note per row."
- **Cursor and the panel:** "off by default, but with a toggle. im thinking a small toggle panel with several editing option toggles like this."
- **Paste:** "gaps count as notes by default overwriting, but again can be a toggle."
- **Dragging:** "i meant a toggle that changed how the basic note drag functions, and it stays that way until toggled back. a drag select box thing is a more advanced feature. i was thinking of how to speed up the writing process where you often quickly need to copy just a few notes, then move them around. i can see just cloning and moving single notes that way being the main used functions in the app"
- **The full list of toggles and buttons:** "ok yes those are good"
- **Drums and samples:** "minibit just has a noise waveform for making drum type sounds. could use something like that, maybe have some default snare, kick, hat, clap, cymbal sounds which are presets on the synth, but then allow user to edit or change the envelope and the synth basically. want to avoid samples completely"

### The page

Everything is on one page. That all 16 tracks are visible at any time is **Decided**. The places and the sizes are a **Proposal**.

| Where | What stands there |
|---|---|
| **Top left** | The logo, the name of the song under it, then the narrower **Song** and **Save**, and the **A** and **B** song buttons beside them |
| **Top** | [Pattern Grid](#how-the-song-looks) with four rows of patterns and buttons at the right end |
| **Middle** | Note Grid with 16 tracks by 32 steps for the column on screen. Both grids use slots of 39 by 23 at the usual size |
| **Under the grid** | [The two rows of controls](#the-two-rows-of-controls) |
| **Bottom left** | [The left shelf](#the-left-shelf) |
| **Bottom right** | The instrument row, and under it the piano or [two rows of keys](#two-rows-of-keys) |

- **A line after every fourth track** shows which tracks belong to one pattern: 1 to 4, 5 to 8, 9 to 12 and 13 to 16. The three lines are solid black, fill the gap between the tracks, and go from the track numbers to the last step (**Decided**). A click on such a line counts for the track above it.
- **The size:** the page is laid out for a window of 1280 by 800, and grows and shrinks as a whole. So nothing moves to another place, and nothing is left out in a small window. The smallest window is **960 by 600**, where everything is three quarters as large. At every start the window opens at 1280 by 800, or smaller so that 48 units stay free on each side. It gives up that free space only to reach 960 by 600. It is on the screen as a whole, with its title bar. If the screen has no room for 960 by 600, as on a small laptop with large text on Windows, the page shrinks as a whole until the window fits, and nothing is cut off. That is so at the start: when the window goes to another screen later, or the screen gets smaller, it keeps its size. A window that is smaller than 960 by 600 can stay so on a larger screen. There it can only grow, until it has reached 960 by 600.
- **The title bar** of the window says RibBit and the version of the build, such as "RibBit 0.1.0-test.45". It is the version that About shows (**Decided**).
- **What opens over the page:** the synth panel, Settings and About lie over the left shelf below its first row, the instrument row and the piano. Their heading and Close lie over the second row of the shelf and the lower row of controls, up to the Mixer button, and cover Options. Their title row is 1063 units wide. The [mixer](#mixer-1) has no heading and covers the Note Grid; its effect settings lie under the two rows of controls. All 16 tracks are in view at any time, except while the Mixer is open. **The song and all 16 tracks stay in view and in reach with the synth panel, Settings and About.** The SONG window covers everything below the song. A question and the progress of an export cover the whole page. While one of these is open, [MIDI keys](#midi-keyboards) begin no new notes.
- **The keyboard in what is open:** Tab and Shift+Tab go round inside it and never reach a button behind it. When the mixer, a panel or the SONG window closes, the keyboard is back where it was. If that button or field is gone, hidden or off by then, the keyboard is in the grid. The keys of the grid go on working while the grid is in reach. Escape closes the mixer and the panels, also after a click in the grid, and the SONG window, also from its text fields. While a number is typed, the first Escape only ends the typing. When nothing is open or under way, Escape opens the SONG window (**decided**). It ends one thing for each press, a held Escape counts once, and while a mouse button or a finger is down it opens nothing. Selected notes stay, and the song plays on.
- **Escape takes back a drag of a slider or knob** (**Decided**). While the mouse holds Velocity, Tempo, Shuffle %, Volume, a fader of the Mixer or a control of the Synth panel, Escape brings back the value from before the press, for every note that the drag changed. There is no Undo step, and Redo stays. The pointer has no effect after that until the next press. This press of Escape does nothing else, also when the key stays down after the mouse button is up: no panel closes, and Clone and Select go on.
- **When nothing has the keyboard,** Tab and Shift+Tab go into what is open over the page. With nothing open, they go on from the grid. Nothing has the keyboard right after the start, and when the button that had it has gone grey, such as Undo after the last step back.
- **The logo** is not a button. It is made of small squares with thin gaps between them, at every size (**Decided**). It shrinks with the window like everything else, and all its squares have the same number of pixels.
- **Trouble with the sound** stands in place of the song's name, for as long as it lasts: that there is no sound, or that [the computer cannot keep up](#when-the-computer-cannot-keep-up).

### The two rows of controls

**Decided.** The two rows are right under the grid, with the big [Mixer](#mixer-1) button at their right end, as tall as both.

| | From left to right |
|---|---|
| **Upper row** | Record, Track, All, **Drag: Move** or **Drag: Copy**; Velocity; Glide, Automation; Playback Volume |
| **Lower row** | Cut, Copy, Paste, Options; Shuffle %; Slower, Faster; Tempo |

The controls stand to the right of the left shelf.

- **Slower and Faster** stand under **Glide** and **Automation**, no longer under the slider of **Tempo**. All four sliders are equally long.
- **Playback Volume is only for listening** (**Decided**). It comes after the limiter and belongs to no song: no export, no automation note and no Undo knows it. RibBit remembers it for the next start, and it starts at 100%. **Master** in the [Mixer](#mixer-1) is the volume of the song. **Playback Volume** is a fader with a meter and no value box, as wide as **Velocity** and with the scale of **Master**, with 25% in the middle. It shows what is heard at last. A click alone moves nothing, and a drag moves it from where it stands. The tooltip shows the number. A double click mutes it to 0%, and another double click brings back the volume from before. A drag, the wheel or a key to another volume forgets it. At 0%, turning further down changes nothing. RibBit never starts muted. A drag has no Undo step; Escape during it brings back the value from before the press. One turn of the wheel is 1% and is not an Undo step either. Option-click, or Alt-click on Windows, is an ordinary click here.
- **A message stands at the top left for a few seconds, over the logo and the song's name.** There it covers no control, also with a panel open. A click on the message takes it away.

### The left shelf

**Decided.** The bottom left of the window is one area with five rows of five buttons, all of the same size. The first row is To start, Play, Loop, Undo, Redo. They stand exactly above the five columns of the buttons that change a pattern.

| | 1 | 2 | 3 | 4 | 5 |
|---|---|---|---|---|---|
| **Row 1** | To start | Play | Loop | Undo | Redo |
| **Row 2** | Clear | Clone | Clone → | Step left | Step right |
| **Row 3** | Rotate left | Rotate right | Select | Break | Stop note |
| **Row 4** | +1 | +2 | +3 | +5 | +12 |
| **Row 5** | -1 | -2 | -3 | -5 | -12 |

On the back of a pattern, **Stop note** becomes **Add note**, and the list of what the automation note changes takes the place of the pitch buttons.

- **Play always stands in the same place,** and the synth panel, the mixer, Settings and About never cover it. It needs to be seen with the mixer open. The space bar works while they are open, too. There is no second Play. Only the SONG window, a question and the progress of an export cover this row.
- **Colours:** the triangle and the outline of Play are the green of the frog (**Decided**). The word and the fill are as on the other buttons. While the song plays, Play is lit and shows the square of Stop, in the dark colour that every lit button has, and its outline is grey like that of every lit button.
- **Undo and Redo always stand directly to the right of Loop.** They work while the synth panel, the mixer, Settings or About is open, too.
- **The ten pitch buttons** move every selected note up or down by that many semitones. One press is one Undo step. They make no sound, and are grey while no note is selected. They show only the number, but a screen reader and the help text say, for example, "Transpose up 2 semitones" or "Transpose down an octave".
- **Clone** is described in [Clone: a copy on the pointer](#clone-a-copy-on-the-pointer), **Clone →** in [Cloning to the right](#cloning-to-the-right), and **Select** in [Select: everything between two slots](#select-everything-between-two-slots).
- **Clone and Select need a second press or a click in the Note Grid.** Until then, the button is red, with the bar that every lit button has. A press on the other one of the two ends the first. So Clone is not grey while Select waits, even when there is nothing to clone.
- **What has to wait for them is grey** (Proposal): Clear, Clone →, Rotate, Break, Stop note and the pitch buttons; Undo, Redo, Cut, Copy, Paste, Track, All, Glide and Velocity with its number; Set notes; and the buttons of the Pattern Grid, except GROUP and the two that scroll. Step is grey only while Clone waits. Velocity comes back with the same number. When the end of Select moves the cursor to a note, it shows that note, as always. A MIDI key brings its own velocity all the time.
- **What touches no note still works** (Proposal), and ends neither of the two: MUTE, SOLO and the track and **Master** faders in the mixer; Tempo, with Slower and Faster; Shuffle; **Playback Volume**; and Copy beside the instrument. Each change of the song is a step to undo as always, but Undo stays grey until Clone or Select has ended; **Playback Volume** is no Undo step. While the copy or the second corner is held down on the grid, MUTE and SOLO do nothing, as during any drag.
- **The two Rotate buttons** belong here because they are editing controls and were never really used when editing the mixer or an instrument. [What they do](#toggles-and-edit-buttons) is the same as before.
- **Break** writes a pattern break at the cursor. The long name does not fit on the button, so the help text and screen readers say "Pattern break" (Proposal).
- **The names for screen readers** (Proposal): the Pattern Grid has a button CLONE, too, which copies patterns. So these two are called "Clone notes" and "Clone notes to the right".
- **The place and the size:** Every button is drawn 60 by 49 units, with 7 between two columns and 8 between two rows. A finger can hit it in an area of 67 by at least 51 units, and these areas touch each other. In the smallest window, that is 50 by 38 pixels.
- **Colours:** the X and the outline of Clear are the same red (**Decided**). The word and the fill are as on the other buttons. A button that cannot be pressed has a grey sign and a grey outline like all others.
- **The first row is never covered by the synth panel, Settings or About, and the first two rows are never covered by the mixer. No panel cuts a button in half.** The mixer begins under the second row, so Clear, Clone, Clone → and Step also work while it is open. Escape then first ends Clone, and closes the mixer after that. The synth panel, Settings and About cover all but the first row.
- **Keyboard and screen readers:** Tab goes through the shelf row by row, and then through the controls. Screen readers call the shelf "Play and edit" (Proposal).

### Hotkeys

**Decided.** Every button of the left shelf has a key of the computer. The keys lie like the buttons, five rows of five, and go by the place of a key, so that this is so on every keyboard. They are always on, without a switch.

| | 1 | 2 | 3 | 4 | 5 |
|---|---|---|---|---|---|
| **Row 1** | the key left of 1, with or without Shift | F1 | F2 | F3 | F4 |
| **Row 2** | 1 | 2 | 3 | 4 | 5 |
| **Row 3** | Q | W | E | R | T |
| **Row 4** | A | S | D | F | G |
| **Row 5** | Z | X | C | V | B |

- A key does what a click on its button would do right now: nothing while the button is grey or a panel covers it. A held key counts once, and only the two Step keys repeat. While **Computer** is on, the letters A to G and Z to B belong to the piano instead; the pitch buttons remain as they are and are not grey. A key whose press was a shortcut does nothing more until it has gone up and is pressed again, on the whole page.
- **To start** works with and without Shift, and the guide shows ~ where that key has one.
- **The guide:** while the pointer is on the small keys field left of Cut, every button that can be seen and has a key shows it on its upper left corner, and a box over the notes lists the keys without a button: Space, the arrows, the two erase keys and Escape, and names the letters that belong to the piano while **Computer** is on. A click on the field does not keep the guide. It goes when the pointer leaves or something opens over the page. On some computers F1 to F4 need Fn. After somebody types a number, digits do not press shelf buttons until a click into the notes.

### Cloning to the right

**Decided.** A button called **Clone →** copies what is selected directly to the right of it. It works by cloning to the spot to the right of where the notes are and overwrites any notes there. It is in [the left shelf](#the-left-shelf).

These details are **Proposal**, unless a row says **Decided**:

| Topic | What ours does |
|---|---|
| Where the copy lands | On the same tracks, in the slots right behind the selection. A selection of several steps lands right behind itself. |
| What it replaces | All that is in those slots, also a stop right behind the note. |
| Empty slots of the selection | The toggle "Gaps erase" decides whether they erase, as with [a copy by right click](#right-click-erase-or-place-a-copy). |
| An END mark behind the selection | On a selected track it is replaced like a note, as with Paste (**Decided:** "overwrite the pattern end even"). On another track it stays, so the part of the copy behind it is not heard. |
| What is selected then | The copy, with the cursor on its top left slot. So the next press goes on to the right. |
| At the last step | Nothing goes on at step 1. What does not fit is left out, and is not part of the new selection. |
| When it is not possible | While no note or stop of the selection would land on the grid, as with a note on step 32. An END mark alone does not count. Also while Clone or Select waits. The button is grey then. During a drag it does nothing, like the other buttons, but does not turn grey. |
| Held keys | Their [chord](#writing-a-chord) ends first, as a step of its own for Undo. The cursor does not move on after it. |
| Hearing it | A single note sounds for a beat, also while the song plays. A stop or several slots make no sound. This is the same as with a right click. |
| While the song plays | It copies what is selected in the column on screen, within that column. |
| Undo | Each press that changes the pattern is one step. A press onto the same notes only moves the selection on. Undo also selects what was selected before, and Redo selects the copy again. Neither does so when something else has been selected since. |
| What the Copy command holds | Is kept. |

### Backspace and Delete

**Decided.** Delete and the button **Clear** empty what is selected. The selection stays where it is.

**What Backspace erases.** The slots that touch the left edge of the selection from outside, **one step wide**, on the tracks of the selection. What is selected stays. A stop and an END mark go like a note.

**What is selected then.** Only the step that was erased, on the same tracks. The cursor stays on its track. So the next press erases the step before it.

**Example.** Tracks 1 to 3 are selected on steps 5 to 8. Backspace empties step 4 on these tracks and selects it. Steps 5 to 8 keep their notes.

**Where nothing is to the left.** The selection still moves one step for each press. At step 1 nothing happens, also when **Auto step** has just gone back there from step 32. Undo takes that note back.

**A held Backspace** runs on to step 1.

**After a chord**, the selection is as tall as the chord. With **Auto step** on, one Backspace takes the whole chord. With it off, Delete takes the chord, and Backspace what is before it.

**Held keys** have their chord over first, as if they had gone up.

**The frame turns red** (**Decided**): when Backspace, Delete or **Clear** has erased something, the frame of the selection is red at once, with the tint of the slots in it. It stays red for 0.2 seconds, and then fades until it is green 1 second after the erasing. Each time that something is erased, this begins anew. Where nothing was to erase, the frame stays green, or goes on fading. Another selection, Undo or a new note makes it green at once. It is the red of Clear (#ff4b4b). Cut does not do this.

**Undo.** Each step that was erased is one step for Undo, also while Backspace is held. Undo also selects what was selected before that press, and Redo selects what it erased. Neither does so when something else has been selected since. A press that has only moved the selection is no step for Undo, and does not count as selecting something else. The last 200 changes are kept.

### Two rows of keys

**Decided.** The toggle **Keytar**, called **Two rows** up to test 34, puts another keyboard in the place of the piano. On a piano, a chord has another shape for each root, because there is no black key between B and C or between E and F. Here each of the two rows has all 12 notes without a gap, so **a chord keeps its shape wherever it is played**.

| Topic | What ours does |
|---|---|
| Bottom row | 25 wide keys, one for each semitone. |
| Top row | A narrow key on each line between two bottom keys. It is 5 semitones above the bottom key to its left and 4 above the one to its right. So E and F lie over a C. |
| A major chord | Its root is in the bottom row, the third at the top left of it, and the fifth in the top row, three keys to the right of the third. That is the same for all 12 roots. |
| Names | Each key has the name of its note. The octave stands only in the overview above the keys. |
| Gold circle | It is on every C in both rows, above the name, and never moves. |
| Colours | The notes of the chosen scale are light, and all others dark, in both rows. The dark keys are the same black in both (`#12161d`), with a thin grey edge, so that neighbours stay apart (**Decided**). See [Root and scale](#root-and-scale). |
| The overview above the keys | **It is a small copy of the two rows,** from C-0 to C-7: a bottom key for each semitone, and a top key on each line between two of them, up to C-7. It shows the same light and dark keys and a gold dot on every C, and changes at once with **Root** and **Scale or chord**. The green frame is round the bottom keys in view. Outside it the keys are less bright, but the dots stay gold. (**Decided**) |
| The computer's keys | While **Computer** is on, two rows of the computer's keyboard play the two rows. They go **by the place of the key, not by its letter**, so that the shapes of chords are the same on every keyboard, also on a German or a French one. |

These details are **Proposal**:

| Topic | What ours does |
|---|---|
| A pressed key | It is green, as on the piano. The key with the same note in the other row does not go down with it. |
| What is in view | The view always starts one key before a C, so that both top keys over that C are whole. So the gold circles are at the same places in every octave. The octave buttons move it by 12 semitones, and dragging the overview brings the note under the pointer into view, from octave to octave, too. In the lowest view, the frame in the overview is one key narrower, because there is no key before C-0. |
| Sizes in the overview | All its keys are the same number of whole pixels wide, so that none looks thicker than another. What is left over stays free at both ends, in equal parts. In a small window, a top key is as wide as a bottom key there, because no pixel would be left between two of them. |
| The ends | There are no keys below C-0 or above C-7. In the lowest view, the place before C-0 is empty and does nothing. In the highest, C-7 is in the top row. After it, the bottom keys are free up to their upper edge. |
| Swapping | It lets go of every held key, and about the same octave stays in view. |
| What is the same as on the piano | The mouse, fingers, sliding from key to key, [holding several keys](#holding-several-keys), Write and [writing a chord](#writing-a-chord) work alike. |

**The computer's keys.** The places have the names of the keys on a US keyboard here.

| Places | What they play |
|---|---|
| The ten from Z to `/` | The bottom row, from the first C in view: C, C#, D and so on up to A. |
| The ten from A to `;` | The top row, from the key on the left edge of that C: E, F, F# and so on up to C#. |
| The keys at the places of `[` and `]` | `[` shows an octave lower, and `]` an octave higher, also while **Computer** is off. |

- **Each key shows the letter that stands at its place** on the keyboard that the computer uses now, inside the outline of a key. So the first C says Z on a US keyboard, Y on a German and W on a French one. When somebody chooses another keyboard while the app runs, the letters follow within a second. The tooltip of **Computer** names the two keys for the octave.
- **On the page of a sound,** a chosen control takes digits, minus and full stop first, to type a number. Only the other keys play notes then. A German keyboard has the minus at the place of `/`.
- **With Shift, Ctrl, Alt or Cmd,** the keys play nothing, so that shortcuts go on working.
- **The number pad plays nothing,** also where it types the same as one of the keys, such as `/` or `.`.
- **A held letter ends when you let go of it.** It also ends when somebody presses Stop, opens another song, swaps the keys, switches **Computer** off, brings another window to the front or chooses another keyboard. A key that is still held then plays nothing until it is pressed again.
- **A key whose press was a shortcut does nothing more until it has gone up and is pressed again,** on the whole page.
- **The piano goes by the place of the key, too.** The ten places from Z to `/` play the white keys from the first C in view, and S, D, G, H, J, L and `;` the black ones. A, F and K play nothing. The keys at the places of `[` and `]` change the octave, also while **Computer** is off. What is said here about shortcuts, the number pad and held letters is the same for it.

### Root and scale

**Decided.** Two choices colour [the two rows of keys](#two-rows-of-keys), so that somebody sees at once which notes fit. They stand to the left of the right **Octave** button, and are there only while the two rows are.

- **Root** is one of the 12 notes. Its name is bold in both rows.
- **Scale or chord** says which notes are light, counted in semitones from the root:

| Choice | Light keys |
|---|---|
| Off | All 12. This is not the same as C Major. |
| Major | 0 2 4 5 7 9 11 |
| Minor | 0 2 3 5 7 8 10 |
| 7 | 0 4 7 10 |
| Maj7 | 0 4 7 11 |
| Min7 | 0 3 7 10 |

- **It starts with C Major,** which has the light and dark keys of a piano. Both choices are remembered.
- **It only colours the keys.** Every key plays and writes its own note, whether it is light or dark.
- **The gold circles stay on every C,** whatever is chosen, and have a dark edge.
- **The piano does not change,** and has no such choices.

These details are **Proposal**: with Off, the name of the root is bold too, because the root stays chosen. While the two choices are there, the overview is about two thirds as wide as with the piano, and is dragged in the same way.

### Holding several keys

**Decided.** Keys that are held together are heard together. This part is about the sound. With **Write** on, they are also [written as a chord](#writing-a-chord).

| Topic | What ours does |
|---|---|
| When | Whether **Write** is on or off, on the piano and on the two rows, with the computer's keys, a [MIDI keyboard](#midi-keyboards) and several fingers on a touch screen. The mouse still plays one key, and that is one of the held keys. |
| Which tracks | A track plays one note at a time, so each held pitch has a track of its own. The first key sounds on the track of the cursor. Each further pitch takes the next track of the same pattern row that no key holds. After the last track of the row, it goes on at the first. |
| How many | A row has 4 tracks, so **4 pitches sound together**, wherever the cursor is. |
| One pitch too many | Its key is silent and does not go down on the screen, or comes up again there after a moment. There is no message. It stays silent until it is pressed again, also when another key is let go in the meantime. The one exception is [the next note of a melody](#a-melody-without-gaps). |
| Letting go of a key | It ends the note of that key only, and not one that another key holds too. |
| Sliding from key to key | The finger or the mouse stays on its track. |
| The sound | All notes have the current instrument and the velocity that is set. Only a MIDI key brings its own velocity. MUTE, SOLO and the fader of a track count for the note on it. |
| While the song plays | Each held key takes over its track, [as a single key does](#details-that-follow-from-those-decisions), until the song's next note or stop there. A chord does so on up to 4 tracks. |
| The song | While **Write** is off, it does not change: there is nothing to save and no Undo step. |

These details are **Proposal**:

- **One pitch sounds on one track,** however many keys hold it, such as a letter and the mouse, or two MIDI keyboards. A new press starts the note again, with its own velocity, and the note ends when the last of these keys is up. So a keyboard that sends every key twice plays 4 notes, as others do.
- **Moving the cursor** leaves the held notes where they are. The next key looks for a free track from the new place of the cursor on, in the row of the cursor. So more than 4 keys can sound when the cursor goes to another row.
- **Switching Write** lets go of nothing. A note that was held before is not written. A key that is held keeps its track, also after switching Write, and each new pitch sounds on the next track from the cursor on that no held key has.
- **A key whose number has no instrument** does nothing at all, with **Write** on or off, and a message says: "Choose a sound first." A new press is silent, does not go down on the screen and is not one of the held keys. A finger or the mouse that slides onto such a key stays on the key that it came from. That one sounds on, on its track, and stays down on the screen, until the finger goes up or slides to a key that can play.
- **While something is dragged on the grid,** keys sound together and write nothing, also with **Write** on.
- **Stop, swapping the piano and the two rows, opening another song, and another window in front** let go of every key, whether a letter, a finger, a MIDI key or the mouse holds it, and whether **Write** is on or off. A key that is still held then plays and writes nothing until it is pressed again, also when the finger or the mouse slides on.

### Writing a chord

**Decided.** With **Write** on, keys that are held together are written together. There is no switch for it. It works the same on the piano and on the two rows, and with letters, fingers, [MIDI keys](#midi-keyboards) and the mouse.

| Topic | What ours does |
|---|---|
| Which step | All keys that are held together write on the step of the first one, in the pattern that was on screen then, also when the music shows another pattern in the meantime. |
| Which tracks | The notes lie **by pitch**, whichever key came first: the lowest on the track of the cursor, the others on the next tracks of the same pattern row. After the last track of the row comes the first. So the same chord always looks the same. |
| How long a chord lasts | Until all of its keys are up, or [the next note or chord begins](#a-melody-without-gaps). Somebody who holds C and taps E and then G has all three in the chord. [A change that touches no note](#turning-a-sound-control-while-keys-are-held), such as a sound control, the tempo or a fader, does not end it. Velocity does not either, and neither does Undo or Redo of such a change. |
| How many | 4 notes, one for each track of the row. While all 4 keys are held, a fifth one is silent and writes nothing, and it does not stay down on the screen. When one of the 4 keys is up already, a fifth key begins the next chord at once. |
| What a chord replaces | All that is in its slots, as a single key does: a note, a stop, a [glide note](#glide-and-instruments) or an END mark, also on the other tracks. When an END mark goes, the pattern gets longer, up to the first END that is left on any track. Slots on tracks that the chord does not need stay as they are. |
| The cursor | It stays on the lowest note while keys are held. If it [moves on after each note](#toggles-and-edit-buttons), it does so **once, when the last key is up** or the next note or chord begins. This is the same for a single key. |
| Undo | One chord is one step, and Undo gives back everything that it replaced. Only [a change in the middle that does not end the chord](#turning-a-sound-control-while-keys-are-held) divides it. |
| Instrument and velocity | Each note gets those that are set when its key goes down. A MIDI key brings its own velocity. [A key whose number has no instrument](#holding-several-keys) does nothing. |

These details are **Proposal**:

- **The order by pitch** is made at each new key, so notes can change places in the grid while the fingers go down. Nothing moves when they go up. It cannot be heard: a held key goes on sounding on the track where it began, and a step that sounds already plays its new notes the next time round.
- **The same pitch again,** from another key or a second press, is not written twice. It sounds on the same track as before, and the note lasts until the last key that holds it is up. Each new press starts it again with the instrument and the velocity that are set then.
- **A finger or the mouse that slides alone** writes each key that it crosses, each on a step of its own if the cursor moves on. If other keys of the chord are held, it changes only its own note, and what that note had replaced comes back if nothing else takes its slot.
- **Moving the cursor, another selection, a press on the grid, Clone, Select, or another pattern that somebody chooses** ends the chord as it is, also after [velocity or a change that touches no note](#turning-a-sound-control-while-keys-are-held). The cursor does not move on after it. The next key begins a new chord at the cursor, also when older keys are still held.
- **A change of a note, the playing order, a pattern or an instrument** does the same, such as **Glide** or Paste. [Velocity and a change that touches no note](#turning-a-sound-control-while-keys-are-held) do not.
- **Undo and Redo while keys are held** end the chord in the same way, except when they go back or forward over [velocity or a change that touches no note](#turning-a-sound-control-while-keys-are-held). If they bring another column on the screen, they always end it, whatever the step was (**Decided**). A column that the music reaches does not end it. Undo takes out all that the keys have written, or the last part of it. The keys sound on, and the next key begins a new chord at the cursor.
- **Stop note, Break and switching Write** end the chord as if its keys had gone up. So if the cursor moves on, a stop lands on the step after the chord. It goes on all tracks that were selected when the button was pressed.

#### Turning a sound control while keys are held

**Decided.** Turning a sound control does not end the chord. With **Write** on, you hold C and E, turn Width and press G. G joins C and E as one chord on the same step.

**Decided.** The same goes for every change that touches no note, such as Tempo, Shuffle, **Playback Volume**, Master, the volumes of the tracks, MUTE and SOLO. So you can play a melody with one hand and change the tempo with the other, and every note stays. What this section says about a change that touches no note goes for these changes too. The title, the author and the comment of the song also touch no note.

**Decided.** A change of velocity does not end the chord either. It changes the same notes as without keys: the one under the cursor, or every selected one [if that is switched on](#toggles-and-edit-buttons). The others keep their velocity. Each key that goes down later gets the velocity of that moment, and a MIDI key that of its hit. So a slow drag during a melody makes its notes louder or softer one after the other. What this section says about a turn goes for velocity too.

**Decided.** While a held chord goes on, the Velocity slider follows Undo and Redo only when they change the note at the cursor. So Undo of a turn or of the tempo leaves the slider where it is, and the next key gets that velocity. When no chord goes on, the slider shows the note at the cursor, as after every Undo and Redo. When Undo or Redo takes that note away, the slider stays where it is.

| Topic | What ours does |
|---|---|
| Which controls | All [controls of the synth panel](synth-proposal.md#the-controls), and **Drum**. It does not matter how they change: by dragging, the wheel, the arrow keys, typing, a double tap or a button. |
| Which keys | The keys on the screen, the computer's keys and [MIDI keys](#midi-keyboards) do the same. |
| When all keys are up | The cursor moves on as it does without a turn. So a melody with a turn during each note keeps every note. |
| A key that [may be the next note](#a-melody-without-gaps) | A turn decides nothing about it. |
| Another instrument | Choosing one does not end the chord either, because it changes nothing in the song. Each note gets the instrument that is set when its key goes down. |
| MUTE and SOLO | They change only what is heard. A chord on a silent track is written all the same. |
| What still ends the chord | Every other change of the song, such as the **Glide** of a note, **Set notes**, Paste, a new pattern, another sound from the list and **Copy** of an instrument. |

**Proposal:** Undo goes back in the order in which things happened. The notes before a turn, the turn, and the notes after it are one step each. After C and E, a turn and G, the first Undo takes out G, the second gives back the old Width, and the third takes out C and E. A turn that goes on over several notes comes apart in the same way. A key whose note is in the song already changes nothing, so it does not divide a turn. In the same way, a change to what is there already does not divide a chord.

**Decided.** Undo and Redo of a turn let a held chord go on. A turn does not end the chord, so taking the turn back does not end it either. You hold C and E, turn Width and press Undo. Then you press G, and G joins C and E on the same step. The same goes for Redo of a turn, and for any number of them in a row. When all keys are up, the cursor moves on as after any chord.

Undo or Redo of anything else ends the chord, such as Undo of a note of this chord (also when its key has only changed the velocity of a note that was there), and so does one that finds nothing to undo or redo. Undo or Redo of a turn does not bring back a chord that is over. So the order decides what the next key does while C and E are still held:

| After C and E | What is there then | The next key |
|---|---|---|
| A turn, Undo | C and E | Joins them. |
| A turn, Undo, Redo | C, E and the turn | Joins them. |
| A turn, Undo, G | C, E and G | Joins them. Undo takes out G first, and then C and E. |
| A turn, G, Undo | C, E and the turn | Begins a new chord at the cursor, so it takes the place of C. E stays. |
| A turn, G, Undo, Undo | C and E | The same. The first Undo took out a note, so the chord was over. |
| A turn, Undo, Undo | What was there before C and E | Begins a new chord at the cursor. |

One more Undo brings back a C that was replaced.

#### A melody without gaps

**Proposal:** in fast playing, a key often goes down a moment before the last one goes up. It is then the next note, and not one more note of a chord.

| Topic | What ours does |
|---|---|
| The rule | A held key goes up, and a newer key is down that came **at most 100 ms** before that. If it also came **more than 50 ms** after the press before it, it is the next note. |
| What happens then | The chord ends without the newer key, as if its last key had gone up: the cursor moves on once, if it [moves on after each note](#toggles-and-edit-buttons). The newer key begins the next chord there, with an Undo step of its own. Keys of the older chord that are still down for a moment do not count any more. When the cursor does not move on, the newer key writes over the older one, as single keys do. |
| A chord right after a chord | Keys that come at most 50 ms after each other stay together. So 3 keys that go down while 3 others go up are two chords with 3 notes each. |
| What stays a chord | Keys that go down together, however quickly they go up again. Keys that are tapped one after the other while another one is held. Keys that are added one by one and held. |
| What can be heard | The newer key sounds at once, on the next track that no key holds, and goes on there whatever it turns out to be. |
| What can be seen | A key that comes while others are held stands in the grid as soon as it is clear where it belongs, after about 0.13 seconds at most. So the song never has it on the wrong step, and nothing on the other tracks is replaced for a moment. |

These cases are known, and that they stay like this is **Proposal**, too:

- **When 4 keys are held,** the first key of the next chord finds no free track. It begins to sound when the first of the 4 goes up, so it is late by as long as the keys overlap. This is the same with **Write** off.
- **A chord that is rolled slowly and let go quickly** is torn: when its last key comes more than 50 ms after the one before, and the first key goes up at most 100 ms later, the last note is on the next step.
- **Keys that overlap for longer than 100 ms** are a chord.

### MIDI keyboards

**Decided.** The keys of a MIDI keyboard do what the keys on the screen do. They play the current instrument, and with **Write** on they write notes and [chords](#writing-a-chord). There is nothing to set up, and several keyboards play side by side. A MIDI key that is down is one of the [held keys](#holding-several-keys), with the same rules, except for what is said here.

| Topic | What ours does |
|---|---|
| Which keyboards | RibBit uses keyboards connected at startup. Since [test 49](https://github.com/JoeMattie/RibBit/pull/342), you can also connect a MIDI keyboard while RibBit runs and play without a restart. |
| Which keys | MIDI note 36 is C-0, 60 is C-2, which is middle C, and 120 is C-7. Keys below and above do nothing. On a keyboard with 88 keys, these are the lowest 15. That is so on the piano. With **Keytar** on (**Decided**), the white keys play the bottom row, one semitone each, and the black keys the top row, 5 semitones above the white key to their left. Number 48 plays the first C in view. |
| How hard a key is hit | **Decided:** that is the velocity of its note, from 1 to 127. The velocity slider does not count for it. The slider moves only when the cursor stands on the new note, because it [shows that note](#details-that-follow-from-those-decisions). |
| On the screen | The key is green while it is held, if it is in view. The view does not go to it. On the piano, the **Octave** buttons move only the view, so a MIDI key plays the same note before and after. With **Keytar** on, they move both. A key that is held goes on with its note. |
| Another program is in front | **Decided:** a key that is held ends its note, new hits do nothing until RibBit is in front again, and a hit that RibBit gets to more than one second late does nothing. Other programs can hear the same keyboard, and nobody should change a song without seeing it. |
| A question, the SONG window, an export, a menu or the system's file window covers the page | A key that is held sounds until it goes up. New hits do nothing until the page is free again. For a menu or a file window, the last look decides whether it is still open. The target is at least 30 looks a second, and a busy screen can delay a look. So a hit just before it closes can count, and a hit after that is never lost. |
| Unplugging | The notes of that keyboard end. Those of others go on. |
| A keyboard that cannot be opened | **Decided:** RibBit starts all the same and says "RibBit cannot use Keyboard A. Another program may be using it." |

These details are **Proposal**:

- **MIDI keys play on where letters do not:** with Shift, Ctrl or Cmd down, while somebody types a text, and with **Computer** off.
- **With the two rows of keys,** the key that is played is green. While it is not in view, the same note in the other row is green, if that is in view. This follows the octave while the key is held (Proposal).
- **A new hit on a key that is still down** starts the note again. A hit with velocity 0 lets go of the key, as MIDI says. The message "All notes off" lets go of all keys of that keyboard.
- **When a key was hit** is what the message of the keyboard says. So [a melody without gaps](#a-melody-without-gaps) is written the same when the screen was busy for a moment.
- **Settings, in its MIDI section, shows what came last,** in one line, such as "Last from Keyboard A: knob 74, value 53 (channel 12)". So somebody can see what a key, a knob or a button sends, also when RibBit does nothing with it. The clock is left out, because it comes 24 times in a beat and would hide everything else. Without a keyboard, there is no such line.
- **On Windows 10,** usually only one program at a time can use a keyboard. While RibBit is open, others may not get it.

#### MIDI knobs in test 74

The sound editor shows **Knobs** when a keyboard is available or an assignment exists. After the user selects a slider, three distinct positions from one absolute MIDI controller assign it. Repeated values and alternating pairs do not qualify. Values range from 0 to 127. RibBit ignores CC 32, 64, and 120 through 127. Relative encoders are unsupported.

The [Pan example](../manual/midi-knobs.md) shows the assignment controls. **Knob** and the controller number identify an assigned slider. Selecting it shows the keyboard and channel. Another knob on that keyboard replaces the assignment. **Take off** removes it. **Done** ends assignment mode.

A hollow ring shows the incoming position until it reaches or crosses the filled dot at the slider value. Large numerical changes ease toward the latest position, including reversals. Reconnecting requires pickup again. [Local settings](saving-and-export.md#versions-of-the-files) retain the assignment.

### Toggles and edit buttons

The toggles, their defaults, their square shape and the buttons are **Decided**, for the first version. The app shows them in this order.

| Toggle | Default | When on | When off | In the first grid build? |
|---|---|---|---|---|
| Move the cursor on after each note | Off | The cursor moves 1 step right after a note or a stop is typed. After a note, that is when its key is up, and after [a chord](#writing-a-chord) when all keys are up, or earlier when [the next note begins](#a-melody-without-gaps). | It stays put. | Yes |
| Pasted gaps erase what is underneath | On | Empty slots in the copied block empty the slots they land on. | Empty slots in the block change nothing. | Yes |
| Play from the start of the pattern | On | Play starts at step 1 of the pattern on screen. | Play carries on from where it stopped. | Yes |
| Hear a note when you tap it | On | Tapping a slot with a note plays that note. | Tapping is silent. | Yes |
| Hear the whole step when you move with STEP | On | < STEP and STEP > play every note in the step they land on. | Moving is silent. | Yes |
| Tapping a note switches to its instrument | On | The tapped note's instrument becomes the current one, because the note itself shows only its name. If the song has no instrument with that number, the current one stays. See [A tap shows the instrument](#a-tap-shows-the-instrument). | The current instrument stays. | Yes |
| Velocity slider changes all selected notes | Off | The slider sets every selected note. | It sets only the note under the cursor. | Yes |
| Tapping the grid moves the playhead | Off | Tapping a slot during playback makes playback jump to that step of the pattern **on screen**. If that pattern has a break on that step or an earlier one, on any track, there is no jump and playback carries on in order. The rest of the tap still happens. See [Jumping by tapping the grid](#jumping-by-tapping-the-grid). | Tapping does not affect playback. | Yes |
| Keytar | Off | [Two rows of keys](#two-rows-of-keys) take the place of the piano. | The piano is there. | No. Added in a later version. |
| Transpose also affects drums | Off | Transpose changes drum notes too. | Drum notes are left alone. | No. Add it when there are drum presets. The [synth proposal](synth-proposal.md) says how the app knows that a sound is a drum. |
| Recording live wipes old notes | Off | Old notes on the rows that you play are wiped as you record over them. | Old notes stay. | Built in test 54, under the name **Rec. wipes** in Options. |

| Button | What it does | In the first grid build? |
|---|---|---|
| Set instrument | All selected notes take the current instrument. Pitch, velocity and glide stay the same. Empty slots, stops and breaks do not change. If no instrument has the current number, as in the empty "new" slot, nothing changes at all, and a message says: "Choose a sound first." | Yes, as **Set notes** in the instrument row |
| Rotate left | Moves the selection's contents 1 step left. | Yes |
| Rotate right | Moves the selection's contents 1 step right. | Yes |

**How Set instrument works.** What it does is decided. Its place, its name and when it is grey are defaults that are easy to change.

- **Where:** in the instrument row, between the right arrow and Copy, under the name **Set notes**. The row stands under the grid and at the top of the synth panel, so the button is in both.
- **How to use it:** select notes, choose an instrument with the arrows or the list, and press the button. Choosing an instrument changes no note, and the notes stay selected. The order matters: a tap on a note after choosing [switches to the instrument of that note](#a-tap-shows-the-instrument).
- **It is one Undo step.** When all selected notes have the current instrument already, nothing changes and there is no step.
- **It makes no sound.** While the song plays, each note uses the new instrument from its next start, except a glide note that takes over a held note, which keeps the held sound's instrument.
- **It is grey while no note is selected.** Its tooltip, which a screen reader reads out, then says to select a note first.
- **Notes with an instrument that the song does not have** get the current one too.

**How rotate works.** That there are two rotate buttons is decided. These details are **Proposal**.

- **Each track rotates by itself.** Nothing moves to another track.
- **At the ends:** with rotate right, the slot in the last selected step goes to the first selected step of the same track. With rotate left, the first goes to the last. So nothing is lost, and nothing outside the selection changes.
- **Everything in a slot moves:** notes with their instrument, velocity and glide, and also stops, breaks and empty slots. If a pattern break moves, the pattern's length changes with it.
- **The selection stays where it is,** so pressing again moves the contents another step. After as many presses as the selection has steps, everything is back where it began.
- **With only one step selected,** the buttons do nothing.

Example, rotate right on steps 1 to 4 of one track (`.` is empty):

```
before   C-2  .    D-2  E-2
after    E-2  C-2  .    D-2
```

**What was under MORE in iSequence is still unknown.** The manual lists four commands (see [MORE menu](#more-menu)), while another memory of it is a set of toggle buttons like those under OPTS. It needs checking on an iPad. This does not hold up our app, because ours has no MORE menu.

### A tap shows the instrument

A note shows only its name, and the colour of its border tells the instruments apart. A tap tells which one it is. The reason: "you can see the color and you can click on a note to then verify which instrument number that is." So this toggle is on by default, unlike in iSequence. These details are a **Proposal**:

- **What you see:** the instrument row shows the number, the name and the colour of that instrument, and so does the synth panel. New notes get that instrument too.
- **A glide note** counts like any other note: its own instrument, whose colour it shows.
- **A tap on a stop** switches to the instrument of the note that it ends. That is the last note before it on its track, glide notes included, also when it has faded out before the stop. A stop ends no note when another stop on its track or an END on any track lies between them, or when there is no note before it. That holds for a second and every further END too (decided).
- **Nothing changes** after a tap on an empty slot, a break, a stop that ends no note, or a note whose instrument the song does not have.
- **Only a plain tap does it,** when you let go. With a key held, such as Shift, the instrument stays. It also stays after a click on one of several selected notes. Such a click selects that note alone, as always, so a second one switches. A selection, a drag, a copy, a right click, the wheel, the arrow keys, the Step buttons and the song that plays never switch the instrument.
- **Not while the list of sounds is open** in the synth panel, or the line for the name of a sound. Both belong to the instrument for which they were opened, so the next sound that somebody picks must not replace that of the tapped note.
- **It is not an Undo step, and it makes no sound.** Whether the tapped note sounds is up to its own toggle.

### The fill of a note

**Decided from pictures.** Neighbouring notes are easy to tell apart, and every note name has two hues that no other name has. C is green or purple.

The notes come in sections of two octaves. Each section goes once through the hues, from green on its first C through blue, purple and red to yellow on its last B. The lowest section has only its upper octave, and C-7 stands alone.

| Notes | Brightness | Highest saturation |
|---|---|---|
| C-0 to B-0 | 35 | 0.185 |
| C-1 to B-2 | 51 | 0.215 |
| C-3 to B-4 | 67 | 0.19 |
| C-5 to B-6 | 83 | 0.19 |
| C-7 | 90 | 0.19 |

1. **Brightness** (CIE L\*): the same for all notes of a section.
2. **Hue** (OKLCH): 134 + 330 × *p* / 23 degrees. Here *p* is the number of semitones above the green C of the section, from 0 to 23. The notes from C-0 to B-0 have 12 to 23, and C-7 has 0, like C-5.
3. **Saturation** (OKLCH chroma): as high as a screen can show at this brightness and hue, but at most the value in the table.

At first the instrument does not change the fill; it shows only in the border. The switch **Instrument colour in the notes** in **Settings** > **Skins** moves the hue of each note a quarter of the way to that of its instrument. The brightness stays. An instrument with a grey colour changes nothing. The switch counts for every skin and is off at first.

A screen can show a colour when its red, green and blue, before the curve of the screen, all lie from 0 to 1. Here each may be 0.0001 outside.

The values are together at the top of `app/look/NoteColours.cpp`, and `app/tests/look/ChosenFills.h` lists all 85 fills.

### The shape of a note

**Decided from pictures.** A note and a stop look like a small raised key that stands on the lower edge of its slot. A note shows only its name, and its height shows its velocity. A note with a chord of its own has a tiny line with the intervals under its name. A dash is a pitch, a dot is a semitone between two pitches. Major is dot dot dot dash dot dot dash. The name is 10.6 there instead of 11.5. So "A note shows only its name" needs this exception. Two shines lie at the lower corners of the face. The top of the face looks like glass: a white light lies over its upper half, below the name, and ends in a gentle curve. A little of it comes back at the lower edge. It is the same on every note; a stop has none. A stop is low but not flat.

When Arp is on for an instrument, the key of its notes is polished metal in the colour of the instrument. This replaces the plain shading of the key, also the shines at the lower corners of the face and the shading of the lip. When Arp is on, the lights in the metal show the pitches that play, from left to right. The higher a pitch is, the closer together they are.

The numbers below are ours. We measured them in the pictures that he chose, or set them so that the app looks like these.

The sizes are for a tile of 37 × 21, which is a slot without its margin of 1 on a page of 1280 × 800. Everything grows and shrinks with the window.

| Part | Size | Colour |
|---|---|---|
| Body | As wide as the tile, corner radius 4.5. It ends 1.5 above the face | The instrument's: 25% towards white at the very top, plain from 10% of its height down to the end of the face |
| Face | 33 wide and 13.25 high, 2 from the left and the right, corner radius 3.25 | The [fill](#the-fill-of-a-note), with the glass light over it |
| Lip | What the body shows below the face. **It shows the velocity:** 6.25 at 127, 0.75 at 1, and evenly in between. At 127 the key fills the tile | From plain at the face to 12% towards black at 45% of the lip, and 52% towards black at the bottom |
| Two shines | 1.2 thick, around the two lower corners of the face, and touching it | White. Full up to 1.4 from the corner and gone 4 from it. They fade out with the lip: full from a lip of 4, gone at 1 |

"Towards" is a plain mix of the red, green and blue values of the screen. The height of a key is rounded to whole pixels of the screen, so there are about 6 different heights in a window of 1280 × 800 on a plain screen, and 11 on a sharp one.

| On the face | Place |
|---|---|
| Name | Size 11.5, in the middle, on a line 10.7 below the top of the face |
| Glide line | Right of the name, 1.6 thick, from 8.3 to 1.3 before the end of the face, and from 9.3 up to 3.8 below its top. The name moves 4.5 to the left for it, so that names with a sharp stay clear of it |
| Square of a stop | 8 × 8, white, in the middle |

**A stop** has no velocity. Its lip is always 2.675, so it is low but not flat. Every stop is grey, whatever note it ends: its face is `#626a76` and its body `#a2aab6`.

**The tail of a note** is 5 high and has no edge. Its middle is 11.5 below the upper edge of the tile, however high the note stands. It has the fill of its note and lies under the notes and stops. Where it ends and how strong it is stands under [How long notes ring](#how-long-notes-ring).

The whole slot belongs to the note, also the lip and what is free above a soft note: clicks, drags and the wheel work there. Frames go around the tile.

### The colours of the instruments

**Decided.** Each of the 99 instruments has a default colour of its own. They come in rows of 11, and each row goes through all the hues, from green through blue, purple and red to yellow. Brightness is CIE L\*. Hue and saturation are the hue and the chroma of the OKLCH colour space. Here *i* is the number of the instrument.

1. **Brightness:** instruments 1 to 11 are light (74), 12 to 22 mid (51.5) and 23 to 33 dark (29). The same again for 34 to 66 and for 67 to 99.
2. **Saturation:** 100% for instruments 1 to 33, 50% for 34 to 66 and 20% for 67 to 99. 100% is the most that a screen can show at this brightness and hue, up to 0.235.
3. **Hue:** 147 + 311 × *j* / 98 degrees. Here *j* = 9 × ((*i* − 1) mod 11) + 3 × *k* + (*i* − 1) div 33, and *k* is 2 for a light instrument, 0 for a mid one and 1 for a dark one. So all 99 hues are different.

A screen can show a colour when its red, green and blue, before the curve of the screen, all lie from 0 to 1. Here each may be 0.0001 outside. That decides a single step now and then, such as in the colour of instrument 77. The values are together at the top of `app/look/NoteColours.cpp`.

People can choose another colour with a right click on the number, or with **Change colour...** in its list. It belongs to the number, and **Copy** does not take it along. A song saves the chosen colour.

By the limit under [Instruments](#instruments-1), the number is black on the light ones and white on all others.

### How long notes ring

**Decided for the first version.** Stop notes stay for good. Notes of one step with hold marks were tried and dropped.

- **A note rings until the next note or a stop on its track.** A [glide note](#glide-and-instruments) does not end it, but bends it.
- **A tail shows it.** It runs from a note to where its sound ends, in the [fill of the note](#the-fill-of-a-note). A stop is always grey and cuts the tail off. The tail takes the colour of the note, while the stop cuts it off. This replaces an earlier choice of a line from a note to its stop, with the stop in the colours of the note. The slots under a tail are empty, and everything works on them as before. A tail follows from the notes, their sounds, the tempo and the shuffle. So it is not saved, not an undo step and not in exports, and nobody can select it.
- **The STOP NOTE button** puts a stop at the cursor. When slots on several tracks are selected, it puts one on each of these tracks, all on the step of the cursor, so that a whole chord ends at once. A slot holds a note, a stop or a pattern break, or it is empty.
- **Cutting, clearing or undoing a note while it sounds lets it ring** until the next note or stop. That suits playing live.
- **A note's pitch can be dragged with the right button.** It shifts the note value up or down, as the mouse wheel does. The pitch changes a semitone for each step, or an octave with Shift. The whole drag is one undo step ([except during live recording](#undo)), and Escape brings the old pitch back. On one of several selected notes, the drag changes all of them.
- **The mouse wheel over a note changes its pitch.** One notch is a semitone, or an octave with Shift, and up is higher. It changes the note under the pointer, which does not have to be selected. If that is one of several selected notes, it changes all of them, as the drag does.
- **A stop can be carried out of a note, also with the middle button.** Drag a note or a stop in any direction with the middle button. A stop follows the pointer and lands on the slot where you let go, also on another track. If there is a note or a pattern break in that slot, the stop replaces it. The note you started from does not change. It is one undo step ([except during live recording](#undo)). Escape, or letting go outside the grid or on the slot where you started, changes nothing. Dropping it on another stop changes nothing and adds no undo step.
- **A right drag to the left draws a selection box.** It is the same box as with [Shift](#dragging-notes-move-or-copy), so it always holds the note where it began.
- **A right drag to the right erases** (decided). Start on a note, a stop or an END mark and drag right. As soon as the pointer is over the middle of the next slot, the starting slot and that slot are empty, and each further slot is emptied when the pointer passes its middle. It stays on that track, and nothing comes back if you go back. Letting go makes it one undo step ([except during live recording](#undo)), and Escape brings everything back while the button is still held. While the song plays, erased slots are silent at once. A finger or a pen does not erase by dragging. Let go before the middle of the next slot, and a note stays; a stop or an END mark goes only if the pointer is still in its slot. From the last slot of a track it does nothing. A right drag to the right no longer copies a stop.
- **The first movement decides** between the pitch, erasing and the box.

A sound can also end its notes by itself. Its Length knob lets each note go after a set time, in milliseconds or in steps, as a stop there would. It is Off until somebody turns it. The rules are in the [synth design](synth-proposal.md#what-happens-when).

**Where the tail of a note ends** is **decided**. The tail is how long a note rings in the pattern. The grid shows it, and the [chips](#the-colours-of-a-pattern) count it.

The tail is still shown when it is very faded, but the pattern chip does not count slots below 10%.

- **In the grid,** a tail ends at whatever comes first:
  1. The sound has faded out, to 60 dB below its full loudness.
  2. The next note on the track, glide notes included.
  3. A stop.
  4. A pattern break or the end of the pattern.
- **On a chip,** a slot counts only if the note has at least 10 percent of its full loudness in the middle of that slot, rounded to its tick. The slot of the note itself always counts, and stops never count. The next note, a stop, a break and the end of the pattern cut this off too.
- **The count is always the same** for the same pattern, on Windows and Mac, stopped and while it plays. It may differ from what is played by one slot of a note at most. More is a fault. The tails in the grid follow the same calculation, so a tail and its chip agree.
- **Attack, Decay, Sustain, Release and Length** of the sound say how loud the note is. Velocity, the volumes of the sound, oscillators, tracks, **Master** and **Playback Volume**, the filter, the LFO, MUTE and SOLO do not count. So a note can be silent under its tail, as with a sound volume at 0.
- **A sound that is held at any Sustain does not end by itself** while its Length is off. With Length on, the note is let go at that time, and its Release counts. If it has faded before, that is the end.
- **Example:** at 120 BPM, a Kick has a tail of 3.6 steps and fills 1 slot of its chip. A Cymbal has one of 20 steps and fills 7.

**How strong a tail is** in the grid is **decided** too. It is as opaque as its note is loud at that moment, in a straight line: 100 percent at full loudness, 50 percent at half of it, and nothing at silence. So it grows during Attack, falls during Decay, stays at Sustain and falls again when the note is let go. There is no lowest value.

Full loudness is drawn at full opacity. Between full loudness and silence the opacity follows the volume at that point, so a tail that fades to zero is seen to fade to zero, and one at 4% is barely seen, which matches what is heard.

**The tails follow at once** while Attack, Decay, Sustain, Release, Length, the shuffle or the tempo is dragged, on all notes of that instrument. With Length off, Release changes no tail, because it only begins where the tail ends.

These details of a tail are **Proposal**:

| Topic | Rule |
|---|---|
| Full loudness | The top of the Attack, also for a note that is let go before it gets there. |
| A slow Attack | The slots after the note do not count on the chip until it is loud enough. |
| Shuffle | A tail ends where the playhead is at that moment. So the same sound can have tails of two lengths. |
| Glide notes | A glide note on a held sound goes on with that sound, as loud as it is then, and its Length starts again. Any other glide note is a normal note, and so is the first note of a pattern, because what plays before it is not known. |
| A note without an instrument | It has no tail, but it ends the one before. A glide note on a held sound is the exception: it goes on with that sound. |
| The ends in the grid | 2 before the tile of the next note, at the tile of a stop, and with the last tile before an END or before the end of the grid. |
| Notes after END | They have tails too, as dim as the notes there. No tail crosses END. |
| MUTE and SOLO | The tails on a silent track look as always, like its notes. |
| A drag before the release, and a copy on the pointer | The grid shows the tails that the release will leave, as it does with the notes. |
| Rounding | The times of the sound count exactly. The loudness is read at the start of a tick, a 200th of a step. Playback begins and ends these times on a whole sample, so it can differ a little. Where a Length ends at the very moment of a glide note, the grid may show either sound. |

These details are **Proposal**, for the first version:

| Topic | Rule |
|---|---|
| STOP NOTE with several steps selected | Each track still gets one stop, on the step of the cursor. After dragging a box, that is the first step of the box. After **Track** or **All**, the cursor stays where it was. So select the tracks on the step where the chord shall end. In a box that begins at the chord, the stops replace the chord. A selection is one block of tracks side by side. So a track between two tracks of a chord gets a stop too, and what was on that step there is gone. To avoid that, press STOP NOTE once for the tracks above it and once for those below. |
| STOP NOTE: what the stops replace | All that is in their slots, also an END mark. The pattern then gets longer, unless another track has an END on that step or an earlier one. In a row without a pattern, a stop makes a new one, because a note from the pattern before can still ring there. All of it is one undo step. When the song has no room for another pattern, no track gets a stop. |
| STOP NOTE: the selection afterwards | It stays. When the cursor [moves on](#details-that-follow-from-those-decisions), it does so once, on its own track, and only its new slot is selected. |
| STOP NOTE while the song plays | The notes end when the playhead comes to the stops. On the step that is playing already, that is the next time round. |
| Other edits to a slot whose note sounds | Moving the note, or replacing it with a break, lets it ring too. This is only about slots. Undoing a new instrument takes its sound away, so its notes end at once. What a changed sound does to notes is in the [synth design](synth-proposal.md#what-happens-when). |
| Which presses count | A press of the right button on a note, whatever keys are held. Shift can be held before it or pressed after it, and means octaves from then on. Ctrl with a left press on a Mac does not count: it [copies](#dragging-notes-move-or-copy). |
| On a stop, a break or an empty slot | From a stop or a break, a right drag to the left draws a box and one to the right erases. Up or down makes a note of a stop and copies a break. From an empty slot, a drag with either button draws a selection box. |
| Which movement decides | The first one that is longer than the shaking of a hand, about a tenth of a slot. Up or down changes the pitch, also when the pointer never leaves the slot. To the right erases, on its own track only, and to the left begins a box. Both can then go in any direction. Exactly between two directions, sideways wins. |
| A drag is never a [right click](#right-click-erase-or-place-a-copy) | Once the movement has decided, letting go never counts as a right click. That also holds when the pointer comes back to where it began, when the pitch ends where it started, and after Escape. A right drag to the right erases as it moves, not on release. |
| Several selected notes | A pitch drag or the wheel on one of them moves all of them by the same number of semitones, so the distances between them stay. That goes for all patterns that the selection covers. Stops, breaks and empty slots in it stay as they are. On a note outside the selection, only that note changes. A drag to the right erases only on its own track, and one to the left draws a new box. |
| Drums among the selected notes | They move as well, as when one drum note is dragged. The transpose buttons leave drums alone. |
| What a pitch drag leaves alone | The selection, the cursor and the playhead stay where they are, as for the wheel. |
| With a finger | There is no right button, so a finger cannot drag a pitch, erase or carry a stop yet. How it will on the iPad is open. |
| How far to drag for a semitone | A fifth of a slot, so that the pointer stays near the note. Up is higher. |
| The ends of the range | The pitch stops at the lowest and the highest note, by drag and by wheel. Octaves stay whole, so one that does not fit is not made. Several selected notes all stop when the first of them gets there. |
| Where a pitch drag ends | The place does not matter, also outside the grid. Only the pitch counts, because a small change ends on the slot where it started. |
| While you drag | The song stays as it is until you let go. The screen shows the new pitch of every note that moves, and while the song plays, it plays them at the pitch they have at that moment. (**Decided**) |
| Hearing the pitch | Each new pitch sounds at once, on the note's own track like a tapped note, also while the song plays. (**Decided**) Of several selected notes, only the one under the pointer sounds. It then sounds [beside the song](#details-that-follow-from-those-decisions). |
| What the wheel leaves alone | The selection, the cursor and the playhead stay where they are. Over anything that is not a note, the grid does nothing with the wheel. During a press or a drag, it does nothing either, also when the wheel itself is what is pressed. |
| Small movements of the wheel | A smooth wheel or a trackpad adds them up to whole notches, so that a light touch does not jump many notes. The run-on after a swipe on a Mac does not count, and neither does a sideways movement without Shift. |
| Hearing the wheel | Like a pitch that is dragged: each new pitch sounds at once, on the note's own track, whatever "Hear tap" says, and while the song plays [beside it](#details-that-follow-from-those-decisions). The note is let go when the run ends. Of several selected notes, only the one under the pointer sounds. |
| One run of the wheel | One undo step ([except during live recording](#undo)). It ends when the pointer leaves the note, also for the same pattern in another row, when another selection changes which slots move along with the note, when the wheel rests for a second, at a press on the grid, or when anything else changes the song. Unlike a drag, each notch is in the song at once, so Undo, Save and the recovery copy see what the screen shows. |
| The song goes on to another pattern while the wheel turns | The run ends, and the wheel does nothing until it has rested for a second. So it cannot change a note of the next pattern by accident. |
| While you carry a stop | The slot under the pointer shows where it will land. The song changes only when you let go. Neither the press nor dropping the stop makes a sound. |
| After dropping a stop | It is selected, like anything else that is dropped. |
| A stop dropped on a break or on another stop | It replaces the break. On another stop nothing changes. |
| The song moves on, or the pattern goes off the screen | As for [any other drag](#dragging-notes-move-or-copy). |

### Dragging notes: move or copy

**Decided for the first version.** These two rules are settled:

- **Dragging a note grabs that note at once.** There is no selecting first, and no separate move mode.
- **One button decides what a drag does.** It says **Drag: Move** or **Drag: Copy**. On **Drag: Move**, the note goes to the new slot. On **Drag: Copy**, the original stays and a copy is dropped. The button stays as set until it is pressed again.

Everything else in this section is **Proposal**, for the first version, unless it says **Decided**. These are our defaults, and they may still change.

**What a drag does**

| You drag | Result |
|---|---|
| A filled slot: a note, a stop or a pattern break | That slot is moved or copied, as the button says. If something else was selected, that selection ends. |
| A note that you clicked just before | Only **clones the note** to where you let go, in every direction and whatever the **Drag: Move** or **Drag: Copy** button says. |
| A note, with the right button | Up or down [changes its pitch](#how-long-notes-ring); to the right erases, and to the left draws a selection box, as with Shift. |
| A filled slot inside a selection | The whole selection is moved or copied. |
| An empty slot, also inside a selection | Draws a selection box, in any direction. What it selects is described below. |
| Any slot with Shift held | Always draws a selection box, even from a note, because some tracks have no empty slot. |
| A filled slot with Ctrl, or with Option on a Mac | Copies, whatever the **Drag: Move** or **Drag: Copy** button says, if the key is down when you let go. |
| A note or a stop, with the middle button | Carries a stop to the slot where the pointer is let go. |
| A pattern break, with the middle button | Copies the break, or the whole selection that it is in. |
| An empty slot, or any slot with Shift, with the middle button | Draws a selection box. |
| A stop or a pattern break, with the right button | From a stop or a break, a drag to the left draws a selection box and one to the right erases. Up or down makes a note of a stop and copies a break. |

The mouse button that began the press decides. Another button that comes down in between changes nothing. Shift counts when the drag starts: if it is held then, together with one of the others or after the click before a clone, Shift wins. The one exception is [dragging a pitch](#how-long-notes-ring), where Shift means octaves and can also be pressed later.

**Switching between Move and Clone during a drag**

**Decided.** Ctrl switches a drag of notes between Move and Clone at any time, and the keys that are down when you let go decide. The box at the target is white for Move and red for Clone.

- Option on a Mac does the same (**our choice**). A key that is already down when the drag starts counts at once.
- When a key goes down or up, the box, the notes in the picture and the pointer change at once, also while the pointer stands still.
- Without a key, the **Drag: Move** or **Drag: Copy** button decides, as it was set when the drag started. On **Drag: Copy**, every drag of notes is red, with or without a key.
- Some drags always clone, so they are always red: right after a click on the note, and from an END mark with the right button (up or down) or the middle button. The middle button is no longer in this list for notes.
- The box is one plain solid line around the place where the notes will land. The green frame of the cursor is left out during the drag, because it would hide the colour around a single note. The slots inside a larger box are tinted in the same colour, and the frame around the place where the notes came from is grey (**our choice**).
- The red is that of Clear (#ff4b4b), as for a selection box.

**What a selection box selects**

**Decided for the first version.** A row or a step is selected only if the box covers the middle of it.

- The box is the exact rectangle between the point where you pressed and the point where the pointer is now. It ends at the edge of the grid if the pointer goes further.
- So it matters in which half of a slot you start. A drag from a note moves that note, so a box around notes often starts on an empty slot beside them. Start in the half nearest the notes, and that empty row or step is left out. Start in the far half, and it is included.
- The same holds for rows and for steps, in all four directions, and at both ends of the drag.
- The slots light up while you drag, so you see what will be selected before you let go.

**Decided after trying test release 0.1.0-test.2.** A drag with Shift that starts on a filled slot always selects that slot.

- It makes no difference where in the slot you press, or which way you drag. The box holds the whole slot, so its row and its step are always selected.
- Everything that can fill a slot counts like a note here, also a stop and the END mark.
- All other rows and steps keep the rule about the middle. A box that starts on an empty slot does not change, with or without Shift.

**Proposal:** if the box covers the middle of no row, the row where the pointer is now is selected. The same goes for steps. So a flat drag along one row, or straight up or down one step, always selects something.

**How a selection box looks**

**Decided.** A selection box is red while you draw it. It turns green when you let go.

- One solid frame lies around the slots that the box selects, and jumps from slot to slot. No line follows the pointer between them.
- The red is that of Clear (#ff4b4b). The frame of the cursor and the tint of the slots inside the box are red too (**our choice**).
- This holds for every way to draw a box, and also for the box in the [Pattern Grid](#the-mouse-in-the-song), which comes later.
- With [Select](#select-everything-between-two-slots), no button is held down, so the box turns green with its second press.
- If the drag is cancelled, as with Escape, the selection from before is back, in green.

**What a drop does to the grid**

> **Every filled slot of the original block, whether note, stop or break, replaces whatever is in the slot it lands on. Gaps do nothing.** The whole block is read before anything is written, so a block that lands partly on its own original follows the same rule.

A single note is a block of one slot. Copying and moving differ in one thing: when moving, the original slots are emptied after the block has been read, and before it is written in the new place.

**Details**

| Topic | Rule |
|---|---|
| When a press clones | It is the second press on the same note, within the double-click time of the system, and a plain left press or a finger. Anything else in between ends the pair, such as a click on a button or an edit of that note. A hand that shakes a little during a double click clones nothing. Stops and breaks are moved or copied as without the click. |
| Drag button | Says **Drag: Move** when the app starts. Pressing it switches to **Drag: Copy** and back. It sits by the edit tools and shows its state with an icon and a short word. It is not one of the eleven toggles. |
| Drag or tap | It counts as a drag once the pointer reaches another slot, and it stays one even if the pointer comes back. If you let go before that, it was a tap. The right button has [its own rule on a note](#how-long-notes-ring). A tap never moves or copies anything. |
| A click with the middle button | Does nothing and makes no sound, also when the hand shakes a little. On the number of a track, it does nothing either. |
| What a tap does, and when | **Only the sound of the note starts when you press. Everything else waits until you let go:** moving the cursor, selecting just that slot, setting the velocity slider, switching the instrument and moving the playhead. So a selection is still there to be dragged. A drag never switches the instrument or moves the playhead. After a drop, the cursor is on the dropped note, so the velocity slider shows that note. |
| The song moves on to another pattern before you let go | While a finger or the mouse button is down on the grid, **the grid keeps showing the pattern where you started**. The tap, drop or selection box goes into that pattern, the one on screen, even if another one is sounding. Then the grid catches up with the song. A tap that moves the playhead still [jumps to the slot you tapped](#jumping-by-tapping-the-grid). |
| The pattern goes off the screen for another reason, such as undo or a key | Only then is the tap, drag or selection box cancelled, and nothing changes: not the notes, the cursor or the selection. A sounding note is let go. The rest of that press does nothing, so press again to start over. |
| Hearing the note | Pressing a note sounds it, if that toggle is on, [also while the song plays](#details-that-follow-from-those-decisions). It is let go when the drag begins, or when you let go. |
| Letting go where the drag started | Nothing changes. |
| Notes | Keep their instrument, velocity and glide. |
| Gaps | Do nothing, whatever the toggle for pasted gaps says. |
| Breaks | A copied, moved or replaced break changes the pattern's length, by the usual rule that the [earliest break counts](#pattern-breaks-and-the-playhead). |
| Edges | The block stops at all four edges, as **Decided** for the right edge, so nothing is lost. It is the whole selected rectangle that stops, including its empty slots. It can still slide along the edge it is touching. |
| Passing over filled slots on the way | Leaves them unharmed. Only the place where you let go counts. |
| Afterwards | The cursor is on the dropped note. A dragged selection stays selected at its new place, with the cursor on its top left slot, as in iSequence. |
| Undo | The whole drag is one undo step, [except during live recording](#undo). |
| What the Copy command holds | Is kept. Copying by dragging does not replace it. |

**Example 1: notes and a gap.** Steps 1 to 3 of one track are selected and dragged 2 steps to the right (`.` is empty):

```
step     1    2    3    4    5
before   C-2  .    D-2  E-2  F-2
copied   C-2  .    C-2  E-2  D-2
moved    .    .    C-2  E-2  D-2
```

The C-2 replaces the D-2 on step 3, and the D-2 replaces the F-2 on step 5. The gap lands on step 4 and does nothing, so E-2 stays.

**Example 2: a stop and a break.** Steps 3 and 4 are selected and dragged 1 step to the right. The break is the only one in the pattern:

```
step     1    2    3      4      5
before   C-2  .    stop   break  .
copied   C-2  .    stop   stop   break
moved    C-2  .    .      stop   break
```

In the copy, the original stop stays on step 3, a stop replaces the break on step 4, and the break is now on step 5. Before, 3 steps played. Now 4 steps play, whether copied or moved.

### Clone: a copy on the pointer

**Decided.** Clone works by placing the cloned note on the mouse as if it were being dragged, and the person clicks where to place it.

> **Clone puts a copy of everything that is selected on the pointer. A click in the Note Grid places it. An arrow key places it right beside the original instead.**

- It is a drag that copies, without a button held down. So the [red box](#dragging-notes-move-or-copy) at the target, the edges, the gaps and the one step to undo are the same as there. The "Gaps erase" toggle makes no difference.
- Escape, a right click or a second press on Clone puts the copy away, and the song is as it was. Escape works wherever the focus is, but closes a number that is being typed first. On a Mac, Ctrl with a click is a right click here too.
- With a mouse, a pen or a finger, the copy can go anywhere. From the keyboard, [an arrow key](#clone-and-an-arrow-key-a-copy-right-beside-the-original) places it beside the original, and Copy and Paste place one anywhere. The "Gaps erase" toggle counts for both.
- While a finger or the mouse holds the copy on the grid, a press on Clone or Select puts the gesture away, starts nothing, and lifting the finger changes nothing; during an ordinary drag both do nothing.

The button is in [the left shelf](#the-left-shelf). All of these are **Proposal**, for the first version:

| Topic | Rule |
|---|---|
| Nothing to clone | Without a note or a stop in the selection, Clone does nothing. END marks alone do not count, as for a [right click](#right-click-erase-or-place-a-copy). |
| Where the copy hangs | By its top left slot, as a right click places it. |
| When it lands | When the mouse button is let go. Until then, the copy still follows the pointer. |
| With a finger | Nothing follows a finger that is not on the screen. The copy appears where the finger touches the grid, and lands where it lifts. |
| The pointer leaves the slots | The copy is out of sight until the pointer comes back. |
| Clicking where the original is | Ends Clone and changes nothing. |
| The middle button, and the number of a track | Do nothing. The copy stays on the pointer. |
| Keys and the **Drag: Move** or **Drag: Copy** button | Make no difference. It is always a copy. |
| Hearing it | It lands without a sound, like any drop. |
| What waits | Until it ends, everything waits that waits during a drag: the wheel, the buttons and keys that edit, and writing with the piano. [Those buttons are grey](#the-left-shelf). Only an arrow key places the copy. The piano sounds, and Play works. |
| The song moves on | The grid keeps showing the pattern where Clone was pressed, and the copy goes into that one. Then the grid catches up with the song. |
| What else ends it | Select, GROUP, choosing another column or another row in the Pattern Grid, opening another song, and opening a panel, the SONG window, a question of the app or Options. A window of the computer for choosing a file ends nothing when it is cancelled, so Clone goes on waiting. |

#### Clone and an arrow key: a copy right beside the original

**Decided about Clone.** If the arrow keys are pressed, Clone copies in that direction.

> **While Clone waits, an arrow key places the copy right beside the original in that direction, and Clone is over.**

It is [Clone →](#cloning-to-the-right) in four directions: what it replaces, also an END mark, the "Gaps erase" toggle, the sound of a single note, the one step to undo and what Undo and Redo select are the same as there. The other details are **Proposal**, unless a row says **Decided**:

| Topic | Rule |
|---|---|
| Where the copy lands (**Decided**) | Up puts it as many tracks higher as the selection is high, Down as many lower, and Left and Right as many steps away as it is wide. So the two always touch and never overlap. |
| At an edge (**Decided**) | What does not fit is left out, and is not part of the new selection. Up over track 1 leaves out the upper tracks of the copy, and Left before step 1 its first steps. Nothing goes on at the other side. |
| When nothing fits (**Decided**) | When no note or stop would land on the grid, nothing happens, and Clone waits on. |
| What is selected then (**Decided**) | The copy, with the cursor on its top left slot. |
| A held arrow key (**Decided**) | Counts once, and does not move the cursor away from the copy. It works again after it was let go. |
| An arrow key that was held already when Clone was pressed | Places nothing until it was let go and is pressed again. |
| While a number is typed, or a fader is chosen (**Decided**) | The arrow keys belong to it, and Clone waits on. |
| While the mouse or a finger holds the copy on the grid | The arrow keys do nothing, as in any drag. |
| With Shift, Ctrl, Alt or Cmd | The arrow keys place nothing. |
| Placing one more | Needs another press on Clone. Without it, the arrow keys move the cursor as always. |

### Select: everything between two slots

**Decided.** The first press on Select marks the slot of the cursor. A click or Step marks a second slot, and the second press selects everything between them. With the mouse, several rows between the two marked slots make a larger box.

> **The first press on Select marks the slot of the cursor. A click or Step marks a second one. The second press selects everything between them.**

- The box between the two slots is a [selection box](#dragging-notes-move-or-copy) that is not done yet, so it is red from the first press on, also around a single slot. The second press turns it green (**Decided**).
- Escape or a right click brings the old selection back. On a Mac, Ctrl with a click is a right click here too.
- While a finger or the mouse holds the second corner, a press on Clone or Select puts the gesture away, starts nothing, and lifting the finger changes nothing; during an ordinary drag both do nothing.
- It changes no notes, and is not a step to undo.

The button is in [the left shelf](#the-left-shelf). All of these are **Proposal**, for the first version:

| Topic | Rule |
|---|---|
| Before a second slot is marked | The box follows the pointer over the slots, to show what a click would mark. That marks nothing yet, so the second press then selects only the first slot. |
| After that | The box stays, wherever the pointer goes, so the way back to the button does not change it. Another click or Step marks another slot instead. |
| A click | Marks its slot, whatever keys are held, and makes no sound. While the button or a finger stays down, the box follows it, and stops at the edges of the grid. The middle button does nothing, and neither does a click beside the slots, such as on the number of a track. |
| Step and the arrow keys | Go on from the second slot, or from the first one before there is a second. Up and down work too. They stop at the edges and do not go round, because the box would jump to the other side. What "Hear step" lets hear is the same as always. |
| Which slots are selected | Both marked slots and all between them, on all tracks from one to the other. It does not matter which one is on the left or above. The cursor goes to the top left. |
| What waits | Until it ends, everything waits that waits during a drag: the wheel, the buttons and keys that edit or change the selection, and writing with the piano. [Those buttons are grey](#the-left-shelf). Only Step and the arrow keys work, as described above. The piano sounds, and Play works. |
| The song moves on | The grid keeps showing the pattern where Select was pressed. After the second press it catches up with the song, as after a box that is drawn with the mouse. |
| What else ends it | Clone, GROUP, choosing another column or another row in the Pattern Grid, opening another song, and opening a panel, the SONG window, a question of the app or Options. A window of the computer for choosing a file ends nothing when it is cancelled, so Select goes on waiting. The marked slots are forgotten when it ends in one of these ways. |

### Right click: erase or place a copy

> **A right click is about the slot under the pointer. If something is in it, that one slot is erased. If it is empty, a copy of everything that is selected is put there.**

**Decided for the first version.** The following rules are settled:

- A right click on a filled slot erases what is in it. A right click on an empty slot places the copy. A left click on an empty slot stays as it is.
- With one slot selected, what is copied is **the note that is shown as selected**, never one from before: "it isnt some invisible last thing, it is the shown selected note that is being copied." The same goes for a selected stop. If the selected slot holds neither, also because it was just erased, a right click on an empty slot does nothing.
- **With several slots selected, the whole block is copied**, such as a note and the stop after it. Its top left goes into the clicked slot. The rest follows the rules of Paste: the "Gaps erase" toggle decides whether the empty slots of the block erase, and what does not fit at the right or the lower edge is left out. What the Copy command holds is kept.
- The copy is exact: the same pitch, instrument, velocity and glide.
- **The copy is selected then, with the cursor on it** (decided). So the wheel, a right drag up or down and the pitch buttons change it at once, and the next right click copies the copy: right click, wheel, right click, wheel, without a left click in between. After a block, the cursor is on its top left slot, as after a drag that copies. What does not fit at the right or the lower edge is not part of the selection.

All of these are **Proposal**, for the first version:

| Topic | Rule |
|---|---|
| A selection without a note or a stop | Copies nothing, whatever its size, and makes no undo step. END marks alone do not count. A block that has at least one note or stop is copied with its gaps, stops and END marks. |
| Breaks | Are erased like a note. |
| What stays where it is | The playhead, also when "Tapping the grid moves the playhead" is on, and the chosen instrument. After a click that erases, the selection and the cursor stay too, also when the click is inside a selection. |
| When no note or stop of a block fits at the edge | The selection stays, so the next right click copies the same block. |
| "Gaps erase" is off | Notes that were there already, under the gaps of the block, are selected with it. So the next right click copies them too. |
| A second right click on the same slot, as in a double click by mistake | Erases the note or the stop that the first click has put there. The selection stays. If only this note or stop was copied, the selection is then an empty slot, so the next right click copies nothing. Undo brings the copy back, still selected. |
| Hearing it | A placed copy of a single note sounds for a beat, also while the song plays, and then [beside it](#details-that-follow-from-those-decisions). A placed stop makes no sound. A placed block makes none either, like a pasted one (**Decided**). Erasing makes no sound, and neither does the press itself. |
| When it counts | From an empty slot, the click counts when you let go in the same slot. Reaching another slot starts a selection box. From a note, stop or break, a shake of less than 4 units both horizontally and vertically still counts as a click, even across the edge. On a note, [the first movement of 4 units](#how-long-notes-ring) starts the drag, also inside the slot. From a stop or a break, the drag starts when the pointer has moved at least that far and leaves the slot. |
| Ctrl with a click | On a Mac it is a right click, and a drag with it copies if Ctrl is still down when you let go. On Windows it stays a normal click. |
| Undo | Each right click that changes the pattern is one undo step, [except during live recording](#undo). Undo of a copy also selects what was selected before the click, and Redo selects the copy again. Neither does so when something else has been selected since. |

### Details that follow from those decisions

All of these are **Proposal**, for the first version, unless a row says **Decided**.

| Topic | Rule |
|---|---|
| Toggle panel | **Decided:** a drawer behind the Options button. The button stands right of Paste in [the lower row of controls](#the-two-rows-of-controls), where it is placed. The drawer opens next to the button and stays open while you press several toggles. Each square has an icon and a short word, and works at once, also during playback. Options again, Escape or a click beside the drawer closes it. That click does nothing else, so it cannot enter or erase a note, and neither can the second click of a double click: no click counts for the double-click time of the system, one second at most. After Escape, clicks count at once. Opening and closing it never stops the song. |
| Toggle panel: the last row | **Instrument Track Lock Mode**, **Settings**, **About**, and **Help**, under the toggles. **Settings** and **About** each close the drawer and open their panel; **Help** closes the drawer and opens the manual (PR 520); Instrument Track Lock Mode is a switch that stays in the drawer. |
| Toggle panel: Help | **Help** opens `https://github.com/JoeMattie/RibBit/blob/main/docs/manual.md` in the browser. Without a browser or a network, RibBit shows the address in a question, so that you can copy it. The manual is always the newest one on `main`, so it can differ from the build. |
| Toggle panel: details | It opens under its button, over the instrument row and the piano, and never covers the notes. The Options button is lit while it is open. Every key except Escape works as it does without the drawer. Tab and Shift+Tab go round its switches and stay inside it. When it closes, the keyboard is back where it was. If that button or field is gone, hidden or off by then, or asks a question, such as Replace, the keyboard is in the panel that is open, or in the grid without one. |
| Remembering the toggles | The app remembers them. They are not part of a song. |
| Cursor toggle on: when it moves | After a note and after a stop, so that a rhythm can be typed in one go. Not after a pattern break. It moves 1 step right and wraps from 32 to 1 on the same track. iSequence does not move after a stop. |
| Cursor after pasting | Moves right by the width of the block, as in iSequence, whatever the toggle says. |
| Gaps toggle off | Only slots holding a note, stop or break are pasted. |
| Pasting past an edge | The part that does not fit is left out, as in iSequence. The copy is kept, so nothing is lost. |
| Slider after tapping or dropping a note | The slider shows the note under the cursor. New notes use the slider's value, so a note typed next gets the tapped or dropped note's loudness. Only a [MIDI key](#midi-keyboards) brings its own. If the cursor lands on an empty slot, a stop or a break, the slider stays where it was. With several slots selected, only the note under the cursor counts. |
| Velocity number | **1 to 127**, in whole numbers, starting at 127. This is the scale MIDI uses, so the same number appears in Ableton Live or FL Studio. The level is the number divided by 127. |
| Shuffle number | **0 to 100%**, in whole numbers, starting at 0. It is `S` in [How shuffle moves notes](#how-shuffle-moves-notes) times 100, so 100% makes even steps half a step late, and 67% gives a triplet swing. |
| Hearing a tapped note or a step | The notes sound for as long as the slot or button is held. A note you start to drag is let go when the drag begins. **A tapped note also sounds while the song plays** (**Decided**), so that you can try out notes that fit. **Dragging a note up or down to change its pitch** follows the same rule (also **Decided**): each new pitch sounds at once, and when the playhead reaches the note, the song plays it at the pitch it has at that moment. The song itself changes only when you let go, and Escape brings the old pitch back. The notes of a step sound only while playback is stopped, so that moving the cursor does not disturb the song. |
| Editing while the song plays | **What the grid lets you hear takes nothing away from the song** (**Decided:** "i want to be able to make quick edits while playing"). That is a tapped note, each new pitch of a drag or of the wheel, and a placed copy. It sounds beside the song and never in its place: it ends, skips and shortens no note of the song, and no glide of the song starts from it. It goes through the note's own track, so MUTE, SOLO and the volume of that track count for it. It ends when you let go, when a drag to another slot begins, after its beat, when the Length of its sound is over, or with Stop or a new Play. The song's next note or stop on the track does not end it, and neither does the end of the song, when nothing is left to play. So while you change the pitch of the very note that sounds, you hear its old pitch and the new one together, until the song's note is over. Two things still end a note of the song. A piano key takes its track over, until the song's next note or stop there. And undoing **Add instrument** cuts a note that sounds with that instrument. |
| Tapping the grid while stopped, playhead toggle on | The playhead moves to that step. Play uses it only if "Play from the start of the pattern" is off. |
| Changing the playhead style | **Decided:** the button goes from the line to the box, then to the dash, and back to the line. It takes effect at once, also during playback. The app remembers it. It is not part of a song. |
| How the line moves | **Decided:** it follows what you hear, so it allows for the sound delay. With shuffle it crosses the long steps more slowly and the short ones faster. A new tempo changes its speed at once, also in the middle of a step. After a pattern break, a loop, a jump or the end of a pattern, it goes on at the left edge of the step that is heard next. It lies in front of the notes. |
| Other marks in the grid | The line and the END mark where the pattern ends are quieter than the playhead, so that nobody mistakes them for it. Notes and stops also have white on them, the text and signs, but it stays inside their slots. The playhead runs over all tracks or stands above them. The row number of the cursor is green, also while a selection box is red. |
| Playhead when stopped | Stays visible where it stopped. The line stands at the left edge of that step. |
| Play from the start is off: which step | The step that was playing when it stopped is played again from its beginning. Notes from earlier steps are not restarted. |
| Play from the start is off: after choosing another pattern | Play starts at step 1 of the pattern now on screen, because the old position belongs to a different one. |
| Play from the start is off: after rewind | Play starts at the beginning of the song. |
| Steps after the break | Keep their notes and show them dimmed, so that it is clear they will not play. Removing the break brings them back. |

### Shift and the arrow keys

**Decided.** Shift with an arrow key moves what is selected one slot in that direction, and a held arrow goes on. It is written at once. What the notes only pass over comes back while Shift is held, and only the place where Shift goes up is overwritten. The whole way is one step for Undo, which also selects the notes where they were. At the edges they stop. It moves also when the drag button is on **Drag: Copy**. With a selection that has only empty slots, and while Clone or Select waits, it does nothing. While Shift is held, keys only sound and write nothing, also when Shift goes up right after them. A key that comes after Shift is up writes as always. Escape puts everything back. If the window loses the keyboard, the notes stay where they are.

### Live recording

**Live recording is built, including the switch that wipes old notes, **Rec. wipes** in Options.** With the song playing and the round **Record** button and **Write** on, keys write notes on the steps where they are heard and stops where they are let go. It works with the piano, the **Keytar** rows, computer keys and MIDI keys. The cursor follows the music along its row. One **Undo** takes back the whole take, and if the song still plays it turns **Record** off; **Write** stays on.

With **Reverse** on, each note is written on the step where it is heard, and letting go of a key writes no stop. Turning **Reverse** on or off during a take turns it around, and all of it is still one **Undo** step. With **Rec. wipes**, old notes on the rows played are deleted from the first key on and are not heard.

**Chords are built.** Keys held together go on rows below each other, up to four, beginning at the row of the cursor, and each one gets its own stop when it is let go. A melody without gaps stays on one row. Keys that overlap for more than 100 ms count as a chord, with the same times as in [writing](#writing-a-chord) (50 and 100 ms), without a switch. A key that stays down keeps its row when other keys change. Notes already on the rows below are replaced where a chord plays, and **Undo** brings them back.

**Still open:** A short dropout of the sound can make recorded notes land one step beside where they are heard for about a second (#512). Points 3 and 4 of issue 513 remain open, and a drum that has ended before an old glide note still gets a stop after that glide.

**Tradeoffs while the cursor follows:** Glide, Cut, Copy, Track, All, Clear, Clone, Clone →, Select, Step, the pitch buttons and Set notes are grey, and their keys do nothing. So are Backspace and Shift with an arrow. Paste, Break and Stop note work at the cursor, with button and key. Velocity is only for the next key. A tap on a note still shows its loudness.

Everything below describes the rules for the whole of live recording, including the parts still open. A note or stop that you put in the grid by hand is written at once. Old notes stay by default, that **Rec. wipes** wipes them, that a new note exactly on an old one replaces it, and that letting go of a key writes a stop, as in iSequence, are **Decided**. So are the points marked **Decided** below. The rest is **Proposal**. It follows iSequence where we could test it, except that it fixes **B2**.

**The step that really plays decides.** A key press or release counts for the step playing now or for the next step to start, whichever **starts nearest in time**. Exactly halfway goes to the next one.

> **If it is the next step, the note or stop waits until that step starts, and is then written there, whatever pattern or position it is in.**

So the app never has to guess where the song will go. NEW, LOOP, a deletion or a jump in the meantime need no rules of their own. [Undo](#live-recording) ends the take.

Words used here:

- A **slot** is one step on one row.
- A **visit** is one particular time the playhead comes to a slot. In a loop, the same slot has a new visit on every pass. Everything about timing below goes by visits, not by slots.
- A stop **belongs to** the note right before it. To find that note, go back along the row in the order things play, past empty slots only:
  - If you come to a note, with or without glide, the stop belongs to that note.
  - If you come to a stop first (in a loop it can be the same one, a pass earlier), or to the start of the song, it belongs to nothing.
  - A pattern that comes up several times can give a different answer each time. The stop then belongs to all of the notes found.
- A **take** runs while three things are on at once: playback, the round record button and **Write**. Switching off any of them ends the take, as described under [If you end the take first](#live-recording). Undo ends it too.
- **New** means put there during this take. **Old** means it was there before.

**Starting and stopping**

| Topic | What ours does |
|---|---|
| Starting | Turn on the round record button, **Write** and play, in any order. As in iSequence, keys write nothing unless **Write** is on. |
| Count-in | **Decided:** none at first. |
| Stopping | Press play to stop the music and the take. Turn the round record button or **Write** off to end only the take and go on playing. |
| Which row | A key belongs to the row the cursor is on when you press it, until you let go. Moving the cursor to another row affects only the next key. The cursor follows the playhead along its row. |
| Which pattern | The one the step belongs to when it plays. The grid follows the song. |
| What a new note stores | The key's pitch, the current instrument and the velocity slider's value, or the velocity of the hit on a [MIDI keyboard](#midi-keyboards). No glide. You can add that afterwards. |

**Pressing a key**

| Topic | What ours does |
|---|---|
| Hearing it | The note sounds at once. It ends whatever was sounding on the row, as any new note does. |
| Where it is stored | In the slot of the step it counts for, by the rule above. Shuffled steps count at their shuffled times. Compare with what is coming out of the speakers, so allow for the whole sound delay, from the app and the sound device together. |
| If something is already there | **Decided:** the new note replaces it, because a slot holds only one thing. With the toggle off, this is the only way an old note is lost. |
| While the note waits for the next step | You are already hearing it. When the step starts, playback does not start the note again, and does not play what the slot held before. Later visits play the note as normal. |
| Replacing a note recorded in this take | The later note takes the slot. Just before that, the app looks at the first note or stop the replaced note would run into, going past empty slots only. If that is a new stop, and it belongs to the replaced note **and to no other**, it is removed, so that it cannot cut the new note short. Check every place the pattern comes up in the song. **Decided**: if a glide lies between the replaced note and its stop, the stop stays. At worst it ends the new note early, and you can see it and delete it. |
| Pressing a second key on the **same** row while holding the first | **A melody without gaps.** The newer key becomes the next note on the same row when the older key goes up at most 100 ms after the newer key went down, and the newer key went down more than 50 ms after the press before it. The first key finishes on its row, with its own stop where it is let go, and the newer key starts its note on that row on its own step. With no such gap, the newer key takes the chord or replaces the note as the rules for chords and times say. |
| Pressing a second key on **another** row while holding the first | Counts as letting go of the first key at that moment, so its stop goes on its own row. Each row waits for its own notes and stops. |
| Chords | Keys held together go on rows below each other, up to four, beginning at the row of the cursor, and each gets its own stop when it is let go. Keys that overlap for more than 100 ms count as a chord, with the same times as in [writing a chord](#writing-a-chord) (50 and 100 ms), without a switch. A key that stays down keeps its row when other keys change. Notes already on the rows below are replaced where a chord plays, and **Undo** brings them back. Outside a take, [held keys sound together](#holding-several-keys) and are [written as a chord](#writing-a-chord). |

**While you hold the key**

One rule: **the held note behaves exactly like a note the song itself had started.** Whatever the playhead reaches on the row acts on it as usual:

| The playhead reaches | What happens to your note |
|---|---|
| A note without glide | Your note ends, and that note plays. |
| A stop | Your note ends. |
| A glide note | Your note slides to the new pitch and is still yours. If its sound has already ended by itself, as drums do, the glide starts a sound of its own, and your note has ended. |
| The end of the pattern | Nothing. It carries on into the next pattern. |
| Its own slot again, on a later visit | It is a note without glide, so it starts again, as it will on playback. |

**Letting go** writes a stop (**Decided**). These are the details:

1. If your note has already been ended by something above, or by a new note on the same row, letting go does nothing. No stop is written. If that happens while a stop is waiting, the stop is dropped.
2. Otherwise the stop goes to the step the release counts for, but always at least one step after the one where the note is written. So the shortest note is 1 step.
3. When that step starts, or at once if it is already playing, the app looks at its slot:

| The slot holds | What the app does | Your note |
|---|---|---|
| Nothing | Writes the stop there. | Ends. |
| A stop, or another note without glide | Writes nothing. That already ends your note on playback. | Ends. |
| The note you just played, on a later visit | Writes nothing, so the note is always kept. | Starts again, as it will on playback. |
| A glide note | Waits for the next step and looks again. A glide would keep your note sounding, so the stop has to come after it. | Slides, and goes on. If its sound had ended by itself, the glide is a new sound, and the stop is dropped. |

You hear what is recorded, so the wait is usually less than one step. If playback jumps before the stop is written, the app looks at the slot where the jump lands, by the same table: an empty slot gets the stop, and a glide passes it on.

**Decided.** A waiting stop is dropped as soon as it meets **any** glide for the second time, on the same step of the same song position. The note then rings on until something else ends it. A jump starts the count again, and the slot where it lands is the first one that counts. That is rare, and you can add a stop by hand.

So the wait ends even if the song never comes back to the first glide. For example, LOOP is off and the song is A, B. Step 32 of A holds an old glide. B has old glides on steps 1 and 2, and a break on step 3. You let go of a key so that the stop counts for step 32 of A. It waits there, and then on steps 1 and 2 of B. While B plays, you turn LOOP on, so B repeats. When step 1 of B comes round again, the stop is dropped.

**If you end the take first.** Doing that while you hold a key counts as letting go at that moment.

- **The music goes on,** because you only switched off the round record button or **Write**: wiping stops and new keys write nothing. If a note or stop is still waiting, the take stays open until it is written in the step that plays, or dropped. Undo drops it at once, as [described below](#live-recording). Old notes now count as they do with the toggle off.
- **The music stops:** all sound is let go at once, and the take ends at once. What is waiting is written where the song would have gone next, by [What plays next](#what-plays-next). A stop still comes at least one step after its note. The table above decides there too, and a glide passes the stop on to the step after it, so that the note also ends on replay. If nothing could play next, nothing is written.

**The toggle: "Recording live wipes old notes"** (**Rec. wipes** in Options, built in test 54)

| | Off (default) | On |
|---|---|---|
| Before the first press of the take | Old notes play and stay. | The same. |
| After the first press | Old notes play and stay. | Each time the playhead **reaches** a slot on the row that holds something old, that is deleted before it can sound. This goes on between your notes too, until the take ends. |
| Which row is wiped | – | The rows of the last note or chord. After a chord, the rows of all its notes are wiped until the next key, and no others. Then the next key decides, a single note or a chord. Before the first key of a recording, nothing is wiped. Moving the cursor changes nothing until you press a key on the new row. |
| New notes and stops | Play and stay, also when a loop comes round again. | The same. Only old ones are wiped. |
| Placing a stop | As in the table above. | The same, but on the row that is being wiped, something old in the slot counts as nothing, so the stop replaces it. On a row you have left, old notes stay, as with the toggle off, also when a stop is still waiting there. |
| Other rows, and pattern breaks | Never changed. | Never changed. |

Wiping only works forwards. If the first press is stored in the slot now playing, the old note there may already have been heard. It is replaced in the pattern, and its sound ends when yours starts. Nothing is done about what was heard before that. In the same way, a sound that is already on its way to the speakers when you press a key cannot be taken back.

**Worked examples**

All are at 120 BPM with no shuffle, so a step lasts 125 ms. One row is used, and there is no sound delay. Unless an example says otherwise, the pattern loops and the slots start empty. Times are in milliseconds from the start of the first pass. Tests can use these as they are.

| | A. One-step loop | B. Two-step loop | C. Held across the loop point |
|---|---|---|---|
| Break on | Step 2 | Step 3 | Step 9 |
| Visits | Step 1 at 0, 125, 250… | Step 1 at 0, 250…, step 2 at 125, 375… | Step 7 at 750, step 8 at 875, step 1 at 1000, step 2 at 1125 |
| Key pressed | 30 | 80 | 760 |
| Note stored | Step 1, at once | Step 2, when it starts at 125 | Step 7, at once |
| Key let go | 90 | 110 | 1150 |
| Nearest step start to that | Step 1 at 125 | Step 2 at 125 | Step 2 at 1125 |
| Earliest place allowed | Step 1 at 125 | Step 1 at 250 | Step 8 at 875 |
| Stop | None. When step 1 starts at 125, it holds the note itself. | Step 1, when it starts at 250 | Step 2, at once |
| Heard during the take | From 30. It starts again at 125, 250 and so on. | From 80 to 250, with no second start at 125 | From 760 to 1150, because step 2 has already begun |
| Heard on the next pass | From 125 to 250, then again on every pass | From 375 to 500 | From 1750 to 2125 |
| Pattern afterwards | Step 1: note | Step 1: stop. Step 2: note. | Step 2: stop. Step 7: note. |

**D. A stop that two notes have used.** The pattern has 8 steps, with a break on step 9.

| Pass | What you play | Result |
|---|---|---|
| 1 | A note on step 1, let go at step 4 | Note 1, stop 4. The stop belongs to note 1. |
| 2 | A note on step 3, let go at step 4 | Note 1, note 3, stop 4. Nothing new is written, because step 4 already holds a stop. It now belongs to note 3. |
| 3 | A new note on step 1, let go at step 2 | The old note 1 is replaced. The next thing it runs into is note 3, so stop 4 is not its own, and stays. Result: note 1, stop 2, note 3, stop 4. |

If pass 3 replaced step 3 instead, stop 4 would be removed, because it belongs only to note 3. Letting go then writes a new stop where it is needed.

**E. A stop behind a glide.** The song is A, B, C, B. Step 1 of B is an old glide note, and the last step of C is an old stop. Wiping is off.

| Pass | What you play | Result |
|---|---|---|
| 1 | A note on the last step of A, held through step 1 of B and let go at step 2 | A stop on step 2 of B. After A, it ends your note. After C nothing is sounding, so the glide on step 1 of B starts a sound of its own, and the same stop ends that. That stop belongs to the glide, the note right before it. |
| 2 | A new note on the last step of A | The first note is replaced. The stop on step 2 of B stays, because the glide lies between. |

**F. A jump before the stop is written.** Pattern A is playing. Pattern B is empty, and loops once playback is there.

| Time | What happens |
|---|---|
| 10 | You press a key. The note is stored on step 1 of A, which started at 0. |
| 60 | You let go. The stop has to come at least one step later, so it waits. |
| 100 | You make playback jump to B. |
| 125 | Step 1 of B starts. It is empty, so the stop is written there, and the note ends. A has the note, but no stop. |

[Example 3](#jumping-by-tapping-the-grid) under jumping shows a note that waits while you press NEW.

**Undo and Redo: Decided**. A take and everything you change by hand during it, for example the tempo, is one step for both. The take lasts until the last note or stop that was waiting is written or dropped.

**Undo during a take** is **Decided**: it ends the take and takes all of it back, with your changes by hand. The music goes on. What was still waiting is dropped, and letting go of a held key writes nothing. The round record button goes off, so that no new take starts at once, and **Write** stays on.

Three cases in detail:

| Case | What happens |
|---|---|
| You switched off **Write** or the round record button, and a note or stop is still waiting | The take is still open, so what you change by hand until then belongs to it. Undo drops what waits at once, and takes back the take with those changes. |
| You start again before that note or stop is written | **Decided**: the same take goes on, and all of it is one step. A new take starts only when nothing is waiting. |
| Nothing has changed the song yet: no key was pressed, or the first note still waits | Undo has nothing of this take to take back. It drops the note that waits, ends the take and switches the round record button off. It leaves the changes from before the take alone, and the next Undo takes back the last of them. **Decided**: such a take adds no step, so Redo has nothing of it, and what Redo could do before the take it still can. |

After Undo has taken back a take, Redo brings all of it back, with the changes by hand. It does not bring back what was only waiting, and it does not start recording.

### Pattern breaks and the playhead

All of this is **Proposal**, for the first version. iSequence obeys a break only when the playhead reaches it, so it can play steps that lie after a break. Ours follows one simple rule instead:

> **A step on or after the break never starts playing.** The break that counts is the earliest one on any of the 16 tracks. It ends all four patterns of the column. A break on step N leaves N − 1 steps.

The app checks this each time a step ends, using the patterns as they are at that moment. In this section and the next one, "the pattern" on screen or playing means the four patterns of a column together.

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
| What does the app remember? | The song position and the step you tapped, as they were when you let go. What the screen shows after that does not change where the jump goes. If the position moves in the song meanwhile, the jump follows it, and if it is gone, there is no jump. |
| When does it jump? | When the step that is playing as you let go ends. The tapped step comes next, before anything else that was due. |
| When is the break checked? | At that same moment, using the earliest break at the **remembered** position as it is then. If the tapped step is on or after that break, there is no jump, and playback goes on as if you had not tapped. |
| What does a break block? | **Only the jump.** The rest of the tap still happens when you let go: the cursor moves, the slot is selected, the velocity slider follows, and the instrument switches if that toggle is on. |
| What if you tap twice before the step ends? | The last tap counts, whether it was on the grid or in the song. |
| What happens to notes still sounding? | They carry on, as at any change of pattern. In [live recording](#live-recording), a recorded note that is still waiting is written in the step that plays after the jump. A waiting stop looks at that step's slot, as under [letting go](#live-recording): it goes into an empty slot, and waits on after a glide. |
| Where does the song go afterwards? | The pattern plays from the tapped step to its end. What follows comes from [What plays next](#what-plays-next), as after any other pattern. With LOOP off, that is the position after the tapped one. With LOOP on and no group, it is the position **on screen at that moment**. With a looping group, it is the next position in the group, or the first one if the tapped position is not in it. |

**Example 1: another pattern on screen.** LOOP is off. Pattern A plays and has a break on step 6. You press NEW, so the empty pattern B is on screen. You tap step 8. When the current step of A ends, step 8 of B plays, then steps 9 to 32, and then the position after B. If B had a break on step 8 or earlier, there would be no jump, and A would play on to its end. The cursor would still move to step 8.

**Example 2: the song moves on while you hold.** LOOP is off, and the song is A, B, C. A has no break, and B has a break on step 6. A plays, and you press step 8 of A. While you hold it, the song moves on to B, but the grid still shows A. You let go while step 2 of B is playing, and the grid catches up and shows B. When step 2 of B ends, step 8 of A plays, then steps 9 to 32, and then B from step 1. The break in B does not block the jump, because the tap was in A.

**Example 3: LOOP on, and a recorded note.** This is for the parts of live recording that are still open. LOOP is on, no group is selected, and A has no break. You are recording live, at 120 BPM with no shuffle and no sound delay.

Times are counted from the start of step 32 of A.

| Time | What you do | What happens |
|---|---|---|
| Before | Tap step 8 of A | When the current step ends, A plays from step 8 on to its end. |
| 80 | Press a key | You hear the note at once. The next step is nearer in time, so the note waits. |
| 90 | Press NEW | The empty pattern B is on screen. A is still heard. |
| 100 | Let go of the key | The stop has to come at least one step after the note, so it waits too. |
| 125 | – | A has ended, and step 1 of **B** starts, because B is on screen. The note is written there. It is already sounding, so it does not start again. |
| 250 | – | Step 2 of B starts. It is empty, so the stop is written there, and the note ends. |

B then loops. A has not changed. Pressing NEW before the key gives the same result. Without NEW, A would still be on screen and would loop, so the note would go on step 1 of A and the stop on step 2.

### SLOW, REVERSE and METRO

**METRO, SLOW and REVERSE are built.**

| Button | What ours does |
|---|---|
| SLOW | Every step takes twice as long. The button says **½ Speed** and stands between **Metro** and **Reverse**. It is off at each start, and stays on when another song is opened. While half speed is on, **Play** says **Play ½** and **Stop** says **Stop ½**, because the **Mixer** and the Synth page cover the button. |
| REVERSE | **Built in test 64.** The song plays from right to left, and each note keeps its normal sound. The button says **Reverse** and stands between **½ Speed** and **Edit**. Pressing it at any moment turns the song around where the playhead is. A note begins at the right edge of its step and sounds until the playhead comes to the next note or **Stop note**. The triangle of **Play** points left while it is on. **Play** then begins at the end of the pattern where it otherwise begins at its start, and with the playhead on the first step of the song, at the end of the song. While the song plays backwards, **To start** goes to the end of the song, or of what **Loop** repeats, and plays on from there. It works with **½ Speed**, loops and groups, in both songs **A** and **B**, and with **Record**, which writes each note on the step heard and no stop when a key is let go. The **Pumper** runs backwards too, lowest where the note on the beat begins, and the **Tremolo** is loud where the first note of each wave begins in both directions. Playing backwards changes nothing in the song, exports play forwards, and it is off at each start. |
| METRO | **Built.** A click every 4 steps, counted from step 1 of each pattern: steps 1, 5, 9 and so on. Step 1 of each column clicks a little higher. The button says **Metro** and stands left of **½ Speed**, **Reverse** and **Edit**. It is off at each start. The click follows the tempo and **Shuffle %**; **Volume** changes how loud it is, and **MUTE**, **SOLO** and the track faders do not. |

**They work in live playback only.** An export always has the normal speed and no click, even if a button is on.

### Glide and instruments

All of this is **Proposal**, for the first version. It follows what we heard in iSequence, and settles what we could not test.

| Situation | What ours does |
|---|---|
| Glide note while a note is sounding on the track | The sounding note is **not** let go, and no new note starts. It slides to the glide note's pitch. |
| The glide note has a different instrument | The same. The sound keeps the instrument it started with, and the glide note's instrument is ignored. |
| Glide time | Taken from the instrument that is sounding. |
| Velocity | The loudness moves to the glide note's velocity during the slide. |
| Several glide notes in a row | All of them bend the same sound, which keeps its first instrument. |
| Nothing is sounding, or the last note has already been let go by a stop | The glide note plays as a normal note, with its own instrument and pitch. |
| The next note without glide | Lets the sound go and starts a new note with its own instrument, as usual. |

### Undo

All of this is **Proposal**, for the first version, with one exception that is **Decided**: a [live recording](#live-recording) and everything changed by hand during it are one step for Undo and Redo. For example, if you drag a note or move a fader during a take, one Undo takes back that change and the recording.

| Topic | Proposal |
|---|---|
| Buttons | Undo and Redo, always visible, [directly to the right of Loop](#the-left-shelf). On a computer also Ctrl+Z and Ctrl+Y (Cmd on a Mac). |
| How far back | The last 200 changes. |
| What it covers | Everything that changes the song: notes, stops, breaks, velocity, glide, clear, cut, paste, moving or copying by dragging, and transpose; adding, copying, reordering and deleting patterns; instruments and synth settings; volume and the rest of the mix; tempo and shuffle. |
| What it leaves out | Things that are not part of the song: the cursor, the selection, play and stop, and app settings. Saving and exporting cannot be undone. There are two exceptions: Undo and Redo of a copy that [a right click](#right-click-erase-or-place-a-copy) or [Clone →](#cloning-to-the-right) has placed also change the selection, and Undo and Redo of Backspace also change the selection. |
| What counts as one change | One action by the person. A whole drag, one paste, one [chord](#writing-a-chord) or one turn of a knob is one change, however many slots or values it touches. Where notes and a turn alternate, [each part is one](#turning-a-sound-control-while-keys-are-held). So is one [live recording](#live-recording), together with everything changed by hand during it (**Decided**). |
| Showing what changed | If something in the notes of another pattern changed, the grid switches to that pattern, also from the column that plays. A column that comes back into the song is shown too, and so is one that gets a pattern back. But Undo and Redo leave the same column on screen, also while the song is stopped, and stay on one that has changed itself, however many others have the same patterns. When Undo or Redo takes away the column on screen while the song plays, the screen shows the column that plays. If the column that plays had left the song and this Undo or Redo brings it back, the screen shows it again, unless the person tapped, typed or changed something in between. When the column that plays goes out of the song, the screen shows the nearest one with the same patterns, or else what came back. |
| During playback | Works without stopping playback. |
| A new change after undoing | Clears the redo list, as in most programs. |
| Saving | Does not clear the list, so you can still undo after a save. |
| Opening or starting another song | Clears the list. It is not stored in the project file. |

### What goes in the first version

This split is **Proposal**, except the items marked Decided and those in the first version's own list.

| Grid feature | When |
|---|---|
| The grid of 16 tracks by 32 steps, cursor, selecting, notes, stops, pattern breaks, clear | First version |
| Piano keys for entering notes, step buttons, the toggle panel | First version |
| Hearing a chord from several held keys, and writing it | First version (Decided) |
| Playing and writing with a [MIDI keyboard](#midi-keyboards) | First version (Decided) |
| Velocity and glide for each note | First version |
| Cut, copy, paste, transpose | First version |
| Dragging a note's pitch, and carrying a stop out of a note | First version (Decided) |
| Dragging notes, with the **Drag: Move** or **Drag: Copy** button | First version (Decided) |
| Rotate left and right | First version (Decided) |
| Set instrument on the selected notes, with the Set notes button | First version (Decided) |
| Play, stop, rewind, clock, LOOP on the current pattern | First version |
| Tempo and shuffle | First version |
| Live recording | Built in test 53, with **Rec. wipes** in test 54: notes and chords, with the cursor following the music, the last note kept at Stop, and a note from the same take replaced on a later pass. With **Rec. wipes** on, old notes on the rows that you play are deleted as the song reaches them. |
| Metronome, SLOW and REVERSE | Metronome built in test 51; **½ Speed** built in test 52; **Reverse** built in test 64; **To start** backwards repaired in test 66. |
| Recording a chord over several rows in a [live recording](#live-recording) (POLY) | Built in test 53: keys held together go on rows below the cursor, up to four, each with its own stop. |
| AUTOMATION | Built in test 53: automation notes on the back of patterns, without effects. |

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

**Decided.** A song is a grid of patterns, 4 rows high. Each pattern has 4 tracks so that patterns can be moved between rows, and four tracks in every pattern also hold four-note chords. Four rows of four tracks are enough. The rest of this section is **Proposal** unless a row says **Decided**.

### Rules

- **Decided.** A pattern is 4 tracks by 32 steps. A song has 4 rows. The pattern in row 1 plays on tracks 1 to 4, the one in row 2 on tracks 5 to 8, then 9 to 12 and 13 to 16. All 16 tracks are visible at once.
- A song is a list of **columns**, played from left to right. The four patterns of a column play together. The number above a column is its place in the song, counted from 1.
- A slot of the grid holds only a pattern number, or nothing. The notes belong to the pattern. The same pattern can stand in several slots, also in different rows, and an edit changes it everywhere.
- **Decided.** Patterns have plain numbers, and one list for all rows. Any pattern can go into any row.
- An empty slot is allowed. A column with nothing in it is not: it disappears. A song always has at least one pattern.
- **Decided.** A pattern break in any row ends the whole column.
- Limits: **1,000 patterns** (0 to 999, shown with at least two digits) and **500 columns**. At 120 BPM, 500 full columns last about 33 minutes. At a limit, the button is greyed out and says why.
- A new song has one empty pattern, number 00, in the top row of its first column. The other rows are empty. Pattern 00 is selected, not the whole column, so NEW puts 01 to its right.
- Every change here can be undone.
- An action happens completely or not at all. If it would leave no pattern in the song, or go past a limit, nothing changes and a message says why.

### Selecting

| Topic | What ours does |
|---|---|
| A click on a pattern | Selects this one. Its column comes to the screen, and the cursor moves into its row, so that the keys write there. |
| A click on the number above a column | **Decided:** selects the whole column. |
| An empty slot | Can be selected, too. |
| A right click | An empty slot takes a copy of the selected pattern. The copy is selected and its notes are shown immediately. A right click on a filled slot takes out its pattern. |
| A drag | What was dropped is selected, the original or its copy. There is [one exception with LOOP](#the-mouse-in-the-song). |
| A click in the grid of notes | Does not change what is selected in the song. |
| When playback moves on to the next column | The selected row stays selected there. |

### Actions

| Action | With one pattern selected | With the whole column selected |
|---|---|---|
| NEW | Puts an empty pattern into the slot to the right, in the same row. If that is taken, a new column comes in between, with nothing in its other rows. On an empty slot, it fills that slot. | Adds a column with four empty patterns right after it. |
| CLONE | **Decided:** the same with a copy that has a new number. | **Decided:** adds a column right after it, in which each pattern is a copy with a new number. |
| REPEAT | **Decided:** the same with the same number. | **Decided:** adds a column right after it with the same numbers. |
| DELETE | Empties the slot. | Removes the column. |
| ▲ and ▼ | Show the next higher or lower number in this slot. Numbers that are not used yet appear as empty patterns. | Greyed out: "Tap one pattern in the song first." |
| Dragging | Onto an empty slot, the pattern moves. Onto another pattern, the two change places. Both work in any row. Behind the last column, it gets a column of its own. With Ctrl, it is [copied](#the-mouse-in-the-song) instead, also between two columns. | Dragging the number above a column moves the column. The others shift to make room. |
| A right click | On a pattern, takes this one out of its slot. On an empty slot, [puts a copy](#the-mouse-in-the-song) of the selected pattern there. | On a pattern, the same. On an empty slot, nothing happens yet, and a message says: "Tap one pattern in the song first." |

After NEW, CLONE and REPEAT, what is new is selected, and it is on the screen.

| Topic | What ours does |
|---|---|
| Empty slots of a column that is cloned or repeated | **Decided:** they stay empty. |
| One pattern in two rows of a column that is cloned | Both slots get the same new number, as they shared it before. |
| CLONE, REPEAT, ▲ and ▼ on an empty slot | Greyed out: "There is no pattern here." |
| Writing a note into an empty row | Makes a pattern there. Undo takes both away. [While the column plays](#playing), both count at once. |
| New number for NEW and CLONE | The lowest number that is empty **and** not used anywhere in the song. A pattern with notes in it is never overwritten. iSequence does not reuse numbers. Ours does, because it has a limit. |
| No free number left | NEW and CLONE are greyed out. REPEAT still works. |
| Repeated patterns | The song does not mark the other slots with the same number (**Decided**). The tooltip of a pattern says in how many places it plays, and that an edit changes them all. |
| DELETE | Takes the pattern out of the slot, not out of the song. No confirmation, because undo brings it back. The last pattern of a song cannot be deleted. |
| A pattern no longer in any slot | Keeps its notes, as in iSequence, and is saved with the song. ▲ and ▼ can bring it back. |
| Selecting a group | GROUP, then tap the first and the last column. A group always holds whole columns. A tap on a pattern or on the number of a column outside the group ends the selection. A tap on an empty slot outside does not, because the music goes on. A tap inside keeps it. Once a group is selected, DELETE takes out the group, wherever the green frame is. After a tap on an empty slot outside, or when what NEW, CLONE, REPEAT or Paste adds lies outside, it takes out what the green frame shows, until a tap inside the group. DELETE itself, ▲ and ▼, moving, Undo, Redo, playing and To start do not change which of the two it is. Undo and Redo give the group the columns that it had, also one that DELETE or a drag took out of it. When DELETE or Undo has taken out the whole group, its columns come back with Undo or Redo, but nothing selects them again. |
| Copy, Paste (clone), Paste (repeat), Delete on a group | As in iSequence, plus delete. Paste goes after the current column. What Delete takes out is in the row above. |
| Paste (clone) when a pattern appears twice in the group | It is copied once, and all its places use the copy. So 01 01 02 becomes 03 03 04. |
| Pasting a group that does not fit | If the song would go past 500 columns, or Paste (clone) needs more free pattern numbers than there are, nothing is pasted. For example, 2 columns cannot be pasted into a song of 499. |
| Naming patterns or sections | Not included. Later, if wanted. |

### The mouse in the song

The mouse works here as in the grid of notes (**Decided**). A box around several patterns, and doing something with all of them, works too.

| Topic | What ours does |
|---|---|
| Copying by dragging | **Decided:** the initiating button defines the drag type. The middle button, and a drag [right after a click on the pattern](#dragging-notes-move-or-copy), always copy. A left drag copies when the **Drag: Move** or **Drag: Copy** button says **Drag: Copy**, or while Ctrl, or Option on a Mac, is held, and repeats while Shift is held. The modifiers can change at any time during the drag, and the keys held when the button is released count; when both are held, the one pressed last wins, and if both were down before the drag began it copies. A drag with the right button has its own rule below. |
| The middle button otherwise | A click does nothing. On an empty slot or on the number of a column, a drag does nothing either. While the button is down, the wheel does not scroll, because a press on it can turn it a little. |
| Dragging with the right button | On a pattern, the first movement decides (**Decided**). To the right repeats the pattern in the one slot where the button is let go, with the same number. Nothing on the way changes. It lands like a copy: it replaces a pattern, and between two columns it gets a new one. Ctrl, Shift and the **Drag: Move** or **Drag: Copy** button make no difference. Let go where it began, it changes nothing. To the left from a pattern, it draws a box around several patterns. Up or down changes the number of the pattern: 8 units for one number, up is higher, and Shift goes in tens from the moment it is pressed. It stops at 0 and 999. The slot shows the number and its picture at once. The song and the notes follow when the button is let go, and the pattern is selected then. While LOOP repeats the column on screen, the screen stays where it is. A number that is not used yet appears as an empty pattern, as with ▲ and ▼. |
| A very quick drag | The place where the button is let go counts, also when no movement has been reported before. It is a click only up to 4 units from where it began. |
| Two clicks on an empty slot | **Decided:** they put a new, empty pattern there, as NEW does. It gets the next free number and is selected. Behind the last column, it gets a new column. It comes when the second click is let go, and not when that press becomes a drag. When the Pattern Grid has scrolled since the first click, nothing happens. While GROUP waits for a column, both clicks only choose columns. Without a free number, nothing changes, and a message says why. |
| A copy on an empty slot, or behind the last column | It gets the slot, or a column of its own. |
| A copy on another pattern | Replaces it there. That pattern stays in the song, as after DELETE. A pattern that is moved and dropped in the middle of another pattern's slot changes places with it. |
| A copy between two columns | **Decided:** it gets a new column of its own there, in the row under the pointer, and the later columns move along. "Between" is the outer 20% of a slot on either side. Before the first column and behind the last one it works too. A pattern that is moved gets a new column there, too (**Decided**). To change places with another pattern, let go in the middle of its slot. A pattern that is alone in its column and is dropped right beside it in the same row changes nothing. |
| Where something is dropped | The pointer decides, and not the picture that hangs on it. |
| What a copy is | A new pattern with a number of its own, as with CLONE. An edit of one leaves the other alone (**Decided**). |
| A right click on an empty slot | **Decided:** puts a copy of the selected pattern there, selects it and shows its notes. The next right click on an empty slot copies that pattern, including any edits just made to it. While the song plays, the copy stays on screen as [an empty slot that was tapped](#playing) does. Behind the last column, the copy goes into the first place, in the row that was clicked. When the whole column or an empty slot is selected, nothing changes, and a message says: "Tap one pattern in the song first." |
| A right click on a pattern | Takes this one out of its slot, wherever the green frame is, and also when a group or a box is selected. It is never the group or the box. The pattern stays in the song, as after DELETE. A column with nothing left in it disappears, and the later ones move up. |
| Taking out the copy that was just made | **Decided:** with a right click or DELETE, it works like Undo of the copy. The pattern it was copied from is selected again. This holds only while the copy is still the selected pattern and nothing else was selected since. Taking out any other pattern works as in the row above, and so does taking out a copy when its source has left its slot. It is a step of its own for Undo, and Undo of it brings the copy back and selects it. The Pattern Grid does not scroll because of it, by the same rule as after Undo of a copy. The second click of a double click on DELETE, and Return that is held down on it, do not take out the source as well. |
| Another right click right after that | At the same place, it does nothing within the time of a double click. So a double click takes the pattern out and does not put a copy there. Anywhere else it counts at once, with one exception: when a column has disappeared, one on the later columns does nothing for half a second at most, because they have just moved up. After Undo it always counts at once. A copy by right click can also move the song, for example when its column was cut off at the edge. Then another right click at the same place does nothing within the time of a double click, because another column lies there. When the copy has not moved the song, it takes the copy out again. |
| When a right click counts | When the button is let go in the slot where it was pressed. A drag is never a right click, also when it comes back. |
| When a drag begins | After 4 pixels. Letting go where it began changes nothing. So does letting go less than 9 units from there, in any direction, where a slot is 39 wide and 23 high: nothing is cloned or repeated. What is dragged up or down and less than 9 units sideways stays in its column. Escape ends it without a change, wherever the keyboard is by then. An open panel, such as the mixer, stays open. |
| What the pointer shows | The pattern itself, with a plus when it will be copied and with two arrows when it will change places with the one below it. Without a sign, it moves. All other slots already look as they will after the drop. The slot that a copy will go into lights up green. Between two columns there is a green line instead, with the plus in its row, and the columns make room only after the drop. Where a copy cannot go, nothing lights up. Between two columns the line is white for a move and has no plus then. |
| Hearing it | A copy makes no sound of its own. The music goes on where it is. |
| A right click copy while LOOP plays | The copy is selected and its notes are shown. The song strip stays with the playing section and the same section keeps looping. So a copy in a column that is cut off or out of view, also in the column that plays, shows as a whole only at Stop, unless the user has scrolled since. When LOOP is switched off, the copy stays on screen. |
| Dragging while LOOP repeats the column on screen | What is dropped in another column, also a new one, is not selected, and the screen stays where it is. Otherwise the music would go there. If the column on screen disappears with the drag, the one with the dropped pattern is shown. |
| A selected group | A right click does not change what DELETE takes out. A copy that is dropped outside the group is what DELETE takes out next, as after CLONE. A new column between two columns of the group belongs to it. One at its edge stays outside. |
| A box around several patterns | **Decided.** A right drag to the left from a pattern draws it, and so does a drag from an empty slot with the left or the right button, as soon as the pointer is in another slot. It is a rectangle of slots, and some can be empty. It ends at the last column. It is red while it is drawn and green when it is done. A box without a pattern is none. A finger draws none, because it scrolls. |
| What a box changes | It ends the group. The column on screen, the music and LOOP stay as they are. DELETE says DELETE BOX and takes out all patterns in the box as one step for Undo, which brings the box back too. NEW, ▲ and ▼ are grey and say why. A click, a right click, also on the number of a column, a group, a new box around nothing and any other change of the order end the box. Escape while a new box is drawn keeps the old one. |
| Dragging a box | **Decided:** a drag of one of its patterns moves all of them, and they keep their places to each other. Each one replaces what it lands on, and the empty slots of the box do nothing. Between two columns, or behind the last one, the box gets new columns. Columns that are empty then go. A white frame shows where the box lands, or a line between two columns. The box stops at the edges as a whole, with its empty slots. Afterwards it is around the patterns at their new place. The column on screen stays, or goes along when all its patterns move. A drag from an empty slot in the box draws a new box. A pattern that is alone in its box changes places with another one. |
| Copies of a box | **Decided:** whatever clones or repeats a single pattern does the same for the whole box, once, where it is let go. That holds for Ctrl, Shift, the middle button, the right drag to the right and the **Drag: Move** or **Drag: Copy** button. The frame is red for a clone and green for a repeat. The copies replace what they land on, and the empty slots of the box do nothing. A pattern that is in the box twice becomes one new pattern. Without enough free numbers, or past 500 columns, no frame shows, nothing changes, and a message says why. |
| CLONE and REPEAT with a box | **Decided:** they put the box once more to its right, into the slots there only when the whole box fits on empty ones, its own empty slots included, and otherwise into new columns between. They never replace a pattern, and the new box holds no pattern that was not in the old one. The box is around the new patterns afterwards, and the Pattern Grid shows them. The column on screen stays. Without room, the buttons are grey and say why. |
| At a limit | Nothing changes, and a message says why: the last pattern of the song, 500 columns, or no free number. With 500 columns, a copy can still go into a slot. |
| Undo | Each right click and each drag is one step. Undo of a copy by right click also selects what was selected before the click, and Redo selects the copy again. Neither does so when something else has been selected since. That the music has moved on does not count. After Undo of a copy by right click, the Pattern Grid does what it did right before the copy. If the user had scrolled away, it stays. If it was following the music, it follows again. Undo itself scrolls nothing in either case. A later Stop does not scroll there either. Redo of the copy shows its whole column, also when that column plays, unless LOOP keeps the Pattern Grid where it is. |

#### The numbers of the columns

| Topic | What ours does |
|---|---|
| Letting go where it began | Less than 9 units from there, in any direction, nothing is cloned or repeated. Escape ends each of these drags without a change. |

#### The wheel on the numbers

| Topic | What ours does |
|---|---|
| While the song plays | The frame moves at once and the music follows when the wheel rests, at the end of the step. The wheel has not rested as long as it moves at all, also when that does not reach the next column. |
| When it does nothing | For Clone and Select, the view stays where it is, too. |

### How the song looks

| Topic | What ours does |
|---|---|
| A column | Its number, and under it a slot for each of the 4 rows. A slot shows the number of its pattern, and an empty one is dark. |
| Size of a slot | The same size as a Note Grid slot, in every window (**Decided**). |
| A pattern | A chip that looks lit from above, with a fine line of light along its lower edge (**Decided**). It shows [the colours of its notes](#the-colours-of-a-pattern), and its number is white. |
| Finding the way | Four lighter and four darker columns take turns, like the beats in the grid of notes. |
| Selected | A selected pattern has a thick green frame, with a dark line inside it, so that it shows on any chip. When a whole column is selected, all its patterns have the frame, and its empty slots stay dark (**Decided**). A selected empty slot has the frame too. |
| The same pattern elsewhere | Looks like any other. Only what is selected has a green frame, also while the song plays (**Decided**). |
| The column that plays | A line under its number grows with the steps that have played. |
| A selected group, and what LOOP repeats | A bar over the numbers of these columns. The one of LOOP has the signs of a repeat at its ends. |
| A song that is longer than the strip | It opens with 18 whole columns, the first one at the left edge, and half of column 19, which shows that there is more to scroll to (**Decided**). Where the arrow buttons and the music stop, 18 columns are whole as well. At the end, the free place behind the last column is whole at the right edge. In between, a quarter of a column shows on either side (**our choice**). |
| Scrolling | Sideways, with the two arrow buttons, the wheel or a finger. A drag to the edge scrolls, too. **Decided:** the Pattern Grid stays exactly where the wheel, a finger or a drag leaves it, also with a column cut off on either side. It never lines itself up afterwards. After a drag, only the column that the drop chooses comes into view as a whole. When the song gets shorter, the Pattern Grid moves only if it would lie past the end. The column with the green frame can get another number because others before it come, go or move, or a new pattern because of a note. Nobody has chosen it then, so the Pattern Grid stays where it is, also after Undo and Redo of that. It also stays when Undo or Redo takes back or repeats a drag of the column with the green frame itself. |
| What always shows as a whole | The column that was chosen, also by a click on its cut half, and the one that NEW, CLONE, REPEAT, a Paste, Undo or Redo leads to. Two things scroll nothing: [Undo of a copy by right click](#the-mouse-in-the-song), and Undo or Redo of a drag of the column with the green frame itself. While the song plays, the column that is heard, together with the next one. Once one scrolls it out of view, the song stays where it is until another column is chosen. While the screen [stays at an empty slot or at a copy](#playing), the song does not follow the music. |
| A column that is cut off | It takes clicks and drags like any other. |
| The second press of a left double click | It does nothing when the Pattern Grid has scrolled since the first press, because another slot may lie under the pointer. |
| After the last column | The places are drawn, but hold nothing. A pattern can be dropped into the first of them. |
| The buttons, from left to right | NEW, CLONE, REPEAT, DELETE; scroll left and right, ▼, ▲; GROUP, Copy, Paste clone, Paste repeat |
| GROUP | The button says what comes next: "Tap the first", then "Tap the last". Another press cancels. After that, GROUP names its columns, for example "GROUP 2-4", and so does DELETE while it takes out the group. |
| A button that cannot be pressed | It is grey, and its tooltip says why. A tap on it shows the same as a message. |

### The colours of a pattern

**Decided from a picture.** The arranger is a small picture of the song in its own colours. The chip of a pattern shows a gradient of the colours of its notes, each in its place. **Decided:** each note puts two colours into the chip: its own above, and the colour of its instrument below. The places without notes take the colours of the notes only.

**Decided from a picture.** The chip also shows how full its pattern is. A pattern with few filled slots is a dark, strong shade of the colours of its notes. One with more of them moves toward their full colours, and from 26 filled slots on it has them. There are no stripes and no cells, and nobody can count the notes on it.

**Decided.** A slot is also filled while a note still rings there, so a note that is held fills its chip more than a short one. A short kick counts as one space, while a long kick with a decay at its end fills the slots where its tail still rings. One note that rings on can give a chip its full colours, and that is accepted. Before, only a stop made a note fill more than its own slot, and the full colours began at 32 filled slots.

**Decided from a picture.** A pattern with arp notes has a chip of metal. Its strength is the share of the filled slots that belong to arp notes, or to notes of an instrument with **Arp** on, to the power of 0.6. Shine and border always cover the whole chip evenly. The higher the chords are on average, the closer together are the lights. The metal lies over the colours, and the number over the metal.

These steps give the colour of each point of a chip of 132 × 66. All mixing is done in the OKLab colour space.

1. **Filled slots:** the chip is divided into 32 steps from left to right and the 4 tracks of the pattern from top to bottom. A note fills its own slot and each one after it where [it is still loud enough](#how-long-notes-ring): at least 10 percent of its full loudness in the middle of the slot. The next note, a stop, an END and the end of the pattern cut it off. A stop fills nothing. *n* is the number of filled slots, out of 128.
2. **Colour of a filled slot:** [the fill of the note](#the-fill-of-a-note). Its sound only says how many slots the note fills.
3. **Full colour of a point:** the average of all filled slots. The weight of a slot is 1 / (*d*² + 3.5²)², where *d* is the distance to its middle. An average of opposite hues is nearly grey. So its chroma is then set to the average chroma of the slots, with the same weights, but to at most 3 times what it was. What the screen cannot show of it is cut off.
4. **Brightness of the whole chip:** *b* = 0.2 + 0.8 × ((*n* − 1) / 25)^0.7, and 1 from 26 filled slots on.
5. **Glow around the filled slots:** *S* is the sum of exp(−0.5 × ((*u* / 0.26)² + (*v* / 0.34)²)) over all of them, where *u* and *v* are the distances to the middle of the slot, as shares of the width and the height of the chip. The brightness of a point is *m* = *b* + (1 − *b*) × 0.30 × *S* / (*S* + 0.75).
6. **Dark colour of a point:** the hue of its full colour, with a lightness of 0.18 and a chroma of 0.10. If the chroma of the full colour is below 0.04, that of the dark one is smaller in the same proportion. If the screen cannot show it, its chroma is lowered until it can.
7. **Colour of a point:** dark colour + *m* × (full colour − dark colour).
8. **Blur:** a Gaussian blur with a sigma of 6.5 over the whole chip. Past the edges, the colours of the edge go on.
9. **The instruments:** a second gradient is made with points 3 to 8 from the colours of the instruments. Its slots have their middle in the middle of their lower half, and its blur is 6.5 across and 3 down. It lies over the first one where a mask says so. The mask is 1 in the lower half of each filled slot and 0 elsewhere, blurred by 6.5 across and 5 down, times 1.5, at most 1, and then times 0.30. So a chip goes at most 30 percent of the way to the colours of the instruments, in OKLab.
10. **Without a note,** the chip is plain grey (`#5a6778`).

With another skin, the default colours of the instruments change in the chips too, and chosen ones stay.

Points 2 and 3 were chosen from pictures. The shading of the chip, its line of light and its number lie over the gradient. They are neither dimmed nor blurred.

The gradient changes at once with a note, its pitch or a stop, also with Undo, and at every place where the pattern stands. Another instrument on a note changes it at once. While a pitch is dragged up or down in the grid, it waits until one lets go.

The tempo, the shuffle, the colours of the instruments, and the Attack, Decay, Sustain, Release and Length of a sound change it once none of them has moved for 0.15 seconds. So the chips stand still while a control turns. After that rest the chips change one after the other in portions of about 10 ms, those in view first and from left to right and from the top row down, so that the playhead goes on. If a control moves again before they are all done, the others wait too, and all start over with the newest settings after the next rest.

Nothing moves in the gradient while the song plays. It follows from the notes, their sounds, the tempo and the shuffle, so it is not saved and not an undo step.

Our choices, still open: velocity, MUTE and SOLO do not change the gradient. Notes after END count like the others. An END in another row cuts off what rings in this one, but changes nothing on the chip, because a pattern looks the same in every column. When Undo changes a control or the tempo, the chips wait for 0.15 seconds as well. When a note changes while a control turns, its chip shows the note at once, but with the sounds as they were before the turn.

### The picture of a song

**Decided from pictures.** A whole song is also one square picture, made of the chips of the Pattern Grid. The SONG window shows it for the selected song, or for the open song if no other is selected. It is also the picture file of **Save picture** and the cover of an MP3.

| What | Rule |
|---|---|
| What it shows | Always every column. The song is cut into blocks of the four rows, all with the same number of columns, one block under the other. |
| Columns in a block | As many as give the largest chips in the shape of the Pattern Grid. When two numbers give equally large chips, the one that fills more of the square counts. 8 columns give 4 across and 2 blocks, 24 give 8 and 3, 60 give 12 and 5, 150 give 19 and 8, 500 give 36 and 14. |
| Filling the square | A chip always has the shape that it has in the Pattern Grid (**decided**). Only its size changes. What the song does not fill is plain black, and the song stays in the middle. |
| An empty place | A black chip (`#101114`) in the shape of the others, without a number and with a softer line of light: 18 percent white, where the others have 50. The places after the last column have the same. Everything between the chips is black, with the same bead look as the filled places rather than gaps. The Pattern Grid keeps its greys. |
| A pattern without notes | It is no empty place, and keeps its grey chip and its number. |
| Small chips | The number and the line of light go away when a slot is less than 11 units of the page high, in one of 156 units from 25 columns on. They have the shine of the metal, but not its border. |

Only **Save picture** ever writes a PNG file. Delete, Rename and Save as leave it alone. It is drawn from the song when it is needed. It is not saved with the song and is no undo step.

### What plays next

Playing, looping and skipping all follow the same two steps.

A **position** is a column with its number.

**1. The playing order** is the list of positions that can come up:

| LOOP | Group selected? | Playing order |
|---|---|---|
| Off | Either | Every column of the song |
| On | No | The column on screen only |
| On | Yes | The columns in the group |

**2. The search.** Given a position to start from, look at it first, then at the ones after it in the playing order. After the last, go on from the first. Stop after one full round. The first position that has at least one step, so no break on step 1 in any of its rows, is the **next playable position**. If there is none, nothing can play: playback stops, or does not start, and a message says why. Because each position is looked at once at most, the search always ends.

**With LOOP on and no group selected, the position on screen loops.** (**Proposal**) NEW, CLONE and REPEAT bring a new position to the screen. So the column that is playing goes on to its end, and then the new position plays and loops. It makes no difference how the playing column was started, for example by a [tap on the grid](#jumping-by-tapping-the-grid). A right click or a drag [does not take the music along](#the-mouse-in-the-song).

This is the only rule for what plays next. Only the starting point differs:

| When | The search starts from |
|---|---|
| A column ends | With LOOP on and no group selected: the position on screen at that moment. Otherwise: the position after the one that just played. |
| You press play | The position on screen |
| You tap a pattern or the number of a column while playing | The tapped position |
| The position that was playing has been deleted | The position that took its place, or position 1 if it was the last |
| The starting point is not in the playing order, for example because you selected a group elsewhere | The first position in the playing order |

### Playing

| Topic | What ours does | When |
|---|---|---|
| No gaps, and notes carrying over from one pattern to the next | As in iSequence. This includes going back to the start of the song, a group or a single pattern. | First version |
| Changing the song while it plays | NEW, CLONE, REPEAT, ▲, ▼, DELETE, moving, pasting, LOOP and undo show at once in the strip and grid. For the sound, they count **when the column now playing ends**. Until then its patterns play on, even if they were deleted. The next row has the exceptions. This is simpler than iSequence, where a deletion is heard at once. | First version |
| Changing the column that plays | A pattern that is put into an empty row of it joins at once, at the step that plays. One that is taken out, or replaced by another number, plays on to the end of the column. One that is moved to another row stays on its tracks until then. **Undo of the first note or break in an empty row counts at once,** like Undo in any other pattern: from the next step on, the pattern that came with it is silent, its break does not end the column any more, and what is written there next joins at once. A note of it that already sounds goes on. **Undo of NEW on an empty slot does the same.** If the column itself was deleted before that, it plays on to its end as it was. | First version |
| Changing notes and breaks while it plays | Notes are heard the next time the playhead reaches them. Breaks count from the next step, as in [Pattern breaks and the playhead](#pattern-breaks-and-the-playhead). | First version |
| Playhead while another column is on screen | Hidden. It shows only when the column on screen is the one playing. | First version |
| Tapping a pattern or a column while playing | As in iSequence, playback moves there as soon as the step now playing ends. It keeps its place: after step 9 comes step 10 of the tapped column. If that column has no step 10 to play, or is skipped, playback starts at step 1 of the next playable position. Notes still sounding carry on. | First version |
| Tapping an empty slot while playing | It is selected and its column is shown, so that NEW can put a pattern there. Playback stays where it is, and a selected group stays selected; DELETE then takes out what the green frame shows, until a tap inside the group. The screen, the strip and the green frame stay at this slot when the next column begins. They follow the music again once something is in the slot, or after a tap on a pattern or a number, a tap in the grid that [moves the playhead](#jumping-by-tapping-the-grid), To start, Stop and Play, Paste (clone), Paste (repeat) or a pattern that is dropped (but not when [LOOP keeps the screen where it is](#the-mouse-in-the-song)), or when Undo or Redo [shows another column](#undo). If Undo, Redo or DELETE empties the slot again while its column is still on the screen, it holds the screen again. After a right click on an empty slot, all this counts for the copy, although its slot is full from the start. Undo of the copy, or [taking it out right away](#the-mouse-in-the-song), ends it: the green frame goes on with the music in the row of the source, and the strip does [what it did before the copy](#the-mouse-in-the-song). (**Proposal**) | First version |
| Tapping a pattern or the number of a column while a group is looping | Inside the group, the group keeps looping. Outside it, the selection ends and LOOP repeats the tapped position. | First version |
| Pressing stop | Notes still sounding are let go and fade out as they would after a stop note. | First version |


### Two songs at once

Two songs can be open at once in **A** and **B**. The buttons stand beside **Save**, and the key beside **]** switches between them. **B** is a new song at first. Each song has its own file, unsaved changes, **Undo**, instruments, **Mixer** and effects, tempo, shuffle, column on screen, **Pattern Grid** selection, **GROUP**, **Loop**, and front or back of the pattern. **Options** except **Instrument Track Lock Mode**, settings, skins, folders, **Playback Volume**, **Metro**, **½ Speed**, the playhead style, **Computer**, **Write**, **Keytar**, the octave, root, scale, the **Note Grid** selection box and cursor, the playhead, and an open panel are shared.

- Only one song plays at a time. A triangle on **A** or **B** shows it, and a dot shows unsaved changes. Switching changes only what is in view. The playing song continues in the background, and the playhead line moves over the pattern in view at the played step.
- **Play** in the song in view waits for the heard step to end, then takes over on the next step at its own tempo. A late press brings the new song in one step later, still on the beat. If the song in view has nothing to play, the first song continues. A second press before the step ends takes the takeover back. After the last step of a column, the other song starts at step 1 of its column on screen, or at step 1 if its pattern has an earlier END mark.
- Switching ends held buttons and keys, **Clone** or **Select** that waits, **Record**, and an armed automation note. The music continues. Opening a song ends only the song in view.
- **All**, **Copy**, and **Paste** carry the notes and automation notes of all 16 tracks of a column from one song to the other, and make missing patterns there. The first paste lands where the copy was taken until the cursor or selection moves. A group of columns stays in its own song and waits there while the other song is in view; **Paste** in the other song says so. It is the same the other way round. Notes whose instrument number has no sound in the other song are pasted silent, and a short message names those numbers.
- The same file cannot be open in both songs by any path, wording, drop, double-click, recovery, or external open. The message names where it is open and offers **Show A** or **Show B**. **Save as**, **Save new**, **Overwrite**, **Save New Version**, **Rename**, **Export project file**, moving, and deleting leave the file of the other song alone. Two versions in **Version mode** are different files.
- Closing asks about both songs. Recovery covers both; each returns to its own place, and unsaved work whose file is open in the other song comes back without a file and asks for a new name at Save. After a normal close, RibBit starts with one song. Own sounds and own waves are shared. After a crash or start, both songs are stopped.

---

# Tracks, instruments and mixing

## In short

- **Tracks and instruments are separate.** A track is a row in the grid. An instrument is a sound with a number. Any note on any track can use any instrument.
- Volume and pan belong to the **instrument**, so they follow it to every track. The mixer fader belongs to the **track**, so it covers every instrument played there.

```
note -> instrument (its sound, volume, pan) -> track fader, MUTE and SOLO -> effects on Insert in FX 1 to FX 8 -> effects of four tracks -> fader, MUTE and SOLO of four tracks -> sends to effects on Send -> effects of Master -> master volume -> limiter -> speakers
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
| Choosing a sound | SET opens the list of ready-made synth sounds. Tapping one puts it in the slot at once. The arrows beside the name of the sound go to the next one and the one before. [When a chosen sound is heard](#when-a-chosen-sound-is-heard) says whether it plays then. The list stays open so that you can try others. Undo brings the old sound back. | First version |
| Choosing an instrument | It is silent, with the arrows and with the list of instruments (**Decided:** "i dont want instrument selection like choosing instrument 1, 2, 3, or using the arrows to make sounds"). | First version |
| Replacing a sound that is in use | Every note with that number uses the new sound from its next start. A note already sounding finishes with the old one. | First version |
| Giving a note an instrument | **Typing, live recording and Set instrument only ever give a note an instrument that exists in the song.** If no instrument has the current number, as in the empty "new" slot, they change nothing, and a message says: "Choose a sound first." Selected notes keep their instrument. EDIT and Copy are greyed out. | First version |
| A note in an opened song whose instrument does not exist | It is kept as it is, with its number, and is silent, as [saving-and-export.md](saving-and-export.md) says. Moving or copying it keeps the number too. Tapping it selects the slot as usual, but makes no sound and never changes the current instrument. A message says, for example: "This song has no instrument 04." To make it sound, choose an instrument that exists and press Set notes. If an instrument with its number is added later, the note plays with that one. | First version |
| Editing a sound | EDIT opens the synth panel, described in [synth-proposal.md](synth-proposal.md). Changes are heard at once, also during playback, and belong to this song only. | First version |
| Copying | A Copy button puts a copy in the next empty slot and goes there, so you can change it without losing the first. | First version |
| Drums | **Decided:** ordinary synth sounds, with no kits and no pads. Each drum is its own instrument, so a kick and a snare can share a track. | First version |
| Colours | **Decided:** the border of a note has the colour of its instrument, and so has the button with the instrument's number in the synth strip. **The number is black (`#0a0d12`) when that colour is bright enough, and white (`#ffffff`) otherwise.** Bright enough means a CIE L\* of 68 or more. This limit is our default and still open. The fill shows the pitch, as [the grid section](#decided) says; with **Instrument colour in the notes** on, it moves a quarter of the way to the instrument's hue. **Each of the 99 instruments has a default colour of its own,** worked out by [a rule](#the-colours-of-the-instruments) that applies to each instrument number. 99 default colours are too many to tell all of them apart, and more so for colour-blind players. So nobody has to rely on colour: a tap on a note shows the number of its instrument. A song saves the colour chosen for each instrument number. | First version |
| Removing an instrument | **Decided:** not possible in the first version. You can give the instrument another sound, and its notes stay. One that no note uses does no harm. | First version |

### When a chosen sound is heard

**Decided.** A chosen sound is heard as described in this section. This replaces the rule that a choice is silent while the song plays.

| What you do | The playing column has notes of the current instrument | It has none |
|---|---|---|
| Another sound while the song plays, from the list or with the arrows | Silent | Heard |
| A tap in the list on the sound that is already chosen, while the song plays | Heard, each time | Heard, each time |
| Either of them while the song is stopped | Heard | Heard |

The reason: when a song plays and its own melody is heard, choosing another instrument for that melody should not play its note over the song. When the playing column has no note of that instrument to test with, the chosen sound is heard. A first tap on the already chosen sound is silent, while tapping it again plays it.

The playing column decides, as the song stands now with every edit: a pattern just taken out of it no longer counts, even while its old notes play to the end of the column, and one just put in counts at once.

| Topic | What ours does |
|---|---|
| Which column | The one that plays at the moment of the tap, with all of its patterns. The one that comes next does not count. |
| Which notes count | Those with the number of the current instrument. Notes on a track that MUTE or another track's SOLO silences do not count. Neither do notes after a pattern break, because they never play. |
| What is heard | The sound for half a second, on the cursor's track, at the pitch of the note under the cursor, or C-2 if there is none. It is silent when that track is silent, and while a note is held there, so that the held one sounds on. |
| While the song plays | It sounds [beside the song](#details-that-follow-from-those-decisions), as a tapped note does. The song keeps every note. |
| What ends it | Every new choice, even a silent one, and Play, Stop, Undo, Redo and another instrument number. Each ends the sound before with its usual short release, except Play, which cuts it off immediately in 5 ms as every start does, and touches no note of the song. Opening another song also ends it. |
| A tap on the sound that is already chosen | It changes nothing in the song and is no Undo step. |
| A sound that was changed by hand | The list still marks it. A tap on it brings the sound of the list back, with an Undo step, so it counts as another sound. |
| Two quick taps on another sound | The first one chooses it, and the second one is a tap on the chosen sound. That is one Undo step. |

[Choosing a waveform](synth-proposal.md#what-happens-when) is heard only while the song is stopped.

### Instrument Track Lock Mode

**Decided.** The following rules are settled.

| Topic | What ours does |
|---|---|
| What it does | While it is on, the track alone decides which instrument its notes play: instrument 1 on track 1, and so on up to 16. Notes do not set an instrument. |
| The button | In the last row of Options. It is lit while the mode is on. |
| The question | In a song with notes: "Switch on Instrument Track Lock Mode? Track 1 will play instrument 1, track 2 instrument 2, and so on up to 16. The instruments that your notes have now will be lost. This changes 214 notes." **Switch on**, **Cancel**. A song without a note in any pattern is not asked. |
| The instrument row | Shows the instrument of the cursor's track. The arrows and the list go to the track of the instrument, on the same step. **Set notes** and **Copy** are off. |
| Where it belongs | To the song. It is off in a new song. |
| Notes and patterns that are moved, copied or pasted | They play the instruments of the tracks where they land. |
| Track settings in automation notes | With the mode on, a change of one of the pattern's own four tracks, or of their volume, MUTE and SOLO together, goes along when the pattern moves to another row. |
| A pattern that stands in several rows | It stays one pattern, and each row plays it with its own instruments. |
| Switching it on | A song with fewer than 16 instruments gets the missing ones. Each has the starting sound and a name such as "Instrument 5". They stay when the mode is switched off. |
| Switching it off | **The song sounds the same.** Each note gets the instrument of its track. A pattern that stands in several rows stays in the topmost one, and each other row gets a copy with a new number. Repeats in a row stay repeats. If the song would then have more than 1,000 patterns, the mode stays on, nothing changes and a message says why. |
| Switching the mode while the song plays | It counts from the next column on: from there the song plays as it then stands. Undo and Redo of a switch count as one too. Until the column ends, its notes keep their instruments, and edits are heard as always. A new note plays the instrument of its track if the column began with the mode on, and otherwise the one that it has in the song. **When a column ends in which playback noticed a switch of Track Lock, every held note ends**, on all tracks, also a key that is held by hand. A glide note on the first step of the next column then starts without a glide. Play starts anew: it ends the notes of the song, and a key that is held by hand goes on until it is let go, as always. In rare orders of edits, a row may join in or play another note in the rest of the column, for example when its pattern was put into a second row just before the mode went off. |
| A pattern that stands nowhere in the song | No track decides about it. It keeps the instruments that it has, also when the mode is switched off. |
| Undo | Switching on is one step, and so is switching off. Undo of switching on brings back the instrument of every note. |
| Drums | Transpose leaves the notes on a track alone when the instrument of that track is a drum. |

### Mixer

| Topic | What ours does | When |
|---|---|---|
| Where | A big **Mixer** button at the right end of the two rows of controls, as tall as both. It opens a panel over the Note Grid and covers the notes. The Pattern Grid and both rows of controls stay in view above it, and the settings of the effects lie under the controls. All 16 tracks are in view at any time, except while the Mixer is open. The button is lit while the mixer is open. Pressing it again closes the mixer, and so does Escape. The panel has no heading and no Close of its own. Its border is the green of the frog and its word is white. Its four faders are green, pink, green and near white, from left to right. While it is lit, they have the dark colour of every lit button. The panel holds a strip for each of the 16 tracks, with its fader on a raised, hand-painted plate, its number, number box, MUTE and SOLO; behind tracks 4, 8, 12 and 16 a strip for those four tracks together, with four places for effects of its own above its fader on a raised plate, then a meter, number box, MUTE and SOLO; and the master at the right end. All strips are a little narrower than before, 56 units wide, so that all of them stand side by side without scrolling. The numbers and the buttons keep the 44 by 44 that a finger needs. A grey outline runs around each four tracks and its strip, and is as wide as the column where their strip label stands, such as **1-4**. While the Mixer is open, the buttons and keys that change or select notes are off, piano keys only sound, and **Options** and **Shuffle %** are hidden. Some buttons that change notes, such as **Automation** and **Velocity**, are grey and their tooltips say "Close the Mixer first". Undo and Redo work, and a recording goes on. The sliders, **On** switches, filter choices and 24 dB, **Wobble**, **Sync**, **Speed**, **Follow** and **Sidechain** of **Hot Toad** (Filter), **Shimmer**, **Duck** and **Freeze** of **Deep Ocean** (Reverb), **Range** and **Sidechain** of **The Black** (Gate), **Sweet spot** and **Model** of **Grand Touring** (Amp), all settings of **8-Bit Hero** (Crusher), the bands and band types of an EQ, its **Slope**, **Shift**, **Threshold**, **Stereo**, **Middle** and **Sides** and its small screen points (**Band** of the EQ pedal only chooses the shown band and does not go into a note, and **Solo** is live only), Delay, Pumper and Tremolo settings, the volume, MUTE and SOLO of four tracks together and the settings of their effects, the **Mix**, **Sidechain**, **Bass cut** and **Auto Gain** of **Shark Bite** (Compressor), and the settings of effects on **Master**, including **The Wizard** (Distortion) and row **Mix** on four-track strips and **Master**, can go into an armed automation note too; a selected note changes only what it already holds. **Ping-pong**, **Left** and **Right** of **Lily Echo** (Delay), **Gap**, **Sync** and **Freeze** of **Deep Ocean** (Reverb), **Sidechain** and **Bass only** of **Dolphin Jumper** (Pumper), **Sidechain** and **Auto Gain** of **Shark Bite** (Compressor), **Clean bass** of **8-Bit Hero** (Crusher), **24 dB**, **Shape** and **Sidechain** of **Hot Toad** (Filter), **Sidechain** of **The Black** (Gate), the **Stereo**, **Middle** or **Sides** part of an EQ band, **Model** of **Grand Touring** (Amp), and switches and choices change on the step; **Duck**, **Tape**, **Mix**, **Bass cut**, **Shimmer**, **Threshold**, **Sweet spot**, **Wobble**, **Follow** and the crusher sliders except Clean bass slide with **Glide**. While armed, adding, removing or moving an effect is refused, but changing the kind of a band of an EQ goes into the note. A change in the Mixer on the same step as a note counts from the start of that step. Above the Master volume are eight places for effects of the whole song, **Master 1** to **Master 8**. A new song has a flat **EQ** on **Master 1**. It changes nothing until a band is moved, shows the spectrum of the whole song, and can be taken out like any other effect. Six buttons **FX 1-8**, **Master**, **1-4**, **5-8**, **9-12** and **13-16** at the left end of the effects row choose which rack is shown; a click on **1-4**, **5-8**, **9-12**, **13-16** or **Master** above the columns, on the heading of a column or on a free part of one, the buttons **FX 1** to **FX 8** at the left of the tracks, or a used place above **Master** or above four tracks shows that rack too, the strip whose effects are shown has a green frame, and Undo of an effect out of view brings its rack back. In **FX 1** to **FX 8** each place at the left of the sends is a button with its number and short name, or a plus when empty: a plus opens the list of effects and an effect shows its pedal. In every rack, a place with an effect is a sign of red glass that glows while the effect is on and goes dark when it is off. When a click leads to a pedal that is in view already, the edge of the pedal lights up for a moment. The routing box in the row above the pedals chooses **Insert** or **Send to Master**, **Send to 1-4**, **Send to 5-8**, **Send to 9-12**, **Send to 13-16**, or **Send to FX N** with another effect on Send, for every effect in **FX 1** to **FX 8**. Only another effect on Send can be its destination. On Insert the tracks go through it in place order; on Send the tracks stay whole and a copy goes through it, and its result goes to its destination. The first effect stays heard and the next adds to it; a circle or the effect itself cannot be chosen, and a grey choice says why. The route moves with its effect within **FX 1** to **FX 8**, returns to **Master** when it leaves or is taken out, a preset does not hold it, and it is not in an automation note. An effect can be dragged by its pedal, by its used place above a fader, or by its name **FX 1** to **FX 8** beside the sends, and dropped on any other of these: an empty place takes it, an occupied place changes places with it, and its settings, preset, automation changes, its route among **FX 1** to **FX 8**, and, among **FX 1** to **FX 8**, the amounts of the tracks go along. While it is dragged, the place among the pedals that takes it says both names where there is room. Holding it over a rack button for a moment opens that rack. With a mouse, dragging a pedal no longer slides the row of pedals; with a finger, a swipe still moves the row, and a pedal is held for a moment to take it. **Escape** stops a drag and one **Undo** takes it back. **Chick** (Maximizer) cannot stand in **FX 1** to **FX 8**. Above the fader of **Master**, each place stands beside its number, and the name of an effect that is off is dimmed. The delay, filter, compressor, reverb, EQ, Pumper, Tube drive, Amp, Fuzz, Crusher, Distortion, Gate, Tremolo, Ring mod, Chorus, Tiny speaker, Stutter, Flanger, Vinyl, and Maximizer are shown as pedals: **Lily Echo** (Delay), **Hot Toad** (Filter), **Shark Bite** (Compressor), **Deep Ocean** (Reverb), **Voodoo FX 3000** (EQ), **Dolphin Jumper** (Pumper), **Hot Rod** (Tube drive), **Grand Touring** (Amp), **16-Bit Master** (Fuzz), **8-Bit Hero** (Crusher), **The Wizard** (Distortion), **The Black** (Gate), **Milkshake** (Tremolo), **Final Bell II** (Ring mod), **Couch Co-Op** (Chorus), **4xAA** (Tiny speaker), **Fry Switch** (Stutter), **Astro-Matic** (Flanger), **The Bubbler** (Vinyl), and **Chick** (Maximizer). The list behind a plus, tooltips, the row above the pedals and the list of presets show both names; beside the sends the short names stay. The pedal of **16-Bit Master** (Fuzz) has a screen that shines while the effect is on. **8-Bit Hero** (Crusher) has a screen that gets as coarse as the sound. The doors of The Black stand as far open as the Gate at that moment, with green light between them; with Range below Full they stay slightly open when closed, and they are shut while it is off. **Hot Toad** (Filter) has 24 dB, Wobble with four waves, Sync, Speed, Follow and Sidechain, and its curve moves live on the pedal and in the large view. **Deep Ocean** (Reverb) has Shimmer, Duck and Freeze; a hand press of Freeze is live only and is not saved in the song. **Grand Touring** (Amp) has Sweet spot and a flick lever, a picker for eight models and eight built-in presets, its screen shows the chosen model, and its **Model** can be automated. The compressor, the filter and the EQ each have a large view: the compressor shows its last four seconds of sound, a threshold line, **Mix**, **Sidechain**, **Bass cut** and **Gain** boxes and an **Auto** toggle; with a **Sidechain**, the graph shows the sound of that track. The filter shows its curve and the tones behind it, and the EQ shows its curve as a spectrum above the pedals; a drag with the right button sideways changes **Q** of a point too. A large view stays open while other effects are used, also those of another rack. Press **Edit**, or the screen or dial of another effect with a large view, to show that one instead; the same again, **All FX** or Escape closes it. While a large view is open, a click on the name of its effect at the left, such as **13-16 FX 4**, shows its pedal. While the song plays, the small screen of the filter shows the sound behind its curve, the small screen of the EQ shows the sound below its curve and the frog on its chip opens its mouth on loud beats (not when the computer is set to show less movement), and the three flaps of Hot Rod open with each hit. The delay and reverb have large views in every rack that holds them, also on **Master** and on four tracks: the delay shows its echoes on a line of 32 steps, and the reverb shows its water on a line of time. The reverb shows moving fish, a manta, bubbles and a loudness needle while the song plays. While the song plays, each light in the tube of **Lily Echo** (Delay) comes on when its echo is heard; after **Stop**, the lights go on until the last one has gone out, then all shine again, and while the song stands still they all shine and show how the echoes will come. After **Stop**, the flaps of **Hot Rod** (Tube drive) move until its sound has ended. The EQ pedal has seven sliders: **Band**, **Type**, **Freq**, **Gain**, **Q**, **Slope** or **Shift**, and **Threshold** for its chosen band, plus **Solo**, **Stereo**, **Middle** and **Sides** keys; **Band** only chooses which band the pedal shows and is not an automation setting, and **Solo** is live only and never saved, undone, automated or exported. Each band can be **Stereo**, **Middle** or **Sides**, and a **Bell**, **Low shelf** or **High shelf** can have a **Threshold** from -60 to 0 dB or **Off**; the orange curve moves live against a fainter target line. Every band can be **Off**, **Bell**, **Low pass**, **High pass**, **Band pass**, **Low shelf** or **High shelf**. **Slope** is 12, 24, 36 or 48 dB per octave for the three passes, with a **Band pass** on each side, and **Shift** is -100 to 100% for the two shelves; **Slope** and **Shift** share the sixth slider. A band that is **Off** keeps its settings and changes nothing. Its small screen has a point for each band: a click chooses the band, a drag changes **Freq** and **Gain**, a right drag or the wheel changes **Q**, and a double-click sets gain to 0 dB; an **Off** band has a faint point and an armed automation note takes the change. While the EQ is off, its screen is dark and has no points. **Edit** or the frog opens its spectrum above the pedals; a click on the small screen does not open it. A band that is **Off** has a faint point there, and a press on it shows the band. The arrow keys move the sliders and the points in the large view, not the points on the small screen. A drag that begins on the lit small screen or on the frog does not pick up the pedal. If a selected automation note changes a band that the pedal does not show, **Edit** has a purple edge, and a right click takes those changes out of the note. **Dolphin Jumper** (Pumper) works only while the song plays, unless it has a **Sidechain**: then each note on that track starts a dip, also when the track is muted and when a key on it is played while the song stands still. Its screen keeps its picture after Stop. It has nine keys, including **Sidechain** and **Bass only** (Off or 60 to 500 Hz, to dip only lower tones), and at the right of its screen the chosen track below a small drum, which flashes with each of its notes, and the frequency below a small curve; a click on either chooses its key, and a double-click switches it off. Its screen shows the pump view first: one round with the line of how much sound gets through, the triangles at the beat, the sound bright where it is heard and faint where the pumping takes it away, and a small box that rides on the line while the song plays; **Shift** moves the dip away from the beat, or against the note in a Sidechain. The key **View**, where **On** was, goes through the pump view, a spectrum and the frogs, and back, and the choice is remembered for all Pumpers on this computer. The spectrum shows the sound that comes out of the pedal, low tones at the left and high tones at the right; a bar jumps up with each sound and falls, with a floating dot for a moment, and with Bass only the bars at the left dip. In the frogs view the frogs jump with the beat. The pedal is wider than before. With **Sync** on, **Speed** of Dolphin Jumper (Pumper) and Milkshake (Tremolo) is from ¼ to 16 steps, with ⅓, ½, ⅔, ¾, 1⅓, 1½ and 2⅔ among them; with shuffle, the parts of a step share its time. While the song plays, the blue rings glow with the beat, evenly above 180 beats a minute or when the computer asks for less movement. A click on the dial of **Dolphin Jumper** (Pumper) switches the effect on and off, as **On** does: while it is on, the dial stands out with its ring lit; while it is off, the dial is pushed in, its ring is dark, and dragging it does nothing. A double click on one of its keys or its number at the top right brings back the start value of that setting; a double click on the dial no longer does that. A row above the pedals shows the place over both names of the effect touched last, with arrows to the other effects in its rack; between the name and the preset row stands the routing box. The same row shows the preset of that effect, with arrows to try each one, and a press on the preset name opens the list of presets in place of the pedals, whose heading and side also show both names. The list stays open until a preset is chosen, **Back to the pedals** or Escape. **Save** and **Save as** stand beside the preset name. **Save** writes at once only into a preset of the person's own that was chosen or saved for this effect since the song was opened; otherwise it asks for a name first. **Save as** always asks for a name and puts the preset into the open folder, or into **My presets**. The list has the person's own folders below **Defaults**, with **New folder**, **Rename** and **Delete**; a new preset goes into the open folder or **My presets**, and a preset cannot be dragged into another folder yet. The files are `.pedal` files in `Effects`, one folder for each kind of effect, with spare copies on Windows and brought over to a new release. In **Settings** > **Folders**, the **Presets** row chooses another folder, with one folder for each kind inside it; sounds and presets cannot use each other's usual folder. A preset changes only the settings, not On, where the sound goes or the amounts of tracks, and **Undo** takes it back; for **Shark Bite** (Compressor) it keeps **Mix** and never changes **Sidechain**; for **Dolphin Jumper** (Pumper) it leaves **Sidechain** as it is and includes **Bass only**; a changed preset says "(changed)". A song does not store which preset an effect had; the row shows the exact match or No preset. Presets cannot be chosen or saved while an automation note is armed. When the effects of a rack need more room, its row slides sideways; the names **FX 1** to **FX 8** at the left of the tracks and a used place on **Master** or above four tracks choose one. While an effect that is there is on and no track has an amount for it, every send box of its row shows a faint **0%**; an amount in an automation note counts too. | First version |
| Track volume | A fader for each track, shown as **0 to 100** without a percent sign. The fader sits on a raised, hand-painted plate and its number box and MUTE and SOLO buttons sit beside it on the plate. 100% lets all of the sound through, 50% half of it, and 0% is silent. It starts at **60%** in a new song, because 16 tracks together are louder than the 8 of iSequence, which start at 80%. | First version |
| Four tracks together | **Decided:** behind tracks 4, 8, 12 and 16 is a strip with four places for effects of its own above a fader from 0 to 100%, a meter, number box, MUTE and SOLO for those four tracks together. Its fader starts at 100%. The four tracks go through their effects together, after the effects on Insert in FX 1 to FX 8 and before the fader, then to Master. What a track sends to an effect on Send does not go through the effects of its four tracks unless that Send effect is routed to those four tracks; then it goes through their effects, fader and MUTE before Master. Its MUTE and SOLO act on all four together. The box beside the effect name in the row above the shelf is row **Mix** from 0 to 100% for effects with a Mix. The separate row control defaults to 100%. The box follows the pedal slider on **Shark Bite**, **Final Bell II**, **Couch Co-Op**, **Astro-Matic**, and **The Bubbler**. **Chick**, **Lily Echo** and **Deep Ocean** keep a disabled **Insert** there. Automation notes can change its volume, MUTE, SOLO, row **Mix** and the settings of its effects; with Glide the volume and effect values slide; the switches change on the step. With Instrument Track Lock Mode on, a change to the pattern's own four tracks, including their effects, goes along when the pattern stands in another row and counts for the four tracks of that row. | First version |
| How the fader feels | The amount is the position squared, as in iSequence. So 80% sits 89% of the way up, 50% sits 71% up, and halfway up is 25%. The song stores the percentage, not the position. | First version |
| Setting it exactly | Double-click or double-tap puts a track back to 60%, and the fader of four tracks back to 100%. Tapping the number lets you type one, and dragging up or down on the number box moves its fader while a plain click opens typing. | First version |
| Volume changes during playback | Smoothed over 20 ms, so there are no clicks. | First version |
| Instrument volume and pan | Knobs in the synth panel. Their ranges are in [synth-proposal.md](synth-proposal.md). Pan keeps the total power the same, as in iSequence. | First version |
| Master volume | One fader, 0 to 100%, starting at 100%. It works like a track fader, is saved with the song, and automation notes can change it. It is the song volume; **Playback Volume** is not part of the song. | First version |
| Listening volume | **Decided:** **Playback Volume** in [the upper row of controls](#the-two-rows-of-controls) is how loud a person hears RibBit. It comes after the limiter, belongs to no song, and RibBit remembers it. It is not in automation notes, exports or Undo. It is a fader with a meter showing what is heard at last, and no number box; the tooltip shows its value. A click alone moves nothing, and a drag moves it from where it stands. A double click mutes it, and another brings back the volume from before; a drag, wheel or key to another volume forgets it. At 0%, turning further down changes nothing. RibBit never starts muted. Option-click or Alt-click is an ordinary click. | First version |
| Master volume and export | **Decided:** it does count, so the file is as loud as the song you hear. **Playback Volume** does not count. To listen more quietly without changing the song, use **Playback Volume**. | First version |
| Limiter | Always on, with no button. 16 tracks together can easily go past full scale, which would sound harsh. It keeps every sample at or below -1 dBFS, looks 2 ms ahead, and recovers over 100 ms. It works the same in playback and export. | First version |
| Limiter delay | Looking ahead makes everything come out 2 ms later, rounded to whole samples: 88 at 44,100 a second and 96 at 48,000. That is the same for every sound, so notes stay in time with each other. | First version |
| Limiter delay in playback | Counted as part of the total sound delay, together with the sound device's. The playhead on screen, and the timing of live recording, both allow for the total. | First version |
| Another sound device, or closing the app | The sound fades out over 5 ms, and on the next device it fades in the same way. So nothing clicks, and the song goes on where it was. The app waits for the fade for 0.2 seconds at most, also when the computer cannot keep up. A device with a longer delay than 0.2 seconds can still click. With blocks of 4,096 frames, a delay of about 0.1 seconds can already click. | First version |
| Limiter delay in export | Removed. Throw away the first 88 samples that come out, and at the end feed in 88 samples of silence to push the last ones through. So step 1 starts at the first sample of the file, nothing at the end is lost, and a loop has exactly the right length. | First version |
| MUTE and SOLO | **Decided:** every track has both in the mixer, beside its number box and fader, on its raised plate, and each strip of four tracks has both for those four together. A muted track is silent, and a strip on MUTE silences its four tracks. If any track or strip is on solo, only tracks that are on solo, or in a strip on solo, and are not muted are heard; mute wins over solo, on a track or on four tracks. Playback carries on underneath, so a track comes back in time. Both are saved with the song. MUTE and SOLO glow indigo when on, and are dark with cyan letters when off. The letters turn dark and the bright glass shows "on" as well, so the colour is never the only sign. | First version |
| Seeing which tracks are silent | **Decided:** the grid marks every silent track with a sign, not by colour alone. That includes tracks that are silent because another track or strip of four is on solo, or because their strip is on **MUTE**. The mixer shows the same sign, beside the name of the track. A track that is heard has none, also when its fader is at 0. **Proposal** for the sign: a crossed-out loudspeaker under the number of the track. **Decided:** the whole row of a silent track fades to half its strength in the **Note Grid**, both with its own **MUTE** and with **SOLO** on another track or strip. The selection, cursor and playhead keep their full strength. Empty cells are filled and have no outline. A tooltip on the number in the grid and on the sign in the mixer, and a screen reader, say why the track is silent: it is muted, it is muted together with its four tracks, or another track or strip is on solo. While the song plays, the marks follow **MUTE** and **SOLO** as automation notes change them; after Stop they show the song again. | First version |
| Muted tracks and export | **Decided:** they are left out of the file, and the app says which. The details are in [saving-and-export.md](saving-and-export.md). | First version |
| Level meters | **Decided**: each Mixer fader, the fader of four tracks and **Master** is also a level meter. Coloured blocks stand behind the white line, which stays the setting of the fader; on tracks they show the sound after the fader, **MUTE** and **SOLO**, on four tracks they show those four together after their faders and before **Master**, and on **Master** the whole song before the limiter. Marks stand at -6, -12 and -24 dB below the top of each bar. | First version |
| Pan for each track | Not included. Pan belongs to the instrument. | Later, if wanted |
| Mixer in test 75 | [Eight pedal displays](../manual/pedal-displays.md) respond to playback. See [display limits](../manual/version-notes.md#display-limits). | Test 75 |
| Mixer in test 73 | **Final Bell II** (Ring mod), **Couch Co-Op** (Chorus), **4xAA** (Tiny speaker), **Fry Switch** (Stutter), **Astro-Matic** (Flanger), and **The Bubbler** (Vinyl) each have seven [presets](../manual/test-73-pedals.md). All six support **Insert**, **Send**, four-track strips, **Master**, and automation. Their [file version](saving-and-export.md#version-33-effects) is 33. | Test 73 |
| Mixer in test 72 | The [pedal controls](later-features.md) include **Own Curve** on **Dolphin Jumper** (Pumper), **Steps** on **Milkshake** (Tremolo), **Clean bass** and mode on **Hot Rod** (Tube drive), **Box** and **Mic** on **Grand Touring** (Amp), **Octave** and **Starve** on **16-Bit Master** (Fuzz), and live LUFS and **Compare** on **Chick** (Maximizer). | Test 72 |
| Sends and effects | Each track has eight boxes, **FX 1** to **FX 8**, each sending 0 to 100% to each of eight shared effect places. **FX 1** holds a delay in every song. An effect place is empty or holds a delay, a reverb, a filter, an EQ, a compressor, a Pumper, a Tube drive, an Amp, a Fuzz, a Crusher, a Distortion, a Gate, a Tremolo, or one of the six test 73 effects. Above the **Master** volume are eight places for effects of the whole song, **Master 1** to **Master 8**, and a Maximizer can stand there or in a four-track strip, but not in FX 1 to FX 8. Each four-track strip has four places for effects of its four tracks together, including a Maximizer. The rack buttons **FX 1-8**, **Master**, **1-4**, **5-8**, **9-12** and **13-16** at the left end of the effects row choose which rack is shown; a click on **1-4**, **5-8**, **9-12**, **13-16** or **Master** above the columns, on a column heading or a free part of a column, the **FX 1** to **FX 8** buttons at the left of the tracks, or a used place above **Master** or above four tracks chooses it too. In **FX 1** to **FX 8** each place at the left of the sends is a button: a plus opens the list of effects, and an effect shows its pedal. The routing box in the row above the pedals chooses **Insert** or **Send to Master**, **Send to 1-4**, **Send to 5-8**, **Send to 9-12**, **Send to 13-16**, or **Send to FX N** with another effect on Send, for every effect in **FX 1** to **FX 8**. Only another effect on Send can be its destination. On Insert the tracks go through it in place order; on Send the tracks stay whole and a copy goes through it, and its result goes to its destination. A circle or the effect itself cannot be chosen, and a grey choice says why. The route moves with its effect within **FX 1** to **FX 8**, returns to **Master** when it leaves or is taken out, a preset does not hold it, and it is not in an automation note. While a large view is open, a click on the name of its effect at the left, such as **13-16 FX 4**, shows its pedal. While an effect is dragged, the place among the pedals that takes it says both names where there is room. A delay has **Left** and **Right** times from ¼ to 16 steps, **Ping-pong**, **Repeats**, **High cut**, **Tape**, **Duck** and **Volume**; with **Ping-pong** each echo jumps to the other side, the first on the left after **Left**, and off each side has echoes of its own; **Tape** makes the echoes wobble and get rounder with each echo; **Duck** makes them step back while somebody plays into the delay and come up in the gaps; its pedal is wider. **Left**, **Right** and **Ping-pong** go into automation and change on the step; **Tape** and **Duck** slide with Glide. Its tube opens a large view of the echoes on 32 steps, with points for **Left**, **Right**, **Repeats** and **Volume**; while the song plays, each light in the tube comes on when its echo is heard, and after **Stop** they go on until the last has gone out, then all shine again. A reverb has **Length**, **Gap** (with **Sync**), **Low cut**, **High cut**, **Shimmer**, **Duck**, **Freeze** and **Volume**; its dial opens a large view of the water, with points for **Gap**, **Volume** and **Length**. Both large views open in every rack that holds them. A filter has **Low**, **Band** or **High**, **24 dB**, **Cutoff**, **Resonance**, **Gain** from 0 to +24 dB in half decibels, usual +2.5 dB, **Wobble** from -100 to 100% with **Sine**, **Ramp**, **Square** and **Random**, **Sync**, **Speed** from ¼ to 128 steps or 0.05 to 20 Hz, **Follow** from -100 to 100% and **Sidechain** from Off to Track 16; a preset leaves **Sidechain** as it is. A double click returns **Gain** to 0 dB; each of its seven presets has its own **Gain**. Its screen opens a large view with the curve, a draggable point and the tones behind it; the curve shows the filter without **Gain** and moves live with **Wobble** and **Follow**, and the grey shape behind it shows what comes out. While the song plays its small screen shows the sound behind the curve. An EQ has five bands, each with **Type**, **Freq**, **Gain** from -18 to +18 dB, **Q**, **Slope** or **Shift**, the **Stereo**, **Middle** or **Sides** part, and a **Threshold** from -60 to 0 dB or **Off** for its Shelf or Bell types; every band can be **Off**, **Bell**, **Low pass**, **High pass**, **Band pass**, **Low shelf** or **High shelf**. **Slope** is 12, 24, 36 or 48 dB per octave for the three passes, with a **Band pass** on each side, and **Shift** is -100 to 100% for the two shelves; **Q** lifts the edge equally at every **Slope**, and more **Gain** makes the hill or valley larger. **Off** keeps the band's settings and changes nothing. The pedal's seven sliders are **Band**, **Type**, **Freq**, **Gain**, **Q**, **Slope** or **Shift**, and **Threshold**, with **Solo**, **Stereo**, **Middle** and **Sides** keys; **Band** only chooses which band is shown and is not an automation setting, and **Solo** is live only. A band with a **Threshold** rests at 0 dB and moves toward its **Gain** only while its tones are louder than **Threshold**; the orange curve moves live against a fainter target line, and **M** or **S** badges mark **Middle** or **Sides** bands in the large view. Its small screen has a point for each band: a click chooses the band, a drag changes **Freq** and **Gain**, a right drag or the wheel changes **Q**, and a double-click sets gain to 0 dB; an **Off** band has a faint point and an armed automation note takes the change. While the EQ is off, its screen is dark and has no points. **Edit** or the frog opens a spectrum above the pedals that shows the curve, draggable points and the tones behind it; a click on the small screen does not open it. A band that is **Off** has a faint point there, and a press on it shows the band. A drag with the right button sideways changes **Q** too, and while the song plays the small screen shows the sound below the curve and the frog opens its mouth on loud beats. The arrow keys work on the sliders and in the large view, not on the small screen. A drag that begins on the lit small screen or on the frog does not pick up the pedal. A compressor has **Threshold**, **Ratio**, **Attack**, **Release**, **Gain**, **Mix**, **Sidechain**, **Bass cut** and **Auto Gain**. **Mix** blends the squashed sound with the sound as it came in, and **Sidechain** chooses the track that decides, from **Track 1** to **Track 16**, also when it is muted; with **Off**, what goes through decides. **Bass cut** filters lows out of what the compressor listens to while leaving the audio itself untouched. **Auto Gain** adds fixed makeup gain from **Threshold** and **Ratio** before **Mix**, while manual **Gain** stays active as trim on top. A preset keeps **Mix**, **Bass cut** and **Auto Gain** and never changes **Sidechain**, and automation notes can change all four: **Mix** and **Bass cut** slide with Glide and **Sidechain** and **Auto Gain** change on the step. A Pumper has **Depth**, **Speed** (from ¼ to 16 steps with **Sync** on, with ⅓, ½, ⅔, ¾, 1⅓, 1½ and 2⅔ among them, or in hertz with **Sync** off), **Attack**, **Hold**, **Release**, **Shape**, **Shift**, **Sidechain** and **Bass only**; it dips tracks in time with the song while the song plays, and with **Sidechain** each note of the chosen track starts a dip, also when muted and while the song stands still, while **Bass only** dips only tones below its frequency from 60 to 500 Hz. Its dial drags in a straight line, and its screen keeps its picture after Stop. Its screen shows the pump view first: the line of how much sound gets through, the beat marks, the sound bright where it is heard and faint where it is pumped, and a small box riding on the line while the song plays; **Shift** moves the dip away from the beat, or against the note in a Sidechain. At the right of the screen the chosen track stands below a small drum, which flashes with its notes, and the frequency below a small curve; a click on either chooses its key and a double-click switches it off. The key **View**, where **On** was, goes through the pump view, a spectrum and the frogs, and back, and is remembered for all Pumpers on this computer. The spectrum shows the sound that comes out of the pedal, low tones at the left and high tones at the right, as bars that jump and fall with floating dots, except with less movement; with **Bass only**, only the bars at the left dip. In the frogs view they jump with the beat. The pedal is wider. With **Sidechain** and **Bass only**, both go into automation and change on the step without Glide; a preset leaves **Sidechain** as it is and includes **Bass only**. The blue rings glow with the beat, evenly above 180 beats a minute or when the computer asks for less movement. A click on its dial switches the effect on and off, as **On** does: on, the dial stands out with its ring lit; off, it is pushed in, its ring is dark, and dragging does nothing. Double-clicking a key or its number at the top right brings back that setting's start value; for **Sidechain** and **Bass only**, that is Off; a double click on the dial does not. A Tube drive has **Drive**, **Tone** and **Volume** from -12 to +24 dB, and while the song plays its three engine flaps open with each hit; after **Stop**, the flaps go on until its sound has ended. An **Amp** has **Gain**, **Bass**, **Mid**, **Sweet spot** from 150 Hz to 4 kHz, **Treble** and **Volume** from -12 to +24 dB, a flick lever, a green lamp and a screen showing the chosen one of eight models (**British crunch**, **Acoustic**, **American clean**, **American tweed**, **British chime**, **Metal**, **Bass**, **Tiny radio**) with a picker; in **Acoustic**, **Gain** stays clean and evens out loud and quiet notes. Its eight built-in presets, one for each model, are **Crunch**, **Acoustic**, **American clean**, **Tweed**, **Chime**, **Metal**, **Deep bass** and **Tiny radio**, **Model** can be automated, and on Insert in FX 1 to FX 8 each track has an amp of its own. A **Fuzz** has **Drive**, **Fuzz** and **Tone** from 0 to 100%, and **Volume** from -12 to +24 dB; it starts at Drive 60%, Fuzz 0%, Tone 50% and Volume 0.0 dB, and its eight presets are **Thick**, **A little**, **Endless**, **Heavy**, **Bright**, **Rough**, **Torn** and **All the way**. It is the pedal **16-Bit Master** (Fuzz), whose screen shines while it is on; it is thick with its lows still there, and each note sings on. Drive makes it thicker and holds a note longer, Fuzz goes from smooth to torn, and Tone goes from dark to bright, with quieter mids halfway. Older songs with the Fuzz sound different: a quiet track comes out louder than before, and one with its fader all the way up a little quieter. A **Crusher** has **Bits** 1 to 16, **Rate** 1 to 48 kHz, **Jitter**, **Tone**, **Clean bass** from Off to 60 to 500 Hz and **Volume** from -12 to +24 dB; its pedal **8-Bit Hero** has a screen that gets as coarse as the sound, and it has seven presets alongside **Usual**. A Gate has **Threshold**, **Attack**, **Hold**, **Release**, **Range** from 1 to 60 dB or Full and **Sidechain** from Off to Track 16, with the pedal **The Black** whose doors show how far it is open and stay slightly open when **Range** is not Full; a preset keeps **Range** and never changes **Sidechain**. A **Tremolo** has **Speed** (from ¼ to 16 steps with **Sync** on, with ⅓, ½, ⅔, ¾, 1⅓, 1½ and 2⅔ among them, or 0.5 to 20 Hz with **Sync** off), **Depth** 0 to 100%, **Shape** 0 to 100%, and **Stereo** 0 to 100%; it swings evenly and is loud on the beat, and works while the song stands still too; its pedal **Milkshake** has a neon tube that is lit while the effect is on and glows with the wave while the song plays, and a screen with the two sides as pink and light blue waves. A **Distortion** is **The Wizard**, a 672-unit pinball pedal with **Gain**, **Bass**, **Treble**, **Scoop**, **Sweet spot**, **Magic**, **Roll**/**Shoot**, **Sync**, **Speed** and **Volume**, and seven built-in presets (**Crunch**, **Scooped wall**, **Mid bite**, **Clean phaser**, **Talking dirt**, **Pinball lead** and **Wild wizard**). **Gain** at 0% with **Magic** above 0% is a clean phaser; **Shoot** launches a deterministic pinball bounce on each grid note across **FX 1** to **FX 8**, four-track strips and **Master**, and its red, blue and yellow bumpers flash on hits unless the computer asks for less movement. A Maximizer has **Loudness**, **Ceiling** and **Release**; its pedal **Chick** has a yellow gauge with a line every 2 dB, and its needle shows how much of the peaks it holds back at this moment. Each has a button **On** and a button to take it out. **FX 1** to **FX 8**, the places of **Master**, and the four places of each four tracks are described in [later-features.md](later-features.md). Filters, EQs, compressors, Tube drives, Amps, Fuzzes, Crushers, Pumpers, Tremolos and Gates work on whole tracks: the amount of a track at one of them on Insert is how much of it goes through it, with 100% only through the effect and 50% half through and half unchanged. Every effect in FX 1 to FX 8 stands on Insert or Send. On Insert the effects work one after another in place order for each track; a delay or reverb on Insert keeps its echoes or reverb per track. On Send the tracks stay whole and copies go through the effect to Master, four tracks or another effect on Send. What a track sends to an effect on Send does not go through the effects of its four tracks unless that Send effect is routed to those four tracks; the four-track effects work after the effects on Insert and before the four-track fader. The volume, **MUTE** and **SOLO** of four tracks come after their effects, then the whole song goes through the eight places of **Master**, from Master 1 down to Master 8, before the **Master** volume and the limiter. The metronome goes through none of them. Each **Maximizer** in a place on **Master** or on four tracks makes the whole song's playback 3 ms late, including keys played by hand; an export is not late. An effect that is off takes nothing in, in exports too, and what it holds rings out; a filter is gone at once. It keeps its settings and sends. What a track sends to an effect, the volume, MUTE, SOLO and effects of four tracks, and the sliders, switches, Delay, Pumper and Tremolo settings, filter **Gain** and new filter settings, reverb **Shimmer**, **Duck** and **Freeze**, gate **Range** and **Sidechain**, amp **Sweet spot** and **Model**, crusher settings, EQ bands, band types, **Slope**, **Shift**, **Threshold**, **Stereo**, **Middle** and **Sides**, EQ points on the small screen, **Mix**, **Sidechain**, **Bass cut** and **Auto Gain** of **Shark Bite** (Compressor), and settings of effects on **Master** can go into an armed automation note; **Band** of an EQ is only a choice of which band the pedal shows and does not go into a note, and **Solo** is live only. Adding, removing or moving an effect is refused while a note is armed. The list says why a change may do nothing just now, such as "no Filter in FX 3 now", "only with Shelf or Bell", "only with a Pass", "only with a Shelf", "not while Type is Off", "only with Sync on" or "only with Sync off". | First version |
| Effects in export | WAV and MP3 files include the faders, **MUTE** and **SOLO** of tracks and of four tracks together, the effects of four tracks together, the effects in **FX 1** to **FX 8** and on **Master**, and wait until the last echo and reverb are over, for 10 seconds at most. An exported file has no delay from a **Maximizer**. After a WAV or MP3 export, the completion dialog shows the file's whole-song integrated loudness in **LUFS** and sample peak in **dBFS**. | First version |

Changes in the mixer and to instruments can be undone. One turn of a knob or fader is one change, [except during live recording](#undo).

**A loud song is not an error.** The limiter holds it at -1 dBFS, in playback and in the file alike, and no message appears. Export has its own check for samples above 0 dBFS, which no song can trigger through the mixer. It is only a safety net against a fault after the limiter. The two need separate tests:

| Test | How | Passes when |
|---|---|---|
| Limiter | Play 16 loud tracks at 100% through the mixer | The loudest sample is at or below -1 dBFS, and export shows no warning |
| Limiter delay | Export a loop with a click on step 1 and on the last step | Both clicks are at the exact sample, and the length is exact |
| Export safety net | Put a signal above 0 dBFS in **after** the limiter | The file is turned down and the warning appears |

### When the computer cannot keep up

Each short block of sound has to be ready before the one before it has played. A slow computer, a small buffer, a very full song or another program can make that too tight, and then the sound has gaps. A few words at the top left of the page say so, so that nobody has to wonder about crackling sound.

| Topic | What ours does | When |
|---|---|---|
| Close to the limit | "Sound at 75% of the limit". The whole sentence is: "Sound is at 75% of what this computer can do." The number is the real one: the time that the blocks of the last second took, as a share of the time they play. The line comes when that is 60% or more for two seconds, and goes when it has been below 50% for two seconds. The number shown stays at the last one that was 50% or more. | First version |
| Dropping out | "Sound is dropping out". The whole sentence is: "Sound is dropping out. Try a larger buffer in Settings, or use fewer notes at once." The line comes with the third dropout in five seconds, if the number above is 50% or more. It goes five seconds after the last dropout. | First version |
| What it does not do | It stops no sound, takes nothing away and changes no setting. It does not say that the song is at fault, because another program can cause the same. | First version |
| No sound at all | "No sound". The whole sentence says what is wrong with the sound device. | First version |
| Where | At the top left, [in place of the song's name](#the-page), in few words. The whole sentence is its tooltip, and stands in the Sound section of Settings. No panel covers it, and it never moves or covers a control. | First version |
| Screen readers | They can read the whole sentence at any time. They hear each one once when it appears, and again only after a minute without trouble. | First version |

---

# Possible bugs

iOS updates broke some features and they were never fixed. These items looked broken, missing or inconsistent. None should be copied into our app before they are settled. That includes how export behaves now.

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
| **B9** | We pressed Import in the SONG window and the app crashed. macOS logged it as a crash. Seen once, and deliberately not repeated. | Import should bring in HSQ songs (Read, [App Store page][as]). The manual does not explain song import. | Cannot tell. Running an iPad app on a Mac may be the cause, or our background press. We cannot say that it also fails on an iPad. |
| **B10** | The SONG window offers only MIDI and WAV export. There is no button for the app's own HSQ project file. | An HSQ choice next to WAV and MIDI. The [manual, p. 53][m53] and the [App Store page][as] both list it. | Unlikely. The other two buttons are there and work. |
| **B11** | WAV export ignores the master VOLUME knob. Files made with it at minimum and at maximum were equally loud. | A file as loud as the song sounds in the app. The [manual, p. 41][m41] calls it the volume of the master output and does not mention export. | Unlikely. The other mixer settings did change the file. It may be the design, so that a quiet listening level does not spoil the export. |

# Could not confirm

- What MORE really does. It did not open for a hand click either, and the two accounts of it differ: the manual lists four commands, while another memory of it is editing toggles. We also cannot say whether rotate wraps separately on each track, or whether MORE works on an iPad.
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
- There may be a setting for a hard cut or a tail at the end of an export. One was remembered. We saw none in the installed version 3.1, and every WAV we made was cut hard. The manual does not mention one. We did not look with Selection chosen.
- What SLOW does to an export.
- Exporting only part of a song, or copying audio to other apps. Only full-song WAV and MIDI were tried.
- Whether anything differs on a real iPad.

# Open questions

**Is it broken, or is it meant to be like that?**

1. On your iPad, what is under MORE below the grid? The manual lists four commands: Set instrument, Rotate left, Rotate right and Bounce selection. You remember editing toggles. For us it does not open at all on a Mac. Ours will have both the toggles and the buttons, so this is only to check that we have not missed anything. Does the GROUP button at the top do anything for you?
2. When you record live and tap a key very quickly, does the note keep ringing until the next one? Did it always do that?
3. What does the GLISS button next to POLY do for you? There is another GLISS by the velocity slider, and that one works.
4. Can you select notes by dragging left or up? For us it only works dragging right and down.
5. If you stop and then press rewind, does the clock go back to zero? For us it keeps the old time until you press play.
6. Which kinds of export are broken for you, and which ones matter to you? We see only MIDI and WAV, with no MP3 and no project file. Where were those two? Full-song WAV files came out right for us, except that the last sound is cut off at the end. You remember a setting for a hard cut or a tail. Where was it? We did not find it.
7. When you export MIDI, are shortened patterns and gliding notes wrong for you too?
8. After you export, does the SONG window get stuck on the Share page? Does the Import button work for you? For us the app crashed when we pressed it, but we were running it on a Mac.
9. Which other features on the main screen used to work and no longer do?

**How does it behave with real fingers?**

10. When you record a chord, which rows do the notes land on? What happens if you start on the bottom row?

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
