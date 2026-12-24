# Synth design, for Louie to mark up

**This is a proposal,** except where it says **Decided**. Cross things out, write in the empty cells, or just answer [the choices](#the-choices-left).

- **[Part 1](#part-1-for-louie)** is for Louie and takes a few minutes.
- **[Part 2](#part-2-for-builders)** has the exact details: controls, waveforms, presets, behaviour and tests.

Nobody has listened to this design yet. Building can start with the suggested answers.

---

# Part 1: for Louie

## The short version

One small synth makes every sound, chiptune first, on one page. The grid stays visible above it.

**Decided, from your answers:**

- An envelope, a filter, about 18 waveforms including noise, and a sub octave.
- An LFO, with a switch that syncs it to the tempo.
- Drums are ordinary presets that you can open and change. There are no samples.
- Later, in this order: a small step sequencer inside a sound, then drawing your own waveforms.

**What we suggest adding:**

- A **sweep**, which bends the pitch or the filter at the start of each note. Kicks, lasers and plucks need it.
- A **Chord** setting, so that one note plays a whole chord.

```
|<-------------------------------- 1264 units --------------------------------->|
+-------------------------------------------------------------------------------+
| < PRESET NAME >    SAVE AS    HOLD TO HEAR    DRUM [ ]                  CLOSE |  36
+------------------+------------+-------------------+----------------+----------+
| WAVE             | SOUND      | FILTER            | ENVELOPE       | LFO      |
|                  | Tune       | Type              | Attack   Decay | Shape    | 132
| 18 buttons,      | Sub        | Cutoff            | Sustain        | Speed    |
| 6 across         |            | Resonance         | Release        | Sync     |
| and 3 down       +------------+-------------------+----------------+          |
|                  | Sub octave | SWEEP             | Chord    Roll  | Target   |
|                  | Glide      | To pitch          | Volume   Pan   | Amount   | 132
|                  |            | To cutoff   Time  |                |          |
+------------------+------------+-------------------+----------------+----------+
        328             152              228               304           228
```

This shows sizes and grouping, not the visual design.

## Making a sound

1. Pick a preset, or start from New Sound.
2. Tap one of the 18 waveforms. They are all in view, so there is no list to scroll.
3. Turn a knob or two. Cutoff, Decay and Release change the most.

HOLD TO HEAR plays the sound while you press it, because the panel covers the piano keys. The sound also changes live while the song plays. SAVE AS keeps it as your own preset. Changing a preset never changes the original, or other songs.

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
- **One note per row:** drums that hit together need their own rows, for example kick on row 1, snare on row 2 and hat on row 3. Drums that never hit together can share a row. There, each new drum makes the old one fade.
- **Transposing:** each drum preset carries a Drum mark, shown as a switch at the top of the panel. Transpose leaves marked sounds alone, unless "Transpose also affects drums" is on. You can switch the mark on for your own drums.

## Chords from one note

You decided that a slot always holds one note, and that a synth sound may turn it into a chord. **We suggest building that now,** not waiting for the step sequencer. It takes two simple controls, and it worked in our test program.

- **Chord** picks the kind, such as Major or Minor. The note you type is the bottom one, and the synth adds the rest.
- **Roll** plays the chord's notes one after another, very fast, like old game music. When it is off, they sound together.
- **To change between major and minor,** use two sounds, such as Major Pad and Minor Pad. Both can sit on the same row.
- **A glide** slides the whole chord, and it stays in tune.
- **MIDI export** writes every note of the chord, so other programs play it right.

The step sequencer can add your own patterns of notes later. It plays notes one after another, so it would not replace Chord.

## Later, or somewhere else

| What | Where it stands |
|---|---|
| Step sequencer inside a sound | **Decided:** first thing to add later |
| Drawing your own waveforms | **Decided:** after the step sequencer |
| Echo and reverb, with sync to the tempo | **Decided:** they come in a later version, with the rest of the **effects rack**. Any sound can use them there. |
| A bigger synth in the direction of Eden | A later direction |
| Bitcrusher, for a rougher sound | **Decided:** not in the first version. It comes later. |
| Other ideas for later | A second LFO, a "surprise me" button |

## The choices left

The first two matter most, because changing them later means redoing work.

| No. | Question | Suggested answer | Your answer |
|---|---|---|---|
| 1 | Should chords from one note, with the fast Roll, be in the first version? | Yes | |
| 2 | Is one simple sweep for pitch and filter enough? miniBit has a full pitch envelope with more knobs. | Yes. It keeps the page small, and the drums work with it. | |
| 3 | The LFO moves one thing at a time: pitch, filter, volume or left-right. Is that enough? | Yes | |
| 4 | Are these the right [18 waveforms](#the-waveforms)? Drop or swap any you like. | Keep all 18 | |
| 5 | Which [presets](#the-presets) are missing? | None to start with | |
| 6 | Should MIDI export write all the notes of a chord, or only the one you typed? | All of them, with a switch for only the one | |

---

# Part 2: for builders

| Label | Meaning |
|---|---|
| **Decided** | Louie has answered. |
| **Read** | From the maker's own page or manual, with a link. |

Everything else is **Proposal**. The rules for the grid are in [Ours: the grid](feature-spec.md#7-ours-the-grid).

- **Step:** one unshuffled step, 60 ÷ BPM ÷ 4 seconds, rounded down to a whole sample as the grid does.
- **Voice:** one sounding note, with its chord notes and sub.
- **Held:** started and not yet let go. **Fading:** let go, but still sounding.

## The controls

There are 21 controls on the panel, plus Volume, Pan and Glide. Volume, Pan and Glide are the same settings as on the instrument strip.

The panel is 1264 units wide and 300 high. Each control gets a cell 76 wide and 132 high, in two rows, with one cell to spare under the LFO. Each wave button is about 54 by 88. The five blocks and the four gaps of 6 between them add up to 1264.

**How controls respond.** `k` is the control's position, from 0 to 1.

| Response | Formula |
|---|---|
| Linear | `min + (max − min) × k` |
| Log | `min × (max ÷ min)^k` |
| Squared | `max × k²` |
| Cubed, two-way | `max × (2k − 1)³`, zero in the middle, for fine control near zero |
| List | A choice, or whole numbers |

Knobs show real values, such as Hz, ms or semitones. Double-tap or double-click returns a control to its default. The names in `code` are the names to use when saving.

### Features decided by Louie

The features are decided. The exact ranges, defaults and responses are our proposal.

| Control | What it does | Range and unit | Default | Response | Keep / change / skip |
|---|---|---|---|---|---|
| **Wave** `waveform` | The basic tone, or noise. | The 18 [waveforms](#the-waveforms) | Square | List | |
| **Tune** `tune` | Moves the whole sound up or down from the note. | −36 to +36 semitones | 0 | List | |
| **Sub** `sub_level` | Adds a square wave below the note, for weight. | 0 to 100% | 0% | Linear | |
| **Sub octave** `sub_octave` | How far below the sub plays. | 1 or 2 octaves | 1 | List | |
| **Type** `filter_type` | What the filter lets through: Low is darker, High is thinner, Band is both. | Low, Band, High | Low | List | |
| **Cutoff** `cutoff` | Where the filter starts to cut. | 20 Hz to 18 kHz | 18 kHz | Log | |
| **Resonance** `resonance` | Boosts the sound at the cutoff, up to a whistle. It never sounds by itself. | 0 to 100% | 0% | Linear | |
| **Attack** `attack` | Time to reach full loudness. | 1 ms to 5 s | 1 ms | Log | |
| **Decay** `decay` | Time to fall from full loudness to Sustain. | 10 ms to 10 s | 300 ms | Log | |
| **Sustain** `sustain` | Loudness while the note is held. At 0% the note ends by itself, as drums do. | 0 to 100% | 100% | Linear | |
| **Release** `release` | Fade-out time after a note is let go. | 10 ms to 10 s | 50 ms | Log | |
| **LFO shape** `lfo_shape` | How the LFO moves something by itself: smoothly, falling then jumping back, switching, or in random steps. | Sine, Ramp, Square, Random | Sine | List | |
| **LFO speed**, sync off `lfo_hz` | How fast it moves. | 0.05 to 20 Hz | 5 Hz | Log | |
| **LFO speed**, sync on `lfo_steps` | Length of one cycle. The same knob, with its own remembered value. | 32, 16, 12, 8, 6, 4, 3, 2⅔, 2, 1⅓, 1 or ½ steps | 4 steps (one beat) | List | |
| **LFO sync** `lfo_sync` | Makes the speed follow the tempo of the song. | Off, On | Off | List | |
| **LFO target** `lfo_target` | What it moves. | Pitch, Cutoff, Volume, Pan | Pitch | List | |
| **LFO amount** `lfo_amount` | How far it moves it. Negative turns the shape upside down. | −100 to +100% | 0% | Linear | |
| **Volume** `volume` | Loudness of the instrument. | Silent to +6 dB. Saved as a multiplier from 0 to 2. | 0 dB (1.0) | Squared | |
| **Pan** `pan` | Left or right. | 100% left to 100% right | Centre | Linear | |
| **Glide** `glide_time` | How long a glide note takes to slide. | ¼ to 16 steps | 1 step | Log | |

At 100%, the LFO moves its target this far:

| Target | At 100% | In between |
|---|---|---|
| Pitch | 12 semitones each way | Cubed, so 25% is a gentle vibrato of about 0.2 semitones |
| Cutoff | 4 octaves each way | Linear |
| Volume | Down to silence and back. It never gets louder than without the LFO. | Linear |
| Pan | Fully left to fully right, from the Pan setting | Linear |

### Our additions

| Control | What it does | Range and unit | Default | Response | Keep / change / skip |
|---|---|---|---|---|---|
| **To pitch** `sweep_to_pitch` | The sweep starts the note this far above or below its pitch, then falls into place. Kicks and lasers need it. | −48 to +48 semitones | 0 | Cubed, two-way | |
| **To cutoff** `sweep_to_cutoff` | The same for the filter. It gives plucks their snap. | −8 to +8 octaves | 0 | Linear | |
| **Time** `sweep_time` | How long the sweep takes. | 10 ms to 10 s | 200 ms | Log | |
| **Chord** `chord` | Adds notes above the one played. | Off, Fifth, Major, Minor, Sus 2, Sus 4, Diminished, Seventh, Major 7, Minor 7 | Off | List | |
| **Roll** `roll` | Plays the chord's notes in turn, very fast, not together. | Off, or 1, 2, 3, 4, 6 or 8 notes per step | Off | List | |
| **Drum** `drum` | Marks the sound as a drum. It changes no sound. | Off, On | Off | List | |

The defaults together are the sound of a new instrument: a plain square wave.

Louder and softer notes need no control. Loudness follows velocity in a straight line, as the grid spec measured in iSequence.

### Ids of the choices

A song or preset saves each choice as one of these fixed ids, as text. They are in the same order as the choices in the tables above.

| Control | Ids |
|---|---|
| `waveform` | Beside each name in [the waveforms](#the-waveforms) |
| `filter_type` | `low`, `band`, `high` |
| `lfo_shape` | `sine`, `ramp`, `square`, `random` |
| `lfo_steps` | `32_steps`, `16_steps`, `12_steps`, `8_steps`, `6_steps`, `4_steps`, `3_steps`, `2.67_steps`, `2_steps`, `1.33_steps`, `1_steps`, `0.5_steps` |
| `lfo_sync` | `off`, `on` |
| `lfo_target` | `pitch`, `cutoff`, `volume`, `pan` |
| `chord` | `off`, `fifth`, `major`, `minor`, `sus_2`, `sus_4`, `diminished`, `seventh`, `major_7`, `minor_7` |
| `roll` | `off`, `1_per_step`, `2_per_step`, `3_per_step`, `4_per_step`, `6_per_step`, `8_per_step` |

- **An id never changes** and is never used again for something else. The name on screen can change.
- **An id is only a label.** Do not work out a number from it: `2.67_steps` is exactly 8 ÷ 3 steps, and `1.33_steps` is exactly 4 ÷ 3.
- **Tune and Sub octave** are whole numbers, so they are saved as numbers.
- **Drum** is saved as true or false, next to the instrument's name.

## The waveforms

**Decided:** a choice of about 18, including noise, which we generate ourselves. The list and recipes are our own.

| Name | Sounds like | One cycle, from `t` = 0 to 1 | Keep / change / skip |
|---|---|---|---|
| **Sine** `sine` | Pure and smooth | `sin(2πt)` | |
| **Triangle** `triangle` | Soft, a little brighter | Straight lines: 0 up to 1, down to −1, back to 0 | |
| **Stair Triangle** `stair_triangle` | Soft with a gritty edge, good for bass | 32 equal steps. Levels 0 to 15 going up, then 15 to 0 going down. | |
| **Saw** `saw` | Bright and full | A straight line from −1 to 1 | |
| **Stair Saw** `stair_saw` | Rough and brassy | 8 equal steps going up | |
| **Square** `square` | Hollow, the classic game lead | High for ½, low for ½ | |
| **Pulse 25** `pulse_25` | Nasal and clear | High for ¼, low for ¾ | |
| **Pulse 12** `pulse_12` | Thin and reedy | High for ⅛, low for ⅞ | |
| **Pulse 6** `pulse_6` | Very thin and buzzy | High for 1⁄16, low for 15⁄16 | |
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

**Levels.** Take the average out of each wave, then scale it to the same power (RMS 0.5), but with no peak above 1.25. That leaves Pulse 12, Voice and Pulse 6 a little quieter, by 0.5, 2.3 and 3.8 dB. Clap gets the same scaling as Hiss, before the bursts are applied.

**Aliasing** is a harsh, out-of-tune sound that appears when a digital wave has tones too high for the sample rate.

| Waves | What to do |
|---|---|
| Sine to Metal, and the sub | **Avoid it.** Build each wave from its harmonics, as tables that leave out every harmonic too high for the note. The steps in Stair Triangle, Stair Saw and Metal still sound rough, but stay in tune. |
| Crunch | **Keep it, on purpose.** It jumps on whole samples. On noise, the extra roughness is part of the sound. |
| Hiss and Clap | **Nothing to do.** Every sample is already random. |

miniBit [leaves aliasing in on purpose][mb]. Ours stays in tune on high notes instead, and gets its grit from the waves themselves.

**A method that worked** in our [trial](#testing-without-ears): 4,096 samples per table, up to 1,024 harmonics, and six tables per octave, read with cubic interpolation and blended between neighbours. Work the tables out once for each sample rate, away from the sound thread. That took 25 MB, before sharing the lowest tables, which are identical.

## The presets

Our own values, not yet tuned by ear. Anything not listed is at its default. Play them at C-2.

| Name | Purpose | Settings | Keep / change / skip |
|---|---|---|---|
| **New Sound** | A plain start | All defaults | |
| **Square Lead** | The classic game melody | Cutoff 9 kHz, Sustain 80%, Release 60 ms | |
| **Thin Lead** | A second melody that stays out of the way | Pulse 12, Cutoff 12 kHz, Attack 5 ms, Sustain 80%, Release 120 ms | |
| **Slide Lead** | Shows off glide, with vibrato | Saw, Cutoff 2.5 kHz, Resonance 35%, To cutoff +1.5 octaves, Time 250 ms, Sustain 80%, Release 80 ms, LFO amount 22%, Glide 2 steps | |
| **Round Bass** | Soft, steady low notes | Stair Triangle, Tune −12, Sub 40%, Cutoff 4 kHz, Decay 400 ms, Sustain 70%, Release 60 ms | |
| **Buzz Bass** | Low notes with bite | Saw, Tune −12, Sub 50%, Cutoff 300 Hz, Resonance 45%, To cutoff +3 octaves, Time 300 ms, Decay 500 ms, Sustain 60%, Release 60 ms | |
| **Wobble Bass** | Shows the LFO in time with the song | Stair Saw, Tune −12, Sub 50%, Cutoff 500 Hz, Resonance 40%, Release 60 ms, LFO target Cutoff, sync on, 2 steps, amount 50% | |
| **Pluck** | Fast patterns | Pulse 25, Cutoff 900 Hz, Resonance 20%, To cutoff +3.5 octaves, Time 250 ms, Decay 600 ms, Sustain 0%, Release 300 ms | |
| **Toy Bell** | High sparkle | Chime, Tune +12, Decay 1.5 s, Sustain 0%, Release 1.2 s | |
| **Small Organ** | Held notes | Organ, Sub 20%, Attack 5 ms, Release 60 ms | |
| **Slow Choir** | Slow background | Voice, Cutoff 5 kHz, Attack 400 ms, Decay 800 ms, Sustain 80%, Release 900 ms, LFO speed 4 Hz, amount 22% | |
| **Major Pad** | A full major chord that slowly opens | Saw, Chord Major, Cutoff 2.5 kHz, To cutoff −2 octaves, Time 3 s, Attack 300 ms, Decay 1 s, Sustain 80%, Release 1.5 s | |
| **Minor Pad** | The same in minor | As Major Pad, with Chord Minor | |
| **Arcade Major** | A rolled chord, like old games | Chord Major, Roll 4, Cutoff 9 kHz, Decay 800 ms, Sustain 40% | |
| **Arcade Minor** | The same in minor | As Arcade Major, with Chord Minor | |
| **Laser** | An effect | Pulse 25, To pitch +36, Time 500 ms, Decay 600 ms, Sustain 0%, Release 200 ms | |
| **Kick** | Drum | Triangle, Tune −29, To pitch +30, Time 60 ms, Decay 450 ms, Sustain 0%, Release 450 ms, Volume +5 dB, Drum on | |
| **Snare** | Drum | Hiss, Tune +6, Sub 60%, Type High, Cutoff 200 Hz, To pitch +12, Time 40 ms, Decay 250 ms, Sustain 0%, Release 250 ms, Volume +4 dB, Drum on | |
| **Hat** | Drum | Hiss, Type High, Cutoff 8 kHz, Resonance 15%, Decay 80 ms, Sustain 0%, Release 80 ms, Drum on | |
| **Clap** | Drum | Clap, Type Band, Cutoff 2 kHz, Decay 400 ms, Sustain 0%, Release 400 ms, Volume +6 dB, Drum on | |
| **Cymbal** | Drum | Hiss, Type High, Cutoff 5 kHz, Resonance 10%, To cutoff +1 octave, Time 400 ms, Decay 2.5 s, Sustain 0%, Release 1.5 s, Drum on | |

**Using a preset** copies all its settings into the instrument. After that, the two are not connected.

## The Drum mark

| Topic | Proposal | Keep / change / skip |
|---|---|---|
| **Where it lives** | One on-off value saved with the sound, in presets and in songs. It changes nothing you hear. | |
| **Presets** | On for Kick, Snare, Hat, Clap and Cymbal. Off for all others and for New Sound. | |
| **SAVE AS** | Keeps the mark. | |
| **Transpose** | With "Transpose also affects drums" off, notes whose instrument is marked are left alone. They also don't count when checking whether a note would leave C-0 to C-7. | |
| **Changing the mark** | Affects the next transpose. Notes already in the grid do not move. | |

## What happens when

The rules for glides, stops and pattern breaks match [Ours: the grid](feature-spec.md#7-ours-the-grid).

| Event | Exact behaviour | Keep / change / skip |
|---|---|---|
| **Note** | On the exact sample of its step, the track's held voice is let go and a new voice starts. In the new voice everything restarts from its beginning: envelope, sweep, LFO, roll, filter and waves. | |
| **Stop** | The held voice is let go and fades by its own Release. With nothing held, nothing happens. | |
| **New note over a fading one** | The old voice keeps fading by its own instrument's settings. Neither affects the other. | |
| **Glide note, voice held** | No new voice starts. The held voice slides from its current pitch in a straight line in Hz, taking the Glide time of the instrument that is sounding. Loudness moves to the new velocity over the same time. Envelope, sweep, LFO and roll carry on. | |
| **Glide note with another instrument** | The same. The sound keeps its instrument, and the glide note's own is ignored. | |
| **Glide note during a glide** | A new slide starts from wherever the pitch and loudness are now. | |
| **Glide note, nothing held** | A normal note with its own instrument. This includes a glide after a stop, or after a sound that has ended by itself. | |
| **Pattern change, loop, rewind or jump while playing** | A held voice carries on until the next note or stop on its track. | |
| **Play pressed** | Anything still sounding fades out in 5 ms, so every start sounds the same. | |
| **Play stopped** | Every held voice is let go and rings out. | |
| **Tapping a note or using STEP while stopped** | Uses the note's own track, so it sounds as it does in the song. It is let go when the slot or button is released. | |
| **Piano keys and HOLD TO HEAR** | Use a ninth lane of their own, so they never cut off the song. HOLD TO HEAR plays the note under the cursor, or C-2 if there is none. | |
| **Turning a knob while a note sounds** | All voices of that instrument follow, including fading ones. The value moves smoothly (time constant 5 ms) and arrives within about 25 ms. | |
| **Changing a time while a note sounds** | The new time applies from that moment. The level never jumps. | |
| **Changing a list while a note sounds** | Wave and filter type crossfade over 10 ms. Chord and Roll apply from the next note. The others apply at once, without restarting anything. | |
| **Tempo change** | Glides, synced LFOs and rolls continue from where they are, at the new speed. Times in ms and speeds in Hz do not change. | |
| **Shuffle** | Moves the notes only. Glides, synced LFOs and rolls use the unshuffled step. | |
| **End of an export** | Let go of every held voice and carry on until the synth reports silence. That takes at most 16.7 seconds, with the longest Release. | |

## How one voice is built

**Order:** wave and sub, filter, volume, pan. The output is stereo in 32-bit floating point, separate for each track, and is never clipped inside the synth.

1. **Pitch.** `f = 440 × 2^((note − 69) ÷ 12)` Hz, where C-2 is note 60. During a glide, `f` moves in a straight line. Then multiply by `2^(x ÷ 12)`, where `x` is Tune + sweep + LFO, in semitones.
2. **Wave.** Each chord note is its own copy of the wave. Divide their sum by the square root of how many there are. An oscillator fades out as it nears 18 to 20 kHz and is silent above that.
3. **Sub.** A square wave 1 or 2 octaves below the typed note, following the same pitch. With `s` as the Sub level, the result is `(wave + s × sub) ÷ √(1 + s²)`, so Sub does not change the loudness much.
4. **Filter.** One two-pole state variable filter that stays stable while the cutoff moves, such as the one in [Cytomic's paper][svf] (checked 2026-12-23).
   - `Q = 0.7071 × 28.28^resonance`. Multiply the filter's input by `√(0.7071 ÷ Q)`, so that high resonance does not get too loud.
   - Low, Band and High are its three outputs. Band is the plain output, not levelled to 0 dB.
5. **Cutoff.** Add the knob, the sweep and the LFO in octaves, then keep the result within 20 Hz to 18 kHz.
6. **Volume.** Multiply by the envelope, the velocity (0 to 1), the LFO if it targets Volume, 0.356, and the Volume control. A full note is then −18 dBFS RMS in each channel.
7. **Pan.** From −1 to +1: left is `cos((pan + 1) × 45°)` and right is `sin((pan + 1) × 45°)`.

**Envelope.** Attack is a straight line from 0 to 1. After it, the level is `S + (1 − S) × 0.001^(t ÷ Decay)`. After letting go, it is `L × 0.001^(t ÷ Release)`, where `L` is the level at that moment. So a Release of 1 s means 60 dB quieter after 1 s.

**A voice ends** when its envelope is below 0.00001 (−100 dB) while fading, or while decaying with Sustain at 0%. Its output is then exactly zero.

**Sweep.** Its level is `0.001^(t ÷ Time)`, counted from the start of the voice. Multiply it by To pitch and by To cutoff. Letting go does not change it.

**LFO.** It restarts with every new note, so a song sounds the same wherever you press play.

- **Shapes:** Sine starts at zero and rises. Ramp falls from +1 to −1. Square starts at +1. Random picks a new value from −1 to +1 each cycle.
- **Jumps** are smoothed with a time constant of 0.5 ms, so they do not click.
- **Pitch:** `12 × amount³ × LFO` semitones. **Cutoff:** `4 × amount × LFO` octaves. **Pan:** add `amount × LFO`, then keep within −1 to +1.
- **Volume:** multiply by `1 − |amount| × (1 − s × LFO) ÷ 2`, where `s` is the sign of the amount.

**Random numbers** must repeat exactly. Write the generator in whole-number maths, not the system's own, and never change it. Start it from the track and step number, so that a slot always sounds the same but two hats differ slightly. Give the LFO its own stream. The ninth lane counts as track 9, step 1.

**Timing inside the synth.** Results must not depend on the audio buffer size. Slow-moving values may be worked out every 16 samples, counted from the start of the voice, sliding in between.

## Chords in detail

| Chord | Semitones above the note | Keep / change / skip |
|---|---|---|
| Off | 0 | |
| Fifth | 0, 7, 12 | |
| Major | 0, 4, 7 | |
| Minor | 0, 3, 7 | |
| Sus 2 | 0, 2, 7 | |
| Sus 4 | 0, 5, 7 | |
| Diminished | 0, 3, 6 | |
| Seventh | 0, 4, 7, 10 | |
| Major 7 | 0, 4, 7, 11 | |
| Minor 7 | 0, 3, 7, 10 | |

- **One voice per chord.** The chord notes share one filter, envelope, sweep and LFO. Nothing is lost, because they start, stop and move together.
- **Starting points.** Chord notes 1 to 4 start their wave at 0, ¼, ½ and ¾ of a cycle. This avoids a loud spike.
- **Glide.** Each chord note keeps its ratio to the typed note, so the chord stays in tune all the way.
- **Roll.** One chord note at a time, lowest first, then round again. The pitch jumps without a new attack. The sub stays on the typed note.
- **Crunch, Hiss and Clap** ignore Chord and Roll.
- **High notes.** Added notes may go above C-7.

**MIDI export,** to agree with the saving and export spec:

- **Chord:** every chord note gets the same start, end, velocity and channel. The sub is not written.
- **Roll:** each short note is written as it is heard.
- **Limit:** MIDI note numbers [have seven bits][midi], so they end at 127. Leave out chord notes above that.
- **Switch:** "Chords as single notes", off by default.
- **Glides:** [pitch bend moves a whole channel][midi]. A chord slides as one block, so one bend is enough if the track has its own channel.

## How many voices

| Where | Most voices |
|---|---|
| Each of the 8 tracks | 1 held, 3 fading, and 1 being cut |
| The ninth lane | The same |
| **Total** | **9 lanes × 5 = 45 voices** |

- **With all 8 tracks playing chords:** 8 held voices, making up to 32 chord notes. Chords need more oscillators, but no more voices.
- **Worst case:** 45 voices × (4 chord notes + 1 sub) = 225 oscillators. Set memory aside for all of them at the start.
- **Too many fading:** if a new note would leave 4 fading voices in a lane, the quietest one fades out in 5 ms. That is always over before the next step, because the shortest possible step is about 27 ms (280 BPM at full shuffle).

Eight loud tracks together can go above full scale, so the mixer needs a final safety limiter.

## What to save with a song

A song must sound the same on another copy of the app, so it never points to a preset on one device.

- **For every instrument used:** its number, name, Drum mark and all 25 values named above. There are 24 controls, but LFO speed remembers two values.
- **Real values, not knob positions,** with enough digits to read back exactly the same number. Choices are saved by [their ids](#ids-of-the-choices), such as `square`, never by place in the list.
- **A synth version number,** starting at 1. If a later version would change how a saved sound plays, old songs keep the old behaviour.
- **Missing values** get the default. Any control added later must have a default that leaves old sounds unchanged.
- **Values out of range** move to the nearest allowed value. Unknown ids play as the default, with a message.
- **From the grid:** each note's pitch, instrument, velocity and glide, plus the tempo and shuffle.

Exports always run at 44,100 samples per second, so they match between devices. Live sound uses the device's own rate. There, noise differs in detail but sounds the same.

## Room for what comes later

- **Step sequencer:** a sound can hold a list of steps. It works inside the voice, so the grid still only starts, glides and lets go of notes.
- **Drawn waveforms:** the synth reads its waves as tables, so a drawn wave is one more set of tables. Its points are saved with the sound.
- **Echo and reverb:** they take the stereo sound of a track, so the synth does not change.
- **A second LFO or a bitcrusher:** new controls whose defaults do nothing.

Do not build any of these yet.

## Testing without ears

Every check renders to memory or a file, with no sound device. Run them at 44,100 and 48,000 samples per second on every change.

**About the trial.** On 2026-12-23 we built this design as a throwaway program outside the project, to see whether the limits can be met. It ran on an Apple M4 Mac. It is not our app's code.

| Check | How | Pass | Trial result |
|---|---|---|---|
| Pitch | All 85 notes, Sine | Within 0.5 cent | 0.01 cent |
| Note start | Every preset at several start times | Identical once shifted by the exact number of samples | Identical |
| Envelope times | Sine at C-6, times from 1 ms to 2 s | Within 2% or 0.5 ms, whichever is larger | Within 0.11 ms |
| No clicks | Sine at C-2, −15 dBFS peak. Try every event and control change above, then measure what is left above 8 kHz. | Below −50 dBFS. A hard cut gives −25. | −55 dBFS at worst, over 17 of them |
| No aliasing | Each wave from Sine to Metal, all 85 notes. Find the loudest tone below 18 kHz that is not a harmonic. | At least 80 dB below the loudest harmonic, or 60 dB for Metal | 96 dB, and 68 dB for Metal |
| Filter | Hiss, cutoff at 1 kHz, no resonance | −3 dB at the cutoff, within 1 dB. Low falls by 12 dB in the second octave above it, within 1.5 dB. | −3.2 dB, then 12.2 dB |
| Loudness | Each wave and chord at C-2 | −18 dBFS RMS in each channel, less the reductions under [Levels](#the-waveforms), within 1.5 dB | Within 1.3 dB |
| Velocity | 25, 50, 75 and 100% | The same share of full level, within 1% | Exact |
| Glide | C-2 to G-2 over 4 steps | Within 0.5% of the straight line at ¼, ½ and ¾. Level steady within 0.1 dB. | 0.03%, and 0.002 dB |
| Chords | A major chord, held and gliding | Within 1 cent when held and 3 cents when gliding | 0.1 and 0.6 cents |
| LFO depth | Pitch at 25% | Within 0.01 semitones of 0.188 | 0.187 |
| Tempo | Glide, synced LFO and roll at 40, 120 and 280 BPM | Right number of steps, within 1 ms | Within 0.02 ms |
| Tempo change | Change the tempo halfway through a glide | Ends where the steps say, within 1 ms | Exact |
| Same every time | Render a song twice, and with buffers of 1, 37, 441, 512 and 4,096 samples | Every byte identical | Identical |
| Same after saving | Save, reopen and render again | Every byte identical | Not tried |
| Same on other computers | Compare Windows, Mac, iPad and Android at 44,100 | No sample differs by more than −90 dBFS | Identical on two processor types on one Mac. Windows not tried. |
| Any sound is safe | 300 random sounds, one track | No invalid numbers, peaks below +6 dBFS, exact silence at the end | All passed. The loudest was −4.8 dBFS. |
| Voice limit | A new 4-note chord on every step at 280 BPM, all lanes, longest Release | Never above 45 voices, and no note lost | 45, none lost |
| Speed | The same song | At least 4 times faster than real time on the hosted Windows machine | 16 times, on the Mac |
| Drums | The five drum presets | Each ends by itself without a stop. The kick falls below 60 Hz within 30 ms. The clap has at least three bursts, averaged over many notes. | All passed. The kick took under 20 ms, and the clap had four bursts. |

These checks cannot say whether a sound is good. Louie should hear the presets as soon as the synth makes sound, the snare, clap and cymbal first.

## Where the ideas come from

We used other synths for ideas about features only. We copied no code, presets, sounds, text or looks. All links were checked on 2026-12-23.

**miniBit 1.8,** Louie's reference for the first version. All of this is **Read**, from its [product page][mb] and [user guide][mb-m]:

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
[midi]: https://midi.org/summary-of-midi-1-0-messages
