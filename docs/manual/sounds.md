---
type: how-to
title: Choose and shape a sound
tags: [sounds, presets]
---

# Choose and shape a sound

A song can use up to 99 instruments. Each instrument has a sound and a number from 1 to 99. Any note on any track can use any instrument. Use the instrument row and the Synth panel to choose a sound from its folders, edit it, use the arpeggiator, and save your own presets. For the full list of Synth panel controls, see [Screen and controls](controls.md#synth-panel).

## Choose a sound

1. Press the green musical note with two red waves between **Piano** and the frog to open **Instrument Edit**. Use the **Octave** arrows beside **Hold to hear** to change the keyboard range. Piano and Instrument Edit share this setting.
2. Click the sound name to show the sound list.
3. Hold a sound or an instrument under **In use** to preview it. Release over the entry to choose it. Release outside the entry to keep your previous choice. A fixed **Length** can end the sound before you release.
4. Press **Set** beside the picker to confirm and return to your keys or pads.

**Set** remembers the original pad even when several pads share a sound. One **Undo** restores the previous assignment. **Track Lock** keeps pads on their tracks and preserves saved assignments.

Close any nested panel first. Press **Piano** to return to your keys or pads. On the keys, you keep the instrument you selected. If you chose an empty slot, the previous instrument returns. RibBit restores **Computer Keys**, and keyboard focus, including **Scale only** on Keytar. Press **Piano** again to switch to piano keys. If you switch songs during editing, the new song keeps its instrument.

To browse without opening **Instrument Edit**, press **Previous sound** or **Next sound** beside the preset name.

In **Instrument Edit**, press and hold either sound arrow to preview the sound immediately. Release on the arrow to select it. To cancel, drag off the arrow and release.

![Instrument Edit with Iron Heel in slot 1 and the Octave arrows between Hold to hear and Piano.](../images/instrument-edit.png)

Browse 424 factory sounds from clean to dirty within each folder. **Kick**, **Snare**, and **Hat** have 32 sounds each. **Crash** has 48 accent drums. **Bass** and **Lead** have 104 sounds each. **Pad** has 72. **Bass**, **Lead**, and **Pad** each include 40 new chiptune sounds.

![The Lead folder lists 104 sounds, starting with Chip Whistle, Glass Twin, and Silky Sine.](../images/factory-sounds.png)

Tab and Shift+Tab scroll the focused folder into view without changing the selection. Return opens it. Factory folders are read-only. RibBit hides **Rename** and **Delete** for built-in entries.

User folders that match a factory name gain **(yours)** on screen only. If you have both **Kick** and **Kick (yours)**, **Save as** can show both as **Kick (yours)** ([#1747](https://github.com/JoeMattie/RibBit/issues/1747)).

The arrows beside the sound name go to the previous or next sound. Choosing a sound changes only the current instrument. The notes already in the song stay where they are.

Keyboard and accessibility clicks still play a short preview of half a second when the song is stopped. The preview uses the note under the cursor, or C-2 if there is no note there, on the cursor's track. While the song plays, the playing column decides:

- If the playing column has notes of the current instrument on tracks that can be heard, a new choice is silent so that you hear your song with the new sound.
- If the playing column has no notes of that instrument on audible tracks, the new choice plays for half a second beside the song.
- Clicking the sound that is already chosen plays it each time, also while the song plays, and changes nothing in the song.

Notes on tracks silenced by **MUTE** or **SOLO** do not count. The playing column counts as the song stands now. A pattern just taken out no longer counts, and one just put in counts at once. The song keeps all of its notes.

Every new choice ends the previous preview, also when the new choice is silent. **Stop**, Undo, Redo, and another instrument number end it too, with its usual short release. **Play** cuts it off in 5 ms. Choosing an instrument number with the arrows is silent.

## Starter instruments

Check the number and color beside the sound name. The built-in template uses these six instruments.

| Slot | Color | Folder | Sound |
|---|---|---|---|
| 1 | Amber | Kick | Iron Heel |
| 2 | Orange | Snare | Copper Crack |
| 3 | Yellow | Hat | Crisp Closed |
| 4 | Purple | Bass | Synth Glide |
| 5 | Green | Lead | Chiptune Pulse |
| 6 | Magenta | Lead | Copper Saw |

Existing songs keep their instruments. If **New** shows a different set, check your [default template](saving.md#start-a-new-song-or-use-a-template). RibBit keeps an existing `_template.rib` and honors a custom default.

## Sound folders

The sound list has folders on the left, the sounds of the chosen folder beside them, and the buttons on the right. **Edit** stands at the top of the buttons, where **Edit** is in the instrument row, and closes the list to show the controls again. A new folder is made with **New folder**. **Rename** and **Delete** appear for one of your own sounds.

- **This song** is the first folder. **IN USE** shows the sound of each instrument with its number, such as "3 Kick 1"; a click gives the open instrument a copy of that sound. **SAVED** shows the sounds that you have saved in this song. Both go along with the song file. A saved sound takes its drawn waves along in each oscillator.
- **Defaults** holds the original built-in sounds.
- **Custom 1** holds your own sounds that are in no other folder.
- Your other folders are folders inside `Sounds`. A folder that you make there by hand also shows up in the list, but folders inside those do not.

Click one of your own folders to open it. The heading above its sounds shows the folder's name as you typed it. **Rename folder** and **Delete folder** appear beside **New folder**. **Rename folder** gives the folder and its sounds another name. In a folder of your choice, **Rename folder** works only when nothing but sounds is inside; your other files stay as they are. **Delete folder** asks first and says how many sounds are in it. An empty folder goes at once. **Delete folder** deletes only your sounds. Other files in the folder stay, and so does the folder then. Instruments that use one of the sounds keep it. Drag one of your own sounds onto another of your folders to move it there. If that folder has a sound with the same name, RibBit asks for another name and replaces nothing.

Drag one of your own sounds onto **This song** to copy it into the song. Drag a sound from **This song** onto one of your folders to copy it there. The first sound stays where it is. If the copy's name is taken there, or an instrument of the song has that name, the copy gets the next number, such as "Snare 2". From one of your folders to another, a sound is still moved and not copied. The chosen folder for new sounds is in **Settings**, **Folders**; see [Set up sound and MIDI keyboards](sound-and-midi.md#choose-the-folders-for-songs-exports-sounds-and-presets).

**Save as** marks the folder that your sound goes into. If a folder of your own is open in the list, **Save as** begins with that folder. Otherwise it begins with **This song**. It also begins with a name that is free in that folder, such as "Bass 2". **Replace** comes only when you type a name that is there already. To keep a sound for other songs, click one of your own folders before you press **Save as**. In **This song**, the saved sound goes along with the song. A sound from **Defaults** gets a number after its name when you save it, such as "Kick 1". The list opens **This song** for a sound that no folder of yours has, and **Defaults** for a new song.

![The sound list from 0.1.0-test.71, open on instrument 7, Lead, over the test song Pond at midnight. The title row shows the number 7 with its pencil, Set notes and Copy, the sound name Lead, Save, Save as, Drum off, Arp off, Hold to hear and Close. The heading says "Sound for instrument 7". On the left, under FOLDERS, This song is chosen in green, with Defaults, Custom 1 and Synth beside and below it; Synth is a folder made by hand inside Sounds. Under IN USE are the nine instruments of the song, 1 Kick to 9 Toms. Under SAVED, 2 SOUNDS, are Warm Lead and Soft Bass. On the right are the buttons Edit and New folder. Behind the list, the Pattern Grid chips show the colours of notes and instruments, and the Note Grid shows pattern 03 with metal arp notes on track 15 and the E-5 note at track 13, step 1 selected.](../images/sound-list.png)

![The sound list from 0.1.0-test.71, open on instrument 7, Lead, over the test song Pond at midnight. The title row shows the number 7 with its pencil, Set notes and Copy, the sound name Lead, Save, Save as, Drum off, Arp off, Hold to hear and Close. The heading says "Sound for instrument 7". On the left, under FOLDERS, This song is first, with Defaults, Custom 1 and Synth beside and below it; Synth is one of your own folders and is chosen in green. The sounds beside it are headed SYNTH, 2 SOUNDS and show Pond Bass and Pond Pad. On the right are Edit, New folder, Rename folder and Delete folder. Behind the list, the Pattern Grid chips show the colours of notes and instruments, and the Note Grid shows pattern 03 with metal arp notes on track 15 and the E-5 note at track 13, step 1 selected.](../images/sound-folder.png)

## Choose the colour of an instrument

Each instrument number has a colour, which shows on its number and on the borders of its notes. Right-click the coloured number in the instrument row, or click the number and choose **Change colour...** in its list. On Windows with a finger or pen, a long press no longer opens a right-click menu; use **Change colour...** in the list. A picker opens under the number. While the Synth panel is open, the number has a tiny pencil; an empty slot has none.

- Drag **Hue**, **Saturation**, or **Brightness** to set the colour. The value is shown beside each name. The number and its notes change while you drag.
- While you drag a slider, Escape brings the old colour back and leaves the picker open. Escape again closes it.
- **Randomize** picks any colour. **Reset to default** brings back the usual colour for that number; it is grey while the instrument already has its default colour.
- With the keyboard, Tab goes to the sliders, and the arrow keys change them by one. One drag is one step for **Undo**, and so is a wheel turn or a held arrow.
- The colour belongs to the instrument number and is saved with the song. It stays when you load another sound into that number. **Copy** makes a new instrument number with its own default colour, so it does not take the colour along. An own sound preset does not keep a colour either. An empty instrument slot has no colour to change.

![The RibBit main window from 0.1.0-test.71 with the colour picker open under the number of instrument 7, Lead. The picker lies over part of the piano and the right side of the bottom two rows of the left shelf. It shows Hue 315°, Saturation 44%, and Brightness 100%, with a coloured bar and marker for each, then Randomize and a grey Reset to default. Its label says Colour of instrument 7. Pattern 03 in the bottom row of column 5 is chosen and the E-5 note at track 13, step 1 is selected in the test song Pond at midnight. The Pattern Grid chips show the colours of notes and instruments, and track 15 has metal arp notes with interval marks. Record is at the left of the upper control row, Track, All, Drag: Move, Velocity, Glide, Automation and Playback Volume follow it, and Options stands beside Paste in the lower row. The instrument row shows Lead with Metro, ½ Speed and Reverse left of Edit.](../images/colour-picker.png)

## Edit the sound

Click **Instrument Edit** beside **Piano**. To control a slider from your keyboard, [assign a MIDI knob](midi-knobs.md).

The Synth panel lies over the lower part of the page, under the tracks, so the notes stay in view. Its title row shows the instrument number with a tiny pencil, the arrows, **Save**, **Save as**, **Drum**, **Arp**, and **Hold to hear**. Press **Set** to confirm the choice. **Piano** or Escape returns to your previous playing mode. A right click on the number opens the colour picker. **Hold to hear** plays the sound while you hold it, because the panel covers the keyboard. It plays the note under the cursor, or C-2 if there is none, on the cursor's track and takes over that track while held, so it can end a long note of the song there.

At the far left, **ALL FOUR** holds the **Volume** and **Glide** of the whole sound. Next to it, **ARPEGGIATOR** holds **Pitch 1** to **Pitch 4** and **Speed**. Hold a chord with **Arp** on, and the four pitch boxes show its pitches, in semitones from its lowest key; that lowest key, the root, stands only in the heading, such as **ARPEGGIATOR: A-4**. **Speed** can still be turned. The note itself always plays first and has no box. Next to that, **OSCILLATOR** chooses one of the four oscillators, switches it on or off, offers **Solo**, and offers **Copy from...**. Then **OUTPUT** holds the open oscillator's **Volume** and **Pan**. To its right belong **Wave**, the display, **Envelope**, **Sound**, **Filter**, **Sweep**, and **LFO**. The **Volume** under **OUTPUT** is the volume of that oscillator, not of the whole sound.

Beside the wave buttons, a display shows one cycle of the chosen wave above and the envelope of a whole note below; see [See the wave and the envelope](#see-the-wave-and-the-envelope). The waves are a list of two columns that scrolls: six are in view, and the others are further down, ending with **Draw new** and any **Delete** for your own wave. Drag a knob or slider, click a choice button, turn the mouse wheel over a control, use the arrow keys, or click a value to type a number. A double click returns a control to its default. Turn the mouse wheel over a control to change it. One notch changes a percent, a pitch or **Pan** by 1. Times, frequencies and volumes in dB go in steps of their own, such as 0.8 dB for **ALL FOUR** **Volume**. Changes are heard at once, including while the song plays, and belong to this song only. Undo takes back a change. The sound keeps playing while you change its controls.

The full list of controls and their ranges is in [Screen and controls](controls.md#synth-panel). The most useful controls at first are:

- **Wave**: the basic tone. There are 15 built-in waves, including **Hiss** and **Clap** noise, and your own drawn waves stand after them.
- **Tune** and **Fine**: move this oscillator. **Tune** moves it in semitones from -36 to +36. **Fine** moves it by up to one semitone in hundredths of a semitone, shown like `+8 ct`, and adds to **Tune**. A sound saved before **Fine** gets 0.
- **Width**: how much of each cycle the first half of the wave takes, from 5 to 50%. See [Width on every wave](#width-on-every-wave).
- **Attack**, **Decay**, **Sustain**, **Release**: the envelope. **Release** continues after a stop or the next note, so a long release can still be heard after the tail in the **Note Grid** ends.
- **Length**: when it is on, each note of that sound ends by itself after the set time, in milliseconds or in steps when **Length sync** is on. It works like a stop there. An earlier stop still releases the note first, and so does the next note unless it is a glide note on a still-held sound. **Length** is off by default.
- **Output Volume** and **Pan**: loudness and left-to-right position of the open oscillator. Its volume belongs to the oscillator; **Pan** places that oscillator. The **Mixer** fader belongs to the track.
- **ALL FOUR Volume**: loudness of all oscillators of the sound together. Turn it down when you add oscillators.
- **Glide**: how long a glide note takes to slide, for the whole sound.
- **Arp** and **ARPEGGIATOR**: play the pitches of the arpeggiator over and over while a note sounds, or use an arp note's own chord. See [Use the arpeggiator and arp notes](#use-the-arpeggiator-and-arp-notes).

Choosing a waveform plays the sound with the new waveform for a moment while the song is stopped. While the song plays, the changed waveform is heard in the sound's notes and adds no preview. None of this sounds while a note is held on the cursor's track or while that track is silent through **MUTE** or another track's **SOLO**.

The **Drum** switch marks the sound as a drum. It changes nothing you hear. It makes the transpose buttons leave notes of this instrument alone. The built-in Kick, Snare, Hat, Clap, and Cymbal sounds have it on. The mark is saved with the sound and your presets.

## Use up to four oscillators

A sound can have up to four oscillators that play together. Each oscillator owns its wave, sub, filter, sweep, envelope, LFO, **Pan** and **Volume**. **Glide**, the **Volume** under **ALL FOUR**, the **Drum** mark and the arpeggiator belong to the whole sound.

1. Open **Edit**. Under **OSCILLATOR**, tap **2**, and then tap **2 is off** to switch it on. It starts as a copy of the first, so change its **Wave**, **Tune** or **Fine** to hear a difference.
2. Everything to the right of the four buttons belongs to the oscillator that is open. **Copy from...** takes over all settings of another oscillator that is on. An oscillator that you switch off keeps its settings for when you switch it on again.
3. Several oscillators together are louder than one: four equal ones up to 12 dB. Turn **Volume** under **ALL FOUR** down when several sound together.

**Solo** lets you hear only the oscillator that is open, for as long as this sound is open and its controls are in view. Click another number, and you hear that one. If the open oscillator is off, this instrument is silent. **Solo** is only for listening: the song and exported files stay as they are. Choosing another sound ends it too.

For a chord from one note, switch on oscillators 2 and 3 and set their **Tune** to +4 and +7 for a major chord, or +3 and +7 for a minor chord. Each oscillator has its own wave and filter, so a change to the sound has to be made in every one. **Copy from...** also takes over **Tune**, **Volume** and **Sub**, so set these again afterwards, or the chord becomes one pitch.

Old songs and sounds with a chord sound as before, and nearly all of them now show an oscillator for each note of the chord. A few old chords cannot become oscillators, such as one with a high **Sub**; they sound as before, but the panel shows no control for the chord. **Chord** and **Roll** are gone from the panel. Old sounds with a **Roll** now use the arpeggiator, with the same notes and speed, so you can change them again. They sound as before, except that a **Sub** or a second oscillator stayed on the key and now moves along with the notes.

In a song from test 55 or older, another pitch than the note itself could come first in an arpeggio, or the note could be left out. Now the note itself takes its place and always comes first. When that, a **Sub** or a second oscillator makes a sound different, RibBit says that Roll and the arpeggiator have changed and some sounds may be a little different, and names the sounds when it opens the song. **Save** then asks for a new name, so the old file stays as it was. The same is so for an old song with a **Roll** that shows the message. A sound of your own that is a little different for the same reason says so when you choose it, and **Save** writes it in its own file. In test 58, every arpeggio sounds different in the way that [Use the arpeggiator and arp notes](#use-the-arpeggiator-and-arp-notes) describes. Test 55 and older open a song with one of the new arpeggiator speeds and say that it was made with a newer version. There the sound plays at the old usual speed, 1/64, and an automation note does not change its speed. **Save** asks for a new name there, so the file stays as it is. See [Use the arpeggiator and arp notes](#use-the-arpeggiator-and-arp-notes).

Four oscillators are about 3.5 times the work of one. On a slow computer, the sound can break up when many such notes ring at the same time. At GitHub, 32 notes at once with four oscillators each needed 38% of one core and no block was late; 64 notes needed 75%, and a few blocks were late. Nobody has tried the oscillators by hand on Windows, with a touch screen or with a real MIDI keyboard. Please tell us if something does not work as you expect.

![The Synth panel from 0.1.0-test.71 with four oscillators on instrument 7, Lead, over the test song Pond at midnight. The title row shows the number 7 with its pencil, Set notes and Copy, the sound name Lead, Save, Save as, Drum off, Arp off, Hold to hear and Close. ALL FOUR shows Volume -6 dB and Glide 1 step. ARPEGGIATOR shows Pitch 1 to Pitch 4 Off, and Speed 1/16. OSCILLATOR shows 1 Saw, 2 Triangle chosen in green with 2 is on, 3 Pulse, and 4 Sine; Solo is off. OUTPUT shows Volume -6 dB and Pan Centre. The display shows one cycle of Triangle with Width 50% and a whole note of 490 ms. ENVELOPE shows Attack 1 ms, Decay 300 ms, Sustain 100%, Release 120 ms, Length sync Off and Length Off; SOUND shows Tune +4 st, Fine 0 ct, Sub 0%, Sub octave 1 and Width 50%; FILTER shows Low, Cutoff 4 kHz and Resonance 0%; SWEEP shows To pitch 0 st, To cutoff 0 oct and Time 200 ms; LFO shows Shape Sine, Sync off, Speed 5 Hz, Target Pitch and Amount 0%. The Pattern Grid chips show the colours of notes and instruments, and track 15 has metal arp notes. Record is at the left of the upper control row, with Track, All, Drag: Move, Velocity, Glide, Automation and Playback Volume beside it; the panel covers the lower row, including Options and Tempo, and the first row of the left shelf stays visible. Pattern 03 in the bottom row of column 5 is chosen and the E-5 note at track 13, step 1 is selected above.](../images/synth-oscillators.png)

## Use the arpeggiator and arp notes

**Arp** is a switch in the title row of the Synth panel, beside **Drum**. It belongs to the whole sound. When it is on, each note plays the note itself first and then the pitches of **ARPEGGIATOR** one after the other, over and over, while the note sounds.

- The note itself always plays and has no box. **Pitch 1** to **Pitch 4** are up to four more pitches, each from -24 to +24 semitones from the note, or **Off**. They all start at **Off**. Off leaves a pitch out.
- **Speed** says how long each pitch lasts, as a note value where a step is 1/16. There are 21 speeds: from 1/1, which holds each pitch for 16 steps, to 1/128, which plays 8 pitches in a step, and **All at once**, which plays them together as a chord. A new sound starts at 1/16, so you hear one pitch in each step. The old usual speed is now called 1/64, and the two **Arcade** sounds keep it. **Speed** has a wide box of its own with a mark for each speed, and one notch of the mouse wheel moves it by one speed. At a slow speed, a short note plays only itself, so make the note longer.
- Each pitch of an arpeggio has its own **Attack**, **Decay**, **Sustain**, **Length**, and **Release**. The pitch before it rings out with its **Release**, and the arpeggio runs until the next note, a stop, or the end of the pattern. A short **Decay** or **Length** ends only that pitch, not the whole run. **Sweep** and **LFO** start again at each pitch, as do the filter and wave.
- In an arpeggio, **Length** counts for each pitch. A short **Length** leaves a gap before the next pitch. **Sustain** and **Length** end only the pitch.
- Hold a chord with **Arp** on, and the four pitch boxes show it, in semitones from its lowest key. The root, its lowest key, stands only in the heading. **Speed** can still be turned.
- While **Arp** is off, the four pitches are grey and keep their values. **Speed** still counts, because an arp note brings its own chord.
- If **Arp** is on and **Pitch 1** to **Pitch 4** are all **Off**, you hear no arpeggio. The **ARPEGGIATOR** block says "Set Pitch 1 to hear Arp".
- In an older song, an arpeggio with **Sustain** at 0 or a short **Length** used to go quiet by itself. It now plays on until the next note or a stop.
- **Arcade Major** and **Arcade Minor** now have a **Decay** of 60 ms, so each pitch is short and bright. An older song keeps its own **Decay** there, and the **Edit** panel says "(changed)" beside the name of the sound. Only the **Edit** panel says it; the sound name on the main page does not. Choosing the sound again brings the new **Decay**, and **Undo** takes it back.

With **Arp** on, keys that you hold together are one note on one track. Hold up to five keys to write an arp note. The lowest key is the note and comes first; the other keys become its other pitches. More than five keys: the five lowest count. With **Write** on, the chord is stored in that note, an arp note. With **Arp** off, a chord goes to tracks of its own, as before; see [Hold several keys and write chords](keyboards.md#hold-several-keys-and-write-chords).

An arp note keeps the chord of the keys that made it, whatever **Arp** says for its instrument. It takes only **Speed** from the instrument. Click an arp note to see its chord in **ARPEGGIATOR**: **Pitch 1** is the first pitch above the note, and the boxes start at Off. A change there goes into the note, not into the sound, and with **Vel. to all** on in **Options**, a change to one of its pitches goes into every selected arp note. In the **Note Grid**, the notes of an instrument with **Arp** on have a metal key in the colour of the instrument, with lights for the pitches; an arp note also has a tiny line with its intervals under its name. See [Notes, stops, and tails](notes-and-sound.md#how-a-note-is-shown).

Automation notes can change **Arp**, **Pitch 1** to **Pitch 4**, **Speed**, and the envelope and **Length**. In a note, **Pitch 1** to **Pitch 4** can be set even when **Arp** is off in the sound, because an earlier note can switch it on. While an arpeggio runs, a new envelope or **Length** counts from the next pitch on. See [Automation](automation.md).

In a MIDI file, an arp note is its whole chord, held for the length of the note. A plain note stays one note there, also when its instrument has **Arp** on. **Pitch 1** to **Pitch 4** of an instrument with **Arp** on stay out. See [Save, open, and export songs](saving.md#export-wav-mp3-or-midi).

Nobody has tried the arpeggiator or arp notes by hand on Windows, with a touch screen, or with a real MIDI keyboard. Please tell us if something does not work as you expect.

![The RibBit main window from 0.1.0-test.71 with the Synth panel open on instrument 6, Arp, over the test song Pond at midnight. The title row shows the number 6 with its pencil, Set notes and Copy, the sound name Arp, Save, Save as, Drum off, Arp lit green, Hold to hear and Close. The heading ARPEGGIATOR: A-4 shows the chord of the selected arp note at track 15, step 1: Pitch 1 +4 st, Pitch 2 +7 st, Pitch 3 Off, Pitch 4 Off, and Speed 1/16. ALL FOUR shows Volume 0 dB and Glide 1 step. OSCILLATOR shows 1 Saw chosen, with 1 is on, 2, 3 and 4 Off, Solo off, and Copy from... grey. OUTPUT shows Volume -6 dB and Pan Centre. The display shows one cycle of Saw with Width 50% and a whole note of 490 ms. The Note Grid shows pattern 03 with four metal arp notes on track 15 and a tiny line of intervals under each name; the first is selected in green, with track number 15 green too, while the E-5 note at track 13, step 1 is not selected. The Pattern Grid chips show the colours of notes and instruments. Record is at the left of the upper control row, with Track, All, Drag: Move, Velocity, Glide, Automation and Playback Volume beside it; the panel covers the lower row, including Options and Tempo, and the first row of the left shelf stays visible. Pattern 03 in the bottom row of column 5 is chosen.](../images/arp-notes.png)

## Draw your own waves

1. Open **Edit** and press **Draw new** at the end of the list of waves. The display takes the place of the wave list and the display together, under **DRAW A WAVE**.
2. Draw one cycle of the wave in a single stroke. Stay inside the display: a stroke that leaves it at the side and goes on up or down ends in a spike, so draw it again. You hear the wave at once, and the next stroke replaces it.
3. Type a name and press **Save**. **Cancel** or Escape brings the old wave back.

Your waves stand after the built-in waves in the list, for every sound in every song. If you save a wave under a name that you already have, RibBit asks first. To delete one, choose it and press **Delete**; the button asks **Really delete?** first. A sound that uses it keeps it only until you choose another wave there, and **Undo** brings it back. Your waves are `.bit` files in the `Waves` folder inside your sounds.

A wave in a song from somebody else plays, and stands only in the list of that oscillator. If such a wave has the same name as one of yours, both stand in the list under that name. A sound holds at most one drawn wave for each oscillator, and it stays in the sound when you choose another wave. An older RibBit opens a song with a drawn wave, says that it was made with a newer version, plays it without the drawn wave, and keeps the wave when it saves.

The mouse wheel over the list of waves scrolls the list and chooses no wave. Click a wave to choose it.

Nobody has tried drawing a wave by hand on Windows, with a touch screen or with a real MIDI keyboard. Please tell us if something does not work as you expect.

![The Synth panel from 0.1.0-test.71 while a wave is being drawn on instrument 7, Lead, over the test song Pond at midnight. The heading DRAW A WAVE is green, and the display takes the place of the wave list and the display together. It shows one smooth green cycle drawn in a single stroke. The title row shows the number 7 with its pencil, Set notes, Copy, the name Mine 1 with Save and Cancel, Hold to hear and Close. ALL FOUR shows Volume 0 dB and Glide 1 step; ARPEGGIATOR shows Pitch 1 to Pitch 4 Off, and Speed 1/16. OSCILLATOR shows 1 chosen with the picture of the drawn wave, 1 is on, Solo off, and 2 to 4 Off; OUTPUT shows Volume -6 dB and Pan Centre. Under SOUND, Width is 50%. An orange dot and "Not saved" stand beside the song title. Record is at the left of the upper control row, and the panel covers the lower row, including Options and Tempo, and the first row of the left shelf stays visible. Pattern 03 in the bottom row of column 5 is chosen and the E-5 note at track 13, step 1 is selected above.](../images/draw-wave.png)

## See the wave and the envelope

The display beside the wave choices in the Synth panel has two halves.

- The upper half shows one cycle of the chosen wave with its **Width**.
- The lower half shows how loud a note is from its beginning to its end: the envelope, filled with the wave. It rises with **Attack**, falls with **Decay** to **Sustain**, stays there while the key is held, and fades away with **Release**. The thin upright line marks where the key is let go, where **Length** ends. Without a **Length**, the note is held just long enough to see every part. The number in the display is the time until the key is let go, plus **Release**.
- Both halves follow every change, also during a drag, and the half that changes lights up for a moment.

While you draw a wave, the display grows to take the place of both the wave list and the ordinary display, under **DRAW A WAVE**. See [Synth panel](controls.md#synth-panel) for the controls and a picture of the display.

## Width on every wave

**Width** is in the **Sound** group, not with **Glide**. It says how much of each cycle the first half of the wave takes, from 5 to 50%. At 50% every wave is as it always was. Lower values make the first half shorter and the second half longer, which sounds thinner and brighter. Most waves also get quieter when very narrow. For **Pulse**, Width is the part of the cycle where the wave is high, so 50% is a square wave.

Drag the slider, turn the mouse wheel, use the arrow keys, or click the number to type a value such as 37.4. The pointer stops at every whole percent from 5 to 50 and also at 6.25 and 12.5, so the four old pulse widths are each one stop. A drag that returns to its start gives back the Width it began with. Width stays when you choose another wave, so you can hear the same Width on several waves. Undo takes back only the wave choice, not Width.

For **Crunch**, the first half of its random steps gets shorter and the rest longer. For **Hiss** and **Clap**, **Width** is grey and changes nothing. A note or chord held on the keys goes on while Width moves.

The wave buttons show the shape of each wave at the current **Width**, also during a drag. **Hiss** and **Clap** have no Width.

### Old waves and files

The old **Square**, **Pulse 25**, **Pulse 12**, and **Pulse 6** waves are now one wave, **Pulse**. They open as **Pulse** with Width 50, 25, 12.5, and 6.25% and sound as before. A song or sound that uses only one of those four widths keeps its old wave name and format when saved, so older versions can open it without a warning.

With any other Width, older versions warn that the file comes from a newer version, play the nearest old wave, and ask for a new name at the first Save so that the file stays as it was. A Width that does not count for the wave is never treated as damage. It produces no message and no new-name prompt. For the exact differences in tests 44 to 47, see [Version notes](version-notes.md#older-test-builds).

## Save, rename, and delete your own sound

Your own sounds are `.bit` files in the **Sounds** folder, or in a folder inside it. Your own waves are `.bit` files in the `Waves` folder inside it.

### Save the open sound

**Save** in the title row keeps your changes in the sound that the instrument uses. It is grey when there is nothing to save. A song saved with this version remembers which saved sound each instrument uses. After you open the song again, **Save** writes to that sound right away, and not to another one with the same name.

- A sound from **Defaults** becomes a new sound under **SAVED** in **This song**, such as "Kick 1".
- A sound saved in **This song** is saved over in the song. **Undo** takes back a **Save** in **This song**.
- A sound from one of your own folders is written over in its file. **Undo** does not bring back a file. If RibBit said when you chose the sound that Roll and the arpeggiator have changed and it may be a little different, **Save** writes it in the new form and the message no longer comes.
- **Save** asks when RibBit is not sure which sound is yours. That happens when several of your own sounds have the same name, when the sound has really changed since you chose or saved it, when another sound has taken its name, or when an older RibBit saved the song last. **Save** opens the **Save as** line with the place and name filled and says why. Press **Replace** to write over the sound it names, or type another name. **Undo** to before you chose or saved a sound makes **Save** ask again.
- In a song from test 60 or older, RibBit does not know which saved sound each instrument uses. The first **Save** asks once for each instrument before it writes over one of your own sounds, or puts the sound into **This song** under a free name. After you save, the song remembers the choice.
- If you delete a sound, instruments that used it no longer have a saved sound. **Save** puts them into **This song** under a free name, and never writes over a copy in another folder.
- If the file of a sound is gone, **Save** says so and opens the line with the name; one press on **Save** there writes it again.

### Save as, rename, and delete

1. Open the Synth panel and change a sound.
2. Click **Save as** in the title row. The folder it marks is the one that the sound goes into. It begins with the folder of your own that is open in the list, or with **This song** when none is open. To keep the sound for other songs, click one of your own folders, or make one with **New folder**, before you press **Save as**. The name begins as a free name in that folder, such as "Bass 2". Type another if you wish, then confirm.
3. Keep that name or type another, then confirm. RibBit saves the sound under that name. Built-in sounds are not changed.

A name that another sound uses asks you to replace it. **Replace** counts only after it has been shown for half a second. **Return** in the name field does not replace a sound. While an earlier change of a sound is still being saved, its name cannot be used for another sound, and RibBit says so. If you give up renaming, you can use the new name again without restarting RibBit.

In the sound list, your own sounds have **Rename** and **Delete** buttons, and a sound saved in the song has them under **SAVED** in **This song**.

- **Rename** acts on the sound marked in the list. Renaming a sound leaves another instrument alone that only has the same name.
- **Delete** asks first. The button changes to **Really delete?** in the same place, and the question above the buttons shows the sound's whole name, such as **Really delete “Alfa”?**.
- A fast run of clicks on **Delete** deletes nothing. A press on **Really delete?** counts only when it began at least half a second after the question appeared. An early press does nothing and starts the wait again. After any press on the same button, the wait is as long as the system double-click time if that is longer, up to one second, so with a slow setting a click after 0.6 seconds does nothing.
- A press that counts removes the file directly, so it does not go to the Recycle Bin or Trash. On Windows, if RibBit has a spare copy of the sound, it goes into the `missing` folder in RibBit's private folder.
- **Rename** stays beside **Delete** and is disabled while the question is shown. The question goes away after four seconds without an answer or when another sound is chosen.
- **Delete** and **Rename** act on the sound marked in the list. **Replace** acts on the sound whose name is typed.
- A song saved with this version remembers which saved sound each instrument uses, even when several of your own sounds have the same name. **Rename** and **Delete** act on the sound marked in the list. **Replace** acts on the sound whose name is typed. If you renamed or deleted one of your sounds, a song that was closed at that time no longer finds it; **Save** puts a new sound into **This song**.

A sound made with a newer version that this version can read says so when loaded. A sound whose Roll or first arpeggio pitch may sound a little different says so when you choose it, and no longer once it is saved. A sound it cannot read does not appear in the list, and RibBit reports it once until the list of unreadable files changes. A note that is still sounding keeps its old sound when you choose another.

## Manage instruments

Use the arrows in the instrument row to move between instrument slots. **Copy** beside the instrument row creates a new instrument by copying the current one, so you can change the copy without losing the original. The new number starts with its own default colour; see [Choose the colour of an instrument](#choose-the-colour-of-an-instrument). Select notes, choose an instrument, then press **Set Notes** in the rightmost column of the playing panel (above **Pads**, **Computer Keys**, and **Keytar**). **Instrument Edit** keeps its separate **Set** button. One **Undo** restores all previous assignments. In both instrument pickers, **Copy** follows the right arrow. With **Instrument Track Lock Mode** on, each track plays its own instrument, the instrument row shows the instrument of the cursor's track, and **Set Notes** and **Copy** are off; see [Options](controls.md#options) and [Tracks, sounds, and mixing](tracks-and-sounds.md#instrument-track-lock-mode). See [Write and edit notes](write-notes.md#change-a-notes-instrument).

[Back to the RibBit manual](../manual.md)
