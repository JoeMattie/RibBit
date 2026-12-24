# Synth design, for Louie to mark up

**This is a proposal,** except where it says **Decided**. The control table and waveforms below are ready to build from. The presets, exact behaviour and tests are still being added.

# The controls

The panel covers the lower part of the window, about 1264 by 300 units, with the grid visible above it. It has 16 controls, plus Volume, Pan and Glide.

```
|<-------------------------------- 1264 units --------------------------------->|
+-------------------------------------------------------------------------------+
| < PRESET NAME >    SAVE AS    HOLD TO HEAR    DRUM [ ]                  CLOSE |  36
+------------------+------------+-------------------+----------------+----------+
| WAVE             | SOUND      | FILTER            | ENVELOPE       |          |
|                  | Tune       | Type              | Attack   Decay | kept     | 132
| 18 buttons,      | Sub        | Cutoff            | Sustain        | free for |
| 6 across         |            | Resonance         | Release        | LFO and  |
| and 3 down       +------------+-------------------+----------------+ Crush    |
|                  | Sub octave | SWEEP             | Chord    Roll  |          |
|                  | Glide      | To pitch          | Volume   Pan   |          | 132
|                  |            | To cutoff   Time  |                |          |
+------------------+------------+-------------------+----------------+----------+
        328             152              228               304           228
```

Each control gets a cell 76 wide and 132 high, in two rows. The five blocks and the four gaps of 6 between them add up to 1264. This shows sizes and grouping, not the visual design.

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
| **Volume** `volume` | Loudness of the instrument. | Silent to +6 dB. Saved as a multiplier from 0 to 2. | 0 dB (1.0) | Squared | |
| **Pan** `pan` | Left or right. | 100% left to 100% right | Centre | Linear | |
| **Glide** `glide` | How long a glide note takes to slide. | ¼ to 16 steps | 1 step | Log | |

What is decided is that these features are in the first version. The exact ranges, defaults and responses are our proposal.

## Build now: our proposal

| Control | What it does | Range and unit | Default | Response | Keep / change / skip |
|---|---|---|---|---|---|
| **To pitch** `sweep_to_pitch` | The sweep starts the note this far above or below its pitch, then falls into place. Kicks and lasers need it. | −48 to +48 semitones | 0 | Cubed, two-way | |
| **To cutoff** `sweep_to_cutoff` | The same for the filter. It gives plucks their snap. | −8 to +8 octaves | 0 | Linear | |
| **Time** `sweep_time` | How long the sweep takes. | 10 ms to 10 s | 200 ms | Log | |
| **Chord** `chord` | Adds notes above the one played. | Off, Fifth, Major, Minor, Sus 2, Sus 4, Diminished, Seventh, Major 7, Minor 7 | Off | List | |
| **Roll** `roll` | Plays the chord's notes in turn, very fast, not together. | Off, or 1, 2, 3, 4, 6 or 8 notes per step | Off | List | |
| **Drum** `drum` | Marks the sound as a drum. It changes no sound. | Off, On | Off | List | |

## Still open: leave room, do not build

Louie is being asked. Our suggestion is LFO and Crush in the first version, and Delay later. With the defaults here, none of them changes a sound that was made without them.

| Control | What it does | Range and unit | Default | Response | Keep / change / skip |
|---|---|---|---|---|---|
| **LFO shape** `lfo_shape` | How it moves by itself: smoothly, falling, switching or in random steps. | Sine, Ramp, Square, Random | Sine | List | |
| **LFO speed** `lfo_hz` | How fast. A small switch, `lfo_lock`, locks it to the tempo and counts steps instead, saved as `lfo_steps`. | 0.05 to 100 Hz, or 32 to ½ steps | 5 Hz, or 4 steps | Log, or list | |
| **LFO target** `lfo_target` | What it moves. | Pitch, Cutoff, Volume, Pan | Pitch | List | |
| **LFO amount** `lfo_amount` | How far. | −100 to +100% | 0% | Linear | |
| **Crush bits** `crush_bits` | Fewer bits sound rougher. | 16 to 1 bits | 16 (off) | List | |
| **Crush rate** `crush_rate` | A lower rate sounds duller and more metallic. | 48 kHz to 500 Hz | 48 kHz (off) | Log | |
| **Delay** | Echo. | Not designed yet | Off | | |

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
- **For deliberate roughness on any wave,** there is Crush, if Louie wants it.
