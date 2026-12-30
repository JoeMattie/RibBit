# Screen and controls

This reference describes every area of the RibBit window and the controls that are not covered on a task page. For the steps to edit notes, arrange patterns, mix, or change a sound, follow the task links.

## Main window

The main window holds everything on one page.

| Area | Contents |
| --- | --- |
| Top left | The RibBit logo, the song title, a dot for unsaved changes, the narrower **Song** and **Save** buttons, and the **A** and **B** song buttons beside them. A triangle on **A** or **B** shows which song plays; the song in view is lit green with a dark underline. A dot shows unsaved changes in that song. The logo is not a button. |
| Top | The **Pattern Grid** with four rows of patterns, and its buttons at the right. |
| Middle | The **Note Grid** with 16 tracks and 32 steps of the chosen column. |
| Under the **Note Grid** | The two rows of controls, with the **Mixer** button at the right end. |
| Bottom left | The left shelf, five rows of five equal buttons. |
| Bottom right | The Synth strip with the instrument row, **Metro**, **½ Speed**, **Reverse**, **Edit**, and under it the piano or the **Keytar** rows. |

The **Pattern Grid** slots are as big as **Note Grid** slots in a window of any size. The buttons beside the **Pattern Grid** are taller, and the **Note Grid** is slightly less tall to make room. A long song opens with 18 whole numbered columns and part of the next column at the right edge. Scroll the **Pattern Grid** with its arrow buttons, the mouse wheel, or a finger. See [Copy and arrange patterns](patterns.md#scroll-the-pattern-grid) for how it follows the song.

Three solid black lines fill the gaps after tracks 4, 8, and 12 in the **Note Grid**, between the four rows of patterns, from the track numbers to the last step. A click on one counts for the track above it.

The smallest window is 960 by 600. It can be smaller on a screen without room for that size, or if it opened on one. The song name is not cut off at the bottom there. On Windows, the title bar stays on screen when you pull an upper corner to make the window larger.

The RibBit logo at the top left is a little larger and has thin gaps between its squares. The title bar shows the version, such as "RibBit 0.1.0-test.70". **Settings**, **Help**, and **About** are behind **Options**.

## Two rows of controls

The control rows are under the **Note Grid**. The **Mixer** button at the right end is as tall as both rows.

| Row | Controls from left to right |
| --- | --- |
| Upper row | **Record**, **Track**, **All**, **Drag: Move** or **Drag: Copy**; **Velocity**; **Glide**, **Automation**; **Playback Volume** |
| Lower row | **Cut**, **Copy**, **Paste**, **Options**; **Shuffle %**; **Slower**, **Faster**; **Tempo** |

**To start**, **Play** (which changes to **Stop** while playing), **Loop**, **Undo**, and **Redo** are in the first row of the [left shelf](#the-left-shelf), to the left of these controls. That first row works while the **Mixer**, Synth panel, **Settings**, or **About** is open. The second row of the shelf also works while the **Mixer** is open.

**Record** is the round button at the left of the upper row. It turns live recording on and off; see [Record notes while the song plays](recording.md).

**Slower** and **Faster** stand under **Glide** and **Automation**. All four sliders (**Velocity**, **Playback Volume**, **Shuffle %** and **Tempo**) are equally long.

**Playback Volume** is in the upper row next to the **Mixer**. **Tempo** is in the lower row next to the **Mixer**, below **Playback Volume**. **Playback Volume** is how loud you hear RibBit. It comes after the limiter and belongs to no song: it is not saved, and exports, **Undo** and automation do not know it. It is a fader with a meter and no number box: a click alone moves nothing, and a drag moves it from where it stands. The tooltip shows the number. A double click mutes it, and another brings back the volume from before. RibBit never starts muted. RibBit remembers the volume. The volume of the song is **Master** in the **Mixer**. See [Mix tracks](mixing.md#listen-at-another-volume) and [Set the master volume](mixing.md#set-the-master-volume).

A small field with key shapes sits at the left end of the lower row, left of **Cut**. Hold the pointer over it to show the hotkeys guide. Every button that has a key shows it, and a box over the notes names the keys that have no button. See [Hotkeys for the left shelf](shortcuts.md#hotkeys-for-the-left-shelf).

A message, such as the message after most saves, stands at the top left for a few seconds, over the logo and the song's name. There it covers no control, also with a panel open. Click the message to dismiss it. While a message such as "Exported..." is open, the close button of the window now also closes RibBit. A question waits for your answer, and RibBit says that it can close only after your answer.

### The back of a pattern

Click **Automation** in the upper row to turn the pattern over. On the back, the slots are purple and the notes of the front stay faintly visible. **Add note** stands in place of **Stop note** in the left shelf, **Arm this note** stands in place of **Velocity**, and the list of what the automation note changes takes the place of the pitch buttons. **Record** is grey and keys sound but write nothing. Click an automation note to show what it changes: its controls have a purple edge and stand at the value of the note. Turn a purple control to change the note, or right-click it to take it out of the note. To put a send or an effect setting into a note, arm the note first and move the control in the **Mixer**; a selected note changes only what it already holds. You need **Arm this note** only to put more controls into the note, and to hear the note on the keys while the song is stopped. A purple line leads to each note with **Glide** from the note it slides from. See [Automation](automation.md).

## The left shelf

The left shelf is at the bottom left. Its buttons stand in five equal rows of five. They are 60 by 49 units in the layout and grow with the window. A finger can hit each in an area of 67 by at least 51 units, and these areas touch each other; in the smallest window that is about 50 by 38 pixels. Screen readers call the shelf "Play and edit".

| Row | 1 | 2 | 3 | 4 | 5 |
| --- | --- | --- | --- | --- | --- |
| 1 | **To start** | **Play** or **Stop** | **Loop** | **Undo** | **Redo** |
| 2 | **Clear** | **Clone** | **Clone →** | **Step** left | **Step** right |
| 3 | **Rotate** left | **Rotate** right | **Select** | **Break** | **Stop note** or **Add note** |
| 4 | +1 | +2 | +3 | +5 | +12 |
| 5 | -1 | -2 | -3 | -5 | -12 |

On the back of a pattern, the third row's last button is **Add note**, and a list of the automation note's changes takes the place of the two pitch rows.

Some buttons show short labels because the full name is too long. Screen readers and tooltips use the full names:

| Short label | Full name |
| --- | --- |
| **To start** | Back to start |
| **Clone** | Clone notes |
| **Clone →** | Clone notes to the right |
| **Step** left, **Step** right | Step back, Step forward |
| **Rotate** left, **Rotate** right | Rotate left, Rotate right |
| **Select** | Select between two slots |
| **Break** | Pattern break |
| **Stop note**, **Add note** | Stop note, Add automation note |
| The ten pitch buttons | Transpose up or down by a semitone, 2, 3, 5, or an octave |

The first row of the left shelf stays in reach beside every panel. The second row also stays in reach while the **Mixer** is open. The Synth panel, **Settings**, and **About** cover the rest of the shelf, the instrument row, the piano, and the whole lower control row, including **Options** and **Tempo**. Close them to reach those. **Clear** has a red X and outline. **Play** changes to **Stop** while the song plays. Every button of the shelf also has a key, except that **Add note** stands in the place of **Stop note**; see [Hotkeys for the left shelf](shortcuts.md#hotkeys-for-the-left-shelf). See [Write and edit notes](write-notes.md), [Move, copy, and change notes](copy-notes.md), and [Automation](automation.md) for what the buttons do.

## Options

Click **Options** in the lower control row, right of **Paste**, to open its switches. The switches stand in six columns and are remembered, and they stay open while you press several. **Options** again, Escape, or a click beside them closes them, and that click does nothing else. **Settings** and **About** close the switches and open their panel. **Help** closes the switches and opens the manual, or shows its address.

| Switch | Default | When on |
| --- | --- | --- |
| **Auto step** | Off | Moves the cursor one step right after each note or stop you enter, wrapping on the same track. |
| **Gaps erase** | On | Empty slots in a pasted block erase the notes underneath. Off leaves them alone. |
| **From start** | On | **Play** starts at step 1 of the pattern on screen. Off carries on from where it stopped. |
| **Hear tap** | On | Clicking a note in the **Note Grid** hears it for as long as you hold the slot. Off is silent. |
| **Hear step** | On | **Step** hears every note on the step that it moves to. |
| **Tap instr.** | On | Clicking a note switches to that note's instrument. |
| **Vel. to all** | Off | The **Velocity** slider changes every selected note, and the pitches of an arp note change every selected arp note. Off changes only the note at the cursor. |
| **Tap jumps** | Off | Clicking a slot in the **Note Grid** during playback makes playback jump to that step of the pattern on screen. |
| **Keytar** | Off | Two rows of keys replace the piano. |
| **Rec. wipes** | Off | Recording live deletes the old notes on the rows that you play as the song reaches them. One **Undo** brings them back. See [Record over old notes with Rec. wipes](recording.md#record-over-old-notes-with-rec-wipes). |

The **Playhead** button cycles through **Playhead: line**, **Playhead: box**, and **Playhead: dash above**. The line is the default. The app remembers the choice. See [Play and loop a song](playback.md#choose-the-playhead-style).

![The Options drawer from 0.1.0-test.70 open over the test song Pond at midnight, with the narrower Song and Save and the A and B buttons at the top left. It stands below the controls in six columns: the first row has Auto step, Gaps erase, From start, Hear tap, Hear step and Tap instr.; the second has Vel. to all, Tap jumps, Keytar, Rec. wipes and Playhead: line. Gaps erase, From start, Hear tap, Hear step and Tap instr. are lit green; Auto step, Vel. to all, Tap jumps, Keytar and Rec. wipes are off, and Playhead shows line. The last row has Instrument Track Lock Mode, Settings, About and Help. Options is lit green. Behind it, the Pattern Grid chips show the colours of notes and instruments, the Note Grid shows pattern 03 with metal arp notes on track 15 and the E-5 note at track 13, step 1 selected, and the left shelf stays at the left. On the right, the right end of the sound name box, Metro, ½ Speed, Reverse, Edit and part of the piano stay visible.](../images/options.png)

The last row holds **Instrument Track Lock Mode**, **Settings**, **About**, and **Help**. **Instrument Track Lock Mode** is a switch that belongs to the song. When it is on, each track plays its own instrument: track 1 plays instrument 1, track 2 plays instrument 2, and so on up to track 16. A note or pattern moved to another track plays that track's instrument. Switching it on asks first and says how many notes will change their instruments; **Switch on** continues and **Cancel** leaves the song alone. A song without notes is not asked. **Undo** brings back the instruments the notes had. Switching it off changes nothing you hear. While it is on, the instrument row shows the instrument of the cursor's track, the arrows and the instrument list go to the track of the instrument on the same step, and **Set notes** and **Copy** beside the instrument row are off. The mode is saved with the song; see [Old songs](song-window.md#old-songs) and [Tracks, sounds, and mixing](tracks-and-sounds.md#instrument-track-lock-mode).

**Help** opens the manual in your browser. Without a network, it says that a connection to the internet is needed and shows the address. If a browser cannot be opened, it says so and shows the address. You can select the address and copy it. The manual at that address is on `main` and is always the newest one, so it can differ a little from your build. **Settings** and **About** open their panels described below.

## Mixer

The **Mixer** button at the right end of the two control rows opens the **Mixer** panel. It covers the **Note Grid** and has, for each of the 16 tracks, eight send boxes **FX 1** to **FX 8** and a volume fader in a recessed cutout, with its percentage box, **MUTE** and **SOLO** glass buttons beside it. The **MUTE** and **SOLO** buttons are black glass when off and glow warm bone-white when on. Drag up or down on a percentage box to move its fader; a plain click on the percentage box opens typing. At the left of the sends, **FX 1** to **FX 8** are buttons: one with an effect shows its number and short name, such as **1 Delay**, and one that is empty shows a plus. A click on a plus opens the list of effects, and a click on an effect shows its pedal. In each rack, a place with an effect is a sign of red glass that glows while the effect is on and goes dark when it is off. When a click leads to a pedal that is in view already, the edge of the pedal lights up for a moment. Behind tracks 4, 8, 12 and 16 is a strip for those four tracks together, with four places for effects of its own above a fader in a cutout, a meter, a percentage box, **MUTE** and **SOLO**. A grey outline runs around each four tracks and its strip, and is as wide as the column where their own column label stands, such as **1-4**. **Master** stands at the right with eight places above its volume fader in a cutout. Each fader, including the four-track faders and **Master**, is also a level meter: coloured blocks stand in its cutout behind the setting of the fader. On a track the blocks show the sound after the fader, **MUTE** and **SOLO**. On a four-track strip they show those four tracks together, after their fader and before **Master**. On **Master** they show the whole song before the limiter; the top means that RibBit is about to limit it. Marks stand at -6, -12 and -24 dB below the top of each bar.

The four tracks of a strip go through the effects in their four places together, then through their common fader, then to **Master**. The effects those four tracks have are the same kinds as in **FX 1** to **FX 8**, and **Chick** (Maximizer) can stand on **Master** or in the places of four tracks, but not in **FX 1** to **FX 8**. The effects stand under the two control rows. The six buttons **FX 1-8**, **Master**, **1-4**, **5-8**, **9-12** and **13-16** at the left end of the row choose the rack of effects in view. A click on one of the names **1-4**, **5-8**, **9-12**, **13-16** or **Master** above the columns at the top of the **Mixer**, on the heading of a column or on a free part of one, on the buttons **FX 1** to **FX 8** at the left of the tracks, or on a used place above **Master** or above a four-track strip chooses that rack too. The strip whose effects are shown has a green frame. Each rack holds **Lily Echo** (Delay), **Deep Ocean** (Reverb), **Hot Toad** (Filter), **Voodoo FX 3000** (EQ), **Shark Bite** (Compressor), **Dolphin Jumper** (Pumper), **Hot Rod** (Tube drive), **Grand Touring** (Amp), **16-Bit Master** (Fuzz), **8-Bit Hero** (Crusher), **The Black** (Gate) or **Milkshake** (Tremolo); **Chick** (Maximizer) can stand on **Master** or in the places of four tracks, but not in **FX 1** to **FX 8**. The **16-Bit Master** (Fuzz) is a black console pedal whose screen shines while the effect is on. A rack slides sideways when it needs more room, with a bar below it. While a large view is open, a click on the name of its effect at the left, such as **13-16 FX 4**, shows its pedal.

Drag an effect to another place by its pedal, by its used place above a fader, or by its name **FX 1** to **FX 8** at the left of the sends. An empty place takes it, and an occupied place changes places with it. Its settings, its preset, what automation notes change, its route among **FX 1** to **FX 8** and, among **FX 1** to **FX 8**, the amounts of the tracks go along. While you drag an effect, the place among the pedals that takes it says both names, where there is room. Hold it over a rack button for a moment to bring that rack into view. With a mouse, dragging a pedal no longer slides the row of pedals; use the wheel, the bar below, or drag between two pedals. With a finger, hold a pedal for a moment to take it. **Escape** stops a drag, and one **Undo** takes it back. **Chick** (Maximizer) cannot stand in **FX 1** to **FX 8**.

A row above the effects shows the place over both names of the effect that you touched last, such as **FX 2** over **Deep Ocean** (Reverb) or **Tracks 1-4 FX 1** over **Grand Touring** (Amp), with arrows to the effect before or after it in the same rack. Between the effect name and the preset row is the routing box. For every effect in **FX 1** to **FX 8**, a press chooses **Insert**, **Send to Master**, **Send to 1-4**, **Send to 5-8**, **Send to 9-12**, **Send to 13-16**, or **Send to FX** with another effect on **Send**. On **Insert**, each track goes through the effect in the order of its place. On **Send**, the tracks stay whole and a copy goes through it. What comes out goes to **Master**, to four tracks through their effects, fader and **MUTE**, or into another effect on **Send**; all of what comes into another effect on **Send** goes through it. Only another effect on **Send** can be a destination. A choice that would lead round in a circle is grey and says why. A route goes with its effect to another place among **FX 1** to **FX 8**, and returns to **Master** when the effect leaves those places or is taken out; a preset does not change it, and the route is not in an automation note. The list behind a plus and the tooltips also show both names, such as **Shark Bite** (Compressor) and **Hot Toad** (Filter). The sends beside the tracks keep short names such as **FX 5 Comp**, **FX 6 Amp** and **FX 8 Tremolo**. Beside the effect name, the preset row has arrows and opens a list of all presets for that effect; the list heading and its side name both kinds, and the list stays open until **Back to the pedals** or Escape. **Save** and **Save as** stand beside the preset name. The list has your own folders below **Defaults**, with **New folder**, **Rename** and **Delete**. A new preset goes into the folder that is open, or into **My presets**. A preset changes only the settings of the effect, not **On**, where it goes or the amounts of tracks, and after a change by hand the name says "(changed)". For **Shark Bite** (Compressor), a preset keeps **Mix**, **Bass cut** and **Auto Gain**, and never changes **Sidechain**. The presets of **Hot Toad** (Filter), **The Black** (Gate) and **Dolphin Jumper** (Pumper) leave **Sidechain** as it is too, and a preset of **Dolphin Jumper** (Pumper) includes **Bass only**. A preset of **The Black** (Gate) keeps **Range**. A new effect shows a faint **0%** in each box of its row until a track has an amount for it. Every effect in **FX 1** to **FX 8** stands on **Insert** or **Send**. Effects on **Insert** work one after another for each track in the order of their places. Effects on **Send** get a copy of the tracks after the track fader, **MUTE** and **SOLO**, after the effects on **Insert**, and after the four-track fader, **MUTE** and **SOLO**, but before the four-track effects, and send their result to their destination. A new **Lily Echo** (Delay) or **Deep Ocean** (Reverb) starts on **Send**; every other effect starts on **Insert**. **Hot Toad** (Filter) adds **24 dB**, **Wobble** with Sine, Ramp, Square and Random, **Sync** and **Speed** up to 128 steps or 0.05 to 20 Hz, **Follow** and **Sidechain**; its curve moves live on its pedal and in the large view. **Deep Ocean** (Reverb) adds **Shimmer**, **Duck** and **Freeze**, and a press by hand on **Freeze** is live only. **The Black** (Gate) adds **Range** and **Sidechain**. **Grand Touring** (Amp) adds **Sweet spot** and a flick lever, and its screen shows the chosen one of eight models, with a model picker and eight built-in presets. **8-Bit Hero** (Crusher) has **Bits**, **Rate**, **Jitter**, **Tone**, **Clean bass** and **Volume**, its picture gets as coarse as the sound, and it has no presets beyond **Usual** yet. **Shark Bite** (Compressor) has **Mix**, **Sidechain**, **Bass cut** and **Auto Gain** too: **Mix** blends the squashed sound with the sound as it came in, **Sidechain** chooses the track that decides, from **Track 1** to **Track 16**, also when it is muted, **Bass cut** filters lows out of what it listens to, and **Auto Gain** adds makeup gain while manual **Gain** stays as trim. With a **Sidechain**, its large view shows the sound of that track, and its waveform is after **Bass cut**. A preset keeps **Mix**, **Bass cut** and **Auto Gain** and never changes **Sidechain**. Automation notes can change **Mix**, **Sidechain**, **Bass cut** and **Auto Gain** too: **Mix** and **Bass cut** slide with **Glide**, and **Sidechain** and **Auto Gain** change on the step. The effects on Master work from Master 1 down to Master 8. The large views open on Master and on four-track strips too, and a large view stays open while you use other effects, also those of another rack. Press **Edit**, or the screen or dial of another effect that has a large view, to see that one instead; press the same again, **All FX** or Escape to close it. **Voodoo FX 3000** (EQ) has seven sliders: **Band**, **Type**, **Freq**, **Gain**, **Q**, **Slope** or **Shift**, and **Threshold** for the chosen band, plus **Solo**, **Stereo**, **Middle** and **Sides** keys; **Solo** is live only. Its curve moves live against a fainter target line when a band has a **Threshold**, and **M** or **S** badges mark **Middle** or **Sides** bands in the large view. Every band can have every type. **Band** only chooses which band is shown. Its small screen has a point for each band: a click chooses the band, a drag changes **Freq** and **Gain**, a right drag or the wheel changes **Q**, and a double-click sets gain to 0 dB; an **Off** band has a faint point, and while the EQ is off the screen is dark and has no points. Armed automation notes take what you change there. Its spectrum opens above the pedals with **Edit** or the frog, and a click on the small screen does not open it; a band that is **Off** has a faint point there, and a press on the point shows the band. The arrow keys move the sliders and the points of the large view, not the points on the small screen. A drag that begins on the lit small screen or the frog does not pick up the pedal. **Lily Echo** (Delay) has **Left** and **Right** from ¼ to 16 steps, with ⅓, ½, ⅔, ¾, 1⅓, 1½ and 2⅔ among them, **Ping-pong**, **Repeats**, **High cut**, **Tape**, **Duck** and **Volume**; its pedal is wider. With **Sync** on, **Speed** of **Dolphin Jumper** (Pumper) and **Milkshake** (Tremolo) goes from ¼ to 16 steps. **Dolphin Jumper** (Pumper) has nine keys, including **Sidechain** and **Bass only**, and shows the chosen track below a small drum and the frequency below a small curve at the right of its screen. Its screen shows the pump view first: the line tells how much sound gets through, the beat marks show the beat, the sound is bright where it is heard and faint where the pumping takes it away, and a small box rides on the line while the song plays. **Shift** moves the dip away from the beat, or against the note in a **Sidechain**. The key **View** goes through the pump view, a spectrum and the frogs, and back again, and RibBit remembers the choice for all **Dolphin Jumper** (Pumper) pedals on this computer. The spectrum shows the sound that comes out of the pedal, low tones at the left and high tones at the right. While the song plays, its blue rings glow with the beat, evenly above 180 beats a minute or when the computer shows less movement. The Pattern Grid and the control rows stay in view; while the **Mixer** is open, **Options** and **Shuffle %** are hidden, and only **Slower**, **Faster** and **Tempo** stay in reach of the lower row. Some buttons that change notes are grey, such as **Automation** and **Velocity**; their tooltips say "Close the Mixer first". **Playback Volume** is in the upper row and only for listening. The button is lit while the **Mixer** is open, and a second press or Escape closes it. While it covers the notes, the buttons and keys that change or select notes are off, and piano keys sound but write nothing. Undo and Redo work, and a recording goes on. See [Mix tracks](mixing.md).

## Synth panel

The Synth panel opens over the lower part of the page, under the 16 tracks. The title row shows the instrument number and name, the arrows to move between instruments, **Save**, **Save as**, **Drum**, **Arp**, **Hold to hear**, and **Close**. The number has the colour of the instrument and a tiny pencil while the panel is open. Right-click it, or choose **Change colour...** in its list, to change the colour; an empty slot has no pencil; see [Choose the colour of an instrument](sounds.md#choose-the-colour-of-an-instrument). The sound list opens from the sound name. The panel keeps the notes visible above it.

Each instrument holds a sound. The built-in presets are **New Sound**, **Square Lead**, **Thin Lead**, **Slide Lead**, **Round Bass**, **Buzz Bass**, **Wobble Bass**, **Pluck**, **Toy Bell**, **Small Organ**, **Slow Choir**, **Major Pad**, **Minor Pad**, **Arcade Major**, **Arcade Minor**, **Laser**, **Kick**, **Snare**, **Hat**, **Clap**, and **Cymbal**. The sound list shows folders on the left, the sounds beside them, and the buttons on the right with **Edit** at the top. See [Sound folders](sounds.md#sound-folders).

At the far left, **ALL FOUR** holds the **Volume** and **Glide** of the whole sound. Next to it, **ARPEGGIATOR** has **Pitch 1** to **Pitch 4** and **Speed**. Hold a chord with **Arp** on, and the four pitch boxes show its pitches, in semitones from its lowest key; that lowest key, the root, stands only in the heading such as **ARPEGGIATOR: A-4**. **Speed** can still be turned. The note itself always plays first and has no box. Next to that, **OSCILLATOR** has four numbered buttons with a small picture of each wave or **Off**, a switch such as **2 is on** or **2 is off**, **Solo**, and **Copy from...**. Then **OUTPUT** holds the open oscillator's **Volume** and **Pan**. Everything to its right belongs to the oscillator that is open: **Wave**, the display, **Envelope**, **Sound**, **Filter**, **Sweep**, and **LFO**. Each oscillator owns its wave, sub, filter, sweep, envelope, LFO, **Pan** and **Volume**. **Glide**, the **Volume** under **ALL FOUR**, the **Drum** mark and the arpeggiator belong to the whole sound. **Solo** lets you hear only the open oscillator, for listening only, for as long as this sound is open and its controls are in view. Choosing another sound ends it too. See [Use up to four oscillators](sounds.md#use-up-to-four-oscillators) and [Use the arpeggiator and arp notes](sounds.md#use-the-arpeggiator-and-arp-notes).

The wave choices are **Sine**, **Triangle**, **Stair Triangle**, **Saw**, **Stair Saw**, **Pulse**, **Bump**, **Organ**, **Chime**, **Voice**, **Tear**, **Metal**, **Crunch**, **Hiss**, and **Clap**. Your own drawn waves stand after the built-in ones in the list, and **Draw new** is at its end. The waves are a list of two columns that scrolls up and down: six are in view, and the rest are below. Beside the waves is a display. Its upper half shows one cycle of the chosen wave with its **Width**. Its lower half shows a whole note: the envelope, filled with the wave. A thin upright line marks where the key is let go, where **Length** ends. Without a **Length**, the note is held just long enough to see every part. The number in the display is the time until the key is let go, plus **Release**. Both halves follow every change, also during a drag, and the half that changes lights up for a moment. Every wave button with a **Width** shows its shape at the current Width, also during a drag; **Hiss** and **Clap** have no Width.

While you draw a wave, the display takes the place of the wave list and the display together, under **DRAW A WAVE**. See [Draw your own waves](sounds.md#draw-your-own-waves).

![The Synth panel from 0.1.0-test.70 with Lead open on instrument 7 over the test song Pond at midnight. The title row shows instrument 7 with its pencil, Set notes and Copy, the sound name Lead, Save, Save as, Drum off, Arp off, Hold to hear and Close. From left to right the panel shows ALL FOUR with Volume 0 dB and Glide 1 step; ARPEGGIATOR with Pitch 1 to Pitch 4 Off, and Speed 1/16; OSCILLATOR with 1 Saw chosen, 2 to 4 Off, Solo off, and Copy from... grey; OUTPUT with Volume -6 dB and Pan Centre; the wave list and display; ENVELOPE with Attack 1 ms, Decay 300 ms, Sustain 100%, Release 120 ms and Length off; SOUND with Tune 0 st, Fine 0 ct, Sub 0%, Sub octave 1 and Width 50%; FILTER with Low, Cutoff 4 kHz and Resonance 0%; SWEEP with To pitch 0 st, To cutoff 0 oct and Time 200 ms; and LFO with Shape Sine, Sync off, Speed 5 Hz, Target Pitch and Amount 0%. The wave list is two columns wide, and the display shows one cycle of Saw with Width 50% above and the whole note envelope below, filled with the wave. The thin upright line marks where the key is let go, and the number says 490 ms. Record is at the left of the upper control row, with Track, All, Drag: Move, Velocity, Glide, Automation and Playback Volume beside it; the panel covers the lower row, including Options and Tempo, and the first row of the left shelf stays visible at the left. Pattern 03 in the bottom row of column 5 is chosen and the E-5 note at track 13, step 1 is selected above.](../images/synth-display.png)

### Synth controls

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

## Settings, Help, and About

**Settings** is behind **Options**. It has four sections in its top row: **Sound**, **MIDI**, **Folders**, and **Skins**. **Sound** is open at first. Escape or the **Close** button closes the panel, and Tab and Shift+Tab move around inside it.

- **Sound** chooses the sound device and its buffer, and shows the device, the buffer, the delay, and how many times the sound dropped out. If the sound keeps dropping out under a heavy load, it suggests a larger buffer or fewer notes at once. RibBit stops nothing and changes no setting. **Reset dropouts** sets the dropout count back to zero.
- **MIDI** names each MIDI keyboard that RibBit hears, including one it cannot use and one that was unplugged, and shows the last message a keyboard sent, such as "Last from Keyboard A: knob 74, value 53 (channel 12)". It leaves out the clock. See [Set up sound and MIDI keyboards](sound-and-midi.md).
- **Folders** has rows for **Songs**, **Exports**, **Sounds** and **Presets**. Each shows its folder, with **Choose…** and **Usual folder** beside it. New songs go to the chosen Songs folder, and the **SONG** window begins there. New exports go to the chosen Exports folder. New sounds go to the chosen Sounds folder, and the sound list shows the sounds of that folder and of the usual one. New presets for effects go to the chosen Presets folder, with one folder for each kind of effect inside it, and the preset lists show the presets of that folder and of the usual `Effects` folder. A folder inside the usual Sounds or `Effects` folder cannot be chosen, and neither can a folder that holds one of them; sounds and presets can share another folder. After another choice, the sounds or presets of the folder before stay in the list until RibBit closes. No file is moved, and RibBit remembers all four choices. If a chosen folder is not there when RibBit starts, such as on a stick that is out, a message says so, and new files go to the usual folder until it is back. As soon as it is back, RibBit uses it again for songs, exports, new sounds and new presets. If RibBit cannot read a chosen Sounds or Presets folder, it says so, and new files of that kind go to the usual folder until it can be read. Songs in a chosen folder outside RibBit's own folders get no spare copies. Your own waves are `.bit` files in the `Waves` folder inside your sounds. See [Song window and files](song-window.md#file-locations) for the folder details.
- **Skins** chooses the colours of the whole app from five skins, and holds your own skins. Below the cards is **Instrument colour in the notes**, off at first. See [Change the colours with skins](skins.md).

![The Settings panel from 0.1.0-test.70 open on Folders over the test song Pond at midnight. The top row shows Settings, Sound, MIDI, Folders and Skins, with Folders chosen in green and Close at the right. The Songs, Exports, Sounds and Presets fields show the ends of the chosen paths, /Users/Shared/RibBitDocs/Documents/RibBit/My Songs, /Users/Shared/RibBitDocs/Documents/RibBit/Mixes, /Users/Shared/RibBitDocs/Documents/RibBit/My Sounds and /Users/Shared/RibBitDocs/Documents/RibBit/My Presets, with the start of each clipped, and Choose… and Usual folder beside each. Below them is the line "Choosing another folder moves no file. The songs, sounds and presets in the usual folder can still be used." Behind the panel, the Pattern Grid chips show the colours of notes and instruments, and the Note Grid has metal arp notes on track 15. Record is at the left of the upper control row, and the first row of the left shelf stays visible at the left; the panel covers the lower row, including Options and Tempo, the instrument row, the rest of the shelf, and the piano. Pattern 03 in the bottom row of column 5 is chosen and the E-5 note at track 13, step 1 is selected above.](../images/settings-folders.png)

**Help** opens the manual in your browser. Without a network, a message says "The manual needs a connection to the internet." If a browser cannot be opened, the message says "The manual could not be opened in a browser." Either message shows the address, `https://github.com/JoeMattie/RibBit/blob/main/docs/manual.md`, so that you can select and copy it. The manual is always the newest one on `main`, so it can differ a little from your build.

**About** is behind **Options**. It shows the RibBit logo, the version, the commit, and the licences. The title bar of the window shows the version too.

When there is no sound, or the computer is close to its limit or cannot keep up, the top left shows a status in place of the song name.

| Status | Meaning |
| --- | --- |
| "Sound is at 75% of what this computer can do." | The load was 60% or more for two seconds. It clears after the load has been below 50% for two seconds. The number is the real load from the last second. |
| "Sound is dropping out. Try a larger buffer in Settings, or use fewer notes at once." | After repeated dropouts under load. It clears five seconds after the last dropout. |
| "No sound" | The message names what is wrong with the sound device. |

The **Sound** section of Settings shows the full status and warning too. See [Set up sound and MIDI keyboards](sound-and-midi.md).

## Colours and look

What is on or chosen is RibBit green, the green of the frog. This includes lit switches and buttons, sliders, the frame of the chosen pattern, the selection, and the frame of the chosen slot. In the song, only what is selected has a green frame. The triangle and outline of **Play** are RibBit green. The X and outline of **Clear** are red. While the song plays, **Play** is lit and shows the square of **Stop** with a grey outline like every lit button. A button that cannot be pressed has a grey sign and grey outline.

Exceptions are lit **MUTE** and **SOLO** (both warm bone-white), the grey bar over columns chosen with **GROUP**, and the number of the chosen instrument, which uses that instrument's colour. A selection box is red while you draw it and green when you release it.

A note's fill shows its pitch, its border shows its instrument, and its height shows its velocity. Each of the 99 instruments has a default colour of its own, and you can choose another for its number; see [Choose the colour of an instrument](sounds.md#choose-the-colour-of-an-instrument). At first the fill is the same with every instrument. With **Instrument colour in the notes** on in **Settings** > **Skins**, the fill moves a quarter of the way to the hue of its instrument without changing brightness; a grey instrument changes nothing. The switch counts for every skin and is off at first. Low notes are dark and high notes are light in steps of two octaves, and neighbouring notes have different hues. Each note name has two hues of its own: C is green or purple. Empty cells of both grids are filled with two shades and have no outline; in your own skin they follow **Buttons** and **Panels**, not **Words**. The whole row of a silent track fades to half its strength in the **Note Grid**. Notes and stops look like small raised keys, with shading on the border and a thick lower edge. The top of a plain note's face looks like glass: a white light lies over its upper half, below the name, and ends in a gentle curve, with a little of it back at the lower edge. It is the same on every plain note; a stop has none. A note of an instrument with **Arp** on has a polished metal key in the colour of the instrument, with lights for its pitches, and an arp note has a tiny line of intervals under its name. Stops are always grey. The selected slot has a plain outline around the slots it selects. See [Notes, stops, and tails](notes-and-sound.md) for tails, chips, and ringing behaviour.

The colours come from a skin. RibBit, Lavender, Candy, Gunmetal and Daylight are ready to choose in **Settings** > **Skins**, and you can make your own. On a light skin, the word "Bit" in the logo is dark. Each pattern chip shows the colours of its notes and of its instruments; a pattern with arp notes has a chip of metal, and a pattern with automation notes has a chip of clear glass. With another skin, the default colours of the instruments change there too, and chosen ones stay. See [Change the colours with skins](skins.md).

The **SONG** window and file rules are in [Song window and files](song-window.md). The test 70 changes and older changes are in [Version notes](version-notes.md).

[Back to the RibBit manual](../manual.md)
