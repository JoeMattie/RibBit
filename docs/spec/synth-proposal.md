# Synth design, for Louie to mark up

**This is a proposal,** except where it says **Decided**. The control table and waveforms below are ready to build from. The presets, exact behaviour and tests are still being added.

# The controls

The panel covers the lower part of the window, about 1264 by 300 units, with the grid visible above it. It has 21 controls, plus Volume, Pan and Glide.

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

Each control gets a cell 76 wide and 132 high, in two rows, with one cell to spare under the LFO. The five blocks and the four gaps of 6 between them add up to 1264. This shows sizes and grouping, not the visual design.

**How controls respond.** `k` is the control's position, from 0 to 1.

| Response | Formula |
|---|---|
| Linear | `min + (max − min) × k` |
| Log | `min × (max ÷ min)^k` |
| Squared | `max × k²` |
| Cubed, two-way | `max × (2k − 1)³`, zero in the middle, for fine control near zero |
| List | A choice, or whole numbers |

Knobs show real values, such as Hz, ms or semitones. Double-tap or double-click returns a control to its default. The names in `code` are the names to use when saving.

## Build now: decided by Louie

| Control | What it does | Range and unit | Default | Response | Keep / change / skip |
|---|---|---|---|---|---|
| **Wave** `wave` | The basic tone, or noise. | The 18 [waveforms](#the-waveforms) | Square | List | |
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
| **Glide** `glide` | How long a glide note takes to slide. | ¼ to 16 steps | 1 step | Log | |

What is decided is that these features are in the first version. The exact ranges, defaults and responses are our proposal.

At 100%, the LFO moves its target this far:

| Target | At 100% | In between |
|---|---|---|
| Pitch | 12 semitones each way | Cubed, so 25% is a gentle vibrato of about 0.2 semitones |
| Cutoff | 4 octaves each way | Linear |
| Volume | Down to silence and back. It never gets louder than without the LFO. | Linear |
| Pan | Fully left to fully right, from the Pan setting | Linear |

## Build now: our proposal

| Control | What it does | Range and unit | Default | Response | Keep / change / skip |
|---|---|---|---|---|---|
| **To pitch** `sweep_to_pitch` | The sweep starts the note this far above or below its pitch, then falls into place. Kicks and lasers need it. | −48 to +48 semitones | 0 | Cubed, two-way | |
| **To cutoff** `sweep_to_cutoff` | The same for the filter. It gives plucks their snap. | −8 to +8 octaves | 0 | Linear | |
| **Time** `sweep_time` | How long the sweep takes. | 10 ms to 10 s | 200 ms | Log | |
| **Chord** `chord` | Adds notes above the one played. | Off, Fifth, Major, Minor, Sus 2, Sus 4, Diminished, Seventh, Major 7, Minor 7 | Off | List | |
| **Roll** `roll` | Plays the chord's notes in turn, very fast, not together. | Off, or 1, 2, 3, 4, 6 or 8 notes per step | Off | List | |
| **Drum** `drum` | Marks the sound as a drum. It changes no sound. | Off, On | Off | List | |

## Not part of the synth: echo and reverb

Louie wants both, each with a switch to sync to the tempo. We plan them for the **effects rack**, where any sound can use them, not for this panel. Louie is being asked where they belong and when the rack is built, so do not build either yet. The synth's output needs no change for them.

# The waveforms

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

**Levels.** Take the average out of each wave, then scale it to the same power (RMS 0.5), but with no peak above 1.25.

**Aliasing** is a harsh, out-of-tune sound that appears when a digital wave has tones too high for the sample rate.

- **Sine to Metal, and the sub, avoid it.** Build each wave from its harmonics only, as tables that leave out every harmonic too high for the note. The steps in Stair Triangle, Stair Saw and Metal still sound rough, but stay in tune.
- **Crunch keeps it on purpose.** It jumps on whole samples, and on noise the extra roughness is part of the sound.
- **Hiss and Clap have none,** because every sample is already random.
