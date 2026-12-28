# Choose and shape a sound

A song can use up to 99 instruments. Each instrument has a sound and a number from 1 to 99. Any note on any track can use any instrument. Use the instrument row and the Synth panel to choose a sound, edit it, and save your own presets. For the full list of Synth panel controls, see [Screen and controls](controls.md#synth-panel).

## Choose a sound

1. Click the sound name in the instrument row, or click **Edit** to open the Synth panel.
2. Click the sound name in the Synth panel to show the sound list.
3. Click a sound.

The sound list shows 21 built-in sounds, including drums and pads, and your own presets in a separate shelf. The arrows beside the sound name go to the previous or next sound. Choosing a sound changes only the current instrument. The notes already in the song stay where they are.

A new choice plays the sound for half a second when the song is stopped. The preview uses the note under the cursor, or C-2 if there is no note there, on the cursor's track. While the song plays, the playing column decides:

- If the playing column has notes of the current instrument on tracks that can be heard, a new choice is silent so that you hear your song with the new sound.
- If the playing column has no notes of that instrument on audible tracks, the new choice plays for half a second beside the song.
- Clicking the sound that is already chosen plays it each time, also while the song plays, and changes nothing in the song.

Notes on tracks silenced by **MUTE** or **SOLO** do not count. The playing column counts as the song stands now. A pattern just taken out no longer counts, and one just put in counts at once. The song keeps all of its notes.

Every new choice ends the previous preview, also when the new choice is silent. **Stop**, Undo, Redo, and another instrument number end it too, with its usual short release. **Play** cuts it off in 5 ms. Choosing an instrument number with the arrows is silent.

## Choose the colour of an instrument

Each instrument number has a colour, which shows on its number and on the borders of its notes. Right-click the coloured number in the instrument row, or click the number and choose **Change colour...** in its list. A picker opens under the number.

- Drag **Hue**, **Saturation**, or **Brightness** to set the colour. The value is shown beside each name. The number and its notes change while you drag.
- While you drag a slider, Escape brings the old colour back and leaves the picker open. Escape again closes it.
- **Randomize** picks any colour. **Reset to default** brings back the usual colour for that number; it is grey while the instrument already has its default colour.
- With the keyboard, Tab goes to the sliders, and the arrow keys change them by one. One drag is one step for **Undo**, and so is a wheel turn or a held arrow.
- The colour belongs to the instrument number and is saved with the song. It stays when you load another sound into that number. **Copy** makes a new instrument number with its own default colour, so it does not take the colour along. An own sound preset does not keep a colour either. An empty instrument slot has no colour to change.

![The RibBit main window from 0.1.0-test.53 with the colour picker open under the number of instrument 7, Lead. The picker lies over part of the piano and the right side of the bottom two rows of the left shelf. It shows Hue 315°, Saturation 44%, and Brightness 100%, with a coloured bar and marker for each, then Randomize and a grey Reset to default. Its label says Colour of instrument 7. Pattern 03 in the bottom row of column 5 is chosen and the E-5 note at track 13, step 1 is selected in the test song Pond at midnight. Record is at the left of the upper control row, Track, All, Drag: Move, Velocity, Glide, Automation and Volume follow it, and Options stands beside Paste in the lower row. The instrument row shows Lead with Metro and ½ Speed left of Edit.](../images/colour-picker.png)

## Edit the sound

The Synth panel lies over the lower part of the page, under the tracks, so the notes stay in view. Its title row shows the instrument number, sound name, the arrows, **Save as**, **Drum**, and **Hold to hear**. **Hold to hear** plays the sound while you hold it, because the panel covers the keyboard. It plays the note under the cursor, or C-2 if there is none, on the cursor's track and takes over that track while held, so it can end a long note of the song there.

At the far left, **ALL FOUR** holds the **Volume** and **Glide** of the whole sound. Next to it, **OSCILLATOR** chooses one of the four oscillators, switches it on or off, and offers **Copy from...**. Everything to the right belongs to the oscillator that is open: **Wave**, **Sound**, **Filter**, **Sweep**, **Envelope**, **LFO**, and its own **Output** **Volume** and **Pan**. The **Volume** under **OUTPUT** is the volume of that oscillator, not of the whole sound.

Beside the wave buttons, a display shows one cycle of the chosen wave above and the envelope of a whole note below; see [See the wave and the envelope](#see-the-wave-and-the-envelope). The waves are a list of two columns that scrolls: six are in view, and the others are further down, ending with **Draw new** and any **Delete** for your own wave. Drag a knob or slider, click a choice button, turn the mouse wheel over a control, use the arrow keys, or click a value to type a number. A double click returns a control to its default. Changes are heard at once, including while the song plays, and belong to this song only. Undo takes back a change. The sound keeps playing while you change its controls.

The full list of controls and their ranges is in [Screen and controls](controls.md#synth-panel). The most useful controls at first are:

- **Wave**: the basic tone. There are 15 built-in waves, including **Hiss** and **Clap** noise, and your own drawn waves stand after them.
- **Tune** and **Fine**: move this oscillator. **Tune** moves it in semitones from -36 to +36. **Fine** moves it by up to one semitone in hundredths of a semitone, shown like `+8 ct`, and adds to **Tune**. A sound saved before **Fine** gets 0.
- **Width**: how much of each cycle the first half of the wave takes, from 5 to 50%. See [Width on every wave](#width-on-every-wave).
- **Attack**, **Decay**, **Sustain**, **Release**: the envelope. **Release** continues after a stop or the next note, so a long release can still be heard after the tail in the **Note Grid** ends.
- **Length**: when it is on, each note of that sound ends by itself after the set time, in milliseconds or in steps when **Length sync** is on. It works like a stop there. An earlier stop still releases the note first, and so does the next note unless it is a glide note on a still-held sound. **Length** is off by default.
- **Output Volume** and **Pan**: loudness and left-to-right position of the open oscillator. Its volume belongs to the oscillator; **Pan** places that oscillator. The **Mixer** fader belongs to the track.
- **ALL FOUR Volume**: loudness of all oscillators of the sound together. Turn it down when you add oscillators.
- **Glide**: how long a glide note takes to slide, for the whole sound.

Choosing a waveform plays the sound with the new waveform for a moment while the song is stopped. While the song plays, the changed waveform is heard in the sound's notes and adds no preview. None of this sounds while a note is held on the cursor's track or while that track is silent through **MUTE** or another track's **SOLO**.

The **Drum** switch marks the sound as a drum. It changes nothing you hear. It makes the transpose buttons leave notes of this instrument alone. The built-in Kick, Snare, Hat, Clap, and Cymbal sounds have it on. The mark is saved with the sound and your presets.

## Use up to four oscillators

A sound can have up to four oscillators that play together. Each one has its own wave, filter, envelope, sweep, LFO, **Output** **Volume** and **Pan**. **Glide**, the **Volume** under **ALL FOUR**, and the **Drum** mark belong to the whole sound.

1. Open **Edit**. Under **OSCILLATOR**, tap **2**, and then tap **2 is off** to switch it on. It starts as a copy of the first, so change its **Wave**, **Tune** or **Fine** to hear a difference.
2. Everything to the right of the four buttons belongs to the oscillator that is open. **Copy from...** takes over all settings of another oscillator that is on. An oscillator that you switch off keeps its settings for when you switch it on again.
3. Several oscillators together are louder than one: four equal ones up to 12 dB. Turn **Volume** under **ALL FOUR** down when several sound together.

For a chord from one note, switch on oscillators 2 and 3 and set their **Tune** to +4 and +7 for a major chord, or +3 and +7 for a minor chord. Each oscillator has its own wave and filter, so a change to the sound has to be made in every one. **Copy from...** also takes over **Tune**, **Volume** and **Sub**, so set these again afterwards, or the chord becomes one pitch.

Old songs and sounds with a chord sound as before, and nearly all of them now show an oscillator for each note of the chord. A few old chords cannot become oscillators, such as one with a high **Sub**; they sound as before, but the panel shows no control for the chord. The same goes for **Arcade Major** and **Arcade Minor**. **Chord** and **Roll** are gone from the panel. Sounds with a Roll play as before, but until the arpeggiator comes, nobody can change a Roll, and old songs keep theirs.

Four oscillators are about 3.5 times the work of one. On a slow computer, the sound can break up when many such notes ring at the same time. At GitHub, 32 notes at once with four oscillators each needed 38% of one core and no block was late; 64 notes needed 75%, and a few blocks were late. Nobody has tried the oscillators by hand on Windows, with a touch screen or with a real MIDI keyboard. Please tell us if something does not work as you expect.

![The Synth panel from 0.1.0-test.53 with four oscillators on instrument 7, Lead, over the test song Pond at midnight. ALL FOUR shows Volume -6 dB and Glide 1 step. OSCILLATOR shows 1 Saw, 2 Triangle chosen in green with 2 is on, 3 Pulse, and 4 Sine; Copy from... is lit. The display shows one cycle of Triangle with Width 50% and a whole note of 490 ms, with Tune +4 st, Fine 0 ct, Filter Low, Cutoff 4 kHz, Envelope Attack 1 ms, Decay 300 ms, Sustain 100%, Release 120 ms, Output Volume -6 dB, and Pan Centre. Record is at the left of the upper control row, with Track, All, Drag: Move, Velocity, Glide, Automation and Volume beside it; the panel covers the lower row, including Options and Tempo, and the first row of the left shelf stays visible. Pattern 03 in the bottom row of column 5 is chosen and the E-5 note at track 13, step 1 is selected above.](../images/synth-oscillators.png)

## Draw your own waves

1. Open **Edit** and press **Draw new** at the end of the list of waves. The display takes the place of the wave list and the display together, under **DRAW A WAVE**.
2. Draw one cycle of the wave in a single stroke. Stay inside the display: a stroke that leaves it at the side and goes on up or down ends in a spike, so draw it again. You hear the wave at once, and the next stroke replaces it.
3. Type a name and press **Save**. **Cancel** or Escape brings the old wave back.

Your waves stand after the built-in waves in the list, for every sound in every song. If you save a wave under a name that you already have, RibBit asks first. To delete one, choose it and press **Delete**; the button asks **Really delete?** first. A sound that uses it keeps it only until you choose another wave there, and **Undo** brings it back. Your waves are `.bit` files in the `Waves` folder inside your sounds.

A wave in a song from somebody else plays, and stands only in the list of that oscillator. If such a wave has the same name as one of yours, both stand in the list under that name. A sound holds at most one drawn wave for each oscillator, and it stays in the sound when you choose another wave. An older RibBit opens a song with a drawn wave, says that it was made with a newer version, plays it without the drawn wave, and keeps the wave when it saves.

The mouse wheel over the list of waves scrolls the list and chooses no wave. Click a wave to choose it.

Nobody has tried drawing a wave by hand on Windows, with a touch screen or with a real MIDI keyboard. Please tell us if something does not work as you expect.

![The Synth panel from 0.1.0-test.53 while a wave is being drawn on instrument 7, Lead, over the test song Pond at midnight. The heading DRAW A WAVE is green, and the display takes the place of the wave list and the display together. It shows one smooth green cycle drawn in a single stroke. The title row shows the name Mine 1 with Save and Cancel, and Hold to hear stays at the right. OSCILLATOR shows 1 Saw chosen and 2 to 4 Off. An unsaved dot stands beside the song title. Record is at the left of the upper control row, and the panel covers the lower row, including Options and Tempo, and the first row of the left shelf stays visible. Pattern 03 in the bottom row of column 5 is chosen and the E-5 note at track 13, step 1 is selected above.](../images/draw-wave.png)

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

Your own presets are `.bit` files in the **Sounds** folder. Your own waves are `.bit` files in the `Waves` folder inside it.

1. Open the Synth panel and change a sound.
2. Click **Save as** in the title row.
3. Type a name and confirm. RibBit saves the sound under a new name. Built-in sounds are not changed.

A name that another sound uses asks you to replace it. **Replace** counts only after it has been shown for half a second. **Return** in the name field does not replace a sound. While an earlier change of a sound is still being saved, its name cannot be used for another sound, and RibBit says so. If you give up renaming, you can use the new name again without restarting RibBit.

In the sound list, your own presets have **Rename** and **Delete** buttons.

- **Rename** acts on the sound marked in the list. Renaming a sound leaves another instrument alone that only has the same name.
- **Delete** asks first. The button changes to **Really delete?** in the same place, and the question above the buttons shows the sound's whole name, such as **Really delete “Alfa”?**.
- A fast run of clicks on **Delete** deletes nothing. A press on **Really delete?** counts only when it began at least half a second after the question appeared. An early press does nothing and starts the wait again. After any press on the same button, the wait is as long as the system double-click time if that is longer, up to one second, so with a slow setting a click after 0.6 seconds does nothing.
- A press that counts removes the file directly, so it does not go to the Recycle Bin or Trash. On Windows, if RibBit has a spare copy of the sound, it goes into the `missing` folder in RibBit's private folder.
- **Rename** stays beside **Delete** and is disabled while the question is shown. The question goes away after four seconds without an answer or when another sound is chosen.
- **Delete** and **Rename** act on the sound marked in the list. **Replace** acts on the sound whose name is typed.
- In a song opened again, RibBit finds a sound of your own by its name. **Rename** and **Delete** work for a sound changed with **Replace**. If you renamed a sound and gave its old name to another, **Replace**, **Rename**, and **Delete** act on the other one, so read the name in the question or name field.

A sound made with a newer version that this version can read says so when loaded. A sound it cannot read does not appear in the list, and RibBit reports it once until the list of unreadable files changes. A note that is still sounding keeps its old sound when you choose another.

## Manage instruments

Use the arrows in the instrument row to move between instrument slots. **Copy** beside the instrument row creates a new instrument by copying the current one, so you can change the copy without losing the original. The new number starts with its own default colour; see [Choose the colour of an instrument](#choose-the-colour-of-an-instrument). **Set notes** gives selected notes the current instrument. With **Instrument Track Lock Mode** on, each track plays its own instrument, the instrument row shows the instrument of the cursor's track, and **Set notes** and **Copy** are off; see [Options](controls.md#options) and [Tracks, sounds, and mixing](tracks-and-sounds.md#instrument-track-lock-mode). See [Write and edit notes](write-notes.md#change-a-notes-instrument).

[Back to the RibBit manual](../manual.md)
