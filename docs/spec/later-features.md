# Later features: the effects rack and automation

These parts come **after the first version**. The most urgent section is [What the first version must leave room for](#4-what-the-first-version-must-leave-room-for), because it affects work being done now.

This file continues the [feature spec](feature-spec.md) and uses its [labels](feature-spec.md#how-to-read-this).

- **Most of this has not been tested in the app.** **Observed** marks what was checked in version 3.1, the installed one. **Read** means it comes from the maker's manual, the App Store page or one of two public videos, [from 2014][v14] and [from 2022][v22]. The manual describes the older version 2.1.
- The rack's five places, A to E, are called **rack slots** here. The manual calls them buses. "Slot" alone still means a square on the grid.
- **Keep / change / skip** is left empty to fill in.

## 1. The effects rack

### How sound flows

In iSequence, with its 8 tracks:

```
track 1-8 (volume, mute, solo) --> Main, or one rack slot
rack slot A-E                  --> Main, or a later rack slot (D not checked)
Main                           --> master volume --> limiter --> speakers

A new song:   A Filter --> B Delay --> Main
              C Filter --> D Delay --> Main
              E empty  --> Main
              all 8 tracks --> Main
```

| Feature | What it does | Evidence | Keep / change / skip |
|---|---|---|---|
| Rack slots | Five, on the mixer screen, all visible at once. Each has a letter, a SET button to choose the effect, a second SET button to choose where the sound goes next, an ON button, and the effect's knobs. | Read, [manual, pp. 29][m29] and [32–33][m32] | |
| Sending a track | Each track has a SET button and goes to **one place only**: Main or one rack slot. A small display shows which. There is no knob for "how much". | Read, [manual, p. 32][m32] | |
| Sharing | Several tracks can go to the same rack slot. The effect covers everything on those tracks, whichever instruments they use. | Read, [manual, p. 34][m34] and [2014 video, 3:30][v14a] | |
| How much effect | Set in the effect itself, with Mix, or Dry and Wet. All tracks in that rack slot share the setting. | Read, [manual, pp. 35][m35] and [39][m39] | |
| Chains | A rack slot can feed another one, and two can feed the same one, such as B → D → E and C → E. | Read, [manual, p. 33][m33] | |
| Which way chains run | Only onwards, never back, so sound cannot go round in a circle. A offers B, C, D, E and Main. B offers C, D, E and Main. C offers D, E and Main. D should offer E and Main. E offers only Main. | A, C and E: Observed. B: Read, [2014 video, 8:20][v14b]. D: Guess from the others, not looked at | |
| Order | The effects in a chain work one after another, in the order of the chain. A Filter into a Delay filters the sound first and then repeats it. | Read, [manual, p. 33][m33] | |
| Track volume | Comes before the effects. | Guess: tracks that share a rack slot keep their own faders, and a rack slot has none | |
| Effect on the whole song | Send every track to the same rack slot. Main has no effects of its own, apart from the limiter. | Read, [manual, pp. 37][m37] and [41][m41] | |
| New song | As in the diagram. No track uses the rack until you send it there. | Read, [manual, pp. 32–33][m32] | |

### The twelve effects

In the order the app lists them: Filter, Flanger, Delay, Compressor, LO-FI crusher, Ring modulator, Reverb, 3B Equalizer, Live looper, Distortion, Chorus and Trance gate (Observed). The table starts with the wanted ones. The knobs have marks but no numbers. The manual counts the marks from 0 to 6.

| Effect | What it does to the sound | Controls | Evidence | Keep / change / skip |
|---|---|---|---|---|
| Filter | Makes it darker, or thinner with HPF on. | HPF button; Cutoff: where it starts to cut; Resonance: a boost at that point. Starts with HPF off and both knobs in the middle. | Read, [manual, pp. 29][m29] and [36][m36] | |
| Delay | Echoes. | L and R: the gap for the left and right side, in **whole steps**, so it always follows the tempo. Feedback: how many echoes, with one at zero. Mix: how loud they are. Cross: swaps the sides of the echoes, see below. Starts with L 2, R 3, Cross on and both knobs in the middle. | Read, [manual, pp. 29][m29] and [34–35][m34]; Cross: Observed | |
| Reverb | Puts it in a room, from very small to a cathedral. | Room size: how long it rings. Low cut: removes bass from the ringing. Predelay: a short gap before it. Dry and Wet: how loud the original and the reverb are. | Read, [manual, p. 39][m39] | |
| 3-band EQ | Turns bass, middle and treble up or down. | Low, Mid, High. All three start fully up. | Read, [manual, p. 40][m40] and [2022 video, 14:00][v22f] | |
| Compressor | Evens out loud and quiet parts. | Threshold: the level where it starts to act. Ratio: how strongly. Attack and Release: how fast it reacts and lets go. Output: level afterwards. A display shows Attack, Release and Ratio. Starts at 0 ms, 60 ms and 1.0 : 1, which does nothing yet. | Read, [manual, p. 38][m38] and [2022 video, 13:08][v22g] | |
| Distortion | Louder, harsher and noisier. | Amount: starts near the minimum. Volume: starts about three quarters up, or a little more. | Sound: Read, [manual, p. 40][m40]. Controls: Observed | |
| Flanger | A slow, hollow swirl. | Delay, Depth, Speed, Feedback, Mix | Read, [manual, p. 38][m38] | |
| LO-FI crusher | Rough, like old digital equipment. | Bits, Frequency, Mix | Read, [manual, p. 39][m39] | |
| Ring modulator | Metallic, like a bell. | Frequency, Amount, Stereo | Read, [manual, p. 39][m39] | |
| Live looper | Repeats what just played, in time with the song. | Length, Play, Reverse, Slow (half speed), Mix, Volume | Read, [manual, p. 40][m40] | |
| Chorus | Not checked by ear. It came after the manual, which does not describe it. | Depth and Mix: start in the middle. Rate: starts a little past the middle. Delay: starts near the minimum. | Controls: Observed. Came later: Read, [App Store][as] version notes | |
| Trance gate | The same. | Rate: starts near the minimum. Fill: starts a little below the middle. | As for Chorus | |

**What Cross does** (Observed). We measured two exported WAV files, with a sound only in the left ear, L at 2 steps and R at 3.

- **Cross off:** every echo stayed on the left.
- **Cross on:** an echo came out on the right 3 steps after the note, at up to about a fifth of the note's level. Later echoes were on both sides.

### Changing the rack while the song plays

| Action | What happens | Evidence | Keep / change / skip |
|---|---|---|---|
| Sending a track somewhere else | Works during playback. | Read, [manual, p. 32][m32] | |
| Switching a rack slot off | Works during playback. The sound carries on without that effect. | Works: Read, [manual, p. 32][m32]. Carries on: Guess from the example on [p. 44][m44], where a track is still heard through A after B, which A feeds, is switched off | |
| Choosing another effect | Works during playback, and the beat goes on without a break. Tracks sent there stay, and so does the place it feeds. | Read, [2022 video, 13:52][v22h]: D changes from Delay to EQ while track 2 plays through C and D | |
| Removing an effect (None) | The sound probably passes straight through. | Guess: an empty rack slot still has its own destination and ON button | |
| Echoes still ringing when an effect is changed, removed or switched off | Not known whether they stop, ring out or click. It only happens in live playback, so a person has to listen for it. | – | |
| Going back to an earlier effect | Its settings are **not** remembered. Every knob is back at its starting position. | Observed: Depth and Rate on a Chorus were changed, the rack slot was set to None, and Chorus was chosen again | |

### Ours: the effects rack

**Decided**

- A rack like the one in iSequence, with **EQ, filter, delay, reverb, compressor, Pumper, Tube drive, Gate and Tremolo**, comes in a **later version**. Built by test 57; drawn as pedals in test 58; effects in automation notes and the large view of the compressor and EQ came in test 59; the Pumper came in test 60; the Tube drive, the Gate, the Maximizer and the four places for effects on Master came in test 61; the Tremolo, four-track volume, MUTE and SOLO, and the large views of the delay and reverb in the rack came in test 62; the effects of four tracks together, presets, The Black pedal and all large views of Master and four-track effects came in test 63.
- The synth's **LFO is in the first version**, with a switch that locks it to the tempo. See [synth-proposal.md](synth-proposal.md).
- The **bitcrusher comes later**. It is not in the first version.

**Built by test 57: a delay in test 54, a reverb and a filter in test 55, then an EQ and a compressor. Test 58 gives the delay, filter, compressor and reverb the look of pedals, without changing their sound or kind. Test 59 adds effect settings, switches and EQ bands to automation notes, and a large view of the compressor. Test 60 adds the Pumper, gives the EQ its pedal, and gives the pedals their names. Test 61 adds the Tube drive and its Hot Rod pedal, the Gate and the Maximizer as plain boxes, four places for effects on Master, and a large view of the filter. Test 62 adds the Tremolo as a plain box, four-track volume, MUTE and SOLO strips, the FX 1-8 and Master rack buttons, large views of the delay and reverb in the rack, EQ band types in automation notes, and the exact Cutoff, High cut and Low cut on the pedals. Test 63 adds four effects for each four tracks together, six rack buttons, the last-touched effect and preset rows, the preset list, **The Black** pedal for the Gate, large views of the delay and reverb on Master and four tracks, and changes to Playback Volume and Save.**

- **Eight places, FX 1 to FX 8.** Each is empty or holds one effect, and all tracks share them. An effect place is empty or holds a **Delay**, a **Reverb**, a **Filter**, an **EQ**, a **Compressor**, a **Pumper**, a **Tube drive**, a **Gate** or a **Tremolo**. The delay is **Lily Echo**, the filter **Hot Toad**, the compressor **Shark Bite**, the reverb **Deep Ocean**, the EQ **Voodoo FX 3000**, the Pumper **Dolphin Jumper**, and the Tube drive **Hot Rod**. The Pumper pedal has no FX number on it; the row of effects, the list and a screen reader name its place, such as FX 5 Pumper. The delay, filter, compressor, reverb, EQ, Pumper, Tube drive and Gate are pedals, **Lily Echo**, **Hot Toad**, **Shark Bite**, **Deep Ocean**, **Voodoo FX 3000**, **Dolphin Jumper**, **Hot Rod** and **The Black**; the Tremolo and Maximizer are plain boxes. The Gate pedal has two doors showing how far the gate is open and green light between them while it opens; while the Gate is off they are shut.
- **The six rack buttons.** **FX 1-8**, **Master**, **1-4**, **5-8**, **9-12** and **13-16** at the left end of the effects row choose which rack is shown. A press on a name **FX 1** to **FX 8** at the left of the tracks, or on a used place above **Master** or above a four-track strip, shows that rack too. The strip whose effects are shown has a green frame. Undo of an effect out of view brings its rack and effect back.
- **Six presets and the touched effect.** A row above the pedals names the effect that was touched last, with arrows to the effect before or after it in the same rack. The same row has the preset of that effect, with arrows to try each one and a press on its name that opens the list of all presets for its kind in place of the pedals. The list stays open until a preset is chosen, **Back to the pedals** or Escape. A preset changes only the settings, not On or the amounts of tracks, and **Undo** takes it back. After a change by hand the name says "(changed)". A song does not store which preset an effect had; after opening, the row shows the exact match or No preset. A preset cannot be chosen while an automation note is armed.
- **Four places on Master, Master 1 to Master 4.** Above the volume of **Master** in its strip, each is empty or holds one effect. The whole song, after FX 1 to FX 8, goes through them from Master 1 down to Master 4, before the **Master** volume and the limiter. They hold the same effects as the rack, including **Maximizer**. Press a used place to show the **Master** rack and slide to its pedal or box. The delay and reverb open a large view there too; the other large views open on Master as well. The **Tremolo** and **Maximizer** are plain boxes and the **Gate** is **The Black** pedal. A Maximizer can also stand in the four places of a four-track strip, but not in FX 1 to FX 8. The metronome goes through none of these effects.
- **Four tracks together.** Behind tracks 4, 8, 12 and 16 is a strip with four places for effects of its own above a fader from 0 to 100%, a meter, MUTE and SOLO for those four tracks together. Its fader starts at 100%, and a double click returns it to 100%. The four tracks go through those effects together, after the effects that work on whole tracks, then through the fader, then to **Master**. What a track sends to FX 1 to FX 8 does not go through the effects of its four tracks. The four places hold the same kinds as the rack, except a Maximizer, and the delay and reverb open large views there too. Its MUTE and SOLO act on all four together; mute wins over solo. Automation notes can change its volume, MUTE, SOLO and its effect settings; with Glide the volume and effect values slide; the switches change on the step. With Instrument Track Lock Mode on, a change to the pattern's own four tracks, including their effects, goes along to another row and counts for the four tracks of that row. The meter shows the four tracks together, after their faders and before **Master**.
- **Eight sends for each track.** Every track sends 0 to 100% to each of the eight places. Sends come after the volume, MUTE and SOLO of the track and after the volume, MUTE and SOLO of its four tracks, also when automation moves them. What a track sends does not go through the effects of its four tracks. What comes back goes in before the effects of **Master**, the master volume and the limiter. While an effect that is there is on and no track has an amount for it, each box of its row shows a faint **0%**. An amount in any automation note of the song counts too.
- **The delay:** **Left** and **Right** time in whole steps from 1 to 16, **Repeats**, **High cut** and **Volume**. It follows the tempo and **½ Speed**, without shuffle. FX 1 holds a delay in every song. In FX 1 to FX 8, press its tube to open a large view of the echoes on 32 steps: left echoes stand up and right echoes hang down, each as tall as loud; drag **L** or **R** sideways for time and up or down for **Volume**; drag a small point up or down for **Repeats**; double click a point for its usual values; the points go into automation notes. Press the tube again, **All FX** above Master, or Escape to go back. The large view opens in every rack that holds a delay, including Master and four tracks.
- **The reverb, Deep Ocean:** **Length** from 0.2 to 5 seconds, **Gap** from 0 to 250 ms (uneven in milliseconds, so short times have more of the slider) or 0.1 to 2 steps with **Sync** on, **Low cut**, **High cut** and **Volume**. A longer length is also a larger room. While the song plays, fish, a manta and bubbles swim in its window and a needle shows how loud it is; they rest when stopped, when it is off, or when the computer asks for less movement. RibBit starts a reverb when Gap says. A reverb needs 5 to 22 ms for its first sound, more with a longer Length. With a shorter Gap than that, it begins as soon as it can. A reverb in a song from test 55 begins up to 22 ms earlier now, more with a longer Length, but never more than its Gap. With Gap at 0, nothing changes. In FX 1 to FX 8, press its dial to open a large view as water on a line of time: drag the first point sideways for **Gap** and up or down for **Volume**, drag the second point sideways for **Length**; double click a point for its usual values; the points go into automation notes. Press the dial again, **All FX** above Master, or Escape to go back. The large view opens in every rack that holds a reverb, including Master and four tracks.
- **The filter, Hot Toad:** **Low**, **Band** or **High**, **Cutoff** from 20 Hz to 18 kHz, and **Resonance** from 0 to 100%. A new one starts at 1 kHz and 20%. It works on whole tracks. The amount of a track at the filter is how much of it goes through the filter, and that part is not heard beside it: at 100% only the filtered sound is heard, at 50% half is filtered and half stays as it was, and at 0% the track is unchanged. Press its screen to open a large view with the curve, a draggable point and the tones behind it. Drag the point sideways for **Cutoff**, and up or down for **Resonance**. The wheel or a drag with the right button changes only **Resonance**. A double click brings back 1 kHz and 20%, and the type stays. Press the screen again, **All FX** above **Master**, or Escape to go back.
- **Filters, EQs, compressors, Tube drives, Pumpers, Gates and Tremolos work one after another from FX 1 to FX 8, and delays and reverbs come after them.** So the echoes and reverb of a filtered, equalised, driven, dipped, gated or swayed track go through those first. The effects of four tracks come after those effects and before the fader, MUTE and SOLO of those four tracks, then Master. A reverb still rings out when it is switched off, and a filter is gone at once.
- **The EQ, Voodoo FX 3000:** five bands, each with **Frequency**, **Gain** from -18 to +18 dB and **Q**. A higher **Q** makes the band narrower. The first and last bands can be **Shelf**, **Pass** or **Bell**: **Shelf** changes everything below or above the frequency, **Pass** takes it away, and **Bell** changes only what is near it. Its pedal is a circuit board with five **Gain** sliders, one for each band, which work with the mouse, the mouse wheel, a finger or the arrow keys. A band set to **Pass** has no Gain, so its slider is grey. The small screen shows the curve and is dark while the EQ is off. Press the screen or **Edit** to open a large view with the curve and the five bands. Drag the points on the curve: left and right is **Frequency**, up and down is **Gain**. The mouse wheel over a point, or a drag with the right button, changes **Q**, and a double-click sets the gain to 0 dB. After a press on a point, the arrow keys move that point. Behind the curve the large view shows how loud each tone is that comes out of the EQ, at the moment when it is heard; it moves only while the large view is open. **Shelf**, **Pass** and **Bell** of bands 1 and 5 go into automation notes: arm the note and choose the kind in the large view. A right click on a purple point takes its band out of the note; a right click on **Shelf**, **Pass** or **Bell** takes only the type out; a right click on a purple **Edit** takes **Frequency**, **Q** and the type of all bands out, while the **Gain** sliders stay. The list says "only with Shelf or Bell" beside **Gain** of a band that is on **Pass**, or that another note makes **Pass**. **All FX** or Escape leads back.
- **The compressor, Shark Bite:** it makes the loud parts of tracks quieter, and all tracks that go through it are squashed together, so a bass makes room for a kick. For one track by itself, use a compressor of its own. Turn up its **FX** on the tracks, and lower **Threshold** until loud sounds get quieter. **Ratio** says how much quieter. **Attack** and **Release** say how fast it takes hold and lets go, and **Gain** makes everything louder again. New ones start at Threshold -9 dB, Ratio 4:1, Attack 10 ms, Release 150 ms and Gain 0.0 dB. Its head and sends say **Comp**. **Edit**, or its radar, opens a large view of the last four seconds of sound, orange for what is taken away, and the **Threshold** as a line that can be dragged, turned with the wheel or reset by a double click to -9 dB; after a press on the line, the arrow keys move it; **All FX**, Escape or the same press leads back.
- **The Tube drive, Hot Rod:** it makes whole tracks warm or really dirty, like a tube amplifier turned up too far. In FX 1 to FX 8 each track goes through it by itself; on Master the whole song goes through one. In the list it is **Tube drive**, beside the sends **Drive**, and its pedal is **Hot Rod**. Its controls are **Drive** from 0 to 100%, usual 40%, **Tone** from 0 to 100%, usual 50%, and **Volume** from -12 to +12 dB in steps of 0.5 dB, usual 0 dB. At Drive 0% the sound stays as it was. More Drive alone hardly makes a track louder. The three flaps of its engine open with Drive and show the Drive that is heard while the song plays. A hi-hat or cymbal can get up to 10 dB quieter, and a bass with its fader very low gets quieter too; turn up **Volume** to bring it back. Its three sliders and **On** go into automation notes. It is in the rack, in the four places of each four-track strip and on Master.
- **The Gate:** it cuts the tails of sounds, so drums get tight. A track or the song is heard only once it is louder than **Threshold**. In the rack each track has a gate of its own; on Master one gate counts for the whole song. Its pedal is **The Black**, a black pedal with two doors showing how far the gate is open at the moment, and green light between them; while it is off, they are shut. In the rack, a track's amount is how much of it goes through the gate, and in a four-track strip the four tracks go through it together. Its controls are **Threshold** from -60 to 0 dB, usual -18 dB, **Attack** from 1 to 100 ms, usual 1 ms, **Hold** from 10 to 1000 ms, usual 20 ms, and **Release** from 10 to 2000 ms, usual 50 ms. At 0 dB a track or the song fills its level meter. The gate stays open until the sound has been 6 dB below Threshold for as long as Hold says, and then begins to close. In FX 1 to FX 8 the Gate comes before each Delay and Reverb, so the echo of a gated drum rings on. A track that is turned down may no longer open its gate, so lower Threshold with it. A slowly beginning sound loses its beginning. If Play begins while a note still rings, its gate is already open, so the first note begins without Attack. Its four settings and **On** go into automation notes. It is in the rack, in the four places of each four-track strip and on Master.
- **The Maximizer:** only for the four places on Master and the four places of a four-track strip, never in FX 1 to FX 8. It is a plain box called **Max** in the strip and **Master 1 Max**, **Tracks 1-4 FX 1 Max** or its place in its box. It makes what it hears as loud as other music, without crackling. Its controls are **Loudness** from 0 to +24 dB in steps of 0.5 dB, usual +6.0 dB, **Ceiling** from -12 to -1 dB in steps of 0.5 dB, usual -1.0 dB, and **Release** from 10 to 1000 ms, usual 150 ms. Only the peaks that would get above Ceiling are held back. A short Release is louder and rougher, a long one is calmer. Each Maximizer in a place on Master or in a four-track strip makes playback, including keys played by hand, 3 ms late; an exported file is not late. Its three settings and **On** go into automation notes.
- **The Tremolo:** it makes a track or the whole song louder and quieter in an even wave, from a soft swing to a hard chop. It is loud on the beat; a Pumper is down on the beat and comes back. It is a plain box. Its controls are **Speed** from 1 to 16 steps with **Sync** on or 0.5 to 20 Hz with **Sync** off, **Depth** from 0 to 100%, **Shape** from 0 to 100%, and **Stereo** from 0 to 100%. The usual values are Speed 2 steps or 5 Hz, Depth 60%, Shape 0% and Stereo 30%. At Depth 0% nothing changes, and at 100% there is silence between the waves. Shape goes from a soft swing to a hard chop. Stereo makes the right side later; at 100% one side is loud when the other is quiet. It also works while the song stands still, and a key played within 0.2 s of the last sound, or while something still rings, can begin quiet. With a hard Shape and Stereo above 50%, it cuts off the beginning of a note on the right side. It comes before delays and reverbs in the rack, so an echo of it does not sway again. Its settings, **Sync** and **On** go into automation notes. It is in the rack, in the four places of each four-track strip and on Master.
- **The Pumper, Dolphin Jumper:** it dips whole tracks in time with the song, as if a kick pushed them away. Its seven settings are **Depth** from 0 to 100%, **Speed** from 1 to 16 steps with **Sync** on or 0.5 to 10 Hz with **Sync** off, **Attack** from 0 to 50%, **Hold** from 0 to 50%, **Release** from 0 to 100%, **Shape** from 0 to 100%, and **Shift** from -50 to +50%. It also has **On** and **Sync**. The usual values are Depth 70%, Speed 4 steps or 2 Hz, Attack 2%, Hold 0%, Release 60%, Shape 50% and Shift 0%. Without Shift, the sound is all the way down exactly on the beat; the Attack lies before that. Shape sets how much of the sound comes back early or late, and a Shift below 0% makes each dip happen earlier. It works only while the song plays, and after Stop it lets go within 0.15 s. Its dial drags in a straight line: up or right for more, down or left for less. Undo or Escape of a drag restores the mark too. While the song plays, frogs jump on its screen and the bars beside them show how much of the sound comes through; they rest when the computer asks for less movement. After Stop the screen keeps its picture, and Play goes on from there.
- **While playing.** Empty places pass the sound through unchanged. Any change fades over quickly, so it does not click. Old echoes stop when their effect is replaced or another song starts, but ring out when it is switched off. A reverb rings out when it is switched off, and a filter is gone at once. When an effect is taken out, the tracks keep their amounts for that place, so a new effect there is heard at once.
- **Controls move while the song plays:** the controls in the Edit panel and in the Mixer move with the automation notes. With **Glide**, they slide. After **Stop**, they show the settings of the song again. If a control that automation moves is turned, it begins at the value that is shown and changes the song itself; it is heard until the next automation note, and one **Undo** brings the old setting back. A control that is held stays under the hand. While **Arm this note** is on, the controls show that note.
- **Each effect has a button On.** Off, it takes nothing in, in exports too, and what it holds rings out. It keeps its settings and sends.
- **What a track sends to an effect, the volume, MUTE and SOLO of four tracks together, the sliders, switches, choices, Pumper and Tremolo settings, EQ bands and band types of the effects, and the settings of the effects on Master, can go into an automation note, but only while the note is armed**; a selected note only changes what is already in it. The five **Gain** sliders on the EQ pedal also go into a note. Adding or removing an effect is refused while armed; changing **Shelf**, **Pass** or **Bell** of a band of an EQ goes into the note. With **Glide**, effect values slide except **Left**, **Right**, **Gap** and **Speed** in steps, and switches and choices, which change on the step, including **Pass**, **Shelf** and **Bell**. A change in the Mixer on the same step as a note counts from the start of that step. The list says why a change may do nothing just now, such as "no Filter in FX 3 now" or "only with Shelf or Bell", and the change stays in the note.
- **Export:** WAV and MP3 files include the faders, MUTE and SOLO of tracks and of four tracks together, the effects in FX 1 to FX 8, in the four places of each four-track strip and on Master, including the Pumper, Tube drive, Gate, Tremolo and Maximizer, and wait until the last echo and reverb are over, for 10 seconds at most. An exported file has no delay from a Maximizer.

## 2. Automation

How the display is opened, drawn on and cleared is in [the grid section](feature-spec.md#automation). This adds the rest.

| Feature | What it does | Evidence | Keep / change / skip |
|---|---|---|---|
| Recording | With live record on and the song playing, turning effect knobs writes their values into the pattern. Two knobs can be recorded at once. | Read, [manual, p. 43][m43] | |
| What can change | Track volume, and effect knobs. The manual names Cutoff, Resonance, Feedback and Dry/Wet. | Volume: Observed in the [grid section](feature-spec.md#automation). Effects: Read, [manual, p. 42][m42] | |
| How to tell | Knobs that can be automated probably have red names. Those four do, if Dry/Wet means Mix. So do all the knobs of the EQ, Distortion and Trance gate, and Depth and Mix on the Chorus. HPF, the Compressor's knobs, and Rate and Delay on the Chorus do not. | The colours: Observed (Distortion, Trance gate, Chorus); Read, [manual, p. 29][m29] and [2022 video, 14:00][v22f] (the rest). What red means: Guess, because the display on [p. 42][m42] offers only the filter's two red knobs | |
| How it is stored | In the pattern: one value for each of the 32 steps, for each knob. This file calls a knob's 32 values its **curve**. Repeated patterns repeat their curves. | Read, [manual, p. 42][m42]; the repeat is a Guess from it | |
| Whose curve it is | An effect curve belongs to the rack slot, so it changes every track sent there. | Guess: the display lists the rack slots next to the current track | |
| Automation inertia | One knob on the mixer. At minimum, values change quickly at each step. Turned up, they glide more slowly. | Read, [manual, p. 44][m44] | |

### Ours: automation

**Built in test 53.** An automation note sits on the back of a pattern. It makes no sound. When playback reaches its step, it gives new values to the controls in it, while the saved settings of the song stay as they are.

- **The back of a pattern.** **Automation** in the upper control row turns the pattern over. Its slots are purple, and the notes of the front stay faintly visible. An automation note says in its slot what it changes, such as "Cutoff", or how many controls it changes. Its tooltip lists every control with its value. **Add note** stands in the place of **Stop note** and puts an empty automation note at the cursor. A click on an empty slot only selects it; a double-click puts a note there.
- **Selecting an automation note.** Click an automation note to see what it changes: those controls have a purple edge, and the **Edit** panel and the **Mixer** show their values without arming. Turn one of them to change the note. Right-click it to take it out of the note, and one **Undo** brings it back. The list at the bottom left, in place of the pitch buttons, says what the note changes, and **×** takes a control out again. If the note changes another instrument than the open one, that instrument opens; turning back to the front opens the previous instrument. Effects on **Master** show their values on their pedals and boxes in the **Master** rack, and effects of four tracks show their values in their strip's rack; the list names their place, such as **Master 1 Filter, Cutoff**, **Tracks 1-4 FX 1 EQ, Band 2 Gain** or **Master 3 Maximizer, Loudness**. The list says "only with Shelf or Bell" beside **Gain** of an EQ band that is on **Pass**, or that another note makes **Pass**.
- **Arming.** Press **Arm this note** to put more controls into the note, and to hear the note on the keys while the song is stopped. A control that somebody moves then goes into the note, and not into the song. The note is red and each control it changes has a purple edge. **Armed: move any control** is the button while a note is armed. Arming ends when the button is pressed again, or when the cursor, the selection, the column or the side changes, or when the note is erased or undone. While a note is armed, the colour of an instrument, the title of the song and **Track Lock** change the song as always. With Instrument Track Lock on, a change of one of the pattern's own four tracks, or of their volume, MUTE, SOLO or effects together, goes along when the pattern moves to another row. With the song stopped, keys sound as the armed note has them.
- **Recording.** A recording ends when the pattern is turned over. On the back, **Record** is grey, and keys sound but write nothing.
- **How long a change holds.** Until another automation note changes the same control, or until a person does. A change in the **Mixer** counts from the start of its step, before the notes on that step; this includes volumes, MUTE, SOLO, sends, and the settings and switches of effects. A double-click on a control after automation has changed it, or a press on the wave that is chosen already, brings back the saved value at once, without an Undo step, and it holds until the next automation note for this control. Play, a jump and the song starting over begin as if the song had played up to there. In a loop, changes stay. Of two automation notes for one control on the same step, the lower track counts. After **Stop**, a key sounds as the song is saved.
- **Glide.** The controls arrive on the step of the note. With Glide on, the slide begins at the last automation note before it that changes the same control, also in an earlier column, or else at the start of its own column with the setting of the song. A purple line leads to each automation note with Glide from the note it slides from, or from the left edge when the slide begins before this column or with the setting of the song. The wave, Sub octave, **MUTE** and **SOLO**, including those of four tracks, do not slide. **Tune** and **Fine** go through whole values. Choices change on the step, including **Pass**, **Shelf** and **Bell**.
- **Editing sides.** **Copy**, **Cut**, **Paste**, **Clear**, **Rotate**, Backspace, **Clone**, dragging, Shift with an arrow and a right-click work on the side in view, and each side keeps what was copied there. **CLONE**, **REPEAT** and **DELETE** take both sides along.
- **Files.** WAV and MP3 files sound like playback, with no **Playback Volume**. A track that only an automation note opens is in them, and in a MIDI file too. A MIDI file has no automation.
- **What cannot go into a note:** **Tempo**, **Shuffle %**, **Playback Volume** beside the **Mixer** (which is only for listening), **Drum**, another sound, copying a sound, saving a sound under a name, another wave of one's own than the one that the oscillator has, and the kind of an effect. What a track sends to an effect, the volume, MUTE and SOLO of four tracks and the settings of their effects, the effect settings, switches, Pumper and Tremolo settings, EQ bands and band types and settings on **Master**, go into an armed note, and a selected note changes only what it already holds. A control that is already at its end goes into the note too when it is turned further. The **Arp** switch, **Pitch 1** to **Pitch 4** of the arpeggiator and **Speed**, and **Width** for **Hiss** and **Clap**, go into an armed note; pitches can be set even when **Arp** is off in the sound, because an earlier note can switch it on. A wave drawing is refused while a note is armed.
- **Moving controls:** while the song plays, the controls in the **Edit** panel and the **Mixer** move with the automation notes, and slide with **Glide**. After **Stop**, they show the settings of the song again. Turning one while it plays begins at the value shown and changes the song. A control held by hand stays under it; while **Arm this note** is on, the controls show that note.
- **Still open:** A short dropout of the sound can make recorded notes land one step beside where they are heard for about a second (#512). The list does not say which **Speed** of a **Tremolo** counts with **Sync** on or off. Nobody has tried automation by hand on Windows, with a touch screen or with a real MIDI keyboard.

The saved settings, the values automation moves to and the smoothed values being heard stay apart. The engine keeps them in `HeardSettings`, and `SongAutomation` in `synth/engine/` prepares the changes away from the sound thread.

## 3. No samples

**Decided:** no samples of any kind ("want to avoid samples completely"), so ours has no sampler and no bouncing a selection to a sample. Drums are ordinary synth presets that you can open and edit: kick, snare, hat, clap and cymbal.

## 4. What the first version must leave room for

All of this is **Proposal**, for the **first version**. It means **room, not code**: no hidden screens, empty menus or unused parts. It covers:

- the effects rack, from this file
- **a small step sequencer inside a sound**, then **drawn waveforms**, in the decided order
- a bitcrusher, which is off in every sound saved without one (R2)

The project file's exact layout belongs in [saving-and-export.md](saving-and-export.md), the synth in [synth-proposal.md](synth-proposal.md), and the code's structure in the architecture notes. This is the list all three need to meet. **R1, R3, R6, R8 and R9 matter most.** They cost little now and are painful to change once people have saved songs.

### In the saved song

| No. | The first version must | Otherwise, later |
|---|---|---|
| **R1** | Write a **format version** in every song and preset file. A newer app opens all older files. An older app that meets a newer file says so and leaves it untouched. | An old copy opens a new song, ignores its effects and curves, and saves them away. |
| **R2** | Treat **anything missing as "off", or as the first version sounded**: an empty rack, no curves, no steps inside the sound, every track to Main. A first-version song does not get iSequence's ready-made filter and delay. | Old songs change when new features arrive. |
| **R3** | Save **every setting of each sound inside the song**, not just the preset's name. | Editing or improving a preset changes finished songs, and a shared song sounds wrong on another device. |
| **R4** | Refer to things by a **fixed ID, never by screen name or place in a list**. This includes waveforms: save `square`, not "waveform 3". Instrument and pattern numbers can be IDs, as long as they never shift when another one is deleted. | Adding a waveform to the middle of the list changes every sound after it. |
| **R5** | Let a sound hold **groups and lists, not only single knobs**. The step sequencer will be a list of steps. A drawn waveform will be the waveform `drawn` plus a list of points. | Both need a new preset format. |
| **R6** | Give every adjustable setting one **permanent name**, such as `track.3.volume` or `instrument.2.cutoff`. Later ones follow the same pattern, such as `effect.1.delay.repeats`. A name is never reused for something else. | Curves point at the wrong knob after an update. |
| **R7** | Save settings in **real units** (Hz, dB, milliseconds, steps, percent), not as knob positions. | Improving how a knob feels changes the sound of old songs. |
| **R8** | Treat a pattern as **one object that can hold more than notes**. Curves will be a list of setting names, each with 32 entries, and "no value" is different from zero. CLONE, undo and save cover the whole object. DELETE only takes a **position** out of the song. The pattern keeps its notes and curves, even if no position uses it any more, as in the [feature spec](feature-spec.md). Later, a pattern that holds only curves does not count as empty. | Every pattern command has to be rewritten, and some would lose curves. |

### In the sound engine

| No. | The first version must | Otherwise, later |
|---|---|---|
| **R9** | Mix **by track, not by instrument**. Each track makes its own stereo signal, then volume and mute, then its destination, then the master. Any instrument can play on any track, so every sounding note must know its track. | Effects on one track are impossible without rebuilding the mixer. |
| **R10** | Send **every setting change the same way**: a timed message to the sound thread, smoothed so it does not click. This holds for Tune too, and however the setting was changed: a turn, a typed number, a double-tap back to the default, undo of any of these, or automation. Putting another sound in the slot with SET is different: notes that already sound [finish with the old one](feature-spec.md#2-ours-tracks-instruments-and-mixing). The synth design has [the time for each control](synth-proposal.md#no-sudden-jumps). Keep apart the saved setting, the value it is moving to, and the smoothed value being heard. | Automation needs a second system, or overwrites the user's settings. |
| **R11** | Tell every sound-making part **where the music is**: the plain step length, the place in the pattern, and exactly when the next step starts. Shuffle moves the step starts but not the plain length. **SLOW**, which comes in the first version with live recording, doubles both. A synced LFO counts plain steps, so it needs this from the start, also while the song is stopped and you try a sound on the keys. | The LFO, and later echoes and steps inside a sound, drift from the beat. |
| **R12** | Let the grid tell a sound only four things: **start, glide, let go, cut off at once**. What happens in between is the sound's own business, so one note on the grid can later play a run of notes. | The step sequencer has to be tangled into the grid's playback. |
| **R13** | Give each sound a **"this is a drum" mark**, set in the drum presets. The [transpose toggle](feature-spec.md#toggles-and-edit-buttons) needs it, because drums are now ordinary synth sounds. | Transposing a whole pattern spoils its drums. |
| **R14** | Have the synth **read its waveform as data handed to it**, prepared away from the sound thread and swapped only when complete. | Drawn waveforms need a new synth core, or crackle while you draw. |
| **R15** | When an export lets the last sounds fade out, let every held note go and **carry on until nothing has anything left to play**, for 10 seconds at most, counting echoes and reverb that are still to come. Do not listen for silence. The engine asks: the synth says when no voice is left, and each effect says when it has nothing left to play, counting echoes that are still to come. An export that stops exactly at the last step keeps its exact length, for loops. | An echo that comes after a short gap is cut off, or a loop comes out too long. |
| **R16** | Make undo able to cover **any named setting, any list and any part of a pattern**. One drag is one change. | Undo has gaps for curves, steps and waveforms. |

### On the screen

- **R17.** Let the area under the grid be **swapped for another panel**, and take the position of the 32 columns from one shared place. Otherwise the back of a pattern and its automation notes will not line up with the steps. Build the sound editor from separate panels too, so that steps and waveform drawing can be added.
- **R18.** Make everything reachable by **tap and drag alone**, for the reasons in section 5.

### How to check it

1. **Keep a saved song from every release** in the automatic tests. Each new build must open all of them, and export the same notes, timing and levels as before.
2. **Play one instrument on two tracks and turn one track down to zero.** Only the other may be heard. This proves R9.
3. **Save a song, change the preset it was made from, and open the song again.** It must sound as it did. This proves R3.
4. **Open a file with a higher version number.** The app must explain, not crash, and the file must be unchanged afterwards.
5. **Export a short hit on the last step** at 120 BPM, without shuffle, through a four-step delay. With the fade-out, the echo that starts 375 ms after the end of the song must be in the file, and the export waits at most 10 seconds for it. With the exact stop, the file must be exactly as long as the song. This proves R15.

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

## 6. Skins

**Shipped in test 54.** Five ready-made skins are ready to choose: **RibBit**, **Lavender**, **Candy**, **Gunmetal** and **Daylight**. An own skin can be this app's colours, and the colours of the notes: its own **hue** for the first and last C, its own **brightness** for low and high notes, and its own **saturation**. The text on a note stays white. The values for hue, saturation and brightness stay separate, all in one place.

People can pick the colour of an instrument; see [the colours of the instruments](feature-spec.md#the-colours-of-the-instruments). A skin's own sliders are the theming section that the first tester asked for. In test 55, the separate switch **Instrument colour in the notes** mixes a quarter of each instrument's hue into its notes, keeps their brightness, and is off at first for every skin. In test 57, an own skin gets two more colours: **Automation**, for automation notes and the edges of the controls that they change, and **Automation page**, for the background behind the notes. A skin with either of those is format 2. The two shades of empty cells in both grids follow **Panels** and **Buttons**, never **Words**.

## 7. Open questions

Only the ones that matter now. If you agree with the suggestion, "yes" is enough.

1. **If you change a preset, or we improve a sound, should songs that already use it change too?** *Suggestion: no. Each song keeps its own copy, so old songs never change by themselves.*
2. **If you repeat a pattern, should its knob movements repeat too?** To change them in one place only, you would clone the pattern first, as you do with notes. *Suggestion: yes.*
3. **Is it fine that each drum is its own instrument?** The kick could be instrument 1 and the snare instrument 2, each with its own colour. In iSequence, a kit is one instrument with 12 pads. *Suggestion: yes, one instrument for each drum.*
4. **For the rack, should each track go to one effect, as in iSequence, or send different amounts to several?** *Answered:* each track sends 0 to 100% to each of eight shared effects. A track's amount at a filter is how much of that track goes through it; filters come before delays and reverbs, whatever order the places stand in. See [the comparison](#ours-the-effects-rack).

## Could not confirm

- **Effects:** what Chorus and Trance gate do to the sound, by ear; most number ranges, including the longest echo; which position of the EQ knobs leaves the sound unchanged.
- **Rack:** whether ringing echoes stop or click when an effect is swapped, set to None or switched off, and whether the tracks sent there drop out for a moment. Someone has to listen for this. In the video, only the whole mix could be checked. Also what D offers as the next place.
- **Automation:** whether red names really mark the knobs it covers, and which names are red on the Flanger, LO-FI crusher, Ring modulator, Reverb and Live looper; what happens before a curve's first value, or when you turn a knob that a curve is moving.
- **Version 3.1:** whether everything not marked Observed still works in the installed app.

[m29]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf#page=29
[m32]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf#page=32
[m33]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf#page=33
[m34]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf#page=34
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
[v22f]: https://www.youtube.com/watch?v=jv4eD2lLKaA&t=838s
[v22g]: https://www.youtube.com/watch?v=jv4eD2lLKaA&t=788s
[v22h]: https://www.youtube.com/watch?v=jv4eD2lLKaA&t=832s
[v22d]: https://www.youtube.com/watch?v=jv4eD2lLKaA&t=2425s
[hig]: https://developer.apple.com/design/human-interface-guidelines/buttons
[andsize]: https://support.google.com/accessibility/android/answer/7101858
