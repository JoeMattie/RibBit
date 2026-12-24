# Later features: effects and automation

These parts come **after the first version**, apart from the open choices listed under [Ours: effects](#ours-effects). The most urgent section is [What the first version must leave room for](#4-what-the-first-version-must-leave-room-for), because it affects work being done now.

This file continues the [feature spec](feature-spec.md) and uses its [labels](feature-spec.md#how-to-read-this).

- **Nothing here was tested in the app.** **Read** means it comes from the maker's manual, the App Store page or one of two public videos, [from 2014][v14] and [from 2022][v22]. The manual describes version 2.1, and the installed app is 3.1.
- The five places that hold effects are called **effect channels** here. The manual calls them buses. "Slot" still means a square on the grid.
- **Keep / change / skip** is empty for Louie to fill in.

## 1. Effects and EQ

### How they connect

```
track 1-8 (volume, mute, solo) --> Main, or one effect channel
effect channel A-E             --> Main, or a LATER effect channel
Main                           --> master volume --> limiter --> speakers
```

| Feature | What it does | Evidence | Keep / change / skip |
|---|---|---|---|
| Effect channels | Five, named A to E. Each holds one effect or none, and has an on/off button. | Read, [manual, p. 32][m32] | |
| Where a track goes | To one place only: Main (the default) or one channel. Several tracks can share a channel. The effect covers everything on the track, whichever instruments it uses. | Read, [manual, pp. 32–34][m32] and [2014 video, 3:30][v14a] | |
| Chains | A channel can feed another channel. Channel B's list offered only C, D, E and Main, so sound can never go round in a circle. | Read, [manual, p. 33][m33] and [2014 video, 8:20][v14b] | |
| Setup in a new song | A Filter → B Delay → Main. C Filter → D Delay → Main. E is empty. | Read, [manual, pp. 29][m29] and [33][m33] | |
| Track fader | Comes before the effect. | Guess: tracks sharing a channel keep their own faders, and a channel has none | |
| Effects on the whole song | Send every track to the same channel. Main has no effect of its own. | Read, [manual, p. 37][m37] | |
| Limiter | On/off. Turns the level down when peaks reach the maximum. | Read, [manual, p. 41][m41] | |

### The twelve effects

The list is from the [2022 video, 13:00][v22a]. Any channel can hold any of them.

| Effect | Controls | Evidence | Keep / change / skip |
|---|---|---|---|
| Filter | Cutoff, Resonance, and an HPF button that switches from low-pass to high-pass | Read, [manual, p. 36][m36] | |
| Delay | Separate left and right echo times in whole steps, so they follow the tempo; Feedback; Mix; a Cross button the manual does not explain | Read, [manual, pp. 29][m29] and [35][m35] | |
| Reverb | Room size, Low cut, Predelay, Dry, Wet | Read, [manual, p. 39][m39] | |
| 3-band EQ | Low, Mid, High | Read, [manual, p. 40][m40] | |
| Compressor | Threshold, Ratio, Attack, Release, Output | Read, [manual, p. 38][m38] | |
| Distortion | Not listed | Read, [manual, p. 40][m40] | |
| Flanger | Delay, Depth, Speed, Feedback, Mix | Read, [manual, p. 38][m38] | |
| Lo-fi crusher | Bits, Frequency, Mix | Read, [manual, p. 39][m39] | |
| Ring modulator | Frequency, Amount, Stereo | Read, [manual, p. 39][m39] | |
| Live looper | Repeats what just played, in time with the song. Length, Play, Reverse, Slow, Mix, Volume | Read, [manual, p. 40][m40] | |
| Chorus, Trance gate | Not known. Both were added after the manual. | Read, [App Store][as] version notes | |

### Ours: effects

**Still open, and Louie is being asked:** an LFO, a bitcrusher and a delay. The suggestion is that the LFO and bitcrusher join the first version as part of the synth, and that delay comes later.

The rest is **Proposal**, later:

- Keep the five channels and the forward-only chains.
- Build Delay first, then Filter, Reverb and EQ, then Compressor and Distortion, then the others. The Live looper replays recorded sound, so check with Louie first that it does not count as a sample.
- Show a number on every knob. Echo times run from 1 to 16 steps.
- Once an effect is released, its sound stays the same. A better one gets a new name in the list.

## 2. Automation

How the display is opened, drawn on and cleared is in [the grid section](feature-spec.md#automation). This adds the rest.

| Feature | What it does | Evidence | Keep / change / skip |
|---|---|---|---|
| Recording | With live record on and the song playing, turning effect knobs writes their values into the pattern. Two knobs can be recorded at once. | Read, [manual, p. 43][m43] | |
| What can change | Track volume, and the effect knobs with red names. The filter's Cutoff and Resonance are red and appear in the display. HPF is not red and does not appear. | Volume: Observed in the [grid section](feature-spec.md#automation). Red names: Guess from the pictures in the [manual, pp. 29][m29] and [42][m42] | |
| How it is stored | In the pattern: one value for each of the 32 steps, for each knob. This file calls a knob's 32 values its **curve**. Repeated patterns repeat their curves. | Read, [manual, p. 42][m42]; the repeat is a Guess from it | |
| Whose curve it is | An effect curve belongs to the channel, so it changes every track sent there. | Guess: the display lists the channels next to the current track | |
| Automation inertia | One knob on the mixer. At minimum, values change quickly at each step. Turned up, they glide more slowly. | Read, [manual, p. 44][m44] | |

### Ours: automation

**Proposal**, later. Keep one value per step, stored in the pattern, with the smoothing knob saved in the song. The manual does not cover two rules we need:

- **A step's value never depends on how you got there.** It is the last one set at or before that step in song order. If there is none, it is the knob's own saved position. Playing from the middle, looping and exporting then all agree. Steps after a pattern break do not count.
- **Curves never overwrite the knob's saved position.** Deleting a curve brings the old setting back.

## 3. No samples

**Decided by Louie:** no samples of any kind ("want to avoid samples completely"), so ours has no sampler and no bouncing a selection to a sample. Drums are ordinary synth presets that you can open and edit: kick, snare, hat, clap and cymbal.

## 4. What the first version must leave room for

All of this is **Proposal**, for the **first version**. It means **room, not code**: no hidden screens, empty menus or unused parts. It covers:

- effects and automation, from this file
- **a small step sequencer inside a sound**, then **drawn waveforms**, in the order Louie has decided
- an LFO, a bitcrusher and a delay, whichever of them miss the first version

The project file's exact layout belongs in [saving-and-export.md](saving-and-export.md), the synth in [synth-proposal.md](synth-proposal.md), and the code's structure in the architecture notes. This is the list all three need to meet. **R1, R3, R6, R8 and R9 matter most.** They cost little now and are painful to change once people have saved songs.

### In the saved song

| No. | The first version must | Otherwise, later |
|---|---|---|
| **R1** | Write a **format version** in every song and preset file. A newer app opens all older files. An older app that meets a newer file says so and leaves it untouched. | An old copy opens a new song, ignores its effects and curves, and saves them away. |
| **R2** | Treat **anything missing as "off", or as the first version sounded**: no effects, no curves, no steps inside the sound, every track to Main. A first-version song does not get iSequence's ready-made filter and delay. | Old songs change when new features arrive. |
| **R3** | Save **every setting of each sound inside the song**, not just the preset's name. | Editing or improving a preset changes finished songs, and a shared song sounds wrong on another device. |
| **R4** | Refer to things by a **fixed ID, never by screen name or place in a list**. This includes waveforms: save `square`, not "waveform 3". Instrument and pattern numbers can be IDs, as long as they never shift when another one is deleted. | Adding a waveform to the middle of the list changes every sound after it. |
| **R5** | Let a sound hold **groups and lists, not only single knobs**. The step sequencer will be a list of steps. A drawn waveform will be the waveform `drawn` plus a list of points. | Both need a new preset format. |
| **R6** | Give every adjustable setting one **permanent name**, such as `track.3.volume` or `instrument.2.filter.cutoff`. Later ones follow the same pattern, such as `channel.A.delay.feedback`. A name is never reused for something else. | Curves point at the wrong knob after an update. |
| **R7** | Save settings in **real units** (Hz, dB, milliseconds, steps, percent), not as knob positions. | Improving how a knob feels changes the sound of old songs. |
| **R8** | Treat a pattern as **one object that can hold more than notes**. Curves will be a list of setting names, each with 32 entries, and "no value" is different from zero. CLONE, delete, undo and save act on the whole object. | Every pattern command has to be rewritten, and some would lose curves. |

### In the sound engine

| No. | The first version must | Otherwise, later |
|---|---|---|
| **R9** | Mix **by track, not by instrument**. Each track makes its own stereo signal, then volume and mute, then its destination, then the master. Any instrument can play on any track, so every sounding note must know its track. | Effects on one track are impossible without rebuilding the mixer. |
| **R10** | Send **every setting change the same way**: a timed message to the sound thread, smoothed so it does not click. Keep the saved value separate from the value being played. | Automation needs a second system, or overwrites the user's settings. |
| **R11** | Tell every sound-making part **where the music is**: step length, place in the pattern, and exactly when the next step starts, with shuffle included and SLOW later. The step length must also be known while the song is stopped, for trying a sound on the keys. | Steps inside a sound, echoes and curves drift from the beat. |
| **R12** | Let the grid tell a sound only four things: **start, glide, let go, cut off at once**. What happens in between is the sound's own business, so one note on the grid can later play a run of notes. | The step sequencer has to be tangled into the grid's playback. |
| **R13** | Give each sound a **"this is a drum" mark**, set in the drum presets. The [transpose toggle](feature-spec.md#toggles-and-edit-buttons) needs it, because drums are now ordinary synth sounds. | Transposing a whole pattern spoils its drums. |
| **R14** | Have the synth **read its waveform as data handed to it**, prepared away from the sound thread and swapped only when complete. | Drawn waveforms need a new synth core, or crackle while you draw. |
| **R15** | At the end of an export, let every note go and **carry on until the sound has really died away**, with a time limit. Do not work it out from the synth's release time. | Echoes and reverb are cut off at the end. |
| **R16** | Make undo able to cover **any named setting, any list and any part of a pattern**. One drag is one change. | Undo has gaps for curves, steps and waveforms. |

### On the screen

- **R17.** Let the area under the grid be **swapped for another panel**, and take the position of the 32 columns from one shared place. Otherwise the automation bars will not line up with the steps. Build the sound editor from separate panels too, so that steps and waveform drawing can be added.
- **R18.** Make everything reachable by **tap and drag alone**, for the reasons in section 5.

### How to check it

1. **Keep a saved song from every release** in the automatic tests. Each new build must open all of them, and export the same notes, timing and levels as before.
2. **Play one instrument on two tracks and turn one track down to zero.** Only the other may be heard. This proves R9.
3. **Save a song, change the preset it was made from, and open the song again.** It must sound as it did. This proves R3.
4. **Open a file with a higher version number.** The app must explain, not crash, and the file must be unchanged afterwards.

## 5. iPad and Android: what changes on touch screens

All **Proposal**.

- **Small slots.** 32 columns across a standard iPad (1,180 points wide) leave about 37 points each. Apple advises [44 points][hig] for buttons, and Android [48][andsize]. The step buttons and a clear cursor therefore matter more than on a PC.
- **Tablets first.** On a phone the same grid would be too small to tap reliably, so it needs its own design.
- **No hovering, right-clicking or shortcuts.** Everything needs a button. A knob's number appears above it, not under the finger.
- **Several fingers.** Chords on the keys, and two knobs at once. The grid still never zooms.
- **Landscape only,** with buttons kept clear of the screen edges. In the [2022 video][v22d], the iPad's home bar covers part of iSequence's bottom row.
- **Files.** Use the system's file picker and share button. Tablets can close an app at any time, so save automatically.
- **Sound.** Handle calls, unplugged headphones and Bluetooth delay. No microphone permission is needed.
- **Android tablets differ in sound delay,** so test on several. The build route is in [the stack decision](../decisions/stack-and-licence.md#android-later).

## 6. Questions for Louie

Only the ones that matter now. If you agree with the suggestion, "yes" is enough.

1. **If you change a preset, should songs that already use it change too?** *Suggestion: no. Each song keeps its own copy of the sound.*
2. **Five shared effect channels, A to E, or separate effects on every track?** With shared ones, several tracks can go through the same echo, and it all fits on one screen. *Suggestion: five shared channels, like iSequence.*
3. **If you repeat a pattern, should its knob movements repeat too?** To change them in one place only, you would clone the pattern first, as you do with notes. *Suggestion: yes.*
4. **If we improve a sound or an effect later, should your old songs keep the old one?** *Suggestion: yes. Old songs never change by themselves.*
5. **Is it fine that each drum is its own instrument?** The kick could be instrument 1 and the snare instrument 2, each with its own colour. In iSequence, a kit is one instrument with 12 pads. *Suggestion: yes, one instrument for each drum.*
6. **Is a tablet enough at first, or do you want it on a phone?** *Suggestion: tablet first.*

## Could not confirm

- **Effects:** the controls of Chorus, Trance gate and Distortion; what the Delay's Cross button does; most number ranges, including the longest echo; whether a channel switched off lets sound pass unchanged.
- **Automation:** which knobs it covers beyond track volume, Cutoff and Resonance; what happens before a curve's first value, or when you turn a knob that a curve is moving.
- **Version 3.1:** whether all of this still works in the installed app.

[m29]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf#page=29
[m32]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf#page=32
[m33]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf#page=33
[m35]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf#page=35
[m36]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf#page=36
[m37]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf#page=37
[m38]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf#page=38
[m39]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf#page=39
[m40]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf#page=40
[m41]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf#page=41
[m42]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf#page=42
[m43]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf#page=43
[m44]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf#page=44
[as]: https://apps.apple.com/us/app/isequence-hd/id369873168
[v14]: https://www.youtube.com/watch?v=2vtiVfpNeTs
[v14a]: https://www.youtube.com/watch?v=2vtiVfpNeTs&t=210s
[v14b]: https://www.youtube.com/watch?v=2vtiVfpNeTs&t=500s
[v22]: https://www.youtube.com/watch?v=jv4eD2lLKaA
[v22a]: https://www.youtube.com/watch?v=jv4eD2lLKaA&t=780s
[v22d]: https://www.youtube.com/watch?v=jv4eD2lLKaA&t=2425s
[hig]: https://developer.apple.com/design/human-interface-guidelines/buttons
[andsize]: https://support.google.com/accessibility/android/answer/7101858
