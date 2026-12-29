# Mix tracks

Use the **Mixer** to set the volume of each track and of the whole song, to mute or solo tracks, to send tracks to eight shared effects, and to add up to four effects to **Master**. For how tracks, instruments, and volumes relate, see [Tracks, sounds, and mixing](tracks-and-sounds.md).

![With RibBit 0.1.0-test.61 in the title bar, the big Mixer panel is open over the Note Grid while the song plays. At the top left, Song and Save are narrower, with the A and B buttons beside them and a green triangle on A. The Pattern Grid stays above with four rows and 18 whole numbered columns, 16 with patterns; its chips show the colours of notes and instruments, and pattern 03 in the bottom row of column 5 is chosen and has a chip of clear glass. Its column plays, so the Play button in the left shelf shows Stop. The Mixer has eight send boxes, FX 1 to FX 8, above each track's fader, then its volume fader and percentage, with MUTE and SOLO buttons under its number, and Master at the right. Each track fader and Master is also a level meter: coloured blocks, green lower down and yellow higher up, stand behind the white line, and small marks stand at -6, -12 and -24 dB. The tracks that sound show blocks; MUTE is lit grey on tracks 2 and 7, which show the crossed-out loudspeaker sign for a silent track and no blocks, and no track is on SOLO. Every track is at 80%, Master is at 100% in the song and shows 70% while the automation note moves it, and Volume in the upper control row is at 100% for listening. Track 1 sends 60% to FX 1, 80% to FX 3, 100% to FX 4 and 40% to FX 5; track 2 sends 35% to FX 2, 100% to FX 3 and 80% to FX 5; track 5 sends 50% to FX 1; track 7 sends 30% to FX 2; track 13 sends 35% to FX 1 and 60% to FX 4; all other send boxes are 0%. Above the Master volume are its four places: Master 1 Tube drive shows Drive, Master 2 Gate shows Gate, Master 3 Maximizer shows Max, and Master 4 is empty and shows a plus. The two control rows remain visible above the effects: Record, Track, All, Drag: Move, Velocity, Glide, Automation and Volume in the upper row; Cut, Copy, Paste, Options, Shuffle %, Slower, Faster and Tempo in the lower row; Mixer at the right. The first two rows of the left shelf stay visible at the left: To start, Stop, Loop, Undo, and Redo above Clear, Clone, Clone →, and the two Step buttons. The left of the sends names FX 1 Delay, FX 2 Reverb, FX 3 Filter, FX 4 EQ, FX 5 Comp, FX 6 off, and empty FX 7 and FX 8. Under the controls, the sliding row of effects is scrolled to its right end. At its left edge is part of FX 6, the delay that is off, with Left 2 steps, Right 3 steps, Repeats 30%, High cut 4 kHz and Volume 70%. Then come empty FX 7 and FX 8, and a line marked Master. After the line is Master 1 Tube drive, the **Hot Rod** pedal, with On lit green, its three engine flaps open, Drive 65%, Tone 50% and Volume 0.0 dB; then Master 2 Gate as a plain box with On, Threshold -18 dB, Attack 1 ms, Hold 20 ms and Release 50 ms; and Master 3 Max as a plain box with On, Loudness +6.0 dB, Ceiling -1.0 dB and Release 150 ms. Both boxes say "The whole song goes through this effect". The bar below the effects shows that the row can slide sideways to the other places.](../images/mixer.png)

## Open the Mixer

Click **Mixer**, the large button at the right end of the control rows. The **Mixer** opens over the Note Grid and covers the notes. The Pattern Grid and both control rows stay in view above it, and the settings of the effects lie under the controls.

The button is lit while the **Mixer** is open. Click it again or press Escape to close it. While the **Mixer** covers the notes, the buttons and keys that change or select notes are off, and piano keys sound but write nothing. Undo and Redo work, and a recording goes on. Clone and Select cannot wait while the **Mixer** is open.

## Set track volume

1. Open the **Mixer**.
2. Drag a track's fader up or down.

Each track has a fader from 0 to 100%, shown as a percentage under the track number. A new song starts every track at 60%. The tracks of an old song keep their own volume. You hear a fader while you move it, also during playback. One drag is one undo step. Two faders held at the same time are one undo step together.

To set a value without dragging, click the track's percentage number and type a value. A double click returns a track fader to 60%. With the fader selected, the up and down arrow keys move it, and the mouse wheel changes it by 1 for each notch. Each press or notch is undoable.

Track volume belongs to the track. It affects every instrument played on that track. A track fades out and in without a click, and its notes keep playing underneath, so the track returns in time. Press Escape while you are dragging a fader to get the value from before the press back; whatever is open stays open.

## Read the meters

Each track fader and **Master** also shows a level meter. Small coloured blocks light up in the fader bar behind the white line. The white line is still the setting of the fader, and the blocks show how loud the sound is right now.

- On a track, the blocks show the sound after the fader, **MUTE** and **SOLO**. They fall when you turn the fader down, and a track that is muted or silent through another track's solo shows none. One ordinary loud note at full velocity comes close to the white line. Drums and chords can go over it, and that is fine.
- On **Master**, the blocks show the whole song before the limiter. When they reach the top, RibBit is about to limit the song. If they stay there, turn **Master** or some tracks down.
- Marks beside each bar stand at -6, -12 and -24 dB below the top of that bar. The arrow at the usual setting and the lines at each quarter are gone. A double click still returns a fader to its usual setting: 60% for a track and 100% for **Master**.
- While the song plays, a control that automation moves moves with it, and slides with **Glide**. After **Stop**, it shows the setting of the song again. If you turn it while it plays, you begin at the value that you see and change the song; you hear your value until the next automation note, and one **Undo** brings the old setting back. A control that you hold stays under your hand.

## Use the effects

Every track has eight send boxes, **FX 1** to **FX 8**, above its fader. They say how much of the track goes to each of eight effects, which all tracks share. A box that belongs to an empty effect place is grey and does nothing. For a **Filter**, **EQ**, **Compressor**, **Pumper**, **Tube drive** or **Gate**, the box says how much of the track goes through it instead: at 100% all of the track goes through, at 50% half of it does, and at 0% the track is unchanged. For a **Filter**, the filtered part is what you hear, and for an **EQ**, **Compressor**, **Pumper**, **Tube drive** or **Gate**, only the part that goes through is changed.

While an effect that is there is on and no track has an amount for it, every send box of its row shows a faint **0%**. An amount in an automation note counts too, so the zeros do not come and go while the song plays. Drag in one of the boxes to send a track to the effect; once a track has an amount, the other boxes of that row are empty again.

**FX 1** has a delay in every song. Drag the **FX 1** box of a track to the right or up, and you hear echoes in time with the song. Drag left or down for less. A double click brings the usual amount back, which is 0%. Turn the mouse wheel over a send or a setting of an effect to change it by 1 for each notch. **High cut** goes in steps of its own, and so do the other times and frequencies of an effect. One drag is one undo step.

To set an exact value on a pedal, turn the mouse wheel over its slider, or click the slider and press the arrow keys. Both go by one. Only over **Gap** of the reverb does the wheel go by 5 ms; the arrow keys still go by 1 ms there. A pedal has no place to type a value.

The effects stand under the two rows of controls. Each of the eight places shows a plus when it is empty. A plus opens a list with **Delay**, **Reverb**, **Filter**, **EQ**, **Compressor**, **Pumper**, **Tube drive** and **Gate**. In a place on **Master**, the list also has **Maximizer**. The cross at the right of an effect takes it out; what the tracks send there stays as it is, so a new effect there is heard at once, and **Undo** brings the old effect back.

A pedal is wider than a box. When the effects need more room than there is, the row slides sideways. Use the bar below them, or drag or use the wheel beside the controls. A drag sideways that begins on an upright slider of a pedal does nothing; begin beside the controls to slide the effects. Click one of the names **FX 1** to **FX 8** at the left of the tracks to bring that effect into view. Click a used place on **Master** to bring its pedal or box into view. The effects of **Master** stand after **FX 8**, behind a line marked **Master**.

![A close-up of the sliding effect row at the bottom of the Mixer from 0.1.0-test.61. Three pedals are in view. FX 1 is Lily Echo, the delay of green glass, with On lit green, Left 3 steps, Right 5 steps, Repeats 45%, High cut 6.3 kHz and Volume 70%. FX 2 is Deep Ocean, the reverb, a brass-framed window onto the sea, with On lit green, Length 2.4 s, Gap 20 ms, Low cut 200 Hz, High cut 6.3 kHz and Volume 70%, Sync below the glass, fish and a manta swimming with bubbles, and the needle up. FX 3 is Hot Toad, the mint-enamel filter, with On lit green, Low chosen, Cutoff 1.3 kHz and Resonance 40%. Each pedal has a cross at the right to take it out, and each slider moves between two rubber lips. The small bar below the row slides the rest of the places into view.](../images/effect-settings.png)

![The Delay pedal from 0.1.0-test.61, cropped to just the pedal. Lily Echo is a pedal of green glass, with the lights in its tube showing the echoes, and it has On lit green, Left 3 steps, Right 5 steps, Repeats 45%, High cut 6.3 kHz and Volume 70%.](../images/pedal-delay.png)

![The Filter pedal from 0.1.0-test.61, cropped to just the pedal. Hot Toad is a pedal of mint enamel with a small screen that shows which tones it lets through. It has On lit green, Low chosen, Cutoff 1.3 kHz and Resonance 40%.](../images/pedal-filter.png)

![The Compressor pedal from 0.1.0-test.61, cropped to just the pedal, while a loud pattern plays. **Shark Bite** is the nose of a plane with the mouth of a shark. Its radar glows with the amount it makes the sound quieter at this moment, with rings for 3, 6 and 12 dB. The settings show Threshold -30 dB, Ratio 10:1, Attack 1 ms, Release 500 ms and Gain +12.0 dB, with On lit green, and Edit at the right opens the large view.](../images/pedal-compressor.png)

![The Reverb pedal from 0.1.0-test.61, cropped to just the pedal, while the song plays. **Deep Ocean** is a brass-framed window into the ocean, with fish, a manta and bubbles swimming, and a gauge with the needle up. It has On lit green, Length 2.4 s, Gap 20 ms, Low cut 200 Hz, High cut 6.3 kHz and Volume 70%, and Sync below the glass.](../images/pedal-reverb.png)

Each effect has a button **On**. Off, it takes nothing in, in exports too, and what it holds rings out. Its settings and what the tracks send there stay. When a reverb is switched off, it rings out. A filter is gone at once.

The delay, the filter, the compressor, the reverb, the EQ, the Pumper and the Tube drive have the look of pedals. The **Gate** and the **Maximizer** are plain boxes. The delay is **Lily Echo**, a pedal of green glass, and the lights in its tube are its echoes: above the middle they show on the left, below it on the right. The filter is **Hot Toad**, of mint enamel: its small screen shows which tones it lets through, and **Cutoff** moves sideways. The compressor is **Shark Bite**, the nose of a plane with the mouth of a shark: its radar shows how much it makes the sound quieter at this moment, with rings for 3, 6 and 12 dB, and the radar or **Edit** opens its large view. The reverb is **Deep Ocean**, a brass-framed window onto the sea, with **Sync** below the glass. Fish, a manta and bubbles swim in its window while the song plays; they rest when it stops, when the reverb is off, and when your computer is set to show less movement. The needle of its gauge shows how loud the reverb is at this moment. The **EQ** is **Voodoo FX 3000**, a circuit board. The **Pumper** is **Dolphin Jumper**, a car stereo. The **Tube drive** is **Hot Rod**, a red pedal with flames and chrome. The lists of effects, the sends and automation notes keep the plain names **Delay**, **Reverb**, **Filter**, **EQ**, **Compressor**, **Pumper**, **Tube drive** and **Gate**; a send may shorten **Compressor** to **Comp** and **Tube drive** to **Drive**, and a place on **Master** shows **Max** for **Maximizer**.

A **Delay** has these controls:

- **Left** and **Right** set the time from a sound to its echo on each side, from 1 to 16 steps. Four steps are one beat.
- **Repeats** sets how loud each echo is compared with the one before it, from 0 to 90%. At 0% there is only one echo.
- **High cut** makes everything above its frequency quieter, and more so with each echo.
- **Volume** sets how loud the echoes are.

A **Reverb** makes a track sound as if it were in a room:

- **Length** sets how long the reverb of a sound rings, from 0.2 to 5 seconds. A longer one is also a larger room.
- **Gap** sets the time from a sound to its reverb, from 0 to 250 ms. With **Sync** on, Gap is in steps from 0.1 to 2 steps and follows the tempo. A short **Gap** in milliseconds is easier to set by hand, because short times have more of the slider's way. RibBit starts a reverb when Gap says. A reverb needs 5 to 22 ms to make its first sound, more with a longer **Length**. If Gap is shorter than that, the reverb begins as soon as it can. Songs from test 55 can sound a little different: their reverb now begins up to 22 ms earlier, more with a longer **Length**, but never by more than its Gap. With Gap at 0, nothing changes.
- **Low cut** makes everything below its frequency quieter in the reverb, and **High cut** does the same above its frequency.
- **Volume** sets how loud the reverb is.

A **Filter** works on whole tracks:

- **Low** makes a track darker, **High** takes its low sounds away, and **Band** leaves only what is near **Cutoff**.
- **Cutoff** sets where the filter works, from 20 Hz to 18 kHz. A new one starts at 1 kHz.
- **Resonance** makes what is near **Cutoff** louder, from 0 to 100%, up to a whistle. A new one starts at 20%.

Press the screen of **Hot Toad** to see the curve of the filter above the faders. Behind the curve, a grey shape shows the tones that come out of the filter at the moment when you hear them. Drag the point sideways for **Cutoff**, and up or down for **Resonance**. The mouse wheel over the point, or a drag with the right button, changes only **Resonance**. A double click brings back the usual **Cutoff** and **Resonance**, 1 kHz and 20%, and the type stays. While the song plays, the curve and the point move with automation notes too. The point goes into automation notes, as the two sliders do. Press the screen again, **All FX** above **Master**, or Escape to go back.

![The large view of the filter from 0.1.0-test.61, open over the Mixer while the song plays. The Pattern Grid stays above with four rows and 18 whole numbered columns, 16 with patterns; pattern 03 in the bottom row of column 5 is chosen and its chip is clear glass. The plot runs from 20 Hz to 20 kHz and from -12 to +12 dB, with a green curve and one green point at Cutoff 1.3 kHz and Resonance 40%. Behind the curve, a grey shape shows the tones that come out of the filter while the song plays. In the send row for FX 3, track 1 shows 80% and track 2 shows 100%; every track fader is at 80% and Master shows 70% while the automation note moves it. FX 3 Filter is lit and its button above Master says ‹ All FX. Below, the sliding row shows FX 1 Lily Echo, with On lit green, Left 3 steps, Right 5 steps, Repeats 45%, High cut 6.3 kHz and Volume 70%; FX 2 Deep Ocean, with On lit green, Length 2.4 s, Gap 20 ms, Low cut 200 Hz, High cut 6.3 kHz, Volume 70%, Sync below the glass, fish and a manta swimming with bubbles, and the needle up; and FX 3 Hot Toad, with On lit green, Low chosen, Cutoff 1.3 kHz and Resonance 40%. The left shelf shows Stop lit, and the two control rows stay in view.](../images/filter-large.png)

Filters, EQs, compressors, Tube drives, Pumpers and Gates work one after another, from **FX 1** to **FX 8**, wherever the delays and reverbs stand. Delays and reverbs always come after them. So the echoes and reverb of a filtered or equalised track go through those first. The effects follow the volume, **MUTE** and **SOLO** of the track; the echoes, and the **Gap** of a reverb with **Sync** on, follow the tempo and **½ Speed**. WAV and MP3 files have all the effects too, including the **Pumper**, **Tube drive**, **Gate** and the effects of **Master**, and wait until the last echo and reverb are over, for 10 seconds at most.

An **EQ** has five bands and a pedal, **Voodoo FX 3000**, a circuit board. Five sliders on the pedal change the **Gain** of the five bands, from -18 to +18 dB, with the mouse, the mouse wheel, a finger or the arrow keys. A band that is set to **Pass** has no **Gain**, so its slider is grey. The small screen shows the real curve of the EQ, and it is dark while the **EQ** is off. Press the screen or **Edit** to open the large view with the curve and the five bands. Each band has **Frequency** from 20 Hz to 20 kHz, **Gain** from -18 to +18 dB, and **Q** from 0.3 to 10. A higher **Q** makes the band narrower. The first and the last band can be **Shelf**, **Pass** or **Bell**: **Shelf** changes everything below or above the frequency, **Pass** takes it away, and **Bell** changes only what is near it. You can also drag the points on the curve: left and right is **Frequency**, up and down is **Gain**. The wheel over a point, or a drag with the right mouse button, changes **Q**. A double-click sets the gain of a point to 0 dB. The five **Gain** sliders on the pedal and the settings in the large view go into automation notes too. While an automation note is armed, moving a slider or point, or a purple **Edit**, puts that setting into the note; a right-click on a purple point takes its band out of the note again, and a right-click on a purple **Edit** takes out the whole EQ. Each EQ remembers its own chosen band. Behind the curve, you see how loud each tone is that comes out of the EQ, at the moment when you hear it. It moves only while the large view is open. **All FX** or Escape leads back to the other effects.

![The EQ pedal from 0.1.0-test.61, cropped to just the pedal. **Voodoo FX 3000** is a circuit board with a small orange screen that shows the real curve of the EQ. Its title shows FX 1 EQ, with On lit green, five sliders from Band 1 to Band 5 set to +4.0 dB, -4.5 dB, +2.5 dB, -3.0 dB and +5.0 dB, Edit, and a cross at the right to take it out.](../images/pedal-eq.png)

![The large view of the EQ from 0.1.0-test.61, open over the Mixer while the song plays. The Pattern Grid stays above with four rows and 18 whole numbered columns, 16 with patterns; pattern 03 in the bottom row of column 5 is chosen and its chip is clear glass with the colours of its notes showing through. The EQ curve runs across a plot from 20 Hz to 20 kHz and -18 to +18 dB, with five numbered points and point 1 chosen in green. Behind the curve, a grey shape shows the tones that come out of the EQ while the song plays. In the send row for FX 4, track 1 shows 100% and track 13 shows 60%; every track fader is at 80% and Master shows 70% while the automation note moves it. Under the curve, the five bands show Band 1 Shelf 100 Hz +4.0 dB Q 0.7, Band 2 Bell 250 Hz -4.5 dB Q 1.3, Band 3 Bell 1 kHz +2.5 dB Q 1.0, Band 4 Bell 4 kHz -3.0 dB Q 1.6 and Band 5 Shelf 10 kHz +5.0 dB Q 0.7, with band 1 chosen in green. FX 4 EQ is lit and its button says ‹ All FX, with the hint "Drag a point to change Frequency and Gain. The wheel, or a drag with the right button, changes Q." The left shelf shows Stop lit, and the two control rows stay in view.](../images/eq-large.png)

A **Compressor** makes the loud parts of tracks quieter. All tracks that go through it are squashed together, so a bass makes room for a kick. For one track by itself, use a compressor of its own. Its pedal is **Shark Bite**, and its row of sends says **Comp**. Turn up its **FX** on the tracks, and lower **Threshold** until loud sounds get quieter. **Ratio** says how much quieter, **Attack** and **Release** say how fast it takes hold and lets go, and **Gain** makes everything louder again. It starts at Threshold -9 dB, Ratio 4:1, Attack 10 ms, Release 150 ms and Gain 0.0 dB. The thresholds run from -36 to 0 dB, Ratio from 1:1 to 20:1, Attack from 1 to 100 ms, Release from 20 to 2000 ms, and Gain from 0 to +24 dB.

Press the radar of **Shark Bite**, or **Edit** on it, to open the large view of the compressor. It shows the sound of the last four seconds. Orange is what the compressor takes away. The line in the picture is the **Threshold**: drag it, or turn the mouse wheel over it, and a double click brings back -9 dB. The right side shows the loudest sound before and after and how much is squashed at this moment. To go back, press the radar or **Edit** again, **All FX** above **Master**, or Escape.

![The large view of the compressor from 0.1.0-test.61, open over the Mixer while a loud pattern plays. The Pattern Grid stays above with pattern 03 in the bottom row of column 5 chosen. The graph shows the sound of the last four seconds with the Threshold line at -30 dB, orange for what the compressor takes away, the loudest before -7.7 dB and after -14.5 dB, and a squashed bar at the right showing -20.1 dB. The settings show Threshold -30 dB, Ratio 10:1, Attack 1 ms, Release 500 ms and Gain +12.0 dB, with On lit green. The left shelf shows Stop lit, and the two control rows stay in view.](../images/compressor-large.png)

## Use the Tube drive

The **Tube drive** makes a track warm or really dirty, like a tube amplifier turned up too far. In the list of effects it is **Tube drive**, beside the sends it says **Drive**, and its pedal is **Hot Rod**, a red pedal with flames and chrome. In **FX 1** to **FX 8**, each track goes through it by itself. On **Master**, the whole song goes through one.

To use it, press the plus of an empty effect place in the **Mixer**, choose **Tube drive**, and drag the **Drive** box of each track that should go through it. The amount is how much of the track goes through the effect: at 100% all of it does, at 50% half does, and at 0% none does.

The pedal has **On** and three sliders:

- **Drive** sets how warm or dirty the sound is, from 0 to 100%. At 0% the sound stays as it was. Its usual value is 40%.
- **Tone** sets how bright the dirt is, from 0 to 100%. Its usual value is 50%.
- **Volume** sets how loud the track comes out, from -12 to +12 dB in steps of 0.5 dB. Its usual value is 0 dB. More **Drive** alone hardly makes a track louder.

The three flaps of the engine open with **Drive**. While the song plays, they show the **Drive** that you hear. The three sliders and **On** go into automation notes, as with the other effects.

A hi-hat or cymbal can get up to 10 dB quieter in the Tube drive, and a bass with its fader very low gets quieter too. Turn up **Volume** to bring it back.

![The Tube drive pedal from 0.1.0-test.61, cropped to just the pedal. **Hot Rod** is a red pedal with flames and chrome. Its screen shows the three flaps of its engine, opened by Drive. It has On lit green, Drive 65%, Tone 50% and Volume 0.0 dB, and a cross at the right to take it out. The sliders move between two rubber lips.](../images/pedal-tube-drive.png)

## Use the Gate

The **Gate** cuts the tails of sounds, so drums get tight. You hear a track or the song only once it is louder than **Threshold**. It has no pedal yet, only a plain box.

In **FX 1** to **FX 8**, each track has a gate of its own, so a loud kick never opens the gate of a quiet pad. Drag the **Gate** box of each track that should go through it. The amount is how much of the track goes through the gate: at 100% all of it does, at 50% half does, and at 0% none does. On **Master**, one gate counts for the whole song, and there is no send box.

The box has **On** and four settings. They start at Threshold -18 dB, Attack 1 ms, Hold 20 ms and Release 50 ms.

- **Threshold** goes from -60 to 0 dB. The gate opens when the sound is louder than this. At 0 dB, a track or the song fills its level meter. The gate then stays open until the sound has been 6 dB below **Threshold** for as long as **Hold** says, and then begins to close. If you turn a track down, turn **Threshold** down with it.
- **Attack** goes from 1 to 100 ms. It is how long the gate takes to open when a sound begins.
- **Hold** goes from 10 to 1000 ms. It is how long the sound has to stay 6 dB below **Threshold** until the gate begins to close.
- **Release** goes from 10 to 2000 ms. It is how long the gate takes to close, until nothing is left.

In **FX 1** to **FX 8**, the **Gate** comes before each **Delay** and **Reverb**, so the echo of a gated drum rings on. On **Master**, it stands in its place in the chain of Master effects.

A track that is turned down may no longer open its gate; lower **Threshold** with it. A sound that begins slowly, such as a pad, loses its beginning in the gate; a lower **Threshold** helps. If you press **Play** while a note still rings, its gate is already open, so the first note begins without **Attack**. You hear that only with a long **Attack**.

The four sliders and **On** go into automation notes.

## Use the Pumper


The **Pumper** makes tracks quieter and louder again in time with the song, as if a kick pushed them away. It is one of the effects in the **Mixer**, and its pedal is **Dolphin Jumper**, a car stereo with seven keys and one dial. The pedal shows **Dolphin Jumper** on its screen and has no FX number on it. The row of effects at the left of the sends, the list of effects and a screen reader still name its place, such as **FX 5 Pumper**.

### Add a Pumper

1. Open the **Mixer** and press the plus of an empty effect place.
2. Choose **Pumper**.
3. Drag the **FX** box of each track that should be dipped. The amount is how much of the track goes through the **Pumper**: at 100% all of the track is dipped, and at 0% none of it is.
4. Press **Play**. The **Pumper** only works while the song plays. Without playing, keys, taps, **Step** and **Hold to hear** do not dip. When you press **Stop**, the sound comes back within 0.15 seconds; if the **Pumper** was holding a note down, its tail comes back for a moment, like a soft note. WAV and MP3 exports include the **Pumper**, because they play the song.

The pedal has a button **On** and a **Sync** switch, besides its seven settings. Press one of the seven keys to choose a setting, and turn the dial to change it. A double-click on the dial returns the setting to its usual value. On the pad, up and down change the value by one small step, and left and right choose the setting before or after. Hold up or down to go on. The lit key shows the setting that the dial changes.

While the song plays, the dolphins on the screen swim with the beat, and the bars beside them show how much of the sound comes through. They rest when the computer is set to show less movement. While the **Pumper** is off, its screen shows only its name, dimmed.

The seven settings are:

- **Depth** sets how far the sound goes down. At 0% it changes nothing, and at 100% there is silence. Its usual value is 70%.
- **Speed** sets the time from one dip to the next. With **Sync** on it is from 1 to 16 steps, and four steps are one beat. With **Sync** off it is from 0.5 to 10 Hz. Its usual value is 4 steps, or 2 Hz without **Sync**.
- **Attack** sets how long the sound takes to go down, as a percent of the time from one dip to the next. Its usual value is 2%. It is all the way down at the dip; without **Shift**, that is exactly on the beat.
- **Hold** sets how long the sound stays down, as a percent of that time. Its usual value is 0%, from 0 to 50%.
- **Release** sets how long the sound takes to come back, as a percent of that time. Its usual value is 60%, from 0 to 100%.
- **Shape** sets how the sound comes back. At 0% most of it comes back early, at 50% it comes back evenly, and at 100% most of it comes back late. Its usual value is 50%.
- **Shift** moves each dip against the beat, as a percent of the time from one dip to the next. Below 0% the dip comes earlier, and above 0% it comes later. Its usual value is 0%, from -50% to +50%.

**Sync** makes **Speed** follow the tempo, in steps. Off, **Speed** is in hertz. Both values stay when you switch it. The **On** switch works as on every effect: off, the **Pumper** takes nothing in and its settings and sends stay.

The seven settings, **Sync** and **On** also go into automation notes. In a note, **Depth**, **Attack**, **Hold**, **Release**, **Shape** and **Shift** slide with **Glide**; **Speed** changes on the step, because a sliding time would bend the sound. Switch **Sync** in the note to choose which **Speed** counts. Both values stay in the note, and the list says "only with Sync on" or "only with Sync off". The **On** switch changes on the step.

![The Pumper pedal from 0.1.0-test.61, cropped to just the pedal, while the song plays. **Dolphin Jumper** is a car stereo with dolphins on its screen and a dial on each side. Its screen shows the name Dolphin Jumper and Depth 70%, with no FX number on the pedal. On is lit blue, the Depth key is lit, and the keys are Depth, Speed, Attack, Hold, Release, Shape and Shift, with Sync at the right. The dolphins swim with the beat and the bars beside them show how much of the sound comes through.](../images/pedal-pumper.png)

### Try two Pumper settings

1. **Make a bass or pad dip on every beat.** Put the **Pumper** in an empty effect place and send only the bass or pad track to it at 100%, leaving the kick out. Set **Depth** to 70%, **Sync** on, **Speed** 4 steps, **Attack** 2%, **Hold** 0%, **Release** 60%, **Shape** 50% and **Shift** 0%. Press **Play**. The track dips on each beat and swells back. Lower **Depth** for a gentler dip, or raise **Release** for a longer swell.
2. **Make a slow pulse on a pad.** Set **Sync** on, **Speed** 8 steps, **Depth** 40%, **Attack** 15%, **Hold** 5%, **Release** 80%, **Shape** 35% and **Shift** 0%. Press **Play**. The sound eases down and comes back over two beats. To make the dip arrive early before each beat, set **Shift** to -20%; to make it arrive late, set **Shift** to 20%.

While an automation note is armed, each track's **Volume**, **MUTE** and **SOLO**, each track's **FX** send boxes, **Master** volume, the four places on **Master**, and the sliders, **On** switches and choices of the effects go into the note. To put a send or an effect setting into a note, arm the note first and move the control in the **Mixer**, or on a pedal or box after **FX 8**; a selected note changes only the controls and sends it already holds. To put an EQ band into a note, arm the note and move a slider or point in its large view. To put a **Pumper** setting into a note, arm the note and move one of its seven settings, its **Sync** switch or its **On** switch. Adding or removing an effect and changing which kind an EQ band is are refused while armed, and RibBit says why. Arm still works while the **Mixer** is open. **Volume** beside the **Mixer** is only for listening and never goes into a note.

Nobody has listened to the reverb, the filter, the EQ, the compressor, the **Pumper**, the **Tube drive**, the **Gate** or the **Maximizer** by ear yet, or to effect changes sliding in an automation note; the tests and trials measured them. Nobody has tried the pedals, the effects on **Master**, two songs, or automation by hand on Windows, with a touch screen, a pen, a real USB stick or a real MIDI keyboard. Please tell us if something does not work as you expect.

## Use Master effects

Above the **Master** volume fader are four places for effects of the whole song, **Master 1** to **Master 4**. Every track, and everything that comes back from the eight effects, goes through them from Master 1 down to Master 4, before the **Master** volume and the limiter. A new song has all four empty.

Press the plus in one of the four places and choose an effect. The same effects are there, and **Maximizer** is only there. Press a used place in the strip to slide the row of effects to its pedal or box. Their pedals and boxes stand after **FX 8**, behind the line marked **Master**. The **Gate** and the **Maximizer** are plain boxes; the **Tube drive** is the **Hot Rod** pedal; the others keep their pedals. The cross on the pedal or box takes the effect out.

The whole song goes through each of these effects once. The metronome does not go through them. WAV and MP3 exports include them, like playback. Automation notes can change their settings; see [Automation](automation.md). Each **Maximizer** in a place on **Master** makes playback 3 ms late, including the keys that you play. An exported file is not late.

## Use the Maximizer

The **Maximizer** makes the whole song as loud as other music, without crackling. It is only for the four places on **Master**, where its place shows **Max** and its box is titled **Master 1 Max** or the place it stands in. It has no pedal yet, only a plain box. It turns the song up with **Loudness** and holds back only the peaks that would get above **Ceiling**.

The box has **On** and three settings. They start at Loudness +6.0 dB, Ceiling -1.0 dB and Release 150 ms.

- **Loudness** goes from 0 to +24 dB in steps of 0.5 dB. It is how much louder the song gets. Only the peaks that would get above **Ceiling** are held back.
- **Ceiling** goes from -12 to -1 dB in steps of 0.5 dB. It is how loud the highest peaks can get, as they are in an export.
- **Release** goes from 10 to 1000 ms. It is how long the Maximizer takes to let go after a peak. A short one is louder and rougher, a long one is calmer.

The three sliders and **On** go into automation notes.

## Set the master volume


The **Master** fader at the right end of the **Mixer** sets the volume of the whole song from 0 to 100%. It starts at 100%. A double click returns it to 100%. Drag it, use the mouse wheel over it, or click its percentage number and type a value. It is saved with the song, goes into exports, and can be changed by automation notes and **Undo**.

## Listen at another volume

**Volume** in the upper control row next to the **Mixer** is how loud you hear RibBit. It comes after the limiter and belongs to no song. It is not saved in a song, it is not in automation notes or exports, and **Undo** does not know it. RibBit remembers it for the next start. To listen more quietly while you work without changing the song or an export, use **Volume**.

It runs from 0 to 100%, starts at 100%, and has the scale of **Master**, with 25% in the middle. Drag **Volume**, click it to jump to a value, double click it for 100%, turn the mouse wheel over it to change it by 1 for each notch, or click its number to type a value. A right click moves it too. Press Escape while you drag to bring back the value from before the press.

## Mute and solo tracks

**MUTE** and **SOLO** are in each track's strip in the **Mixer**, beside its fader and under its number.

- **MUTE** silences the track. It lights up grey, lighter than a button that is off.
- **SOLO** silences every track that is not on solo. It lights up yellow.
- The words on the buttons and a bar show when each is on, so colour is not the only sign.
- **MUTE** wins over **SOLO**. A track on both is silent. While any track is on **SOLO**, you hear only tracks that are on **SOLO** and not muted.
- Several tracks can be on **SOLO** together. Each press is one undo step.
- While you hold a copy or the second corner in the **Note Grid**, **MUTE** and **SOLO** do nothing.

Every silent track has the same crossed-out loudspeaker sign in the **Note Grid** and in the **Mixer**, including tracks silenced because another track is on **SOLO**. The whole row of a silent track fades to half its strength in the **Note Grid**, including its empty cells, notes, tails and stops. That happens both with its own **MUTE** and with **SOLO** on another track. The selection, cursor and playhead keep their full strength. A tooltip and a screen reader say why the track is silent: it is muted, or another track is on **SOLO**. A track that can be heard has no sign, also when its fader is at 0.

![A close-up of the Note Grid from 0.1.0-test.61 with track 14 muted. Its entire row, including empty cells and notes, fades to half strength, and a crossed-out loudspeaker stands under the track number. The other rows keep full strength, and empty cells are filled with no outline.](../images/silent-track.png)

**MUTE** and **SOLO** also silence taps, copies placed with a right click, keyboard keys, the **Step** buttons, **Hold to hear**, choosing a sound or waveform, and pitch previews from dragging or the mouse wheel. They do not change the notes. **MUTE**, **SOLO**, and track volumes are saved with the song and can be undone. Sends and effects follow them too.

## What the Mixer does not change

**MUTE**, **SOLO**, and the faders do not change note tails or pattern chips. Sends and effects do not change them either. The limiter is always on in playback and export. It keeps the output below full scale, so a loud song does not clip. To listen more quietly without changing the song, use **Volume**.

[Back to the RibBit manual](../manual.md)
