---
type: reference
title: Screen and controls
tags: [controls, mixer]
---

# Screen and controls

This reference describes every area of the RibBit window and the controls that are not covered on a task page. For the steps to edit notes, arrange patterns, mix, or change a sound, follow the task links.

## Main window

The **Switch grid focus** button stays the same size at the left edge. Its outline and arrow are green for the Pattern Grid and red for the Note Grid. Both grids keep their selections. The button sends the four rounded arrows and editing commands to the other grid. Browsing pattern rows preserves the note cursor and instrument.

| Area | Controls |
| --- | --- |
| Top left | Song title above **Song**, **X**, and **Y** (with unsaved dots), and the RibBit logo below. The logo shows the version. Hover over it for the [Hotkey Hover Guide](shortcuts.md#editing-and-playback-hotkeys) and the Help hint. Temporary notices cover only the logo so the buttons stay usable. |
| Top centre | The Pattern Grid has four rows, A to D. Empty cells in a partial column at the right edge indicate more room to scroll. |
| Top right | **Group**, **Play**, **Loop**, **Follow**, and **WRITE** sit beside the direction pad. **Follow** looks like **Loop**. The wider **Playback Volume** sits below the first three buttons. **Undo** sits below **Follow** and **Redo** below **WRITE**. |
| Middle | The Note Grid has 32 steps and 16 tracks. A track number chooses where to write. |
| Right end of the editing bar | **Options** sits beside the green outline around **Automation**, **RACK**, and **Mixer**. Tab and screen readers reach **Automation**, **RACK**, then **Mixer**. **Mixer** toggles the faders. |
| Bottom | Four equal playing columns on the left: transpose buttons in columns 1 and 2, **Stop note**, **Break**, **Auto Step**, and **Metro** in column 3, and **Set Notes**, **Pads**, **Computer Keys**, and **Keytar** in column 4. Turn **Pads** and **Keytar** off for Piano. |

Three solid black lines fill the gaps after tracks 4, 8, and 12 in the **Note Grid**, between the four rows of patterns, from the track numbers to the last step. A click on one counts for the track above it.

The smallest window is 960 by 600. It can be smaller on a screen without room for that size, or if it opened on one. The song name is not cut off at the bottom there. On Windows, the title bar stays on screen when you pull an upper corner to make the window larger.

## Editing bar

The context bar between the grids has more room for editing commands now that **WRITE** sits in the top row. Both grid toolbars show a red **Delete** button in place of **Clear**. When unavailable commands disappear, the remaining editing buttons expand evenly to fill the space with wider click targets while keeping their order. Navigation stays fixed. Selecting content or using **Undo** brings available commands back.

The Pattern Grid uses matching icons for **New**, **Clone**, **Repeat**, **Copy**, **Paste clone**, and **Paste repeat**. Both paste buttons show a clipboard. Check the label to distinguish [independent copies from linked repeats](patterns.md#copy-a-group-of-columns).

**WRITE** stays visible with the **FX Shelf** open. **Automation**, **RACK**, and **Mixer** switch independently inside the green outline. Two stacked green and red units mark **RACK**.

**Piano**, **Instrument Edit**, and **FX Shelf** sit beside the instrument strip below the notes. The lower row has the same green outline. The **FX Shelf** frog gains a red border and a red tongue when selected. A green musical note with two red waves between **Piano** and the frog opens **Instrument Edit** and keeps its screen reader name and selection border. **Options** opens directly below its button over part of the Note Grid. The playback controls stay at the top right.

- In both grids, **Select** beside **All** marks two corners with a white box that turns green on the second press. The direction pad moves the cursor or extends the box.
- **Rotate** appears for editable selections spanning multiple steps. With **Rotate** on, use left or right on the direction pad, the mouse wheel, or a horizontal right-drag inside the selection to cycle steps. Left-drag to select the next box without turning **Rotate** off.
- **Copy** and **Paste** appear when available. **Wrap** beside **Paste** continues past step 32 at step 1.
- In the Pattern Grid, **Clone** creates an independent pattern. **Repeat** shares the pattern number.
- Tap **Tempo**, **Shuffle**, or a selected note’s **Velocity** or [**Offset**](write-notes.md#delay-a-note) to leave a slider open. Its buttons change the value one step at a time.
- Drag up to increase the value or down to decrease it. A temporary vertical slider appears. Release to keep the change or press Escape to restore the previous value. A sideways drag shows a temporary horizontal slider. On touchscreens, [close Tempo before you adjust Shuffle](playback.md#change-tempo-and-shuffle).
- [**Graph**](automation.md#edit-automation-points) in the Automation Grid shows one colored line per automated control. The graph stays open when you switch grids.
- **Automation** turns the pattern over. Select an empty Automation cell and click **New** between the grids to add an event, and use **WRITE** beside **Follow** to record control changes. See [Record a control change](automation.md#record-a-control-change).

![After Cut, the cursor is on step 2. Paste and Wrap appear between Cut and All.](../images/paste-wrap.png)

## Options

**Options** opens directly below its button over part of the Note Grid. The drawer protects the notes it covers. Escape closes it.

| Switch | Default | When on |
| --- | --- | --- |
| **Auto step** | Off | Moves the cursor one step right after each note or stop you enter, wrapping on the same track. |
| **Gaps erase** | On | Empty slots in a pasted block erase the notes underneath. Off leaves them alone. |
| **From start** | On | **Play** starts at step 1 of the pattern on screen. Off carries on from where it stopped. |
| **Hear tap** | On | Clicking a note in the **Note Grid** hears it for as long as you hold the slot. Off is silent. |
| **Hear step** | On | **Step** hears every note on the step that it moves to. |
| **Tap instr.** | On | Clicking a note switches to that note's instrument. |
| **Vel. to all** | Off | **Velocity** and **Offset** each change every selected note, and the pitches of an arp note change every selected arp note. Off changes only the note at the cursor. |
| **Tap jumps** | Off | Clicking a slot in the **Note Grid** during playback makes playback jump to that step of the pattern on screen. |
| **Keytar** | Off | Two rows of keys replace the piano. When you switch **Keytar** through macOS Accessibility, the instrument strip and **Options** show the same state. The keyboard layout and the notes you play change together. |
| **Rec. wipes** | Off | Recording live deletes the old notes on the rows that you play as the song reaches them. One **Undo** brings them back. See [Record over old notes with Rec. wipes](recording.md#record-over-old-notes-with-rec-wipes). |

The **Playhead** button cycles through **Playhead: line**, **Playhead: box**, and **Playhead: dash above**. The line is the default. The app remembers the choice. See [Play and loop a song](playback.md#choose-the-playhead-style).

![Options open over the upper right of the Note Grid with Settings, About, and Help along the bottom.](../images/options.png)

The last row holds **Instrument Track Lock Mode**, **Settings**, **About**, and **Help**. **Instrument Track Lock Mode** is a switch that belongs to the song. When it is on, each track plays its own instrument: track 1 plays instrument 1, track 2 plays instrument 2, and so on up to track 16. A note or pattern moved to another track plays that track's instrument. Switching it on asks first and says how many notes will change their instruments; **Switch on** continues and **Cancel** leaves the song alone. A song without notes is not asked. **Undo** brings back the instruments the notes had. Switching it off changes nothing you hear. While it is on, the instrument row shows the instrument of the cursor's track, the arrows and the instrument list go to the track of the instrument on the same step, and **Set Notes** and **Copy** are off. The mode is saved with the song; see [Old songs](song-window.md#old-songs) and [Tracks, sounds, and mixing](tracks-and-sounds.md#instrument-track-lock-mode).

**Help** opens the manual in your browser. Without a network, it says that a connection to the internet is needed and shows the address. If a browser cannot be opened, it says so and shows the address. You can select the address and copy it. The manual at that address is on `main` and is always the newest one, so it can differ a little from your build. **Settings** and **About** open their panels described below.

## Mixer

**RACK** shows routing above the selected grid. **Mixer** shows faders below it. Together they cover the grid. **Automation** still changes which grid returns. See [Open the Mixer](mixing.md#open-the-mixer).

The four tracks of a strip go through the effects in their eight places together, then through their common fader, then to **Master**. The effects those four tracks have are the same kinds as in **FX 1** to **FX 8**, and **Chick** (Maximizer) can stand on **Master** or in the places of four tracks, but not in **FX 1** to **FX 8**. The effects stand under the editing bar. The six buttons **SENDS**, **Master**, **1-4**, **5-8**, **9-12** and **13-16** at the left end of the row choose the rack of effects in view. A click on one of the names **1-4**, **5-8**, **9-12**, **13-16** or **Master** above the columns at the top of the **Mixer**, on the heading of a column or on a free part of one, on the buttons **FX 1** to **FX 8** at the left of the tracks, or on a used place above **Master** or above a four-track strip chooses that rack too. The strip whose effects are shown has a green frame. Each rack offers the [six test 73 pedals](test-73-pedals.md) as well as **Lily Echo** (Delay), **Deep Ocean** (Reverb), **Hot Toad** (Filter), **Voodoo FX 3000** (EQ), **Shark Bite** (Compressor), **Dolphin Jumper** (Pumper), **Hot Rod** (Tube drive), **Grand Touring** (Amp), **16-Bit Master** (Fuzz), **8-Bit Hero** (Crusher), **The Wizard** (Distortion), **The Black** (Gate) or **Milkshake** (Tremolo); **Chick** (Maximizer) can stand on **Master** or in the places of four tracks, but not in **FX 1** to **FX 8**. The **16-Bit Master** (Fuzz) is a black console pedal whose screen shines while the effect is on. A rack slides sideways when it needs more room, with a bar below it. While a large view is open, a click on the name of its effect at the left, such as **13-16 FX 4**, shows its pedal.

Drag an effect to another place by its pedal, by its used place above a fader, or by its name **FX 1** to **FX 8** at the left of the sends. An empty place takes it, and an occupied place changes places with it. Its settings, its preset, what automation notes change, its route among **FX 1** to **FX 8** and, among **FX 1** to **FX 8**, the amounts of the tracks go along. While you drag an effect, the place among the pedals that takes it says both names, where there is room. Hold it over a rack button for a moment to bring that rack into view. With a mouse, dragging a pedal no longer slides the row of pedals; use the wheel, the bar below, or drag between two pedals. With a finger, hold a pedal for a moment to take it. **Escape** stops a drag, and one **Undo** takes it back. **Chick** (Maximizer) cannot stand in **FX 1** to **FX 8**.

Beside the preset, drag **Mix** or output **Volume** left or down to decrease it, right or up to increase it. See [Mix tracks](mixing.md) for routing, effect settings, and automation.

See [Mixer pedal displays](pedal-displays.md) for the eight animations and [Mixer pedals added in test 73](test-73-pedals.md) for controls and presets.

## Synth panel

The Synth panel opens over the lower part of the page, under the 16 tracks. The title row shows the instrument number and name, instrument arrows, **Copy**, **Set**, sound arrows, **Save**, **Save as**, **Drum**, **Arp**, **Hold to hear**, and the **Octave** arrows. The arrows change the same range as Piano. Press **Piano** to return with the selected instrument. Press **Set** to confirm the choice. **Piano** or Escape returns to your previous playing mode. The number has the colour of the instrument and a tiny pencil while the panel is open. Right-click it, or choose **Change colour...** in its list, to change the colour; an empty slot has no pencil; see [Choose the colour of an instrument](sounds.md#choose-the-colour-of-an-instrument). In **Instrument Edit**, press and hold either sound arrow to preview the sound immediately. Release on the arrow to select it. To cancel, drag off the arrow and release. The sound list opens from the sound name. The panel keeps the notes visible above it.

Each instrument holds a sound. The seven [factory folders](sounds.md#choose-a-sound) hold 424 sounds. Each folder runs from clean to dirty. **Defaults** still contains **New Sound**, **Square Lead**, **Thin Lead**, **Slide Lead**, **Round Bass**, **Buzz Bass**, **Wobble Bass**, **Pluck**, **Toy Bell**, **Small Organ**, **Slow Choir**, **Major Pad**, **Minor Pad**, **Arcade Major**, **Arcade Minor**, **Laser**, **Kick**, **Snare**, **Hat**, **Clap**, and **Cymbal**. The sound list shows folders on the left, the sounds beside them, and the buttons on the right with **Edit** at the top. See [Sound folders](sounds.md#sound-folders).

At the far left, **ALL FOUR** holds the **Volume** and **Glide** of the whole sound. Next to it, **ARPEGGIATOR** has **Pitch 1** to **Pitch 4** and **Speed**. Hold a chord with **Arp** on, and the four pitch boxes show its pitches, in semitones from its lowest key; that lowest key, the root, stands only in the heading such as **ARPEGGIATOR: A-4**. **Speed** can still be turned. The note itself always plays first and has no box. Next to that, **OSCILLATOR** has four numbered buttons with a small picture of each wave or **Off**, a switch such as **2 is on** or **2 is off**, **Solo**, and **Copy from...**. Then **OUTPUT** holds the open oscillator's **Volume** and **Pan**. Everything to its right belongs to the oscillator that is open: **Wave**, the display, **Envelope**, **Sound**, **Filter**, **Sweep**, and **LFO**. Each oscillator owns its wave, sub, filter, sweep, envelope, LFO, **Pan** and **Volume**. **Glide**, the **Volume** under **ALL FOUR**, the **Drum** mark and the arpeggiator belong to the whole sound. **Solo** lets you hear only the open oscillator, for listening only, for as long as this sound is open and its controls are in view. Choosing another sound ends it too. See [Use up to four oscillators](sounds.md#use-up-to-four-oscillators) and [Use the arpeggiator and arp notes](sounds.md#use-the-arpeggiator-and-arp-notes).

The wave choices are **Sine**, **Triangle**, **Stair Triangle**, **Saw**, **Stair Saw**, **Pulse**, **Bump**, **Organ**, **Chime**, **Voice**, **Tear**, **Metal**, **Crunch**, **Hiss**, and **Clap**. Your own drawn waves stand after the built-in ones in the list, and **Draw new** is at its end. The waves are a list of two columns that scrolls up and down: six are in view, and the rest are below. Beside the waves is a display. Its upper half shows one cycle of the chosen wave with its **Width**. Its lower half shows a whole note: the envelope, filled with the wave. A thin upright line marks where the key is let go, where **Length** ends. Without a **Length**, the note is held just long enough to see every part. The number in the display is the time until the key is let go, plus **Release**. Both halves follow every change, also during a drag, and the half that changes lights up for a moment. Every wave button with a **Width** shows its shape at the current Width, also during a drag; **Hiss** and **Clap** have no Width.

While you draw a wave, the display takes the place of the wave list and the display together, under **DRAW A WAVE**. See [Draw your own waves](sounds.md#draw-your-own-waves).

![The Synth panel from 0.1.0-test.71 with Lead open on instrument 7 over the test song Pond at midnight. The title row shows instrument 7 with its pencil, Set notes and Copy, the sound name Lead, Save, Save as, Drum off, Arp off, Hold to hear and Close. From left to right the panel shows ALL FOUR with Volume 0 dB and Glide 1 step; ARPEGGIATOR with Pitch 1 to Pitch 4 Off, and Speed 1/16; OSCILLATOR with 1 Saw chosen, 2 to 4 Off, Solo off, and Copy from... grey; OUTPUT with Volume -6 dB and Pan Centre; the wave list and display; ENVELOPE with Attack 1 ms, Decay 300 ms, Sustain 100%, Release 120 ms and Length off; SOUND with Tune 0 st, Fine 0 ct, Sub 0%, Sub octave 1 and Width 50%; FILTER with Low, Cutoff 4 kHz and Resonance 0%; SWEEP with To pitch 0 st, To cutoff 0 oct and Time 200 ms; and LFO with Shape Sine, Sync off, Speed 5 Hz, Target Pitch and Amount 0%. The wave list is two columns wide, and the display shows one cycle of Saw with Width 50% above and the whole note envelope below, filled with the wave. The thin upright line marks where the key is let go, and the number says 490 ms. Record is at the left of the upper control row, with Track, All, Drag: Move, Velocity, Glide, Automation and Playback Volume beside it; the panel covers the lower row, including Options and Tempo, and the first row of the left shelf stays visible at the left. Pattern 03 in the bottom row of column 5 is chosen and the E-5 note at track 13, step 1 is selected above.](../images/synth-display.png)

### Synth controls

**Knobs** appears when RibBit detects a MIDI keyboard or has a saved assignment. [Assigned sliders](midi-knobs.md) show the controller number in this view. Select one to see the keyboard and channel. The tooltip also identifies the source. **Take off** clears the assignment. **Done** returns to editing.

A double click or double tap returns a control to its default. Drag, turn the wheel, use the arrow keys, or click the value to type a number. Values shown here are the defaults for **New Sound**.

| Group | Control | Range or choices | Default |
| --- | --- | --- | --- |
| All four | **Volume** | Silent to +6 dB | 0 dB |
| All four | **Glide** | 0.25 to 16 steps | 1 step |
| Arpeggiator | **Pitch 1** | -24 to +24 semitones from the note, or Off | Off |
| Arpeggiator | **Pitch 2** to **Pitch 4** | -24 to +24 semitones from the note, or Off | Off |
| Arpeggiator | **Speed** | 21 note values: 1/1, 1/2, 3/8, 1/4, 3/16, 1/6, 1/8, 3/32, 1/12, 1/16, 1/20, 3/64, 1/24, 1/32, 1/40, 1/48, 1/64, 1/80, 1/96, 1/128, or All at once. A step is 1/16. | 1/16 |
| Oscillator | **Oscillator 1 to 4** | Choose the oscillator whose controls are shown | 1 |
| Oscillator | **1 is on**, and **2 is on** or **2 is off** (the same for 3 and 4) | Switches the open oscillator on or off. Oscillator 1 is always on. | 1 on; 2 to 4 off |
| Oscillator | **Solo** | Lets only the open oscillator be heard, for listening only | Off |
| Oscillator | **Copy from...** | Takes all settings of another oscillator that is on | – |
| Output | **Volume** | Silent to +6 dB, for this oscillator | 0 dB |
| Output | **Pan** | 100% left to 100% right | Centre |
| Wave | **Wave** | 15 waves above, plus your own drawn waves | **Pulse** |
| Envelope | **Attack** | 1 ms to 5 s | 1 ms |
| Envelope | **Decay** | 10 ms to 10 s | 300 ms |
| Envelope | **Sustain** | 0 to 100% | 100% |
| Envelope | **Release** | 10 ms to 10 s | 50 ms |
| Envelope | **Length sync** | Off, On | Off |
| Envelope | **Length** with sync off | 10 ms to 10 s, then Off | Off |
| Envelope | **Length** with sync on | 0.1 to 2 steps in tenths, then 3, 4, 6, 8, 12, 16, 32 steps, then Off | Off |
| Sound | **Tune** | -36 to +36 semitones | 0 |
| Sound | **Fine** | -100 to +100 hundredths of a semitone, shown as `ct` | 0 |
| Sound | **Sub** | 0 to 100% | 0% |
| Sound | **Sub octave** | 1 or 2 octaves below | 1 |
| Sound | **Width** | 5 to 50%, with stops at whole percents and 6.25 and 12.5%. Grey for **Hiss** and **Clap**. | 50% |
| Filter | **Type** | Low, Band, High | Low |
| Filter | **Cutoff** | 20 Hz to 18 kHz | 18 kHz |
| Filter | **Resonance** | 0 to 100% | 0% |
| Sweep | **To pitch** | -48 to +48 semitones | 0 |
| Sweep | **To cutoff** | -8 to +8 octaves | 0 |
| Sweep | **Time** | 10 ms to 10 s | 200 ms |
| LFO | **Shape** | Sine, Ramp, Square, Random | Sine |
| LFO | **Sync** | Off, On | Off |
| LFO | **Speed** with sync off | 0.05 to 20 Hz | 5 Hz |
| LFO | **Speed** with sync on | 32, 16, 12, 8, 6, 4, 3, 2⅔, 2, 1⅓, 1, ½, ⅓, ¼ steps | 4 steps |
| LFO | **Target** | Pitch, Cutoff, Volume, Pan | Pitch |
| LFO | **Amount** | -100 to +100% | 0% |
| Title row | **Drum** | Off, On | Off |
| Title row | **Arp** | Off, On | Off |

The **Drum** mark changes no sound. It makes the transpose buttons leave notes of this instrument alone. **Arp** is described in [Use the arpeggiator and arp notes](sounds.md#use-the-arpeggiator-and-arp-notes). While **Arp** is off, the four pitches are grey and keep their values. If **Arp** is on and **Pitch 1** to **Pitch 4** are all **Off**, you hear no arpeggio, and the **ARPEGGIATOR** block says "Set Pitch 1 to hear Arp". When an arp note is selected, the four boxes show its own chord above the note and changing one changes only that note, or every selected arp note with **Vel. to all** on. Turn the mouse wheel over a control to change it. One notch changes a percent, a pitch or **Pan** by 1; over **Speed** it moves to the next speed. Times, frequencies and volumes in dB go in steps of their own, such as 0.8 dB for **ALL FOUR** **Volume**.

**Hold to hear** plays the sound while you press it. **Save** writes your changes to the saved sound that the instrument uses, immediately when the song remembers it, and asks when RibBit is not sure. **Save as** keeps the sound as a `.bit` preset of your own, in **This song** or in a folder of your own. See [Choose and shape a sound](sounds.md).

## Keytar scales and chords

Piano and Keytar share **Root** and **Scale or chord**. [Piano](keyboards.md#use-the-piano) keeps all pitches available. Only Keytar offers **Scale only**.

**Scale or chord** groups 62 scales by family. It also offers three chords (**7**, **Maj7**, and **Min7**) and **Off**. Keytar keeps your previous selection. The name stays clear of the menu arrow. **Hungarian Minor** belongs to **Double harmonic**. Its notes are 0, 2, 3, 6, 7, 8, and 11 semitones above the root.

| Family | Scales |
| --- | --- |
| Diatonic | Major, Minor, Dorian, Phrygian, Lydian, Mixolydian, Locrian |
| Harmonic minor | Harmonic Minor, Locrian Natural 6, Ionian Augmented, Dorian #4, Phrygian Dominant, Lydian #2, Ultra Locrian |
| Melodic minor | Melodic Minor, Dorian b2, Lydian Augmented, Lydian Dominant, Mixolydian b6, Locrian Natural 2, Altered |
| Harmonic major | Harmonic Major, Dorian b5, Phrygian b4, Lydian b3, Mixolydian b2, Lydian Augmented #2, Locrian bb7 |
| Double harmonic | Hungarian Minor, Double Harmonic Major, Lydian #2 #6, Ultraphrygian, Oriental, Ionian Augmented #2, Locrian bb3 bb7 |
| Pentatonic and blues | Major Pentatonic, Egyptian, Man Gong, Ritusen, Minor Pentatonic, Major Blues, Minor Blues |
| Other pentatonics | Hirajoshi, In Sen, Iwato, Kumoi, Pelog |
| Symmetric | Whole Tone, Whole Half Diminished, Half Whole Diminished, Augmented, Tritone |
| Bebop | Bebop Major, Bebop Minor, Bebop Dominant, Bebop Melodic Minor |
| Other scales | Persian, Hungarian Major, Neapolitan Major, Neapolitan Minor, Enigmatic, Prometheus |

## Settings, Help, and About

**Settings** is behind **Options**. The desktop tabs are **Sound**, **MIDI**, **Folders**, **Skins**, and [**MCP**](mcp.md). **Sound** is open at first. Escape or the **Close** button closes the panel, and Tab and Shift+Tab move around inside it.

- **Sound** chooses the sound device and its buffer, and shows the device, the buffer, the delay, and how many times the sound dropped out. If the sound keeps dropping out under a heavy load, it suggests a larger buffer or fewer notes at once. RibBit stops nothing and changes no setting. **Reset dropouts** sets the dropout count back to zero.
- **MIDI** names each MIDI keyboard that RibBit hears, including one it cannot use and one that was unplugged, and shows the last message a keyboard sent, such as "Last from Keyboard A: knob 74, value 53 (channel 12)". It leaves out the clock. See [Set up sound and MIDI keyboards](sound-and-midi.md).
- **Folders** has rows for **Songs**, **Exports**, **Sounds** and **Presets**. Each shows its folder, with **Choose…** and **Usual folder** beside it. New songs go to the chosen Songs folder, and the **SONG** window begins there. New exports go to the chosen Exports folder. New sounds go to the chosen Sounds folder, and the sound list shows the sounds of that folder and of the usual one. New presets for effects go to the chosen Presets folder, with one folder for each kind of effect inside it, and the preset lists show the presets of that folder and of the usual `Effects` folder. A folder inside the usual Sounds or `Effects` folder cannot be chosen, and neither can a folder that holds one of them; sounds and presets can share another folder. After another choice, the sounds or presets of the folder before stay in the list until RibBit closes. No file is moved, and RibBit remembers all four choices. If a chosen folder is not there when RibBit starts, such as on a stick that is out, a message says so, and new files go to the usual folder until it is back. As soon as it is back, RibBit uses it again for songs, exports, new sounds and new presets. If RibBit cannot read a chosen Sounds or Presets folder, it says so, and new files of that kind go to the usual folder until it can be read. Songs in a chosen folder outside RibBit's own folders get no spare copies. Your own waves are `.bit` files in the `Waves` folder inside your sounds. See [Song window and files](song-window.md#file-locations) for the folder details.
- **Skins** chooses the colours of the whole app from five skins, and holds your own skins. Below the cards is **Instrument colour in the notes**, off at first. See [Change the colours with skins](skins.md).

![The Settings panel from 0.1.0-test.71 open on Folders over the test song Pond at midnight. The top row shows Settings, Sound, MIDI, Folders and Skins, with Folders chosen in green and Close at the right. The Songs, Exports, Sounds and Presets fields show the ends of the chosen paths, /Users/Shared/RibBitDocs/Documents/RibBit/My Songs, /Users/Shared/RibBitDocs/Documents/RibBit/Mixes, /Users/Shared/RibBitDocs/Documents/RibBit/My Sounds and /Users/Shared/RibBitDocs/Documents/RibBit/My Presets, with the start of each clipped, and Choose… and Usual folder beside each. Below them is the line "Choosing another folder moves no file. The songs, sounds and presets in the usual folder can still be used." Behind the panel, the Pattern Grid chips show the colours of notes and instruments, and the Note Grid has metal arp notes on track 15. Record is at the left of the upper control row, and the first row of the left shelf stays visible at the left; the panel covers the lower row, including Options and Tempo, the instrument row, the rest of the shelf, and the piano. Pattern 03 in the bottom row of column 5 is chosen and the E-5 note at track 13, step 1 is selected above.](../images/settings-folders.png)

**Help** opens the manual in your browser. Without a network, a message says "The manual needs a connection to the internet." If a browser cannot be opened, the message says "The manual could not be opened in a browser." Either message shows the address, `https://github.com/JoeMattie/RibBit/blob/main/docs/manual.md`, so that you can select and copy it. The manual is always the newest one on `main`, so it can differ a little from your build.

**About** is behind **Options**. It shows the RibBit logo, the version, the commit, and the licences. The title bar of the window shows the version too.

When there is no sound, or the computer is close to its limit or cannot keep up, a status notice appears over the RibBit logo at the top left, keeping the song title and **Song**, **X**, and **Y** buttons usable.

| Status | Meaning |
| --- | --- |
| "Sound is at 75% of what this computer can do." | The load was 60% or more for two seconds. It clears after the load has been below 50% for two seconds. The number is the real load from the last second. |
| "Sound is dropping out. Try a larger buffer in Settings, or use fewer notes at once." | After repeated dropouts under load. It clears five seconds after the last dropout. |
| "No sound" | The message names what is wrong with the sound device. |

The **Sound** section of Settings shows the full status and warning too. See [Set up sound and MIDI keyboards](sound-and-midi.md).

## Colours and look

The active grid uses the skin’s active colour for its selection. The other grid uses the outline colour. In the default skin, many switches and sliders use RibBit green. The triangle and outline of **Play** are RibBit green. The X and outline of **Delete** are red in both grids, and shared **Write** has its own red outline. While the song plays, **Play** is lit and shows the square of **Stop** with a grey outline like every lit button. A button that cannot be pressed has a grey sign and grey outline, or hides on the context bar so remaining commands expand evenly.

Exceptions are lit **MUTE** and **SOLO** (both indigo), the grey bar over columns chosen with **GROUP**, and the number of the chosen instrument, which uses that instrument's colour. In both grids, a selection outline stays white while you drag or extend a **Select** box and turns green (the active colour) when you release or confirm it. A red outline follows the eraser across gaps and shows where copies or linked repeats will land.

A note's fill shows its pitch, its border shows its instrument, and its height shows its velocity. Each of the 99 instruments has a default colour of its own, and you can choose another for its number; see [Choose the colour of an instrument](sounds.md#choose-the-colour-of-an-instrument). At first the fill is the same with every instrument. With **Instrument colour in the notes** on in **Settings** > **Skins**, the fill moves a quarter of the way to the hue of its instrument without changing brightness; a grey instrument changes nothing. The switch counts for every skin and is off at first. Low notes are dark and high notes are light in steps of two octaves, and neighbouring notes have different hues. Each note name has two hues of its own: C is green or purple. Empty cells of both grids are filled with two shades and have no outline; in your own skin they follow **Buttons** and **Panels**, not **Words**. The whole row of a silent track fades to half its strength in the **Note Grid**. Notes and stops look like small raised keys, with shading on the border and a thick lower edge. The top of a plain note's face looks like glass: a white light lies over its upper half, below the name, and ends in a gentle curve, with a little of it back at the lower edge. It is the same on every plain note; a stop has none. A note of an instrument with **Arp** on has a polished metal key in the colour of the instrument, with lights for its pitches, and an arp note has a tiny line of intervals under its name. Stops are always grey. The selected slot has a plain outline around the slots it selects. See [Notes, stops, and tails](notes-and-sound.md) for tails, chips, and ringing behaviour.

The colours come from a skin. RibBit, Lavender, Candy, Gunmetal and Daylight are ready to choose in **Settings** > **Skins**, and you can make your own. On a light skin, the word "Bit" in the logo is dark. Each pattern chip shows the colours of its notes and of its instruments; a pattern with arp notes has a chip of metal, and a pattern with automation notes has a chip of clear glass. With another skin, the default colours of the instruments change there too, and chosen ones stay. See [Change the colours with skins](skins.md).

The **SONG** window and file rules are in [Song window and files](song-window.md). For changes in test 75 and earlier builds, see [Version notes](version-notes.md).

[Back to the RibBit manual](../manual.md)
