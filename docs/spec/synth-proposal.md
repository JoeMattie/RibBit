# Synth design

**Approved, and ready to build.** The project owner has approved the whole design, and [the six choices](#the-six-choices) are answered. **Decided** marks what is settled. These may still change, so cross things out or write in the empty cells at any time.

- **[Part 1](#part-1-questions)** is a short set of questions and takes a few minutes.
- **[Part 2](#part-2-for-builders)** has the exact details: controls, waveforms, presets, behaviour and tests.

Two presets changed: a louder clap and a bit more white noise in the snare. Nobody has checked anything else in this design by ear.

---

# Part 1: questions

## The short version

One small synth makes every sound, chiptune first, on one page. The grid stays visible above it.

**Decided, from your answers:**

- An envelope, a filter, about 18 waveforms including noise, and a sub octave. Four of them are [one wave with a slider](#the-width-of-a-wave) now, so there are 15.
- A **Fine** knob beside Tune, for pitches between two semitones.
- An LFO that moves one thing at a time, with a switch that syncs it to the tempo.
- Up to four oscillators in a sound, so one note can play a chord, and your own drawn waves.
- One simple **sweep**, which bends the pitch or the filter at the start of each note. Kicks, lasers and plucks need it.
- Drums are ordinary presets that you can open and change. There are no samples.
- Later: a small step sequencer inside a sound.

From left to right the panel stands **ALL FOUR** with **Volume** and **Glide**, then **ARPEGGIATOR** with **Pitch 1** to **Pitch 4** and **Speed**, then **OSCILLATOR** with four numbered buttons, a switch, **Solo** and **Copy from...**, then **OUTPUT** with **Volume** and **Pan**, then the wave list and display, and then **ENVELOPE**, **SOUND**, **FILTER**, **SWEEP** and **LFO**. The title row holds the sound's number and name, **Save**, **Save as**, **Drum**, **Arp**, and **Hold to hear**. **Piano** returns to the keyboard. The number has a tiny pencil while the panel is open.

## Making a sound

1. Pick a preset or start from **New Sound**. In **Instrument Edit**, press and hold either sound arrow to preview the sound immediately. Release on the arrow to select it. To cancel, drag off the arrow and release.
2. Tap one of the 15 waveforms. The list is two columns wide, shows six at a time and scrolls; the rest, then your own drawn waves and **Draw new**, are below. The display beside them shows one cycle of the chosen one. A slider, Width, makes the first half of each wave shorter, which takes Pulse from a full square wave to a thin buzz. While the song is stopped, each one plays for a moment.
3. Turn a knob or two. Cutoff, Decay and Release change the most.

HOLD TO HEAR plays the sound while you press it, because the panel covers the piano keys. The sound also changes live while the song plays. SAVE keeps changes in the sound that the instrument uses. A song saved with this version remembers which saved sound each instrument uses, so after the song is opened again SAVE writes to it without asking. SAVE asks when RibBit is not sure: several of your own sounds share the name, the sound has really changed since it chose or saved it, another sound took its name, or an older RibBit saved the song last. It then opens the name line with the place and name filled and says why; choose Replace or type another name. In a song from test 60 or older, the first SAVE asks once for each instrument, or puts the sound into This song. SAVE AS keeps it as your own preset. Changing a preset never changes the original, or other songs.

## Drums

Kick, snare, hat, clap and cymbal come as presets, made with the same knobs as every other sound.

| Drum | What makes it | What we expect |
|---|---|---|
| Kick | A low triangle wave whose pitch drops very fast | Good |
| Snare | Noise, plus the sub for the body of the drum | Usable but simple |
| Hat | Bright noise that dies away at once. A longer Decay makes it an open hat. | Good, hissy rather than metallic |
| Clap | A special noise wave with a few quick bursts | Usable, the hardest of the five |
| Cymbal | Bright noise that fades over 2 to 3 seconds | Usable, more of a splash of noise than a ringing cymbal |

- **Playing them:** each drum is its own instrument. Pick Kick, then type notes with the piano keys. C-2 plays it as designed, and other keys tune the kick and the body of the snare. The hat, clap and cymbal sound the same on every key.
- **On the grid:** put drums wherever you like. The app has no rules for them. As with every sound, a row plays one note at a time, so a new note on a row makes the one before it fade.
- **Transposing:** each drum preset carries a Drum mark, shown as a switch at the top of the panel. Transpose leaves marked sounds alone, unless "Transpose also affects drums" is on. You can switch the mark on for your own drums.

## Chords from one note

**Decided, then changed in test 53.** Up to four oscillators play together in a sound. The note you type is the first oscillator. For a chord from one note, switch on oscillators 2 and 3 and set their **Tune** to +4 and +7 for a major chord, or +3 and +7 for a minor chord. Each oscillator has its own wave, sub, filter, sweep, envelope, LFO, **Pan** and **Volume**; **Glide**, the **Volume** for all four, the **Drum** mark and the **arpeggiator** belong to the whole sound. **Copy from...** also takes over **Tune**, **Volume** and **Sub**, so set these again afterwards, or the chord becomes one pitch.

The old **Chord** maker is gone from the panel, and nearly all old songs and sounds with a chord now show an oscillator for each note of it. A few old chords cannot become oscillators, such as those with a high **Sub**; they sound as before, but the panel shows no control for the chord. Old `chord` and `roll` settings stay in files, and opening a sound with a `chord` but no `roll` turns its chord notes into oscillators and sets `chord` to `off`.

**Roll** is gone from the panel too, and stays only as a legacy file setting. An old sound with a Roll becomes an arpeggiator with the same notes and speed when it opens, so it can be changed again. It sounds as before, except that a **Sub** or a second oscillator moves along now. When that changes a sound in a song, RibBit names the sounds when it opens the song, until the song is saved. **MIDI export** still writes only the note you typed: the four pitches of an instrument with **Arp** on stay out, like a chord or a Roll. An arp note is the exception; see [Chords in detail](#chords-in-detail) and [Only the typed note](saving-and-export.md#only-the-typed-note).

## Later, or somewhere else

| What | Where it stands |
|---|---|
| Step sequencer inside a sound | **Decided:** first thing to add later |
| Echo and reverb, with sync to the tempo | **Decided:** they come in a later version, with the rest of the **effects rack**. Any sound can use them there. |
| A bigger synth in the direction of Eden | A later direction |
| Bitcrusher, for a rougher sound | **Decided:** not in the first version. It comes later. |
| Other ideas for later | A second LFO, a "surprise me" button |

## The six choices

These answers are settled, and may still change.

| No. | Question | Answer | Anything to change? |
|---|---|---|---|
| 1 | Should chords from one note, with the fast Roll, be in the first version? | **Decided:** yes. In test 53 the chord maker became oscillators 2 to 4; a chord is oscillators 2 and 3 at Tune +4 and +7. Roll remains only as a legacy file setting, and an old Roll becomes the arpeggiator. | |
| 2 | Is one simple sweep for pitch and filter enough? miniBit has a full pitch envelope with more knobs. | **Decided:** yes. | |
| 3 | The LFO moves one thing at a time: pitch, filter, volume or left-right. Is that enough? | **Decided:** yes. | |
| 4 | Are these the right [18 waveforms](#the-waveforms)? Drop or swap any you like. | **Decided:** keep all 18. All of their sounds are still there. The four pulses are [one wave with a slider](#the-width-of-a-wave), as the first tester asked. | |
| 5 | Which [presets](#the-presets) are missing? | **Decided:** none. | |
| 6 | Should MIDI export write all the notes of a chord, or only the one you typed? | **Decided:** only the one you typed. There is no switch. | |

---

# Part 2: for builders

| Label | Meaning |
|---|---|
| **Decided** | Settled. |
| **Read** | From the maker's own page or manual, with a link. |

Everything else is our own design. The project owner has approved it. The rules for the grid are in [Ours: the grid](feature-spec.md#7-ours-the-grid), and those for files and export in [Saving, the project file and song export](saving-and-export.md).

- **Step:** the plain length of one step, without shuffle: 60 ÷ BPM ÷ 4 seconds. It is rarely a whole number of samples, so keep the fraction and [never round it](#keeping-time).
- **Voice:** one sounding note, with up to four oscillators. Each oscillator owns its wave, sub, filter, sweep, envelope, LFO, **Pan** and **Volume**. **Glide**, the **Volume** for all four, the **Drum** mark and the **arpeggiator** belong to the whole sound.
- **Held:** started and not yet let go. **Fading:** let go, but still sounding. **Being cut:** fading out in 5 ms, whatever its Release.

## The controls

The panel lies [over the lower part of the page](feature-spec.md#the-page), under the 16 tracks. Its controls get 1248 by 169 units. At its far left, **ALL FOUR** holds **Volume** (`sound_volume`) and **Glide** (`glide_time`) for the whole sound. Then **ARPEGGIATOR** holds **Pitch 1** to **Pitch 4** and **Speed** for the whole sound. The note itself always comes first and has no box. Then **OSCILLATOR** has four numbered buttons, each with a picture of its wave or **Off**, a switch such as **2 is on** or **2 is off**, **Solo**, and **Copy from...**. Then **OUTPUT** holds the open oscillator's **Volume** and **Pan**. To its right belong **Wave**, the display, **Envelope**, **Sound**, **Filter**, **Sweep** and **LFO**. The row above it holds the sound's number and name, **Copy**, **Set**, **Save**, **Save as**, **Drum**, **Arp**, and **Hold to hear**. The editor’s **Set** confirms the choice. [Set Notes](../manual/write-notes.md#change-a-notes-instrument) in the playing panel's rightmost column changes selected notes. **Solo** lets only the open oscillator be heard, for listening only. It lasts as long as this sound is open and its controls are in view. Choosing another sound ends it too.

The waves are a list of two columns that scrolls up and down: six are in view at once, and the rest, then any own drawn waves and **Draw new**, are below. To the right of it is the display. Its upper half shows one cycle of the chosen wave with its Width. Its lower half shows a whole note: the envelope, filled with the wave. A thin upright line marks where the key is let go, which is where Length ends. Without a Length the note is held just long enough to see every part. The number above it is the time until the key is let go, plus Release. Both halves follow every change, also during a drag, and the half that changes lights up for a moment. While somebody draws, the display takes the place of **WAVE** and **DISPLAY** together, under the heading **DRAW A WAVE**. Every control and every button has at least the 44 by 44 that a finger needs, less the gap of 4 between two of them. The row above it holds the sound's number and name, **Copy**, **Set**, and the other buttons for whole sounds.

**How controls respond.** `k` is the control's position, from 0 to 1.

| Response | Formula |
|---|---|
| Linear | `min + (max − min) × k` |
| Log | `min × (max ÷ min)^k` |
| Squared | `max × k²` |
| Cubed, two-way | `max × (2k − 1)³`, zero in the middle, for fine control near zero |
| List | A choice, or whole numbers |

Knobs show real values, such as Hz, ms or semitones. Double-tap or double-click returns a control to its default. Notes that are sounding follow [without a jump](#no-sudden-jumps), as they do when you turn the knob. The names in `code` are the names to use when saving.

### Features decided

The features are decided. The exact ranges, defaults and responses are ours.

| Control | What it does | Range and unit | Default | Response | Keep / change / skip |
|---|---|---|---|---|---|
| **Wave** `waveform` | The basic tone, or noise. | The 15 [waveforms](#the-waveforms), plus a drawn wave | Pulse | List | |
| **Volume** `sound_volume` | Loudness of all four oscillators together, under **ALL FOUR**. | Silent to +6 dB; saved as a multiplier from 0 to 2. | 0 dB (1.0) | Squared | |
| **Start** `wave_start` | Where in its cycle a wave begins a note. It has no control on the panel. | 0 to 100% | 0% | Linear | |
| **Tune** `tune` | Moves this oscillator up or down from the note. | −36 to +36 semitones | 0 | List | |
| **Fine** `fine_tune` | **Decided:** Tunes this oscillator between two semitones. It adds to Tune. | −100 to +100 hundredths of a semitone, shown like +8 ct | 0 | List | |
| **Width** `width` | How much of each cycle the first half of the wave takes. 50% is the plain wave, and less sounds thinner. In the Sound group, and grey for Hiss and Clap. | 5 to 50% | 50% | [In steps](#the-width-of-a-wave) | |
| **Sub** `sub_level` | Adds a square wave below the note, for weight. | 0 to 100% | 0% | Linear | |
| **Sub octave** `sub_octave` | How far below the sub plays. | 1 or 2 octaves | 1 | List | |
| **Type** `filter_type` | What the filter lets through: Low is darker, High is thinner, Band is both. | Low, Band, High | Low | List | |
| **Cutoff** `cutoff` | Where the filter starts to cut. | 20 Hz to 18 kHz | 18 kHz | Log | |
| **Resonance** `resonance` | Boosts the sound at the cutoff, up to a whistle. It never sounds by itself. | 0 to 100% | 0% | Linear | |
| **Attack** `attack` | Time to reach full loudness. | 1 ms to 5 s | 1 ms | Log | |
| **Decay** `decay` | Time to fall from full loudness to Sustain. | 10 ms to 10 s | 300 ms | Log | |
| **Sustain** `sustain` | Loudness while the note is held. At 0% the note ends by itself, as drums do. | 0 to 100% | 100% | Linear | |
| **Release** `release` | Fade-out time after a note is let go. | 10 ms to 10 s | 50 ms | Log | |
| **Length**, sync off `length_ms` | **Decided.** Lets a note go by itself after this time, [exactly as a stop there would](#what-happens-when). | 10 ms to 10 s. Off comes after that, at the end of the knob. | Off | Log | |
| **Length**, sync on `length_steps` | The same in steps. The same knob, with its own remembered value. | 0.1 to 2 steps in tenths, then 3, 4, 6, 8, 12, 16 or 32 steps, then Off. The menu also shows the note value: 1 step is 1/16, 2 steps are 1/8 and 4 steps are 1/4. | Off | List | |
| **Length sync** `length_sync` | Makes Length follow the tempo of the song. | Off, On | Off | List | |
| **LFO shape** `lfo_shape` | How the LFO moves something by itself: smoothly, falling then jumping back, switching, or in random steps. | Sine, Ramp, Square, Random | Sine | List | |
| **LFO speed**, sync off `lfo_hz` | How fast it moves. | 0.05 to 20 Hz | 5 Hz | Log | |
| **LFO speed**, sync on `lfo_steps` | Length of one cycle. The same knob, with its own remembered value. | 32, 16, 12, 8, 6, 4, 3, 2⅔, 2, 1⅓, 1, ½, ⅓ or ¼ steps | 4 steps (one beat) | List | |
| **LFO sync** `lfo_sync` | Makes the speed follow the tempo of the song. | Off, On | Off | List | |
| **LFO target** `lfo_target` | What it moves. | Pitch, Cutoff, Volume, Pan | Pitch | List | |
| **LFO amount** `lfo_amount` | How far it moves it. Negative turns the shape upside down. | −100 to +100% | 0% | Linear | |
| **Volume** `volume` | Loudness of the open oscillator, under **OUTPUT**. | Silent to +6 dB. Saved as a multiplier from 0 to 2. | 0 dB (1.0) | Squared | |
| **Pan** `pan` | Left or right. | 100% left to 100% right | Centre | Linear | |
| **Glide** `glide_time` | How long a glide note takes to slide. Belongs to the whole sound, under **ALL FOUR**. | ¼ to 16 steps | 1 step | Log | |
| **Arp** `arpeggio` | Switch beside **Drum** in the title row. While a note sounds, it plays the note itself first and then the pitches of the arpeggiator, over and over. Belongs to the whole sound. While Arp is on and Pitch 1 to Pitch 4 are all Off, it changes nothing to hear, and the block says "Set Pitch 1 to hear Arp". | Off, On | Off | List | |
| **Pitch 1** to **Pitch 4** `arpeggio_2` to `arpeggio_5` | Where each pitch lies, counted from the note. The note itself is `arpeggio_1`: it is always 0 in a new file, always plays first, and has no box. An older file with another value there has it made 0 and says that sounds may differ. **Off** leaves a pitch out. Belong to the whole sound. | Off, −24 to +24 semitones | Off | List | |
| **Speed** `arpeggio_speed` | How long each pitch lasts as a note value, where a step is 1/16, or all of them together. Belongs to the whole sound. | 21 note values from 1/1 to 1/128, or All at once | 1/16 | List | |

At 100%, the LFO moves its target this far:

| Target | At 100% | In between |
|---|---|---|
| Pitch | 12 semitones each way | Cubed, so 25% is a gentle vibrato of about 0.2 semitones |
| Cutoff | 4 octaves each way | Linear |
| Volume | Down to silence and back. It never gets louder than without the LFO. | Linear |
| Pan | Fully left to fully right, from the Pan setting | Linear |

### Sweep, Drum, and old Chord and Roll

Sweep and the Drum mark are on the panel. **Chord** and **Roll** are not on the panel; their settings remain for old sounds and files, and they are only legacy file settings.

| Control | What it does | Range and unit | Default | Response | Keep / change / skip |
|---|---|---|---|---|---|
| **To pitch** `sweep_to_pitch` | The sweep starts the note this far above or below its pitch, then falls into place. Kicks and lasers need it. | −48 to +48 semitones | 0 | Cubed, two-way | |
| **To cutoff** `sweep_to_cutoff` | The same for the filter. It gives plucks their snap. | −8 to +8 octaves | 0 | Linear | |
| **Time** `sweep_time` | How long the sweep takes. | 10 ms to 10 s | 200 ms | Log | |
| **Chord** `chord` | Old setting that adds notes above the one played. Not on the panel since test 53. | Off, Fifth, Major, Minor, Sus 2, Sus 4, Diminished, 7th, Major 7, Minor 7 | Off | List | |
| **Roll** `roll` | Legacy file setting that plays the chord's notes in turn, very fast. An old sound with a Roll becomes an arpeggiator with the same notes and speed when it opens, and can be changed there. | Off, or 1, 2, 3, 4, 6 or 8 notes per step | Off | List | |
| **Drum** `drum` | Marks the sound as a drum. It changes no sound. Belongs to the whole sound. | Off, On | Off | List | |

The defaults together are the sound of a new instrument: a plain square wave, which is Pulse with a Width of 50%.

Louder and softer notes need no control. Loudness follows velocity in a straight line, as the grid spec measured in iSequence.

### Ids of the choices

A song or preset saves each choice as one of these fixed ids, as text. They are in the same order as the choices in the tables above.

| Control | Ids |
|---|---|
| `waveform` | Beside each name in [the waveforms](#the-waveforms). Pulse has [four in a file](saving-and-export.md#the-width-of-a-wave-in-a-file). |
| `filter_type` | `low`, `band`, `high` |
| `lfo_shape` | `sine`, `ramp`, `square`, `random` |
| `lfo_steps` | `32_steps`, `16_steps`, `12_steps`, `8_steps`, `6_steps`, `4_steps`, `3_steps`, `2.67_steps`, `2_steps`, `1.33_steps`, `1_steps`, `0.5_steps` |
| `lfo_sync` | `off`, `on` |
| `lfo_target` | `pitch`, `cutoff`, `volume`, `pan` |
| `chord` | `off`, `fifth`, `major`, `minor`, `sus_2`, `sus_4`, `diminished`, `seventh`, `major_7`, `minor_7` |
| `roll` | `off`, `1_per_step`, `2_per_step`, `3_per_step`, `4_per_step`, `6_per_step`, `8_per_step` |
| `arpeggio` | `off`, `on` |
| `arpeggio_speed` | `1_per_16_steps`, `1_per_8_steps`, `1_per_6_steps`, `1_per_4_steps`, `1_per_3_steps`, `3_per_8_steps`, `1_per_2_steps`, `2_per_3_steps`, `3_per_4_steps`, `1_per_step`, `5_per_4_steps`, `4_per_3_steps`, `3_per_2_steps`, `2_per_step`, `5_per_2_steps`, `3_per_step`, `4_per_step`, `5_per_step`, `6_per_step`, `8_per_step`, `all_at_once` |

- **An id never changes** and is never used again for something else. The name on screen can change.
- **An id is only a label.** Do not work out a number from it: `2.67_steps` is exactly 8 ÷ 3 steps, and `1.33_steps` is exactly 4 ÷ 3.
- **Tune, Fine and Sub octave** are whole numbers, so they are saved as numbers.
- **Drum** is saved as true or false, next to the instrument's name.

## The waveforms

**Decided:** a choice of about 18, including noise, which we generate ourselves. The list and recipes are our own. It had 18 waves before Square, Pulse 25, Pulse 12 and Pulse 6 became Pulse, so there are 15.

| Name | Sounds like | One cycle, from `t` = 0 to 1 | Keep / change / skip |
|---|---|---|---|
| **Sine** `sine` | Pure and smooth | `sin(2πt)` | |
| **Triangle** `triangle` | Soft, a little brighter | Straight lines: 0 up to 1, down to −1, back to 0 | |
| **Stair Triangle** `stair_triangle` | Soft with a gritty edge, good for bass | 32 equal steps. Levels 0 to 15 going up, then 15 to 0 going down. | |
| **Saw** `saw` | Bright and full | A straight line from −1 to 1 | |
| **Stair Saw** `stair_saw` | Rough and brassy | 8 equal steps going up | |
| **Pulse** `pulse` | At 50% the classic game lead, hollow. Nasal at 25%, thin and reedy at 12.5%, very thin and buzzy at 6.25%. | High for the part that [Width](#the-width-of-a-wave) says, low for the rest | |
| **Bump** `bump` | Round and warm | `sin(2πt)` for the first half, 0 for the second | |
| **Organ** `organ` | Like a small organ | Harmonics 1, 2, 4 and 8 at 1, 0.8, 0.6 and 0.4 | |
| **Chime** `chime` | Glassy, like a toy bell | Harmonics 1, 4, 7 and 11 at 1, 0.6, 0.4 and 0.25 | |
| **Voice** `voice` | Like a sung "ah" | Harmonics 1 to 16. Harmonic `n` has level `0.5 ÷ n + e^(−(n−4)² ÷ 3) + 0.5 × e^(−(n−10)² ÷ 6)`. | |
| **Tear** `tear` | Harsh and ripping | A −1 to 1 ramp that runs 2½ times, then restarts | |
| **Metal** `metal` | Buzzing metal, follows the keys | A fixed loop of 127 high or low steps, played once every two cycles of the note | |
| **Crunch** `crunch` | Rough game noise, lower on lower keys | A new random high or low, 16 times per cycle of the note | |
| **Hiss** `hiss` | Smooth noise, the same on every key | A new random value from −1 to 1 on every sample | |
| **Clap** `clap` | Noise in quick bursts, the same on every key | Hiss multiplied by `1 − fade × ramp`. `ramp` rises from 0 to 1 every 11 ms. `fade` falls from 1 to 0 over the first 55 ms. | |

**Harmonics** are sine waves that all start at 0. Harmonic 4 has 4 times the note's frequency.

**Metal's loop** comes from a 7-bit shift register that starts with all bits at 1. Each step outputs the lowest bit, then shifts right and puts the XOR of the two lowest old bits in at the top.

**Levels.** Take the average out of each wave, then scale it to the same power (RMS 0.5), but with no peak above 1.25. That leaves Voice 2.3 dB quieter, and a narrow pulse too: by 1.4 dB at 12.5%, 4.6 dB at 6.25% and 5.7 dB at 5%. From 17% up it is as loud as the others. The same rule holds for the other waves with a [Width](#the-width-of-a-wave). At 5%, Bump is 8.0 dB quieter, Saw 5.1, Stair Saw 4.5, Chime 4.4, Voice 4.3, Triangle 4.1 and Sine 3.6. Stair Triangle, Organ, Tear, Metal and Crunch stay as loud as the others. On high notes a narrow pulse is quieter still, because few of its harmonics are left there: 12 dB at 5% on the highest one. Clap gets the same scaling as Hiss, before the bursts are applied.

**Aliasing** is a harsh, out-of-tune sound that appears when a digital wave has tones too high for the sample rate.

| Waves | What to do |
|---|---|
| Sine to Metal, and the sub | **Avoid it.** Build each wave from its harmonics, as tables that leave out every harmonic above [the top frequency](#sample-rates). The steps in Stair Triangle, Stair Saw and Metal still sound rough, but stay in tune. |
| Crunch | **Keep it, on purpose.** It jumps on whole samples. On noise, the extra roughness is part of the sound. |
| Hiss and Clap | **Nothing to do.** Every sample is already random. |

miniBit [leaves aliasing in on purpose][mb]. Ours stays in tune on high notes instead, and gets its grit from the waves themselves.

**A method that worked** in our [trial](#testing-without-ears): 4,096 samples per table, up to 1,024 harmonics, and six tables per octave, read with cubic interpolation and blended between neighbours. That took 25 MB, before sharing the lowest tables, which are identical.

**Only use finished tables.** Work them out once for each sample rate, away from the sound thread, and hand over the whole set in one go when it is complete. When the sample rate changes, no sound starts until the new set is there. A wave that changes later, such as a drawn one, works the same way: the old table plays until the new one is complete, and then they swap like [any two waves](#what-happens-when).

### The width of a wave

Width started on Pulse and now applies to every wave. Every wave has it, "including sine and square, and triangle, etc." The details are ours.

- **What it does:** Width is the part of each cycle that the first half of the wave takes. The second half takes the rest. At 50% every wave is what the table above says. At 20%, the first half is over after a fifth of the cycle, and the second half is slower. For Pulse, this is the part of the cycle that it is high.
- **Every wave with a cycle has it,** from Sine to Crunch. In Metal, each cycle of the note has its own two halves. In Crunch, the first 8 of its 16 random steps get shorter and the other 8 longer. Hiss and Clap have no cycle, so Width is grey there, shows its value and cannot be turned.
- **Crunch is on trial.** It is judged by ear in the app. One line in [`hasWidth()`](../../synth/instruments/Waveforms.cpp) takes its Width away again, and then a file that has one [plays at 50%](saving-and-export.md#the-width-of-a-wave-in-a-file).
- **Width stays when another wave is chosen.** So the same width can be heard on several waves. Undo takes back the choice of the wave and leaves Width alone.

- **One wave, Pulse, in the place of Square.** The picture on every button has the shape that Width gives the wave, also during a drag. Hiss and Clap have none. The four waves before Pulse are Pulse with these widths, and sound exactly as they did:

  | Wave before | Width |
  |---|---|
  | Square | 50% |
  | Pulse 25 | 25% |
  | Pulse 12 | 12.5% |
  | Pulse 6 | 6.25% |

- **Dragging, the wheel and the arrow keys go through 48 widths:** the whole percents from 5 to 50, and 6.25 and 12.5 between them. So nobody misses one of the four by a little. Every other width can be typed, such as 37.4.
- **A drag that comes back to its start gives back exactly the width from before,** also a typed one, and also when it went past an end on the way. So does a drag of every other control with steps, such as Tune.
- **The wheel and the arrow keys stop at the ends,** so one notch back from there changes the width at once.
- **With Hiss and Clap,** Width changes nothing. It is still there when somebody chooses another wave, until the song is closed. A file [does not have it](saving-and-export.md#the-width-of-a-wave-in-a-file), and it does not count as a change of the sound.
- **How a pulse is made:** at the four widths above, from a table of its own, as before. At all others from the Saw, read at two places of its cycle. The one minus the other is a pulse, and none of its harmonics is too high, because the Saw has none that is.
- **How the other waves are made:** at 50% from the same table as before, so older songs sound the same to the last bit. Every other width gets a table of its own, from the exact harmonics of the wave with its two halves. Reading the plain table at a changing speed would be simpler, but it brings in tones that do not belong to the note. Crunch has no table. It is made while it plays, at every width.
- **On high notes, these tables lose their last harmonic a little earlier** than the plain waves do: from 3 semitones before it gets too high instead of half a semitone. At 44,100, they end between 13 and 16.5 kHz on most notes, where the plain waves end between 15.5 and 19. At C-6 they have three harmonics instead of four. On a low C, what is missing is 29 dB below the sound for Saw, 44 for Organ, and about 60 for Sine and Triangle. A narrow wave can be loud up to its last harmonic, and that one needs time to fade out when Tune jumps up. When it stops at once, it clicks: on Metal at 12.5%, 0.029 above [the loudest held pitch](#measuring-clicks), where 0.003 is allowed.
- **When the tables are made:** when a sound with that width is chosen, away from the sound thread. While somebody drags Width, each step makes one. That takes about 1 ms on an Apple M4 Mac. A test prints the time.
- **How long the tables stay:** as long as the song or a voice plays them. A voice holds the table that fades out as well. Of the others, the last 8 stay for the next time, about 3.5 MB. The sound thread never frees one.
- **Why not below 5%:** a narrower pulse gets quieter and quieter. At 1%, it would be 13 dB below the other waves.

## The presets

The table lists **Defaults**. Desktop test 82 also has [seven factory folders](../manual/sounds.md#choose-a-sound) with 304 sounds total (**Kick** 32, **Snare** 32, **Hat** 32, **Crash** 48, **Bass** 64, **Lead** 64, and **Pad** 32). Anything not listed is at its default. Play them at C-2.

| Name | Purpose | Settings | Keep / change / skip |
|---|---|---|---|
| **New Sound** | A plain start | All defaults | |
| **Square Lead** | The classic game melody | Cutoff 9 kHz, Sustain 80%, Release 60 ms | |
| **Thin Lead** | A second melody that stays out of the way | Width 12.5%, Cutoff 12 kHz, Attack 5 ms, Sustain 80%, Release 120 ms | |
| **Slide Lead** | Shows off glide, with vibrato | Saw, Cutoff 2.5 kHz, Resonance 35%, To cutoff +1.5 octaves, Time 250 ms, Sustain 80%, Release 80 ms, LFO amount 22%, Glide 2 steps | |
| **Round Bass** | Soft, steady low notes | Stair Triangle, Tune −12, Sub 40%, Cutoff 4 kHz, Decay 400 ms, Sustain 70%, Release 60 ms | |
| **Buzz Bass** | Low notes with bite | Saw, Tune −12, Sub 50%, Cutoff 300 Hz, Resonance 45%, To cutoff +3 octaves, Time 300 ms, Decay 500 ms, Sustain 60%, Release 60 ms | |
| **Wobble Bass** | Shows the LFO in time with the song | Stair Saw, Tune −12, Sub 50%, Cutoff 500 Hz, Resonance 40%, Release 60 ms, LFO target Cutoff, sync on, 2 steps, amount 50% | |
| **Pluck** | Fast patterns | Width 25%, Cutoff 900 Hz, Resonance 20%, To cutoff +3.5 octaves, Time 250 ms, Decay 600 ms, Sustain 0%, Release 300 ms | |
| **Toy Bell** | High sparkle | Chime, Tune +12, Decay 1.5 s, Sustain 0%, Release 1.2 s | |
| **Small Organ** | Held notes | Organ, Sub 20%, Attack 5 ms, Release 60 ms | |
| **Slow Choir** | Slow background | Voice, Cutoff 5 kHz, Attack 400 ms, Decay 800 ms, Sustain 80%, Release 900 ms, LFO speed 4 Hz, amount 22% | |
| **Major Pad** | A full major chord that slowly opens | Saw, Chord Major, Cutoff 2.5 kHz, To cutoff −2 octaves, Time 3 s, Attack 300 ms, Decay 1 s, Sustain 80%, Release 1.5 s | |
| **Minor Pad** | The same in minor | As Major Pad, with Chord Minor | |
| **Arcade Major** | A chord, one note after the other, like old games | Arp on, Pitch 2 +4, Pitch 3 +7, Cutoff 9 kHz, Decay 800 ms, Sustain 40% | |
| **Arcade Minor** | The same in minor | As Arcade Major, with Pitch 2 +3 | |
| **Laser** | An effect | Width 25%, To pitch +36, Time 500 ms, Decay 600 ms, Sustain 0%, Release 200 ms | |
| **Kick** | Drum | Triangle, Tune −29, To pitch +30, Time 60 ms, Decay 450 ms, Sustain 0%, Release 450 ms, Volume +5 dB, Drum on | |
| **Snare** | Drum | Hiss, Tune +6, Sub 45%, Type High, Cutoff 200 Hz, To pitch +12, Time 40 ms, Decay 250 ms, Sustain 0%, Release 250 ms, Volume +4.7 dB, Drum on. Asked for: a bit more white noise. | |
| **Hat** | Drum | Hiss, Type High, Cutoff 8 kHz, Resonance 15%, Decay 80 ms, Sustain 0%, Release 80 ms, Drum on | |
| **Clap** | Drum | Clap, Cutoff 5 kHz, Resonance 20%, To cutoff +2 octaves, Time 200 ms, Decay 600 ms, Sustain 0%, Release 600 ms, Volume +6 dB, Drum on. Asked for: louder. We chose to make it as loud as the snare. | |
| **Cymbal** | Drum | Hiss, Type High, Cutoff 5 kHz, Resonance 10%, To cutoff +1 octave, Time 400 ms, Decay 2.5 s, Sustain 0%, Release 1.5 s, Drum on | |

**Using a preset** copies all its settings into the instrument. After that, the two are not connected. Notes that already sound [finish with the old sound](#what-happens-when).

## The Drum mark

| Topic | What ours does | Keep / change / skip |
|---|---|---|
| **Where it lives** | One on-off value saved with the sound, in presets and in songs. It changes nothing you hear. | |
| **Presets** | In **Defaults**, on for Kick, Snare, Hat, Clap, and Cymbal. Off for the other entries in that folder. | |
| **Save** and **Save as** | Keeps the mark. | |
| **Transpose** | With "Transpose also affects drums" off, notes whose instrument is marked are left alone. They also don't count when checking whether a note would leave C-0 to C-7. | |
| **Changing the mark** | Affects the next transpose. Notes already in the grid do not move. | |
| **Nothing else** | **Decided:** the app does not steer or limit where drums go. The mark must not lead to rules, hints or warnings about rows. | |

## What happens when

The rules for glides, stops and pattern breaks match [Ours: the grid](feature-spec.md#7-ours-the-grid).

| Event | Exact behaviour | Keep / change / skip |
|---|---|---|
| **Note** | On the exact sample of its step, the track's held voice is let go and a new voice starts. In the new voice everything restarts from its beginning: envelope, sweep, LFO, arpeggio, filter and waves. | |
| **Stop** | The held voice is let go and fades by its own Release. With nothing held, nothing happens. A stop never cuts another voice. | |
| **The time of the Length control is over** | **Decided.** The held voice is let go on that sample and fades by its own Release, exactly as at a stop. Nothing is held then. The time counts from the start of the note, for the song, a tap, a held key, HOLD TO HEAR and the export alike. A stop, the next note or letting go before that still ends it first. A Length in steps ends on the sample on which the player starts what is due at that place, whatever the tempo has done since the note began. In milliseconds, if the end falls between two samples, the later one counts. | |
| **Note whose instrument does not exist** | The held voice is let go, and nothing starts. Nothing is held then, so a glide note after it is a normal note. | |
| **New note over a fading one** | The old voice keeps fading by its own instrument's settings. Neither affects the other. | |
| **Glide note, voice held** | No new voice starts. The held voice slides from its current pitch in a straight line in Hz, taking the Glide time of the instrument that is sounding. Loudness moves to the new velocity over the same time. Envelope, sweep, LFO and arpeggio carry on, and the time of the Length control starts again. | |
| **Glide note right at the end of the Length** | The voice still counts as held, so it slides. With a Length of 1 step, a row of glide notes is one long sound, and with 0.9 steps each of them starts as a new note. | |
| **Glide note with another instrument** | The same. The sound keeps its instrument, and the glide note's own is ignored, even if it does not exist. | |
| **Glide note during a glide** | A new slide starts from wherever the pitch and loudness are now. | |
| **Glide note, nothing held** | A normal note with its own instrument. This includes a glide after a stop, after the time of the Length control, or after a sound that has ended by itself. | |
| **Pattern change, loop, rewind or jump while playing** | A held voice carries on until the next note or stop on its track. So none of these may use the start command below, because that cuts. | |
| **The slot of a sounding note is cut or cleared, or its note is undone** | The held voice carries on until the next note or stop on its track. **Decided.** Moving the note does the same, as a [proposal](feature-spec.md#how-long-notes-ring). | |
| **Start command** | A command inside the engine, not a button. Every voice on every track is cut at once, and the first notes start on that same sample. So every start sounds the same. If the engine gets the command while it is already playing, it starts again in the same way. | |
| **Play button** | While stopped, it gives the start command. While playing, it [stops the song and any take](feature-spec.md#live-recording) and lets go of every held voice, as in the next row. It never makes a playing song start again. | |
| **Playback stops** | Every held voice is let go and fades by its own Release, also one from a piano key that is still down. None is cut, and nothing new starts. One exception: when the song ends by itself, a note that the grid lets you hear [beside the track](#how-many-voices) sounds on until you let go or its Length is over. | |
| **Tapping a note or using STEP** | STEP only while stopped, but a tapped note [also while the song plays](feature-spec.md#details-that-follow-from-those-decisions), where it sounds beside the track and has [voices of its own](#how-many-voices). Each note plays on its own track, so it sounds as it does in the song, but a glide note plays as a normal one. It is held [for as long as you hold the slot or button](feature-spec.md#details-that-follow-from-those-decisions), even for many beats. [Starting to drag](feature-spec.md#dragging-notes-move-or-copy) lets it go too. | |
| **Letting go of a slot, button or key** | Lets go of the voice that this same press started, and of no other. If a newer note, a stop or the start command has already ended that voice, nothing happens. So every press needs its own number, and letting go must give that number, not just the track. A STEP can start several voices, and each is checked by itself. | |
| **Very short presses** | A voice from a tap, STEP or key is held for at least 10 ms, so that one which begins and ends within the same audio block is still heard. A newer note on its track replaces it at once all the same. | |
| **Piano keys and HOLD TO HEAR** | Play on the cursor's track for as long as you hold them, and behave there like a note in the song: they let go what is held, and the next note or stop of the song ends them. When [several keys are held](feature-spec.md#holding-several-keys) while Write is off, each has a track of its own. HOLD TO HEAR plays the note under the cursor, or C-2 if there is none. During a take, [Live recording](feature-spec.md#live-recording) says when a key is let go. | |
| **Choosing a waveform** | **Decided.** While the song is stopped, the instrument plays for a moment with the new waveform, exactly as when you [choose a sound](feature-spec.md#when-a-chosen-sound-is-heard): the note under the cursor, or C-2 if there is none, on the cursor's track. A second choice soon after ends the first sound. While the song plays, the choice adds no sound. The arrow keys over the waveforms count too, each time they get to another one, and tapping the waveform that is chosen already plays it again. The mouse wheel over the list of waves scrolls the list and chooses no wave. A waveform that changes in any other way, such as with undo, plays nothing. | |
| **An oscillator switched off or on** | An oscillator that is switched off ends within 5 ms, also in a note that is sounding. One that is switched on starts with the next note. | |
| **Several events close together** | Live events take effect at the start of the next audio block, in the order they came. A block can be very short, so there is no shortest time between two events. Two events on the same sample are handled one after the other, so the last one wins. A voice that is stopped or replaced on the sample it started makes no sound. [How many voices](#how-many-voices) says what happens to the others. | |
| **Changing a control while a note sounds** | All voices that play this sound follow, including fading ones. Undoing the change is heard in the same way. Nothing jumps, and [No sudden jumps](#no-sudden-jumps) gives the time for each control. | |
| **Putting another sound in the slot** | With SET, or by picking a preset or New Sound in the panel. As in the [feature spec](feature-spec.md#2-ours-tracks-instruments-and-mixing), only notes that start later use the new sound. A voice that already sounds, held or fading, finishes with the old one and all its settings, Release and Glide time included. A glide note starts no voice, so the voice it moves keeps the old sound. Undo of SET works the same way: only later notes get the old sound back. | |
| **Changing a time while a note sounds** | The new time applies from that moment. The level never jumps. A glide on its way goes on from where it is, at the new speed. | |
| **Changing Length while a note sounds** | A held voice that is already older than the new time is let go at once. Otherwise it ends when the new time is over, counted from its start. One that has been let go already keeps fading. The other of the two lengths keeps its value when the switch changes. | |
| **Changing Wave or Sub octave while a note sounds** | The old one fades out over 5 ms, they swap, and the new one fades in over 5 ms, both in a straight line. The new one is where it would have been if the note had started with it. | |
| **Changing Type while a note sounds** | The two filter outputs crossfade over 10 ms, in a straight line. | |
| **Changing the LFO target while a note sounds** | Each of the four targets has its own amount. The old target's goes to 0 while the new one's rises, as smoothly as a knob. | |
| **Changing the LFO's shape, speed or sync** | The LFO carries on from where it is in its cycle. The jump to another shape is smoothed like its [other jumps](#no-sudden-jumps). | |
| **Changing Tune, Fine, old Chord or Roll while a note sounds** | Tune and Fine move to their new values as smoothly as any knob, without restarting anything. If one of them takes an oscillator too high for the sample rate, or back, that oscillator [fades](#crossing-the-top-frequency). Old Chord and Roll apply from the next note. | |
| **Tempo change** | Glides, synced LFOs, arpeggios and a Length in steps continue from where they are, at the new speed, also in a held note. Times in ms and speeds in Hz do not change. | |
| **SLOW** | Doubles the step, so glides, synced LFOs, arpeggios and a Length in steps take twice as long. Times in ms and speeds in Hz do not change. | |
| **Shuffle** | Moves the notes only. Glides, synced LFOs, arpeggios and a Length in steps use the plain step. | |
| **Trying a sound while stopped** | Glides, synced LFOs, arpeggios and a Length in steps use the tempo the song has now, and SLOW if it is on. They count from the start of the note. | |
| **End of an export** | Every held voice is let go. How long the file then rings out is set in [Length](saving-and-export.md#length). It goes on until [no track has anything left to play](#how-many-voices). | |

## How one voice is built

Each oscillator has its own wave, sub, filter, sweep, envelope, LFO, **Pan** and **Volume**. **Glide**, the **Volume** for all four, the **Drum** mark and the **arpeggiator** belong to the whole sound.

**Order within one oscillator:** wave and sub, filter, its **Volume**, pan. The output of the voice is stereo in 32-bit floating point, separate for each track, and is never clipped inside the synth.

1. **Pitch.** The voice's note gives `f = 440 × 2^((note − 69) ÷ 12)` Hz, where C-2 is note 60. During a glide, `f` moves in a straight line. Each oscillator then multiplies by `2^(x ÷ 12)`, where `x` is that oscillator's Tune + Fine ÷ 100 + sweep + LFO, in semitones. Tune and Fine together are one number here, [the smoothed one](#no-sudden-jumps), and the rules for Tune below hold for that number.
2. **Wave.** Each oscillator has its own wave. None has harmonics above [the top frequency](#sample-rates). An oscillator that is itself above it is silent, and [fades on the way there and back](#crossing-the-top-frequency).
3. **Sub.** Each oscillator has its own sub. It is a square wave 1 or 2 octaves below the typed note, following the same pitch, with the same limit and fade. With `s` as the Sub level, the result is `(wave + s × sub) ÷ √(1 + s²)`, so Sub does not change the loudness much.
4. **Filter.** Each oscillator has its own two-pole state variable filter that stays stable while its cutoff moves, such as the one in [Cytomic's paper][svf] (checked 2026-12-23).
   - `Q = 0.7071 × 28.28^resonance`. Multiply the filter's input by `√(0.7071 ÷ Q)`, so that high resonance does not get too loud.
   - Low, Band and High are its three outputs. Band is the plain output, not levelled to 0 dB.
5. **Cutoff.** For each oscillator, add its knob, its sweep and its LFO in octaves, then keep the result between 20 Hz and 18 kHz, or [the top frequency](#sample-rates) if that is lower.
6. **Volume.** Multiply each oscillator's output by its own envelope, the velocity (0 to 1), its own LFO if it targets Volume, 0.356, and its own **Volume** control. The whole sound's **ALL FOUR** **Volume** applies to all four together. A full note is then −18 dBFS RMS in each channel.
7. **Pan.** Each oscillator has its own **Pan**. From −1 to +1: left is `cos((pan + 1) × 45°)` and right is `sin((pan + 1) × 45°)`.

**Envelope.** Each oscillator has its own envelope. Attack is a straight line from 0 to 1. After it, the level is `S + (1 − S) × 0.001^(t ÷ Decay)`. After the note is let go, the envelope is `L × 0.001^(t ÷ Release)`, where `L` is the level at that moment. So a Release of 1 s means 60 dB quieter after 1 s.

**An oscillator ends** when its own envelope is below 0.00001 (−100 dB) while fading, or while decaying with Sustain at 0%. Its output is then exactly zero. **A voice ends** when all its oscillators have ended, and its output is exactly zero.

**Sweep.** Each oscillator has its own sweep. Its level is `0.001^(t ÷ Time)`, counted from the start of the voice. Multiply it by that oscillator's To pitch and To cutoff. Letting go does not change it.

**LFO.** Each oscillator has its own LFO. It restarts with every new note, so a song sounds the same wherever you press play.

- **Shapes:** Sine starts at zero and rises. Ramp falls from +1 to −1. Square starts at +1. Random picks a new value from −1 to +1 each cycle.
- **Jumps** are smoothed, so they do not click. Every shape goes through this, so that changing the shape does not click either. It takes two smoothed copies of the LFO: one with a time constant of 1 ms for Pitch, and one with 5 ms for Cutoff, Volume and Pan. A new note starts both at the first value of the shape. The slower copy takes a little off fast movements: a Sine keeps 99% of its depth at 5 Hz, and 85% at 20 Hz.
- **Pitch:** `12 × amount³ × LFO` semitones. **Cutoff:** `4 × amount × LFO` octaves. **Pan:** add `amount × LFO`, then keep within −1 to +1.
- **Volume:** multiply by `1 − |amount| × (1 − s × LFO) ÷ 2`, where `s` is the sign of the amount.
- **Amounts:** each target has its own, and all but one are on their way to 0 or there already.

**Random numbers** must repeat exactly. Write the generator in whole-number maths, not the system's own, and never change it. Start it from the track and step number, so that a slot always sounds the same but two hats differ slightly. Give each oscillator's LFO its own stream. Notes played by hand count as step 1 of their track.

**Timing inside the synth.** Results must not depend on the audio buffer size. Slow-moving values may be worked out every 16 samples, counted from the start of the voice, sliding in between.

### No sudden jumps

A sound that changes at once clicks, and most of all on a high note. When Tune goes from −3 to 0 at once, the click is −75 dBFS at C-2, but −48 dBFS at C-6. So while a voice sounds, everything moves like this:

| What changes | How it moves |
|---|---|
| **Tune, Fine,** Sub, Cutoff, Resonance, Sustain, To pitch, To cutoff, LFO amount, Volume and Pan | Smoothly, with a time constant of 5 ms. It arrives within about 25 ms. Tune and Fine move in semitones and Cutoff in octaves. |
| The LFO's own jumps, on Cutoff, Volume and Pan | The same, 5 ms |
| Pitch jumps that belong to the sound: the next pitch of an arpeggio, and the LFO on Pitch | Smoothly, with a time constant of 1 ms. This is quick enough to keep them crisp. |
| Wave and Sub octave | 5 ms out, swap, 5 ms in |
| Width | A crossfade of 10 ms from the old width to the new one. If it has changed again meanwhile, the next crossfade follows. It does not glide, because that would shift the tone for a moment. A wave that goes out for another one keeps its width. |
| Type | A crossfade of 10 ms |
| An oscillator that crosses the top frequency | [A fade of 5 ms](#crossing-the-top-frequency) |
| A voice that is cut | A fade of 5 ms, also when [another voice takes its place](#how-many-voices). A straight line and half a cosine wave both passed the tests. |
| Attack, Decay, Release, Time, Glide, LFO speed, LFO sync, tempo and SLOW | At once, because they are speeds. The level, pitch or place in the cycle goes on from where it is. |
| Old Chord and Roll, as legacy settings | From the next note |

- **It does not matter how a control was changed:** by turning it, typing a number, a double-tap back to the default, undo of any of these, or automation. Each of these only sets the value to move to. None may set the value that is heard.
- **Another sound in the slot is not such a change.** A voice follows the controls only while the sound it started with is in the slot. The settings alone do not show whether someone turned a control or used SET, so the app has to tell the synth which one it was.
- **A new voice starts at the values it is set to.** It is silent at that moment, so there is nothing to smooth.
- **A new control** needs a row in this table before it is built.

### Keeping time

Glide, the arpeggiator, the synced LFO and a Length in steps count in plain steps.

- **Use the step length the sequencer gives,** in samples and with its fraction, as described in [its timing rules](../architecture.md#timing). At 120 BPM and 44,100 samples per second it is 5,512.5. Rounding that down would put the LFO 64 samples early after only 128 steps.
- **Each sample moves the LFO on** by 1 ÷ (cycle in steps × step length), from the exact sample on which the note starts.
- **A Length in steps counts from the exact place of its note.** The player starts each note on a whole sample, so up to half a sample beside that place, and says by how much. Without it, a new tempo during the note could end the Length a sample before a glide note. The sound would then start again instead of sliding.
- **The synth needs the step length all the time,** not only when a note starts, because the tempo and SLOW can change while a note is held.

### Sample rates

The synth supports **8,000 to 192,000** samples per second, and the app must not start it outside that. Low rates do happen: a Bluetooth headset used for calls [runs at 8,000 or 16,000][bt], and Windows does not always hide that.

**The top frequency is 0.45 × the sample rate,** and it limits two things:

| What | Limit | At 32,000 | At 44,100 | At 48,000 |
|---|---|---|---|---|
| Harmonics, chord notes and sub | The top frequency | 14,400 Hz | 19,845 Hz | 21,600 Hz |
| Cutoff, after adding the sweep and the LFO | 18 kHz, or the top frequency if that is lower | 14,400 Hz | 18,000 Hz | 18,000 Hz |

Without this, the filter becomes unstable when the cutoff passes half the sample rate. In our trial at 32,000, a fixed limit of 18 kHz made even the default sound blow up. The Cutoff knob still goes to 18 kHz, and the saved value does not change.

### Crossing the top frequency

Tune, a glide, the sweep, the LFO and an arpeggio can all take an oscillator over the top frequency while it sounds. At 44,100, a held Sine at C-6 goes from 4,186 to 33,488 Hz when Tune changes from 0 to +36, and the limit is 19,845 Hz. Going silent in the middle of the wave would click. So each oscillator does this for its own wave and sub:

| The pitch it should have | What the oscillator does |
|---|---|
| Goes above the limit | It stays at the last pitch it had below the limit, fades out over 5 ms in a straight line, and is then silent. |
| Is above the limit | It adds exactly nothing to the sound. |
| Comes back to the limit or below | It takes the new pitch at once, and fades in over 5 ms in a straight line. If it was still fading out, it turns round from the level it has, and its pitch moves on smoothly from where it stayed. |
| Is above the limit when the note starts, or when a new Wave or Sub octave comes in | It is silent from the start, without a fade. |

- **Look at where Tune and the arpeggio are going,** not only at how far their smoothing has got. If the pitch at the end of the move is above the limit, the oscillator stays where it is and fades out at once. So Tune from 0 to +36 never sweeps up through the high tones in between.
- **Smooth Tune and the arpeggio for each oscillator by itself.** One that is silent takes every new value at once, so it comes back at the right pitch, while the others are still on their way.
- **Never fade out at the new pitch.** 33,488 Hz is more than half the sample rate, so it would come out as a wrong tone of 10,612 Hz.
- **Its place in the cycle** moves on with the pitch it is playing, or while silent, with the pitch it should have. Coming back does not restart the wave.
- **Harmonics that cross** need no fade of their own, because the rest of the wave goes on. Whenever a new pitch is worked out, use the table that is safe for the higher of the old and the new one, from that moment on.
- **For Metal,** the pitch that counts is half the note's, because its loop lasts two cycles.
- **Crunch, Hiss and Clap** are noise and have no such limit.

## Chords in detail

**Chord and Roll are gone from the panel.** A chord from one note is now oscillators 2 and 3 at **Tune** +4 and +7 for major, or +3 and +7 for minor. When a sound has a `chord` without a `roll`, opening it turns each chord note into an oscillator and sets `chord` to `off`. An old sound with a `roll` becomes an arpeggiator with the same notes and speed when it opens, and sets `roll` to `off`.

- **Starting points.** Oscillators 1 to 4 start their wave at 0, ¼, ½ and ¾ of a cycle. This avoids a loud spike.
- **Glide.** Each oscillator keeps its ratio to the typed note, so the chord stays in tune all the way.
- **MIDI export. Decided:** a chord or a Roll never adds notes to the file. It holds [only the typed note](saving-and-export.md#only-the-typed-note), except that an arp note is written as its whole chord for the length of the note. The export spec also says how glides are written.

### Legacy Chord and Roll

This table stays for old sounds and files only.

| Chord | Semitones above the note | Keep / change / skip |
|---|---|---|
| Off | 0 | |
| Fifth | 0, 7, 12 | |
| Major | 0, 4, 7 | |
| Minor | 0, 3, 7 | |
| Sus 2 | 0, 2, 7 | |
| Sus 4 | 0, 5, 7 | |
| Diminished | 0, 3, 6 | |
| 7th | 0, 4, 7, 10 | |
| Major 7 | 0, 4, 7, 11 | |
| Minor 7 | 0, 3, 7, 10 | |

- **Every chord note is an oscillator of its own,** with its own wave at its own pitch. A chord of four notes therefore uses four oscillators, each with its own sub.
- **One voice per chord.** The chord notes are oscillators of one voice. Each oscillator has its own wave, sub, filter, sweep, envelope, LFO, **Pan** and **Volume**; **Glide**, the **Volume** for all four, the **Drum** mark and the **arpeggiator** belong to the whole sound.
- **Roll.** Legacy setting: one chord note at a time, lowest first, then round again. The pitch moves to the next one [within a few ms](#no-sudden-jumps), without a new attack. On opening, an old Roll becomes the arpeggiator with the same notes and speed; a Sub or a second oscillator moves along with it.
- **Crunch, Hiss and Clap** ignore Chord and Roll.
- **High notes.** Added notes may go above C-7.

**The names `chord` and `roll` stay known to the reader for good,** and never get another meaning. `roll` is only a legacy file setting. On opening, an old Roll becomes the arpeggiator; the file changes only when the person saves. Nothing else depends on Roll, so keep it that way.

## Drawn waves

**Built in test 53.** A sound holds at most one drawn wave for each oscillator, and it stays in the sound when another wave is chosen. While somebody draws, the drawing takes the place of **WAVE** and **DISPLAY** together, under **DRAW A WAVE**: one cycle in a single stroke, in the display. The next stroke replaces it until **Save** or **Cancel**.

Your own waves stand after the built-in ones in the list, for every sound of every song. A wave from another person's song plays, and stands only in the list of that oscillator; it does not go into the list for all songs by itself. The mouse wheel over the list of waves scrolls the list and chooses no wave. An older RibBit opens a song with a drawn wave, says that it was made with a newer version, plays it without the drawn wave and keeps the wave. The saved form is described in [Saving and export](saving-and-export.md#sound-controls).

## How many voices

The current limits are those in the code: `mostOscillators = 4` oscillators for each sound, `TrackVoices::mostWholeVoices = 4`, and `TrackVoices::voiceCount = 5` voices for each track. There are 16 tracks, and one more set of 5 voices beside each track, for [what the grid lets you hear while the song plays](feature-spec.md#details-that-follow-from-those-decisions). Do not calculate new totals from old trial counts.

| Where | Most voices |
|---|---|
| Each of the 16 tracks | 5: at most 4 held or fading, and the rest being cut |
| Beside each track, for what the grid lets you hear while the song plays | 5 more, by the same rules |

These limits always hold, however fast the events come:

1. **A stop never cuts anything.** It can leave all 4 voices of a track fading.
2. **A new note first lets the held voice go.** If 4 voices are then fading, the quietest is cut. That is the one with the lowest envelope × velocity.
3. **The new voice always starts on its exact sample.** It is never late and never left out.
4. **If all 5 voices are still in use,** the new one takes over the voice being cut whose output is lowest at that moment. The rest of that voice's fade is still heard. Work it out at once, with the controls as they are then, and add it to a short buffer that belongs to the track. The rest never lasts longer than 5 ms, so the buffer needs no more than that, however many voices are taken over.
5. **A track has nothing left to play** when all its voices have ended and that buffer has been played to its end. The synth as a whole is finished when that is true for all 16 tracks. Do not go by loudness, because an LFO on the volume can silence a note for a moment.

- **Do not shorten rule 4** by letting only the last output of the old voice die away. We tried that with a time constant of 1 ms. It was fine at C-2, but clicked at −31 dBFS at C-6.
- **In a song, rule 4 is almost never needed.** The shortest possible step is about 27 ms (280 BPM at full shuffle), and a cut takes 5 ms. Only keys, taps, STEP and the start command can come faster than that.
- **Worst case in the old trial (2026-12-25, before four oscillators and the arpeggiator):** 80 voices × (4 chord notes + 1 sub) = 400 oscillators, and as many again beside the tracks. This old count is kept only for the trial history; it is not a current limit. The current limits are in the code, as stated above.
- **The voices beside the tracks cost nothing that can be measured until one sounds.** All 80 voices of the song take 10.6% of the time that the sound thread has. One note from the grid adds 0.2%, and a fast turn of the wheel, which fills all 5 voices of a track, adds 0.7%.
- **How we measured that,** on 2026-12-25: on an Apple M4 Mac, with an optimised build at 48 kHz and blocks of 512 samples. We took the processor time of 4 seconds of sound, and the lowest of 5 rounds. Every track had a new note on every step, with the heaviest sound we found: Bump with Chord Major 7, Sub 100%, Resonance 50%, an LFO of 20 Hz and a Release of 10 s.
- **A pulse of its own width costs a third more,** because each oscillator reads the Saw twice: 13.8% for all 80 voices, and 18.5% while its Width moves 60 times a second. That is measured in the same way on 2026-12-26, with this pulse in place of Bump. Bump took 10.5% then, and 10.0% just before Pulse got its Width.
- **The other waves cost about the same at every width,** because each oscillator still reads one table. Only while Width moves does it read two: at 60 times a second, 16% for Saw, 19% for Sine and Voice, 24% for Metal and 11% for Crunch, where a steady Bump takes 11%. That is measured in the same way on 2026-12-27, but while the Mac had other work, so the numbers are rather too high.

Several loud tracks together can go above full scale, so the mixer needs a final safety limiter.

## What to save with a song

A song must sound the same on another copy of the app, so it never points to a preset on one device.

- **For every instrument in the song, even if no note uses it:** its number, name, Drum mark, synth version and all values named above, including `sound_volume` for all four, `wave_start`, the settings of each oscillator that was on, and each oscillator's own drawn wave. LFO speed and Length each remember two values. A file has the Width of a wave [only when it needs it](saving-and-export.md#the-width-of-a-wave-in-a-file).
- **Real values, not knob positions,** with enough digits to read back exactly the same number. Choices are saved by [their ids](#ids-of-the-choices), such as `saw`, never by place in the list.
- **Units:** times in ms, but `glide_time` in steps. Frequencies in Hz. `fine_tune` in hundredths of a semitone, `sweep_to_pitch` in semitones and `sweep_to_cutoff` in octaves. Percentages as 0 to 100, or −100 to 100. `pan` from −100 (left) to 100 (right). `volume` as a multiplier from 0 to 2.
- **Missing values** get the default, and a missing Width what the name of the wave says. Any control added later must have a default that leaves old sounds unchanged.
- **Values out of range** move to the nearest allowed value. Unknown ids play as the default, with a message.
- **From the grid:** each note's pitch, instrument, velocity and glide, plus the tempo and shuffle.

**The synth version** is a whole number called `synthVersion`, saved with each sound, in songs and in presets. It is 1 now, and 1 if missing.

- **It says which rules the sound was made with.** If a later version of the synth plays the same settings differently, the number goes up. Sounds with a lower number keep the old rules.
- **The app never raises it by itself.** New sounds get the newest number.
- **It belongs to the sound, not to the song,** because loading a preset can mix versions in one song.
- **A number newer than the app knows** plays by the newest rules the app has, and is kept when saving.
- **A new control or choice** does not need a new number, because its default leaves old sounds unchanged.

The file itself, and what the app says when something does not fit, are described in [Sound controls](saving-and-export.md#sound-controls). This is a complete sound in that form. None of its 29 values is the default, so it is a good test for saving. Width is not among them, because the wave is at 50%:

```json
{
  "name": "Nothing at its default", "drum": true, "synthVersion": 1,
  "settings": {
    "attack": 12.5, "chord": "minor_7", "cutoff": 4321.5, "decay": 456.25,
    "filter_type": "band", "fine_tune": 8, "glide_time": 2.75, "length_ms": 1234.5,
    "length_steps": "0.7_steps", "length_sync": "on", "lfo_amount": -37.5, "lfo_hz": 3.3,
    "lfo_shape": "random", "lfo_steps": "2.67_steps", "lfo_sync": "on",
    "lfo_target": "cutoff", "pan": -30.5, "release": 789.5, "resonance": 41.5,
    "roll": "3_per_step", "sub_level": 35.5, "sub_octave": 2, "sustain": 62.5,
    "sweep_time": 345.5, "sweep_to_cutoff": 1.75, "sweep_to_pitch": -7.25,
    "tune": -5, "volume": 1.3, "waveform": "chime"
  }
}
```

Exports always run at 44,100 samples per second, so they match between devices. Live sound uses the device's own rate. There, noise differs in detail but sounds the same.

## Room for what comes later

- **Step sequencer:** a sound can hold a list of steps. It works inside the voice. The grid only ever tells a sound four things: **start, glide, let go, and cut at once**. The first version already needs the last one, for the start command.
- **Echo and reverb:** they take the stereo sound of a track, so the synth does not change.
- **A second LFO or a bitcrusher:** new controls whose defaults do nothing.

Do not build any of these yet.

## Testing without ears

Every check renders to memory or a file, with no sound device. Run them at 44,100 and 48,000 samples per second on every change, and the Sample rates check at every rate it names.

**About the trial.** On 2026-12-23 we built this design as a throwaway program outside the project, to see whether the limits can be met. It ran on an Apple M4 Mac. It is not our app's code, and it has no mixer. It had 8 tracks, as the app had then, so its results for all tracks together, also the speed, are for 8. It was before four oscillators and the arpeggiator. The results are for the design as it was that day. It had all 18 waves, so the numbers of waves and of changes between them below are for those. The later old counts and tests below, dated 2026-12-25 to 2026-12-27 and including the 400 oscillators, are also from before four oscillators and the arpeggiator. The four pulses are [one wave](#the-width-of-a-wave) now, Clap and Snare have changed since, and the project's own tests check them. Current limits must be taken from the code, not from these old figures.

| Check | How | Pass | Trial result |
|---|---|---|---|
| Pitch | All 85 notes, Sine | Within 0.5 cent | 0.01 cent |
| Fine | Sine from −100 to +100, on low and high notes, at 8,000 to 192,000. Then every built-in sound with 100 more or less of Fine, compared with 1 more or less of Tune. | Within 0.1 cent. The two sounds are identical, byte for byte. | Not in the trial. The project's own tests check it. |
| Note start | Every preset at several start times | Identical once shifted by the exact number of samples | Identical |
| Envelope times | Sine at C-6, times from 1 ms to 2 s | Within 2% or 0.5 ms, whichever is larger | Within 0.11 ms |
| No clicks | Every control and every event, on low and on high notes. [Measuring clicks](#measuring-clicks) lists what to test and how. It also names [one extreme case](#a-known-limit-extremely-fast-presses) that is not part of this check. | Below −50 dBFS | −53.1 dBFS at worst, for a chord that starts over a fading one at C-5. Tune by 3 semitones at C-6: −90.7 dBFS. |
| No aliasing | Each wave from Sine to Metal, all 85 notes. Find the loudest tone below 18 kHz that is not a harmonic. | At least 80 dB below the loudest harmonic, or 60 dB for Metal | 96 dB, and 68 dB for Metal |
| Sample rates | At 8,000, 16,000, 32,000, 44,100, 48,000, 96,000 and 192,000: the default sound on all 85 notes. Then three waves and all filter types, with the cutoff pushed past its limit by the sweep and the LFO, and full Resonance. Then 300 random sounds. | No invalid numbers, peaks below +6 dBFS, exact silence at the end | All passed. The loudest was −2.9 dBFS. |
| Filter | Hiss, cutoff at 1 kHz, no resonance | −3 dB at the cutoff, within 1 dB. Low falls by 12 dB in the second octave above it, within 1.5 dB. | −3.2 dB, then 12.2 dB |
| Loudness | Each wave and chord at C-2 | −18 dBFS RMS in each channel, less the reductions under [Levels](#the-waveforms), within 1.5 dB | Within 1.3 dB |
| Velocity | 25, 50, 75 and 100% | The same share of full level, within 1% | Exact |
| Length | In ms, and in steps at several tempos and with shuffle. Then with a glide note, a held key, and the knob turned down or up while the note sounds. Compare with the same sound without a Length, let go on that sample. | Identical, byte for byte, with every buffer size. **Proposal:** where the knob is turned, turn it on the same sample in both sounds, in the other one to a Length that is never over. With an LFO, a sound in which nothing is turned is [not the same](#turning-length-while-an-lfo-plays). | Not in the trial. The project's own tests check it. |
| Glide | C-2 to G-2 over 4 steps | Within 0.5% of the straight line at ¼, ½ and ¾. Level steady within 0.1 dB. | 0.03%, and 0.002 dB |
| Chords | A major chord, held and gliding | Within 1 cent when held and 3 cents when gliding | 0.1 and 0.8 cents |
| Chord oscillators | Minor 7 with the sub, Sine. List the tones, leaving out the sub's own harmonics. | Four chord notes and the sub, at 0, 3, 7, 10 and −12 semitones | All five there |
| LFO depth | Pitch at 25% | Within 0.01 semitones of 0.188 | 0.187 |
| Tempo | Glide, synced LFO and roll at 40, 120 and 280 BPM | Right number of steps, within 1 ms | Within 0.02 ms |
| Tempo change | Change the tempo halfway through a glide. Hold one note with a synced LFO, change the tempo, then turn SLOW on. | The glide ends where the steps say, within 1 ms. Every LFO cycle starts within 1 sample of its place. | Within 0.02 ms, and within 1 sample |
| Staying in time | Hold one note for 10,240 steps, which is 320 full patterns, at 40, 97, 120, 133 and 280 BPM, with LFO cycles of 2, 2⅔ and 32 steps | Every cycle starts within 1 sample of 60 ÷ BPM ÷ 4 seconds × steps. The same against the sequencer's own steps. | Within 1 sample. With rounded steps it would be 5,120 samples off at 120 BPM. |
| Another sound in the slot | On two tracks, let one note be held and one fade, both with instrument 1. Turn a control, and 2 ms later put another preset in that slot with SET. Turn a control of the new sound, then play a third note with instrument 1. Undo the SET, and play a fourth. | The held and the fading note are the same as without the SET, byte for byte. The third note is exactly the new sound, and the fourth exactly the old one. | Passed for all 420 pairs of our presets. If sounding notes followed the SET, all 420 would fail. |
| A control turned while notes sound | One note held and one fading, both with instrument 1. Turn Volume down to a quarter, then undo that. | 50 ms later, both notes are 12 dB quieter, and after the undo both are back. The fading one keeps fading meanwhile. | Passed |
| Same every time | Render a song twice, and with buffers of 1, 37, 441, 512 and 4,096 samples | Every byte identical | Identical, also while 300 voices were being taken over |
| Same after saving | Save, reopen and render the [sound with no default values](#what-to-save-with-a-song) and 300 random ones | Every setting is the same, and every byte of the sound | Identical, with the trial's own reading and writing. The app's is not built yet. |
| Same on other computers | Compare Windows, Mac, iPad and Android at 44,100 | No sample differs by more than −90 dBFS | Two processor types on one Mac: 9 of 705,600 samples differed, by −175 dBFS at most. Windows not tried. |
| Any sound is safe | 300 random sounds, one track | No invalid numbers, peaks below +6 dBFS, exact silence at the end | All passed. The loudest was −3.3 dBFS. |
| Voice limit, in a song (old trial, 2026-12-25, before four oscillators and the arpeggiator) | A new 4-note chord with sub on every step at 280 BPM, all tracks, longest Release | Never above 80 voices or 400 oscillators, and no note lost | With 8 tracks, the limits were 40 and 200. It reached both, and none was lost. |
| Voice limit, by hand | One minute of random notes, glides, stops and start commands on all tracks, 0 to 10 ms apart and often on the same sample. Also stop a track that has 3 voices fading, then play a note. | Never more than 5 voices on a track, and 5 more beside it. Every new note starts on its sample. No invalid numbers, and exact silence at the end. | 34,569 events with 20,790 new notes. All passed. The trial had no voices beside the tracks. |
| Start command | Give it while 4 voices sound on every track, and again while a song plays. | The first notes start on that sample. All older voices are gone 5 ms later. From 20 ms on, the sound is the same as after a start in silence, within −90 dBFS. | Passed, with no difference |
| Play button | Press it while a song plays and a piano key is down. Then press it again. | The first press stops playback and the take. No voice is cut, none starts, and each held voice fades by its own Release. The second press gives the start command. | Passed. All 8 held voices fell by 6 dB in 100 ms with a Release of 1 s. The trial cannot record, so the take is not tested. |
| Taps and STEP | Let go after 0, 1, 30 and 100 ms, and after 3 beats. Also STEP with three notes. | Held for 10 ms or until you let go, whichever is later. After 3 beats, the note is still at its full level when you let go. | Passed |
| Letting go of an old press | Press a note, then replace it on the same track by a key, a tap, a STEP or the start command. Then let go of the first press, also within its first 10 ms. After that, one minute of random presses, let go in any order. | The newer note sounds as if the first press had never been let go, byte for byte. | 27 of 27 cases passed. When letting go gave only the track, 14 of them failed. In the random minute, 1,480 of 2,429 let-goes came after the note had been replaced, and none ended another note. |
| Over the top frequency | See [Measuring clicks](#measuring-clicks) | Below −50 dBFS in both directions, and below −90 dBFS while above the limit | −73.5 dBFS for Tune, and −66.1 dBFS at worst for everything else. Without the fade, a click of −24 dBFS. |
| Speed | The song from the first voice limit check | At least 4 times faster than real time on the hosted Windows machine | About 15 times, going by processor time |
| Silence at the end | All tracks sound, with different Releases, one of them the longest. Let go of everything and look at the finished mix, after the mixer. Then the same with one note that an LFO silences for a moment. | The synth says it is finished only once every track is. After that, and the limiter's 2 ms delay, every sample of the mix is exactly zero. A quiet moment does not count as the end. | All 8 tracks added up: finished after 16.67 s, and exactly zero from then on. The note was silent for a moment, came back, and ended after 3.33 s with a Release of 2 s. |
| Drums | The five drum presets | Each ends by itself without a stop. The kick falls below 60 Hz within 30 ms. The clap has at least three bursts, averaged over many notes. | All passed. The kick took under 20 ms, and the clap had four bursts. |

### Turning Length while an LFO plays

Turning any knob starts a new stretch of smoothing, up to 16 samples long. An LFO then moves along slightly different straight lines from there on. So a note whose Length is turned differs from the same note left alone, even if it ends on the same sample.

Measured on 2026-12-24 with main `24330a5e`, on a Mac at 44,100 samples per second: the largest difference between two samples of the left side, in dBFS. Length went from Off to 9 seconds during a note of half a second, at 8 moments. The sound was a Square with Sustain 60%, Decay 400 ms and Release 80 ms, on three notes, with Cutoff at 2,000 and 8,000 Hz.

| LFO | On Pitch, Sine | On Pitch, worst shape | On Cutoff, Sine | On Cutoff, worst shape |
|---|---|---|---|---|
| 7 Hz, 10% | −127.5 | −127.5 | −108.9 | −105.3 |
| 7 Hz, 40% | −91.3 | −91.3 | −70.8 | −70.8 |
| 7 Hz, 100% | −52.0 | −52.0 | −50.6 | −50.6 |
| 20 Hz, 100% | −41.0 | −18.8 | −42.6 | −33.2 |

Without an LFO, both were the same, byte for byte. This is a difference between two recordings and not a click, and nobody has judged it by ear. So there is no limit for it here.

### Measuring clicks

A click is a short burst of high sound that nobody asked for. So first use sounds that have nothing above 8 kHz of their own. **Anything up there is then a click.**

1. Take Sine with full velocity, Release 100 ms and the rest at default. Its peak is −15 dBFS. **Test it at C-2, C-5 and C-6,** because a low note hides clicks that a high one shows. For chords, Roll and the LFO on Pitch, use notes an octave lower, so that nothing goes above C-6.
2. Start the note, wait 250 ms, then make one change. Do this 24 times, starting 17 samples later every time, so that the changes fall all over the wave's cycle. Keep the worst result. Then do the same with the change back.
3. Filter the result with an 8th-order Butterworth high-pass at 8 kHz, once forwards and once backwards. Take the largest sample, from 5 ms before the change on.
4. **Check the measurement itself,** always with Sine at C-2 at 48,000 samples per second: set the sine to zero right after one of its peaks. That must give −24.5 dBFS, within 0.5 dB. Another note or sample rate gives another number, so use only this one. It checks the method and does not change the limit, which is −50 dBFS at every note and rate.

With Resonance up, also keep the cutoff no higher than the pitch of the note. Far above it, the filter itself rings above 8 kHz, and that belongs to the sound.

**Tune by three semitones has a test of its own,** because a double-tap on Tune does just this. Use Sine at C-6, which is 3,520 Hz with Tune at −3 and 4,186 Hz at 0. Make the change after 250 ms, and in 49 more runs 16 samples later every time. These results are calculated, in dBFS, without the trial program. Its own worst results were within 0.5 dB of them:

| Sine at C-6 | Sample rate | At once, after 250 ms | At once, worst of 50 | With 5 ms, after 250 ms | With 5 ms, worst of 50 |
|---|---|---|---|---|---|
| Tune from −3 to 0 | 44,100 | −48.2, fails | −47.7, fails | −95.5 | −95.4 |
| | 48,000 | −49.1, fails | −48.5, fails | −95.7 | −95.3 |
| Tune from 0 to −3 | 44,100 | −48.1, fails | −47.7, fails | −91.2 | −90.9 |
| | 48,000 | −49.0, fails | −48.5, fails | −91.5 | −90.7 |

**The [top frequency](#crossing-the-top-frequency) needs two more tests.** Both have the same limit of −50 dBFS:

- **Tune:** use Sine at C-6. Change Tune from 0 to +36, and in other runs from +36 to 0. Do each 50 times, starting 16 samples later every time. Measure as in step 3. Nothing above 8 kHz belongs there, because the tone stays at 4,186 Hz for as long as it sounds. From 10 ms after a change up, the sound must be below −90 dBFS.
- **Everything else that moves the pitch:** use Sine at C-6 with Tune at +24, or +25 at 48,000 samples per second. That is about 17 kHz. Cross the limit in both directions with the LFO, the sweep, glides, Roll and a held chord, but keep the pitch above 10 kHz, for example with an LFO amount of 69%. Nothing below 8 kHz belongs there then, so use a low-pass at 8 kHz in step 3 instead.

**Other waves have high sound of their own,** so they need a comparison:

- **Changing the wave, Type or the sub:** make three recordings that start on the same track and step, so that the noise is the same: the old setting all the way, the new setting all the way, and the change after 250 ms. Before the change, the third must be the same as the first, byte for byte. For 50 ms after it, it may be no more than 0.003 (−50 dBFS) above the louder of the other two, comparing the largest samples above 8 kHz. From 100 ms after it, it must be the same as the second, within −90 dBFS.
- **The same on high notes:** look only at a gap between the harmonics, where any sound is a click. For Wave at C-6 that is 6,279 Hz, give or take 700. With Metal, use C-7 and the same gap. For the sub it is 7,325 Hz, give or take 350, at C-7.
- **Width** (not in the trial): jumps between seven pairs of widths, as for a change of the wave, and in gaps between the harmonics at C-6 and C-7. Also a slider that goes down and up again with a new width every 10 ms. It may be no more than 0.003 above the loudest of all these widths when held, and stay below −50 dBFS in the gap at C-6. With Metal, use C-7 and the same gap. Crunch is noise and leaves no gap, so only the first of the two limits counts for it. Every wave that has a Width must pass, at both sample rates.
- **Tune on other waves:** on its way, the pitch passes notes that can be brighter than both ends. So compare with the loudest of all the held pitches from the old one to the new one, in steps of ⅛ semitone, set with Fine because Tune moves in whole semitones. The change may be no more than 0.003 above that. A pitch that jumps still fails: tried 24 times, 17 samples later every time, it gets 0.0036 above. From 100 ms after it, the loudness must be that of the new setting, within 0.1 dB. Every wave with a Width must also pass at 5, 12.5, 25 and 41.7%, apart from Crunch, which is noise.

This is what the trial covered. Every row was run at 44,100 and 48,000.

| Method | Changes | Notes | Worst result |
|---|---|---|---|
| Sine, nothing above 8 kHz | Stop, also with the shortest Release. New note, also with chords and with the LFO. Glide note, cutting the quietest voice, ten presses 1 to 4 ms apart with 4 voices sounding, the start command, and the start command twice, 0.5 to 4 ms apart. | C-2, C-5, C-6 | −53.1 dBFS |
| | Volume, Pan, Cutoff, Resonance, Type, Attack, Decay, Sustain, Release, To pitch, To cutoff, Time, Chord and Roll. Glide and the tempo during a glide. Cutoff also with full Resonance. | C-2, C-5, C-6 | −54.0 dBFS |
| | Tune by 1, 3, 7, 12, 24 and 36 semitones, down and back. Also turned back halfway, and moved every 3 ms. | C-2, C-5, C-6 | −70.2 dBFS |
| | LFO target, shape, speed, sync and amount, for all four shapes on all four targets. The LFO and Roll just running, the LFO on Cutoff also with full Resonance. | C-2, C-5, C-6 | −53.5 dBFS |
| | 150 times all these controls at once, but without an LFO on Pitch or Cutoff. Also 60 times a random one every 4 ms, for 240 ms. | C-2, C-5, C-6 | −62.0 dBFS |
| Crossing the top frequency | Sine, with Tune from 0 to +36 and back | C-6 | −73.5 dBFS |
| | From about 17 kHz: the LFO at 20 Hz in all four shapes, To pitch, glides of ¼ and 4 steps, Roll, a held chord, and Tune over and back within 2 ms | C-6 | −66.1 dBFS |
| Three recordings | All 306 changes from one wave to another, all changes of Type with Saw and with Hiss, Sub octave, and Sub from 0 to 100% and back | C-2 | 0.0002 (−74 dBFS) above the louder one |
| Gap between the harmonics | All 210 changes between the waves from Sine to Metal | C-6, C-7 | −61.8 dBFS. A hard cut gives −32. |
| | Sub octave, and Sub from 0 to 100% and back, with three waves | C-7 | −70.6 dBFS. A hard cut gives −35. |
| Tune on other waves | By 1, 3, 7, 12, 24 and 36 semitones up and down, for all 15 waves from Sine to Metal, also over the top frequency | C-2 to C-6, every octave | 0.0025 (−52 dBFS) above the loudest held pitch. At once, 496 of the 10,800 changes failed. The loudness afterwards was right within 0.02 dB, tried for 1 semitone at C-3 to C-5 and for 36 at C-6 and C-7. |

- **Other sample rates:** the Sine rows at C-6 also passed at 32,000, 96,000 and 192,000, with −50.5 dBFS at worst, for the LFO on Cutoff with full Resonance at 192,000.
- **Not covered:** changes of Wave between a tone and noise, or between two noises, on notes other than C-2. Noise has no gap to look at. The fade is the same one.

### A known limit: extremely fast presses

**Ten presses about 0.1 ms apart can click.** This is on one track at C-6, with 4 voices already sounding. The starts and fades of so many voices then add up. Nothing in the design rules out such presses. We accept this and add no rule for it, and it is not one of the required tests.

| Sample rate | 32,000 | 44,100 | 48,000 | 96,000 | 192,000 |
|---|---|---|---|---|---|
| Worst result, in dBFS | −47.6 | −48.0 | −48.8 | −49.9 | −52.9 |

We tried 20 to 23 spacings up to 1 ms at each rate. Only the one nearest to 0.1 ms went over −50 dBFS, and at 192,000 none did.

These checks cannot say whether a sound is good. The presets should be heard as soon as the synth makes sound, the snare, clap and cymbal first.

## Where the ideas come from

We used other synths for ideas about features only. We copied no code, presets, sounds, text or looks. All links were checked on 2026-12-23.

**miniBit 1.8,** the reference for the first version. All of this is **Read**, from its [product page][mb] and [user guide][mb-m]:

- One oscillator with 18 waveforms, plus a square sub oscillator an octave below ([product page][mb]).
- A 12 dB ("2-poles") filter, low-pass or high-pass ([product page][mb]).
- Envelopes for volume and pitch, and one LFO with sync, for pitch, volume, cutoff or downsampling ([guide, p. 6][mb6]).
- A step sequencer, 8 steps by default ([guide, p. 10][mb10]), and drawn waveforms of 32 steps ([guide, p. 8][mb8]).

**Eden,** a later direction, is the synth in **NanoStudio 1**. NanoStudio 2 has a different one, [Obsidian][ns2]. This is **Read**, from the version 1.45 manual. The maker's site did not load for us, so the links go to the Internet Archive.

- Two oscillators that can be mixed, detuned, ring-modulated or synced ([p. 22][ns22]).
- A filter with its own envelope ([p. 24][ns24]), four LFOs and a spare envelope ([p. 26][ns26]).
- A page that connects each of them to almost any setting ([p. 27][ns27]).

## What we could not confirm

- **How it sounds.** The drum ratings in part 1 are expectations, based on measurements only.
- **Speed and exact sameness on Windows, iPad and Android.** Only one Mac was tried.
- **Which 18 waveforms miniBit has.** Its page and guide do not list them. Ours were chosen without them, so some basic ones, such as square and saw, are surely in both.
- **Whose glide time iSequence uses** when a glide note has another instrument. The grid spec could not tell either, and proposes the same rule as here.

[mb]: https://www.audiothing.net/instruments/minibit/
[mb-m]: https://www.audiothing.net/docs/AudioThing_miniBit.pdf
[mb6]: https://www.audiothing.net/docs/AudioThing_miniBit.pdf#page=6
[mb8]: https://www.audiothing.net/docs/AudioThing_miniBit.pdf#page=8
[mb10]: https://www.audiothing.net/docs/AudioThing_miniBit.pdf#page=10
[ns22]: https://web.archive.org/web/20191009233553/https://www.blipinteractive.co.uk/nanostudio1/user-manual/NS1UserManual.pdf#page=22
[ns24]: https://web.archive.org/web/20191009233553/https://www.blipinteractive.co.uk/nanostudio1/user-manual/NS1UserManual.pdf#page=24
[ns26]: https://web.archive.org/web/20191009233553/https://www.blipinteractive.co.uk/nanostudio1/user-manual/NS1UserManual.pdf#page=26
[ns27]: https://web.archive.org/web/20191009233553/https://www.blipinteractive.co.uk/nanostudio1/user-manual/NS1UserManual.pdf#page=27
[ns2]: https://web.archive.org/web/20210413223049/https://www.blipinteractive.co.uk/nanostudio2/
[svf]: https://cytomic.com/files/dsp/SvfLinearTrapOptimised2.pdf
[bt]: https://learn.microsoft.com/en-us/windows-hardware/drivers/bluetooth/bluetooth-classic-audio
