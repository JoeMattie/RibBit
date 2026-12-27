# Screen and controls

This reference describes every area of the RibBit window and the controls that are not covered on a task page. For the steps to edit notes, arrange patterns, mix, or change a sound, follow the task links.

## Main window

The main window holds everything on one page.

| Area | Contents |
| --- | --- |
| Top left | The RibBit logo, the song title, a dot for unsaved changes, and **Song** and **Save**. The logo is not a button. |
| Top | The **Pattern Grid** with four rows of patterns, and its buttons at the right. |
| Middle | The **Note Grid** with 16 tracks and 32 steps of the chosen column. |
| Under the **Note Grid** | The two rows of controls, with the **Mixer** button at the right end. |
| Bottom left | The four-row button grid. |
| Bottom right | The Synth strip with the instrument row, and under it the piano or the **Keytar** rows. |

The **Pattern Grid** slots are as big as **Note Grid** slots in a window of any size. The buttons beside the **Pattern Grid** are taller, and the **Note Grid** is slightly less tall to make room. A long song opens with 18 whole numbered columns and part of the next column at the right edge. Scroll the **Pattern Grid** with its arrow buttons, the mouse wheel, or a finger. See [Copy and arrange patterns](patterns.md#scroll-the-pattern-grid) for how it follows the song.

Three solid black lines fill the gaps after tracks 4, 8, and 12 in the **Note Grid**, between the four rows of patterns, from the track numbers to the last step. A click on one counts for the track above it.

The smallest window is 960 by 600. It can be smaller on a screen without room for that size, or if it opened on one. The song name is not cut off at the bottom there. On Windows, the title bar stays on screen when you pull an upper corner to make the window larger.

The RibBit logo at the top left is a little larger and has thin gaps between its squares. The title bar shows the version, such as "RibBit 0.1.0-test.48". **Sound settings** and **About** are behind **Options**.

## Two rows of controls

The control rows are under the **Note Grid**. The **Mixer** button at the right end is as tall as both rows.

| Row | Controls from left to right |
| --- | --- |
| Upper row | **To start**, **Play** (changes to **Stop** while playing), **Loop**, **Undo**, **Redo**, **Velocity**, **Glide**, **Tempo**, **Volume** |
| Lower row | **Cut**, **Copy**, **Paste**, **Shuffle %**, **Slower**, **Faster**, **Track**, **All**, **Drag: Move** or **Drag: Copy**, **Options** |

**Play** is directly after **To start** and changes to **Stop** while the song plays. **Undo** and **Redo** are directly to the right of **Loop**. **Play**, **Undo**, and **Redo** work while the **Mixer**, Synth panel, **Sound settings**, or **About** is open. The first row of the button grid stands beside the lower row and works while the **Mixer** is open.

**Volume** is between **Tempo** and **Mixer**. It is the volume of the whole song, the same as **Master** in the **Mixer**. Both always show the same number and move together. One **Undo** brings back exactly the volume from before. See [Mix tracks](mixing.md#set-the-master-volume).

A message over the controls, such as the message after most saves, ends at **Glide** when its text fits on one line, so **Tempo** stays readable and can be changed at once. A longer message covers **Tempo** for a few seconds, such as after a save with a song name from about 32 letters on. **Volume** is never covered. Click the message to dismiss it.

## Button grid

The button grid is at the bottom left. Its buttons are 60 by 52 units in the layout and grow with the window.

| Row | 1 | 2 | 3 | 4 | 5 |
| --- | --- | --- | --- | --- | --- |
| 1 | **Clear** | **Clone** | **Clone →** | **Step** left | **Step** right |
| 2 | **Rotate** left | **Rotate** right | **Select** | **Break** | **Stop note** |
| 3 | +1 | +2 | +3 | +5 | +12 |
| 4 | -1 | -2 | -3 | -5 | -12 |

Some buttons show short labels because the full name is too long. Screen readers and tooltips use the full names:

| Short label | Full name |
| --- | --- |
| **Clone** | Clone notes |
| **Clone →** | Clone notes to the right |
| **Step** left, **Step** right | Step back, Step forward |
| **Rotate** left, **Rotate** right | Rotate left, Rotate right |
| **Select** | Select between two slots |
| **Break** | Pattern break |
| The ten pitch buttons | Transpose up or down by a semitone, 2, 3, 5, or an octave |

The first row of the button grid stays in reach while the **Mixer** is open. The Synth panel, **Sound settings**, and **About** cover all four rows. **Clear** has a red X and outline. See [Write and edit notes](write-notes.md) and [Move, copy, and change notes](copy-notes.md) for what the buttons do.

## Options

Click **Options** at the right end of the lower control row to open its switches. The switches are remembered and stay open while you press several. **Options** again, Escape, or a click beside them closes them, and that click does nothing else. **Sound settings** and **About** close the switches and open their panel.

| Switch | Default | When on |
| --- | --- | --- |
| **Auto step** | Off | Moves the cursor one step right after each note or stop you enter, wrapping on the same track. |
| **Gaps erase** | On | Empty slots in a pasted block erase the notes underneath. Off leaves them alone. |
| **From start** | On | **Play** starts at step 1 of the pattern on screen. Off carries on from where it stopped. |
| **Hear tap** | On | Clicking a note in the **Note Grid** hears it for as long as you hold the slot. Off is silent. |
| **Hear step** | On | **Step** hears every note on the step that it moves to. |
| **Tap instr.** | On | Clicking a note switches to that note's instrument. |
| **Vel. to all** | Off | The **Velocity** slider changes every selected note. Off changes only the note at the cursor. |
| **Tap jumps** | Off | Clicking a slot in the **Note Grid** during playback makes playback jump to that step of the pattern on screen. |
| **Keytar** | Off | Two rows of keys replace the piano. |

The **Playhead** button cycles through **Playhead: line**, **Playhead: box**, and **Playhead: dash above**. The line is the default. The app remembers the choice. See [Play and loop a song](playback.md#choose-the-playhead-style).

## Mixer

The **Mixer** button at the right end of the two control rows opens the **Mixer** panel. It has one volume fader for each of the 16 tracks and one for **Master**, with **MUTE** and **SOLO** beside each track fader under its number. The song and all 16 tracks stay in view above it. The button is lit while the **Mixer** is open, and a second press closes it. See [Mix tracks](mixing.md).

## Synth panel

The Synth panel opens over the lower part of the page, under the 16 tracks. The title row shows the instrument number and name, the arrows to move between instruments, **Save as**, **Drum**, and **Hold to hear**. The sound list opens from the sound name. The panel keeps the notes visible above it.

Each instrument holds a sound. The built-in presets are **New Sound**, **Square Lead**, **Thin Lead**, **Slide Lead**, **Round Bass**, **Buzz Bass**, **Wobble Bass**, **Pluck**, **Toy Bell**, **Small Organ**, **Slow Choir**, **Major Pad**, **Minor Pad**, **Arcade Major**, **Arcade Minor**, **Laser**, **Kick**, **Snare**, **Hat**, **Clap**, and **Cymbal**. Your own presets appear in a separate shelf.

The wave choices are **Sine**, **Triangle**, **Stair Triangle**, **Saw**, **Stair Saw**, **Pulse**, **Bump**, **Organ**, **Chime**, **Voice**, **Tear**, **Metal**, **Crunch**, **Hiss**, and **Clap**. On `main`, a display beside the waves shows one cycle of the chosen wave at its **Width**, and the wave list scrolls with ten waves in view. In test 48 there is no display, and only the **Pulse** button picture follows **Width**.

### Synth controls

A double click or double tap returns a control to its default. Drag, turn the wheel, use the arrow keys, or click the value to type a number. Values shown here are the defaults for **New Sound**.

| Group | Control | Range or choices | Default |
| --- | --- | --- | --- |
| Wave | **Wave** | 15 waves above | **Pulse** |
| Sound | **Tune** | -36 to +36 semitones | 0 |
| Sound | **Fine** | -100 to +100 hundredths of a semitone, shown as `ct` | 0 |
| Sound | **Sub** | 0 to 100% | 0% |
| Sound | **Sub octave** | 1 or 2 octaves below | 1 |
| Sound | **Glide** | 0.25 to 16 steps | 1 step |
| Sound | **Width** | 5 to 50%, with stops at whole percents and 6.25 and 12.5%. Grey for **Hiss** and **Clap**. | 50% |
| Filter | **Type** | Low, Band, High | Low |
| Filter | **Cutoff** | 20 Hz to 18 kHz | 18 kHz |
| Filter | **Resonance** | 0 to 100% | 0% |
| Sweep | **To pitch** | -48 to +48 semitones | 0 |
| Sweep | **To cutoff** | -8 to +8 octaves | 0 |
| Sweep | **Time** | 10 ms to 10 s | 200 ms |
| Envelope | **Attack** | 1 ms to 5 s | 1 ms |
| Envelope | **Decay** | 10 ms to 10 s | 300 ms |
| Envelope | **Sustain** | 0 to 100% | 100% |
| Envelope | **Release** | 10 ms to 10 s | 50 ms |
| Envelope | **Length sync** | Off, On | Off |
| Envelope | **Length** with sync off | 10 ms to 10 s, then Off | Off |
| Envelope | **Length** with sync on | 0.1 to 2 steps in tenths, then 3, 4, 6, 8, 12, 16, 32 steps, then Off | Off |
| Chord | **Chord** | Off, Fifth, Major, Minor, Sus 2, Sus 4, Diminished, 7th, Major 7, Minor 7 | Off |
| LFO | **Shape** | Sine, Ramp, Square, Random | Sine |
| LFO | **Sync** | Off, On | Off |
| LFO | **Speed** with sync off | 0.05 to 20 Hz | 5 Hz |
| LFO | **Speed** with sync on | 32, 16, 12, 8, 6, 4, 3, 2⅔, 2, 1⅓, 1, ½ steps | 4 steps |
| LFO | **Target** | Pitch, Cutoff, Volume, Pan | Pitch |
| LFO | **Amount** | -100 to +100% | 0% |
| Output | **Roll** | Off, or 1, 2, 3, 4, 6, 8 notes per step | Off |
| Output | **Volume** | Silent to +6 dB | 0 dB |
| Output | **Pan** | 100% left to 100% right | Centre |
| Title row | **Drum** | Off, On | Off |

The **Drum** mark changes no sound. It makes the transpose buttons leave notes of this instrument alone. **Hold to hear** plays the sound while you press it. **Save as** keeps the sound as a `.bit` preset of your own. See [Choose and shape a sound](sounds.md).

## Sound settings and About

**Sound settings** is behind **Options**. It chooses the sound device and buffer, and shows the device, the buffer, the delay, and how many times the sound dropped out.

- If the sound keeps dropping out under a heavy load, **Sound settings** suggests a larger buffer or fewer notes at once. RibBit stops nothing and changes no setting.
- Its last line shows what a MIDI keyboard sent last, if one is connected, such as "Last from Keyboard A: knob 74, value 53 (channel 12)". It leaves out the clock.
- On `main`, a field beside **Buffer** names every MIDI keyboard RibBit hears, including one it cannot use and one that was unplugged. This field is not in test 48.
- Changing the sound device or buffer while the song plays does not click, and closing the app does not click. A sound device with a delay of more than 0.2 seconds, such as some wireless headphones, can still cut sound when you change the device or buffer or close the app.

When there is no sound, or the computer is close to its limit or cannot keep up, the top left shows a status in place of the song name.

| Status | Meaning |
| --- | --- |
| "Sound is at 75% of what this computer can do." | The load was 60% or more for two seconds. It clears after the load has been below 50% for two seconds. The number is the real load from the last second. |
| "Sound is dropping out. Try a larger buffer in Sound settings, or use fewer notes at once." | After repeated dropouts under load. It clears five seconds after the last dropout. |
| "No sound" | The message names what is wrong with the sound device. |

**Sound settings** shows the full status and warning too. See [Set up sound and MIDI keyboards](sound-and-midi.md).

**About** is behind **Options**. It shows the RibBit logo, the version, the commit, and the licences. The title bar of the window shows the version too.

## Colours and look

What is on or chosen is RibBit green, the green of the frog. This includes lit switches and buttons, sliders, the frame of the chosen pattern, the selection, and the frame of the chosen slot. In the song, only what is selected has a green frame. The triangle and outline of **Play** are RibBit green. The X and outline of **Clear** are red. While the song plays, **Play** is lit and shows the square of **Stop** with a grey outline like every lit button. A button that cannot be pressed has a grey sign and grey outline.

Exceptions are lit **MUTE** (grey), **SOLO** (yellow), the grey bar over columns chosen with **GROUP**, and the number of the chosen instrument, which uses that instrument's colour. A selection box is red while you draw it and green when you release it. On `main`, the frame around a slot flashes red for a moment after **Backspace**, **Delete**, or **Clear** erases something. Test 48 has no Backspace erase-left command and no red flash.

A note's fill shows its pitch, its border shows its instrument, and its height shows its velocity. Each of the 99 instruments has a colour of its own. The fill is the same with every instrument. Low notes are dark and high notes are light in steps of two octaves, and neighbouring notes have different hues. Each note name has two hues of its own: C is green or purple. Notes and stops look like small raised keys, with a flat face, shading on the border, and a thick lower edge. Stops are always grey. The selected slot has a plain outline around the slots it selects. See [Notes, stops, and tails](notes-and-sound.md) for tails, chips, and ringing behaviour.

The **SONG** window and file rules are in [Song window and files](song-window.md). The test 48 differences and older changes are in [Version notes](version-notes.md).

[Back to the RibBit manual](../manual.md)
