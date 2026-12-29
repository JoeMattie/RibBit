# Mix tracks

Use the **Mixer** to set the volume of each track and of each four tracks together, to mute or solo tracks or four tracks, to send tracks to eight shared effects, and to add up to four effects to each four tracks together and up to four to **Master**. For how tracks, instruments, and volumes relate, see [Tracks, sounds, and mixing](tracks-and-sounds.md).

![With RibBit 0.1.0-test.65 in the title bar, the big Mixer panel is open over the Note Grid while the song plays. At the top left, Song and Save are narrower, with the A and B buttons beside them and a green triangle on A. The Pattern Grid stays above with four rows and 18 whole numbered columns, 16 with patterns; its chips show the colours of notes and instruments, and pattern 07 in the bottom row of column 6 is chosen and playing. The Play button in the left shelf shows Stop. The Mixer has eight send boxes, FX 1 to FX 8, above each track's fader, then its volume fader and percentage, with MUTE and SOLO buttons under its number. A grey outline runs around each four tracks and their column: Tracks 1-4, 5-8, 9-12 and 13-16. Behind tracks 4, 8, 12 and 16 is a strip for those four tracks together, with four places for its own effects above its fader, then a meter, MUTE and SOLO: Tracks 5-8 are at 65%, Tracks 9-12 are muted together, and the other two are at 100%. Tracks 1-4 have an Amp in their first place, a Tremolo in their second, a Fuzz in their third and a Maximizer in their fourth; Tracks 13-16 have a Reverb in their second place; the other two strips have four plus signs each. Track 2 and track 7 are muted, and tracks 9 to 12 are muted together, so they show the crossed-out loudspeaker sign for a silent track and no blocks; no track or strip is on SOLO. Each fader and Master is also a level meter: coloured blocks, green lower down and yellow higher up, stand behind the white line, and small marks stand at -6, -12 and -24 dB. Every track is at 80%, Master is at 100% in the song and shows 70% while the automation note moves it, and Playback Volume in the upper control row is at 100% for listening. Track 1 shows 60% to FX 1, 80% to FX 3, 100% to FX 4 and 40% to FX 5; track 2 shows 35% to FX 2, 100% to FX 3 and 80% to FX 5; track 5 shows 50% to FX 1; track 7 shows 30% to FX 2; track 13 shows 35% to FX 1 and 60% to FX 4; all other send boxes are 0%. Above the Master volume are its four places: Master 1 Tube drive shows Drive, Master 2 Gate shows Gate, Master 3 Maximizer shows Max, and Master 4 is empty and shows a plus. The controls show Record, Track, All, Drag: Move, Velocity, Glide, Automation and Playback Volume above, and Slower, Faster and Tempo below; Options and Shuffle are hidden while the Mixer is open, and Mixer is at the right. The first two rows of the left shelf stay visible at the left: To start, Stop, Loop, Undo, and Redo above Clear, Clone, Clone →, and the two Step buttons. Under the controls, the six buttons FX 1-8, Master, 1-4, 5-8, 9-12 and 13-16 choose the rack; 1-4 is lit green, and the Tracks 1-4 strip has a green frame. The effect bar names the effect touched last as 1-4 FX 1 Amp, with arrows to the other effects in that rack, and the preset row shows Crunch with arrows; Save is grey and Save as is lit. The Tracks 1-4 rack shows the **Grand Touring** (Amp) pedal, with On lit green, five sliders labeled Gain, Bass, Mid, Treble and Volume showing 50%, 50%, 50%, 50% and 0.0 dB, and a cross; then the **Milkshake** (Tremolo) pedal, with On lit green, Speed 2 steps, Sync lit, Depth 60%, Shape 0% and Stereo 30%, and a cross; then the Fuzz as a plain box titled 1-4 FX 3 Fuzz, with On lit green, Drive 70%, Fuzz 30%, Tone 60% and Volume 0.0 dB, and a cross. The fourth place, which holds the Maximizer, is out of view to the right. The bar below the effects shows that the row can slide sideways.](../images/mixer.png)

## Open the Mixer

Click **Mixer**, the large button at the right end of the control rows. The **Mixer** opens over the Note Grid and covers the notes. The Pattern Grid and both control rows stay in view above it, and the settings of the effects lie under the controls.

The button is lit while the **Mixer** is open. Click it again or press Escape to close it. While the **Mixer** is open, **Options** and **Shuffle %** are hidden; click **Mixer** again or press Escape to get them back. While the **Mixer** covers the notes, the buttons and keys that change or select notes are off, and piano keys sound but write nothing. Some buttons that change notes are grey, such as **Automation** and **Velocity**, and their tooltips say "Close the Mixer first". Undo and Redo work, and a recording goes on. Clone and Select cannot wait while the **Mixer** is open.

## Set track volume

1. Open the **Mixer**.
2. Drag a track's fader up or down.

Each track has a fader from 0 to 100%, shown as a percentage under the track number. A new song starts every track at 60%. The tracks of an old song keep their own volume. You hear a fader while you move it, also during playback. One drag is one undo step. Two faders held at the same time are one undo step together.

To set a value without dragging, click the track's percentage number and type a value. A double click returns a track fader to 60%. With the fader selected, the up and down arrow keys move it, and the mouse wheel changes it by 1 for each notch. Each press or notch is undoable.

Track volume belongs to the track. It affects every instrument played on that track. A track fades out and in without a click, and its notes keep playing underneath, so the track returns in time. Press Escape while you are dragging a fader to get the value from before the press back; whatever is open stays open.

## Set the volume of four tracks

The **Mixer** has a strip behind tracks 4, 8, 12 and 16. It sets the volume of those four tracks together, with a fader from 0 to 100%. A grey outline runs around each four tracks and their strip. Where their own column stands, such as **1-4**, the outline is as wide as that column, so you see at once which strip is for four tracks.

- A new song starts every strip of four tracks at 100%. Drag its fader, click its percentage number and type a value, use the mouse wheel, or use the arrow keys. A double click returns it to 100%. One drag is one undo step.
- The faders and buttons of the single tracks stay as they are. The fader of four tracks does not move them.
- The four tracks go through the effects of their own strip together, then through this fader, then to **Master**. What a track sends to **FX 1** to **FX 8** does not go through the effects of its four tracks. An effect on the four tracks still does the same work as before, and the echoes and reverb of those four tracks get quieter with the fader.
- The strip has its own **MUTE** and **SOLO** for those four tracks together, and its own meter. See [Read the meters](#read-the-meters) and [Mute and solo tracks](#mute-and-solo-tracks).
- Automation notes can change its **Volume**, **MUTE**, **SOLO** and the settings of its four effects. With **Glide**, its volume slides; **MUTE**, **SOLO** and switches and choices change on the step. With **Instrument Track Lock Mode** on, a change to the four tracks of a pattern goes along when the pattern stands in another row. It then counts for the four tracks of that row.

## Read the meters

Each track fader, each fader of four tracks, and **Master** also shows a level meter. Small coloured blocks light up in the fader bar behind the white line. The white line is still the setting of the fader, and the blocks show how loud the sound is right now.

- On a track, the blocks show the sound after the fader, **MUTE** and **SOLO**. They fall when you turn the fader down, and a track that is muted or silent through another track's solo shows none. One ordinary loud note at full velocity comes close to the white line. Drums and chords can go over it, and that is fine.
- On a strip of four tracks, the blocks show those four tracks together, after their faders and before **Master**. A strip that is muted, or whose four tracks are silent through **SOLO**, shows none.
- On **Master**, the blocks show the whole song before the limiter. When they reach the top, RibBit is about to limit the song. If they stay there, turn **Master** or some tracks down.
- Marks beside each bar stand at -6, -12 and -24 dB below the top of that bar. The arrow at the usual setting and the lines at each quarter are gone. A double click still returns a fader to its usual setting: 60% for a track, and 100% for a strip of four tracks and for **Master**.
- While the song plays, a control that automation moves moves with it, and slides with **Glide**. After **Stop**, it shows the setting of the song again. If you turn it while it plays, you begin at the value that you see and change the song; you hear your value until the next automation note, and one **Undo** brings the old setting back. A control that you hold stays under your hand. The tooltip of a control also opens while automation moves that control.

## Use the effects

Every track has eight send boxes, **FX 1** to **FX 8**, above its fader. They say how much of the track goes to each of eight effects, which all tracks share. A box that belongs to an empty effect place is grey and does nothing. For a **Filter**, **EQ**, **Compressor**, **Pumper**, **Tube drive**, **Amp**, **Fuzz**, **Gate** or **Tremolo**, the box says how much of the track goes through it instead: at 100% all of the track goes through, at 50% half of it does, and at 0% the track is unchanged. For a **Filter**, the filtered part is what you hear, and for an **EQ**, **Compressor**, **Pumper**, **Tube drive**, **Amp**, **Fuzz**, **Gate** or **Tremolo**, only the part that goes through is changed.

While an effect that is there is on and no track has an amount for it, every send box of its row shows a faint **0%**. An amount in an automation note counts too, so the zeros do not come and go while the song plays. Drag in one of the boxes to send a track to the effect; once a track has an amount, the other boxes of that row are empty again.

**FX 1** has a delay in every song. Drag the **FX 1** box of a track to the right or up, and you hear echoes in time with the song. Drag left or down for less. A double click brings the usual amount back, which is 0%. Turn the mouse wheel over a send or a setting of an effect to change it by 1 for each notch. **High cut** goes in steps of its own, and so do the other times and frequencies of an effect. One drag is one undo step.

To set an exact value on a pedal, turn the mouse wheel over its slider, or click the slider and press the arrow keys. Both go by one. Only over **Gap** of the reverb does the wheel go by 5 ms; the arrow keys still go by 1 ms there. An effect slider has no place to type a value.

The effects stand under the two rows of controls. The six buttons **FX 1-8**, **Master**, **1-4**, **5-8**, **9-12** and **13-16** at the left of the row choose which rack of effects you see. **FX 1-8** shows the shared effects. **Master** shows the four effects of the whole song. **1-4**, **5-8**, **9-12** and **13-16** show the four effects of those four tracks together. A press on a name **FX 1** to **FX 8** at the left of the tracks, on a used place above **Master**, or on a used place in a four-track strip, shows that rack too and slides to its effect. The chosen button is lit and the strip whose effects are shown has a green frame. If **Undo** changes an effect that is out of view, its rack and effect come into view.

Each place in **FX 1-8**, in the four places of a four-track strip, and on **Master** shows a plus when it is empty. A plus opens a list with **Delay**, **Reverb**, **Filter**, **EQ**, **Compressor**, **Pumper**, **Tube drive**, **Amp**, **Fuzz**, **Gate** and **Tremolo**. In the places of a four-track strip and on **Master**, the list also has **Maximizer**. The cross at the right of an effect takes it out; what the tracks send there stays as it is, so a new effect there is heard at once, and **Undo** brings the old effect back.

A large view stays open while you use other effects, also those of another strip. You can turn a **Filter** on **1-4**, for example, and see in the spectrum of the **EQ** on **Master** what it does. Press the screen or **Edit** of another effect to see that one instead. Press the same screen or **Edit** again, **All FX** above **Master**, or Escape to close it. The same holds for the large view of a **Delay**, a **Reverb**, a **Filter**, an **EQ** or a **Compressor** in any rack.

A pedal is wider than a box. When the effects of a rack need more room than there is, its row slides sideways. Use the bar below them, or drag or use the wheel beside the controls. A drag sideways that begins on an upright slider of a pedal does nothing; begin beside the controls to slide the effects.

### Choose a preset

Above the pedals is a row that names the effect you touched last, such as **FX 2 Filter** or **Tracks 1-4 FX 1 EQ**. Its arrows go to the effect before or after it in the same rack, and a press on the name brings that pedal into view. The same row shows the preset of that effect. Its arrows try one preset after another, and a press on the preset name opens the list of all presets for this effect.

In the list, press a preset to choose it. The list stays open, so you can try another one. **Back to the pedals** or Escape closes it. Each effect has presets, such as **Small room** and **Cathedral** for the **Reverb**, or **Telephone** and **Under water** for the **Filter**. The **Amp** has eight: **Crunch**, **Clean**, **Dirty**, **Hollow**, **Melody**, **Deep**, **Small** and **All the way**. The seven presets of the **Filter** each have their own **Gain**. A preset changes only the settings of the effect: it does not change whether the effect is on, and it does not change how much of each track goes there. One **Undo** takes it back. After you change a setting by hand, the name says "(changed)". A song does not store which preset an effect had; when you open it, the row shows the preset with exactly the same settings, or **No preset**. You cannot choose or save a preset while an automation note is armed.

**Save** and **Save as** stand beside the preset name. **Save** writes at once only into a preset of yours that you have chosen or saved for this effect since you opened the song. Otherwise it asks for a name first. **Save as** always asks for a name and puts the preset into the folder that is open in the list, or into **My presets**.

The list of presets has your own folders below **Defaults**. **New folder** makes another one. For one of your own presets or folders, **Rename** and **Delete** change or remove it. A new preset goes into the folder that is open, or into **My presets**. You cannot drag a preset into another folder yet.

Your own presets for effects are files in the `Effects` folder, with one folder for each kind of effect inside it. In **Settings** > **Folders**, the **Presets** row chooses another folder for them. See [Set up sound and MIDI keyboards](sound-and-midi.md#choose-the-folders-for-songs-exports-sounds-and-presets). Your presets have spare copies on Windows, and they come along when you change to a newer RibBit, as your songs and sounds do.

![The effect row of the Mixer from 0.1.0-test.65 with the presets for the Reverb open. Above the effect shelf, the FX 2 Reverb effect and Pond hall preset are shown, with arrows on both sides. Below, the list stands in the place of the pedals: the FOLDERS column has Defaults, My presets chosen in green, and Rooms. The heading says "My presets, 2 PRESETS FOR THE REVERB", with Bright room and Pond hall; Pond hall is chosen in green. At the right are **Back to the pedals**, **New folder**, **Rename** and **Delete**, under "For FX 2 Reverb". The six rack buttons are at the left, FX 1-8 is chosen, and the Pattern Grid, send boxes, faders and Playback Volume remain above. Pattern 03 in the bottom row of column 5 is chosen.](../images/presets.png)

![A close-up of the effect row and effect shelf at the bottom of the Mixer from 0.1.0-test.65. At the top are the arrows and name of the touched effect, FX 1 Delay, the small hotkeys field, the preset row with No preset and its arrows, Slower, Faster, Tempo and the Mixer button. At the left end of the shelf are the six rack buttons, with FX 1-8 lit. Three pedals are in view: FX 1 is Lily Echo (Delay), the pedal of green glass, with On lit green, Left 3 steps, Right 5 steps, Repeats 45%, High cut 6.3 kHz and Volume 70%; FX 2 is Deep Ocean (Reverb), the reverb, a brass-framed window onto the sea, with On lit green, Length 2.4 s, Gap 20 ms, Low cut 200 Hz, High cut 6.3 kHz and Volume 70%, Sync below the glass, fish and a manta swimming with bubbles, and the needle up; part of FX 3 Hot Toad (Filter), the mint-enamel filter, is at the right edge, with Low chosen and Cutoff 1.2 kHz. Each pedal has a cross at the right to take it out, and each slider moves between two rubber lips. The small bar below the row slides the rest of the places into view.](../images/effect-settings.png)

![The Delay pedal from 0.1.0-test.65, cropped to just the pedal. Lily Echo (Delay) is a pedal of green glass, with the lights in its tube showing the echoes, and it has On lit green, Left 3 steps, Right 5 steps, Repeats 45%, High cut 6.3 kHz and Volume 70%.](../images/pedal-delay.png)

![The Filter pedal from 0.1.0-test.65, cropped to just the pedal, while the song plays. Hot Toad (Filter) is a pedal of mint enamel. Its small screen shows the curve and, behind it, the sound that comes out of the filter. It has On lit green, Low chosen, Cutoff 1.2 kHz, Resonance 40% and Gain +2.5 dB.](../images/pedal-filter.png)

![The Compressor pedal from 0.1.0-test.65, cropped to just the pedal, while a loud pattern plays. **Shark Bite** (Compressor) is the nose of a plane with the mouth of a shark. Its radar glows with the amount it makes the sound quieter at this moment, with rings for 3, 6 and 12 dB. The settings show Threshold -30 dB, Ratio 10:1, Attack 1 ms, Release 500 ms and Gain +12.0 dB, with On lit green, and Edit at the right opens the large view.](../images/pedal-compressor.png)

![The Reverb pedal from 0.1.0-test.65, cropped to just the pedal, while the song plays. **Deep Ocean** (Reverb) is a brass-framed window into the ocean, with fish, a manta and bubbles swimming, and a gauge with the needle up. It has On lit green, Length 2.4 s, Gap 20 ms, Low cut 200 Hz, High cut 6.3 kHz and Volume 70%, and Sync below the glass.](../images/pedal-reverb.png)

Each effect has a button **On**. Off, it takes nothing in, in exports too, and what it holds rings out. Its settings and what the tracks send there stay. When a reverb is switched off, it rings out. A filter is gone at once.

The delay, the filter, the compressor, the reverb, the EQ, the Pumper, the Tube drive, the Amp, the Gate, the Tremolo and the Maximizer have the look of pedals. The **Fuzz** has no pedal yet, only a plain box. Its pedal will be **16-Bit Master** (Fuzz). The app does not yet show both names together: the list behind a plus, the sends, the row above the pedals and automation notes keep the plain names **Delay**, **Reverb**, **Filter**, **EQ**, **Compressor**, **Pumper**, **Tube drive**, **Amp**, **Fuzz**, **Gate**, **Tremolo** and **Maximizer**. A send may shorten **Compressor** to **Comp**, **Tube drive** to **Drive** and **Maximizer** to **Max**. This manual pairs each pedal with its kind to help you learn them:
- **Lily Echo** (Delay) is a pedal of green glass. The lights in its tube are its echoes: above the middle they show on the left, below it on the right.
- **Deep Ocean** (Reverb) is a brass-framed window onto the sea, with **Sync** below the glass. Fish, a manta and bubbles swim in its window while the song plays; they rest when it stops, when the reverb is off, and when your computer is set to show less movement. The needle of its gauge shows how loud the reverb is at this moment.
- **Hot Toad** (Filter) is of mint enamel. Its small screen shows which tones it lets through, and **Cutoff** moves sideways. While the song plays, the screen shows the sound that comes out behind the curve.
- **Voodoo FX 3000** (EQ) is a circuit board with a small orange screen. While the song plays, the screen shows the sound that comes out below the curve, and the frog on its chip opens its mouth on loud beats.
- **Shark Bite** (Compressor) is the nose of a plane with the mouth of a shark. Its radar shows how much it makes the sound quieter at this moment, with rings for 3, 6 and 12 dB, and the radar or **Edit** opens its large view.
- **Dolphin Jumper** (Pumper) is a car stereo with frogs on its screen.
- **Hot Rod** (Tube drive) is a red pedal with flames and chrome. While the song plays, the three flaps of its engine open with each hit, and more **Drive** opens them wider.
- **Grand Touring** (Amp) is the inside of an old car, with leather, wood and steel. Its gear stick switches it on and off, and its needle shows how loud the sound comes out at this moment.
- **The Black** (Gate) is a black pedal with two doors.
- **Milkshake** (Tremolo) is a small diner at night. Its neon tube is lit while the effect is on, and glows with the wave while the song plays. Its screen shows how loud each side is, as **Depth**, **Shape** and **Stereo** make them.
- **Chick** (Maximizer) is the front of a red racing car. Its yellow gauge has a line for every 2 dB, and its needle shows how much of the peaks it holds back at this moment.

A **Delay** has these controls:

- **Left** and **Right** set the time from a sound to its echo on each side, from 1 to 16 steps. Four steps are one beat.
- **Repeats** sets how loud each echo is compared with the one before it, from 0 to 90%. At 0% there is only one echo.
- **High cut** makes everything above its frequency quieter, and more so with each echo.
- **Volume** sets how loud the echoes are.

Press the tube of **Lily Echo** (Delay) to see the echoes of the delay above the faders, on a line of 32 steps. Those of the left side stand up, and those of the right side hang down. Each echo is as tall as it is loud. While the song plays, the sound runs along the line, and each echo lights up when you hear it. Drag **L** or **R** sideways to change the time of that side in whole steps, and up or down for **Volume**. Drag one of the small points up or down for **Repeats**. A double click on a point brings back its usual values. After you press a point, the arrow keys move it. The points go into automation notes too. Press the tube again, **All FX** above **Master**, or Escape to close the large view.

![The large view of the delay from 0.1.0-test.65, open over the Mixer while the song plays. The Pattern Grid stays above with four rows and 18 whole numbered columns, 16 with patterns; pattern 03 in the bottom row of column 7 is chosen and its chip is clear glass. The plot is a line of 32 steps, with Sound at 0 and marks at 4, 8, 12, 16, 20, 24 and 28 steps, and 32 steps at the right. Left echo points stand above the middle and Right echo points hang below it: L is at 3 steps, R at 5 steps, and the small Repeats points are at 6 and 10 steps, with 3 steps, 5 steps and Repeats 45% beside them. The grey shape is the sound that runs along the line, and the gold echo bars light up as the sound reaches them. In the send row for FX 1, track 1 shows 60%, track 5 shows 50% and track 13 shows 35%; every track fader is at 80%, every four-track fader is at 100%, and Master shows 70% while the automation note moves it. FX 1 Delay is lit and its button above Master says ‹ All FX. Below, the sliding row shows FX 1 Lily Echo (Delay), with On lit green, Left 3 steps, Right 5 steps, Repeats 45%, High cut 6.3 kHz and Volume 70%; FX 2 Deep Ocean (Reverb), with On lit green, Length 2.4 s, Gap 20 ms, Low cut 200 Hz, High cut 6.3 kHz, Volume 70%, Sync below the glass, fish and a manta swimming with bubbles, and the needle up; and part of FX 3 Hot Toad (Filter), with Low chosen and Cutoff 1.2 kHz. The left shelf shows Stop lit, and the two control rows stay in view.](../images/delay-large.png)

A **Reverb** makes a track sound as if it were in a room:

- **Length** sets how long the reverb of a sound rings, from 0.2 to 5 seconds. A longer one is also a larger room.
- **Gap** sets the time from a sound to its reverb, from 0 to 250 ms. With **Sync** on, Gap is in steps from 0.1 to 2 steps and follows the tempo. A short **Gap** in milliseconds is easier to set by hand, because short times have more of the slider's way. RibBit starts a reverb when Gap says. A reverb needs 5 to 22 ms to make its first sound, more with a longer **Length**. If Gap is shorter than that, the reverb begins as soon as it can. Songs from test 55 can sound a little different: their reverb now begins up to 22 ms earlier, more with a longer **Length**, but never by more than its Gap. With Gap at 0, nothing changes.
- **Low cut** makes everything below its frequency quieter in the reverb, and **High cut** does the same above its frequency.
- **Volume** sets how loud the reverb is.

Press the round dial of **Deep Ocean** (Reverb) to see the reverb as water on a line of time above the faders. While the song plays, the sound runs through the **Gap** and turns into waves that get flatter. Drag the first point sideways for **Gap**, and up or down for **Volume**. Drag the second point sideways for **Length**. A double click on a point brings back its usual values. After you press a point, the arrow keys move it. The points go into automation notes too. Press the dial again, **All FX** above **Master**, or Escape to close the large view.

![The large view of the reverb from 0.1.0-test.65, open over the Mixer while the song plays. The Pattern Grid stays above with four rows and 18 whole numbered columns, 16 with patterns; pattern 03 in the bottom row of column 7 is chosen and its chip is clear glass. The plot is a line of time from Sound to 5 s, with marks at 10 ms, 50, 100, 250, 500 ms, 1 s, 2, 3, 4 and 5 s. The first point stands at Gap 20 ms and Volume 70%, the second at Length 2.4 s, and the plot shows the sound passing the Gap and turning into waves that get flatter. In the send row for FX 2, track 2 shows 35% and track 7 shows 30%; every track fader is at 80%, every four-track fader is at 100%, and Master shows 70% while the automation note moves it. FX 2 Reverb is lit and its button above Master says ‹ All FX. Below, the sliding row shows FX 1 Lily Echo (Delay), with On lit green, Left 3 steps, Right 5 steps, Repeats 45%, High cut 6.3 kHz and Volume 70%; FX 2 Deep Ocean (Reverb), with On lit green, Length 2.4 s, Gap 20 ms, Low cut 200 Hz, High cut 6.3 kHz, Volume 70%, Sync below the glass, fish and a manta swimming with bubbles, and the needle up; and part of FX 3 Hot Toad (Filter), with Low chosen and Cutoff 1.2 kHz. The left shelf shows Stop lit, and the two control rows stay in view.](../images/reverb-large.png)

A **Filter** works on whole tracks:

- **Low** makes a track darker, **High** takes its low sounds away, and **Band** leaves only what is near **Cutoff**.
- **Cutoff** sets where the filter works, from 20 Hz to 18 kHz. A new one starts at 1 kHz.
- **Resonance** makes what is near **Cutoff** louder, from 0 to 100%, up to a whistle. A new one starts at 20%.
- **Gain** makes what comes out of the filter louder, from 0 to +24 dB, in steps of 0.5 dB. A new filter starts at +2.5 dB, as its **Darker** preset does. A double click on the slider returns it to 0 dB. For a track at 50%, only the half that goes through the filter gets louder.

Press the screen of **Hot Toad** (Filter) to see the curve of the filter above the faders. The curve shows the filter without **Gain**. Behind it, a grey shape shows the tones that come out of the filter at the moment when you hear them, with **Gain**. Drag the point sideways for **Cutoff**, and up or down for **Resonance**. The mouse wheel over the point, or a drag with the right button, changes only **Resonance**. A double click brings back the usual **Cutoff** and **Resonance**, 1 kHz and 20%, while the type and **Gain** stay. After you press the point, the arrow keys move it. While the song plays, the curve and the point move with automation notes too. The point goes into automation notes, as the three sliders do, including **Gain**. Press the screen again, **All FX** above **Master**, or Escape to close the large view.

![The large view of the filter from 0.1.0-test.65, open over the Mixer while the song plays. The Pattern Grid stays above with four rows and 18 whole numbered columns, 16 with patterns; pattern 07 in the bottom row of column 6 is chosen and its chip shows the colours of its notes and instruments. The plot runs from 20 Hz to 20 kHz with marks from -12 to +12 dB, with a green curve and one green point at Cutoff 1.2 kHz and Resonance 40%. Behind the curve, a grey shape shows the tones that come out of the filter while the song plays. In the send row for FX 3, track 1 shows 80% and track 2 shows 100%; every track fader is at 80%, every four-track fader is at 100%, and Master shows 70% while the automation note moves it. FX 3 Filter is lit and its button above Master says ‹ All FX. Below, the sliding row shows part of FX 1 Lily Echo (Delay); FX 2 Deep Ocean (Reverb), with On lit green, Length 2.4 s, Gap 20 ms, Low cut 200 Hz, High cut 6.3 kHz, Volume 70%, Sync below the glass, fish and a manta swimming with bubbles, and the needle up; and FX 3 Hot Toad (Filter), with On lit green, Low chosen, Cutoff 1.2 kHz, Resonance 40% and Gain +2.5 dB. The left shelf shows Stop lit, and the two control rows stay in view.](../images/filter-large.png)

Filters, EQs, compressors, Tube drives, Pumpers, Gates, Tremolos, Amps and Fuzzes work one after another, from **FX 1** to **FX 8**, wherever the delays and reverbs stand. Delays and reverbs always come after them. So the echoes and reverb of a filtered or equalised track go through those first. The volume, **MUTE** and **SOLO** of each four tracks come after the effects that work on whole tracks and before delays, reverbs and **Master**. The effects follow the volume, **MUTE** and **SOLO** of the track; the echoes, and the **Gap** of a reverb with **Sync** on, follow the tempo and **½ Speed**. WAV and MP3 files have all the effects too, including the **Pumper**, **Tube drive**, **Amp**, **Fuzz**, **Gate**, **Tremolo** and the effects of **Master**, and wait until the last echo and reverb are over, for 10 seconds at most.

An **EQ** has five bands and a pedal, **Voodoo FX 3000** (EQ), a circuit board. The pedal has five sliders: **Band**, **Type**, **Freq**, **Gain** and **Q**. **Band** chooses one of the five bands, from 1 to 5, and the other four sliders change it. **Band** is only a choice of which band the pedal shows: it is not a setting of its own, so it does not go into an automation note and has no purple edge. **Freq** runs from 20 Hz to 20 kHz, **Gain** from -18 to +18 dB, and **Q** from 0.3 to 10. A higher **Q** makes the band narrower. The first band can be **High pass**, **Low shelf** or **Bell**, and the last **Low pass**, **High shelf** or **Bell**. Bands 2 to 4 are always **Bell**, so their **Type** is grey. **High pass** and **Low pass** take away the tones below or above the frequency, **Low shelf** and **High shelf** change everything below or above it, and **Bell** changes only what is near it. A band set to a pass has no **Gain**, so its slider is grey. Each EQ remembers its chosen band, and the mouse, mouse wheel, a finger or the arrow keys work on its sliders.

The small screen shows the real curve of the EQ, and it is dark while the **EQ** is off. While the song plays, the screen shows the sound that comes out below the curve, and the frog on its chip opens its mouth on loud beats. Press the screen or **Edit** to open the spectrum above the pedals. The send boxes, faders and pedals stay where they are. Press the same screen or **Edit** again, **All FX** above **Master**, or Escape to close the spectrum. The curve runs across a plot from 20 Hz to 20 kHz and -18 to +18 dB, with five numbered points. A press on a point chooses its band on the pedal. Drag a point: left and right is **Freq**, up and down is **Gain**. The wheel over a point, or a drag with the right mouse button, changes **Q**. A drag with the right button sideways changes **Q** too: right or up for more, left or down for less. A double-click sets the gain of a point to 0 dB. After you press a point, the arrow keys move it. Behind the curve, a grey shape shows how loud each tone comes out of the EQ at the moment when you hear it. It moves only while the spectrum is open.

The **Type**, **Freq**, **Gain** and **Q** sliders go into automation notes too. To put a setting of a band into a note, arm the note and move one of those sliders or a point, or change the **Type** of band 1 or 5. While an automation note is armed, a right-click on a purple point takes its band out of the note, a right-click on a purple slider takes only that setting out, and a right-click on **Type** takes only the type out. If a selected automation note changes a band that the pedal does not show, **Edit** has a purple edge. A right click on **Edit** takes those changes out of the note. Beside **Gain** of a band that is on a pass, or that another note makes a pass, the list says "only with Shelf or Bell".

![The EQ pedal from 0.1.0-test.65, cropped to just the pedal, while the song plays. **Voodoo FX 3000** (EQ) is a circuit board with a small orange screen that shows the real curve of the EQ and, below it, the sound that comes out. The frog on its chip has its mouth open on a loud beat. Its title shows FX 1 EQ, with On lit green, five sliders showing Band 1, Type Low shelf, Freq 100 Hz, Gain +4.0 dB and Q 0.7, Edit, and a cross at the right to take it out.](../images/pedal-eq.png)

![The large view of the EQ from 0.1.0-test.65, open above the pedals over the Mixer while the song plays. The Pattern Grid stays above with four rows and 18 whole numbered columns, 16 with patterns; pattern 07 in the bottom row of column 6 is chosen and its chip shows the colours of its notes and instruments. The EQ curve runs across a plot from 20 Hz to 20 kHz and -18 to +18 dB, with five numbered points and point 1 chosen in green. Behind the curve, a grey shape shows the tones that come out of the EQ while the song plays. In the send row for FX 4, track 1 shows 100% and track 13 shows 60%; every track fader is at 80%, every four-track fader is at 100%, and Master shows 70% while the automation note moves it. FX 4 EQ is lit and its button says ‹ All FX. Below, the pedals stay in view: FX 3 Hot Toad (Filter), with Gain +2.5 dB, and FX 4 Voodoo FX 3000 (EQ) with its sliders showing Band 1, Type Low shelf, Freq 100 Hz, Gain +4.0 dB and Q 0.7. The left shelf shows Stop lit, and the two control rows stay in view.](../images/eq-large.png)

A **Compressor** makes the loud parts of tracks quieter. All tracks that go through it are squashed together, so a bass makes room for a kick. For one track by itself, use a compressor of its own. Its pedal is **Shark Bite** (Compressor), and its row of sends says **Comp**. Turn up its **FX** on the tracks, and lower **Threshold** until loud sounds get quieter. **Ratio** says how much quieter, **Attack** and **Release** say how fast it takes hold and lets go, and **Gain** makes everything louder again. It starts at Threshold -9 dB, Ratio 4:1, Attack 10 ms, Release 150 ms and Gain 0.0 dB. The thresholds run from -36 to 0 dB, Ratio from 1:1 to 20:1, Attack from 1 to 100 ms, Release from 20 to 2000 ms, and Gain from 0 to +24 dB.

Press the radar of **Shark Bite** (Compressor), or **Edit** on it, to open the large view of the compressor. It shows the sound of the last four seconds. Orange is what the compressor takes away. The line in the picture is the **Threshold**: drag it, or turn the mouse wheel over it, and a double click brings back -9 dB. After you press the line, the arrow keys move it. The right side shows the loudest sound before and after and how much is squashed at this moment. Press the radar or **Edit** again, **All FX** above **Master**, or Escape to close the large view.

![The large view of the compressor from 0.1.0-test.65, open over the Mixer while a loud pattern plays. The Pattern Grid stays above with pattern 07 in the bottom row of column 6 chosen. The graph shows the sound of the last four seconds with the Threshold line at -30 dB, orange for what the compressor takes away, the loudest before -7.7 dB and after -14.5 dB, and a squashed bar at the right showing -20.1 dB. The settings show Threshold -30 dB, Ratio 10:1, Attack 1 ms, Release 500 ms and Gain +12.0 dB, with On lit green. Every four-track fader is at 100%, and the left shelf shows Stop lit, and the two control rows stay in view.](../images/compressor-large.png)

## Use the Amp

The **Amp** makes whole tracks sound as if they came out of a guitar amplifier with its loudspeaker. In the list of effects it is **Amp**, and its pedal is **Grand Touring** (Amp), the inside of an old car, with leather, wood and steel. Its gear stick switches it on and off, and its needle shows how loud the sound comes out at this moment. In **FX 1** to **FX 8**, each track goes through an amp of its own, so two tracks in the same Amp do not make each other dirty. In a four-track strip, the four tracks go through it together. On **Master**, the whole song goes through one.

To use it, press the plus of an empty effect place in the **Mixer**, choose **Amp**, and drag the **FX** box of each track that should go through it. The amount is how much of the track goes through the effect: at 100% all of it does, at 50% half does, and at 0% none does.

The pedal has **On** and five sliders. They start at Gain 50%, Bass 50%, Mid 50%, Treble 50% and Volume 0.0 dB.

- **Gain** goes from 0 to 100%. It goes from clean to a lot of dirt, and a soft note stays cleaner than a loud one.
- **Bass**, **Mid** and **Treble** each go from 0 to 100%. They shape the sound, and each changes a little what the others do.
- **Volume** sets how loud the track comes out, from -12 to +24 dB in steps of 0.5 dB. More **Gain** alone hardly makes a track louder.

Its eight presets are **Crunch**, **Clean**, **Dirty**, **Hollow**, **Melody**, **Deep**, **Small** and **All the way**. The pedal has a gauge for the loudness. While the song plays, its needle moves with it. Its five sliders and **On** go into automation notes.

An **Amp** makes a hi-hat or a cymbal quieter, by up to 18 dB with **Gain** at 0. Turn up **Volume** to bring it back.

![The Amp pedal from 0.1.0-test.65, cropped to just the pedal, while the song plays. **Grand Touring** (Amp) is the inside of an old car, with leather, wood and steel, and a gear stick that switches the effect on and off. Its gauge shows how loud the sound comes out at this moment. It has On lit green, Gain 50%, Bass 50%, Mid 50%, Treble 50% and Volume 0.0 dB, and a cross at the right to take it out.](../images/pedal-amp.png)

## Use the Fuzz

The **Fuzz** cuts a track off hard, so that it buzzes. **Hot Rod** (Tube drive) sounds warm, and **Fuzz** sounds hard and torn. The **Fuzz** is a plain box. Its pedal, **16-Bit Master** (Fuzz), is not built yet. In **FX 1** to **FX 8**, each track goes through it by itself. In a four-track strip, the four tracks go through it together. On **Master**, the whole song goes through one.

To use it, press the plus of an empty effect place in the **Mixer**, choose **Fuzz**, and drag the **FX** box of each track that should go through it. The amount is how much of the track goes through the effect: at 100% all of it does, at 50% half does, and at 0% none does.

The box has **On** and four sliders. They start at Drive 70%, Fuzz 30%, Tone 60% and Volume 0.0 dB.

- **Drive** goes from 0 to 100% and says how hard the sound is cut off. At 0% the sound stays as it was.
- **Fuzz** goes from 0 to 100%, from tight to torn. With more of it, a fading note spits and breaks off.
- **Tone** goes from 0 to 100% and says how bright the buzz is.
- **Volume** sets how loud the track comes out, from -12 to +24 dB in steps of 0.5 dB. More **Drive** alone hardly makes it louder.

The four sliders and **On** go into automation notes.

## Use the Tube drive

The **Tube drive** makes a track warm or really dirty, like a tube amplifier turned up too far. In the list of effects it is **Tube drive**, beside the sends it says **Drive**, and its pedal is **Hot Rod** (Tube drive), a red pedal with flames and chrome. In **FX 1** to **FX 8**, each track goes through it by itself. On **Master**, the whole song goes through one.

To use it, press the plus of an empty effect place in the **Mixer**, choose **Tube drive**, and drag the **Drive** box of each track that should go through it. The amount is how much of the track goes through the effect: at 100% all of it does, at 50% half does, and at 0% none does.

The pedal has **On** and three sliders:

- **Drive** sets how warm or dirty the sound is, from 0 to 100%. At 0% the sound stays as it was. Its usual value is 40%.
- **Tone** sets how bright the dirt is, from 0 to 100%. Its usual value is 50%.
- **Volume** sets how loud the track comes out, from -12 to +24 dB in steps of 0.5 dB. Its usual value is 0 dB. More **Drive** alone hardly makes a track louder.

The three flaps of the engine open with **Drive**. While the song plays, they open with each hit, and the more **Drive**, the wider they open. The three sliders and **On** go into automation notes, as with the other effects.

A hi-hat or cymbal can get up to 10 dB quieter in the Tube drive, and a bass with its fader very low gets quieter too. Turn up **Volume** to bring it back.

![The Tube drive pedal from 0.1.0-test.65, cropped to just the pedal, while the song plays. **Hot Rod** (Tube drive) is a red pedal with flames and chrome. Its screen shows the three flaps of its engine, open with Drive and with the hits of the song. It has On lit green, Drive 65%, Tone 50% and Volume 0.0 dB, and a cross at the right to take it out. The sliders move between two rubber lips.](../images/pedal-tube-drive.png)

## Use the Gate

The **Gate** cuts the tails of sounds, so drums get tight. You hear a track or the song only once it is louder than **Threshold**. Its pedal is **The Black** (Gate), a black pedal with two doors. The doors in its window stand as far open as the gate at this moment, with green light between them; while the **Gate** is off, they are shut.

In **FX 1** to **FX 8**, each track has a gate of its own, so a loud kick never opens the gate of a quiet pad. Drag the **Gate** box of each track that should go through it. The amount is how much of the track goes through the gate: at 100% all of it does, at 50% half does, and at 0% none does. In a four-track strip, the four tracks go through the gate together. On **Master**, one gate counts for the whole song, and there is no send box.

The pedal has **On** and four settings. They start at Threshold -18 dB, Attack 1 ms, Hold 20 ms and Release 50 ms.

- **Threshold** goes from -60 to 0 dB. The gate opens when the sound is louder than this. At 0 dB, a track or the song fills its level meter. The gate then stays open until the sound has been 6 dB below **Threshold** for as long as **Hold** says, and then begins to close. If you turn a track down, turn **Threshold** down with it.
- **Attack** goes from 1 to 100 ms. It is how long the gate takes to open when a sound begins.
- **Hold** goes from 10 to 1000 ms. It is how long the sound has to stay 6 dB below **Threshold** until the gate begins to close.
- **Release** goes from 10 to 2000 ms. It is how long the gate takes to close, until nothing is left.

In **FX 1** to **FX 8**, the **Gate** comes before each **Delay** and **Reverb**, so the echo of a gated drum rings on. On **Master**, it stands in its place in the chain of Master effects. A gate in a four-track strip works on those four tracks together.

A track that is turned down may no longer open its gate; lower **Threshold** with it. A sound that begins slowly, such as a pad, loses its beginning in the gate; a lower **Threshold** helps. If you press **Play** while a note still rings, its gate is already open, so the first note begins without **Attack**. You hear that only with a long **Attack**.

The four sliders and **On** go into automation notes.

![The Gate pedal from 0.1.0-test.65, cropped to just the pedal, while the song plays. **The Black** (Gate) is a black pedal with a window of two doors standing open and green light showing between them. It shows FX 1 Gate, On lit green, Threshold -18 dB, Attack 1 ms, Hold 20 ms and Release 50 ms, and a cross at the right to take it out.](../images/pedal-gate.png)

## Use the Tremolo

The **Tremolo** makes a track or the whole song louder and quieter in an even wave, from a soft swing to a hard chop. It is loud on the beat. With **Reverse** on, it is loud where the first note of each wave begins, in both directions. A **Pumper** is down on the beat and comes back. Its pedal is **Milkshake** (Tremolo), a small diner at night. Its neon tube is lit while the effect is on, and glows with the wave while the song plays. Its screen shows how loud each side is, as **Depth**, **Shape** and **Stereo** make them. In **FX 1** to **FX 8**, each track goes through it by itself. In a four-track strip, the four tracks go through it together. On **Master**, the whole song goes through one. In **FX 1** to **FX 8** it comes before delays and reverbs, so an echo of it does not sway again.

To use it, press the plus of an empty effect place in the **Mixer**, choose **Tremolo**, and drag the **Tremolo** box of each track that should go through it. The amount is how much of the track goes through the effect: at 100% all of it does, at 50% half does, and at 0% none does. On **Master**, there is no send box.

The pedal has **On** and these settings. A new one starts at Speed 2 steps with **Sync** on, Depth 60%, Shape 0% and Stereo 30%.

- **Speed** sets how long one wave is. With **Sync** on it is from 1 to 16 steps, and four steps are one beat. With **Sync** off it is how many waves there are in a second, from 0.5 to 20 Hz. Both values stay when you switch **Sync**. Its usual value is 2 steps, or 5 Hz without **Sync**.
- **Depth** sets how far the sound goes down between the waves, from 0 to 100%. At 0% nothing changes, and at 100% there is silence between the waves. Its usual value is 60%.
- **Shape** sets how the wave moves, from 0 to 100%. At 0% it swings softly, and at 100% it is chopped into loud and quiet. Its usual value is 0%.
- **Stereo** sets how much later the right side comes, from 0 to 100%. At 0% both sides move together, and at 100% one side is loud when the other is quiet. Its usual value is 30%.

It also works while the song stands still, so you can play through it. A key played within 0.2 s of the last sound, or while something still rings, can begin quiet. That is how a tremolo works. With a hard **Shape** and **Stereo** above 50%, it cuts off the beginning of a note on the right side.

The settings, **Sync** and **On** go into automation notes. The **On** switch works as on every effect: off, the **Tremolo** takes nothing in and its settings and sends stay.

![The Tremolo pedal from 0.1.0-test.65, cropped to just the pedal, while the song plays. **Milkshake** (Tremolo) is a small diner at night, with a pink neon tube around its mint panel and a screen that shows two waves: pink for the left side and light blue for the right. It has On lit green, Speed 2 steps, Sync lit, Depth 60%, Shape 0% and Stereo 30%, and a cross at the right to take it out.](../images/pedal-tremolo.png)

## Use the Pumper

The **Pumper** makes tracks quieter and louder again in time with the song, as if a kick pushed them away. With **Reverse** on, the **Pumper** runs backwards too, so its lowest point is where the note on the beat begins. It is one of the effects in the **Mixer**, and its pedal is **Dolphin Jumper** (Pumper), a car stereo with seven keys, one dial and one pad. The pedal shows **Dolphin Jumper** on its screen and has no FX number on it. The row of effects at the left of the sends, the list of effects and a screen reader still name its place, such as **FX 5 Pumper**.

### Add a Pumper

1. Open the **Mixer** and press the plus of an empty effect place.
2. Choose **Pumper**.
3. Drag the **FX** box of each track that should be dipped. The amount is how much of the track goes through the **Pumper**: at 100% all of the track is dipped, and at 0% none of it is.
4. Press **Play**. The **Pumper** only works while the song plays. Without playing, keys, taps, **Step** and **Hold to hear** do not dip. When you press **Stop**, the sound comes back within 0.15 seconds; if the **Pumper** was holding a note down, its tail comes back for a moment, like a soft note. WAV and MP3 exports include the **Pumper**, because they play the song.

The pedal has a button **On** and a **Sync** switch, besides its seven settings. Press one of the seven keys to choose a setting, and drag the dial in a straight line to change it: up or right for more, down or left for less. No turn around the dial is needed. A double-click on the dial returns the setting to its usual value. Press Escape while you drag to bring back the value and the mark from before the press. On the pad, up and down change the value by one small step, and left and right choose the setting before or after. Hold up or down to go on. The lit key shows the setting that the dial changes.

While the song plays, frogs jump on the screen, and the bars beside them show how much of the sound comes through. They rest when the computer is set to show less movement. After **Stop**, the screen keeps the picture it had, and **Play** goes on from there. While the **Pumper** is off, its screen shows only its name, dimmed.

The seven settings are:

- **Depth** sets how far the sound goes down. At 0% it changes nothing, and at 100% there is silence. Its usual value is 70%.
- **Speed** sets the time from one dip to the next. With **Sync** on it is from 1 to 16 steps, and four steps are one beat. With **Sync** off it is from 0.5 to 10 Hz. Its usual value is 4 steps, or 2 Hz without **Sync**.
- **Attack** sets how long the sound takes to go down, as a percent of the time from one dip to the next. Its usual value is 2%. It is all the way down at the dip; without **Shift**, that is exactly on the beat.
- **Hold** sets how long the sound stays down, as a percent of that time. Its usual value is 0%, from 0 to 50%.
- **Release** sets how long the sound takes to come back, as a percent of that time. Its usual value is 60%, from 0 to 100%.
- **Shape** sets how the sound comes back. At 0% most of it comes back early, at 50% it comes back evenly, and at 100% most of it comes back late. Its usual value is 50%.
- **Shift** moves each dip against the beat, as a percent of the time from one dip to the next. Below 0% the dip comes earlier, and above 0% it comes later. Its usual value is 0%, from -50% to +50%.

**Sync** makes **Speed** follow the tempo, in steps. Off, **Speed** is in hertz. Both values stay when you switch it. The **On** switch works as on every effect: off, the **Pumper** takes nothing in and its settings and sends stay.

The seven settings, **Sync** and **On** also go into automation notes. In a note, **Depth**, **Attack**, **Hold**, **Release**, **Shape** and **Shift** slide with **Glide**. **Speed** in steps changes on the step, because a sliding time would bend the sound. Switch **Sync** in the note to choose which **Speed** counts. Both values stay in the note, and the list says "only with Sync on" or "only with Sync off". The **On** switch changes on the step.

![The Pumper pedal from 0.1.0-test.65, cropped to just the pedal, while the song plays. **Dolphin Jumper** (Pumper) is a car stereo with frogs on its screen, a dial on the left and a pad on the right. Its screen shows the name Dolphin Jumper and Depth 70%, with no FX number on the pedal and no coarse grid. On is lit blue, the Depth key is lit, and the keys are Depth, Speed, Attack, Hold, Release, Shape and Shift, with Sync at the right. The frogs jump with the beat and the bars beside them show how much of the sound comes through.](../images/pedal-pumper.png)

### Try two Pumper settings

1. **Make a bass or pad dip on every beat.** Put the **Pumper** in an empty effect place and send only the bass or pad track to it at 100%, leaving the kick out. Set **Depth** to 70%, **Sync** on, **Speed** 4 steps, **Attack** 2%, **Hold** 0%, **Release** 60%, **Shape** 50% and **Shift** 0%. Press **Play**. The track dips on each beat and swells back. Lower **Depth** for a gentler dip, or raise **Release** for a longer swell.
2. **Make a slow pulse on a pad.** Set **Sync** on, **Speed** 8 steps, **Depth** 40%, **Attack** 15%, **Hold** 5%, **Release** 80%, **Shape** 35% and **Shift** 0%. Press **Play**. The sound eases down and comes back over two beats. To make the dip arrive early before each beat, set **Shift** to -20%; to make it arrive late, set **Shift** to 20%.

While an automation note is armed, each track's **Volume**, **MUTE** and **SOLO**, each four-track strip's **Volume**, **MUTE** and **SOLO**, each track's **FX** send boxes, **Master** volume, the four places on **Master**, the four places of each four-track strip, and the sliders, **On** switches and choices of the effects go into the note. With **Instrument Track Lock Mode** on, a change to the volume, **MUTE**, **SOLO** or an effect of the pattern's own four tracks goes along when the pattern stands in another row. It then counts for the four tracks of that row. To put a send or an effect setting into a note, arm the note first and move the control in the **Mixer**, or on a pedal or box in the **Master** rack; a selected note changes only the controls and sends it already holds. To put a setting of an EQ band into a note, arm the note and move its **Type**, **Freq**, **Gain** or **Q** slider, or a point in its spectrum. **Band** only chooses which band the pedal shows, so it does not go into a note. To put the kind of band 1 or 5 into a note, arm the note and choose **Type**. If a selected note changes a band that the pedal does not show, **Edit** has a purple edge, and a right click on **Edit** takes those changes out of the note. To put a **Pumper** setting into a note, arm the note and move one of its seven settings, its **Sync** switch or its **On** switch. To put a **Tremolo** setting into a note, arm the note and move its **Speed**, **Depth**, **Shape** or **Stereo**, its **Sync** switch or its **On** switch. Adding or removing an effect is refused while armed, and RibBit says why. Arm still works while the **Mixer** is open. **Playback Volume** beside the **Mixer** is only for listening and never goes into a note.

Nobody has listened to the reverb, the filter, the EQ, the compressor, the **Pumper**, the **Tube drive**, the **Amp**, the **Fuzz**, the **Gate**, the **Tremolo** or the **Maximizer** by ear yet, or to effect changes sliding in an automation note; the tests and trials measured them. Nobody has tried the pedals, the effects on **Master**, two songs, or automation by hand on Windows, with a touch screen, a pen, a real USB stick or a real MIDI keyboard. Please tell us if something does not work as you expect.

## Use effects on four tracks

Each four tracks have four places of their own for effects above their fader in the **Mixer**. A grey outline runs around each four tracks and their column. Press a plus in one of the four places and choose an effect. The same effects are there as in **FX 1** to **FX 8**, and a **Maximizer** can stand there too; it cannot stand in **FX 1** to **FX 8**. The four tracks go through these effects together, after the effects that work on each track in **FX 1** to **FX 8**, and then through their common fader to **Master**. What a track sends to **FX 1** to **FX 8** does not go through the effects of its four tracks.

Press a used place in a four-track strip to show that rack and slide to its pedal or box, or press one of the buttons **1-4**, **5-8**, **9-12** or **13-16** at the left of the effects. The strip whose effects are shown has a green frame. The effects work like those of **FX 1** to **FX 8**, including presets, large views and automation. The four tracks of each strip go through one place each; there is no amount for a single track, because all four go through together.

## Use Master effects

Above the **Master** volume fader are four places for effects of the whole song, **Master 1** to **Master 4**. Every track, and everything that comes back from the eight effects, goes through them from Master 1 down to Master 4, before the **Master** volume and the limiter. A new song has a flat **EQ** on **Master 1**. It changes nothing until you move a band, and it shows you the spectrum of the whole song. You can take it out like any other effect.

Press the plus in one of the four places and choose an effect. The same effects are there, and **Maximizer** can stand there and in the places of a four-track strip, but not in **FX 1** to **FX 8**. Press a used place in the strip to show the **Master** rack and slide to its pedal or box, or press the **Master** button at the left end of the effects row to show the rack. Their pedals and boxes stand in the **Master** rack, not after FX 8. All the large views open for them too: press the pedal of a **Delay** or **Reverb** on **Master**, or **Edit** on it, exactly as in **FX 1** to **FX 8**. The cross on the pedal or box takes the effect out.

The whole song goes through each of these effects once. The metronome does not go through them. WAV and MP3 exports include them, like playback. Automation notes can change their settings; see [Automation](automation.md). Each **Maximizer** in a place on **Master** or on four tracks makes the whole song's playback 3 ms late, including the keys that you play. An exported file is not late.

## Use the Maximizer

The **Maximizer** makes the whole song as loud as other music, without crackling. It is only for the four places on **Master** and the four places of a four-track strip, never in **FX 1** to **FX 8**. Its place shows **Max**, and its pedal is **Chick** (Maximizer), the front of a red racing car. Its yellow gauge has a line for every 2 dB, and its needle shows how much of the peaks it holds back at this moment. The pedal is titled **Master 1 Maximizer** or **Tracks 1-4 FX 1 Maximizer**. It turns the song up with **Loudness** and holds back only the peaks that would get above **Ceiling**.

The pedal has **On** and three sliders. They start at Loudness +6.0 dB, Ceiling -1.0 dB and Release 150 ms.

- **Loudness** goes from 0 to +24 dB in steps of 0.5 dB. It is how much louder the song gets. Only the peaks that would get above **Ceiling** are held back.
- **Ceiling** goes from -12 to -1 dB in steps of 0.5 dB. It is how loud the highest peaks can get, as they are in an export.
- **Release** goes from 10 to 1000 ms. It is how long the Maximizer takes to let go after a peak. A short one is louder and rougher, a long one is calmer.

The three sliders and **On** go into automation notes.

![The Maximizer pedal from 0.1.0-test.65, cropped to just the pedal, while the song plays. **Chick** (Maximizer) is the front of a red racing car, with a yellow gauge and a line for every 2 dB. Its needle shows how much of the peaks it holds back at this moment. The pedal shows Master 1 Maximizer, with On lit green, Loudness +6.0 dB, Ceiling -1.0 dB, Release 150 ms, and a cross at the right to take it out.](../images/pedal-maximizer.png)

## Set the master volume

The **Master** fader at the right end of the **Mixer** sets the volume of the whole song from 0 to 100%. It starts at 100%. A double click returns it to 100%. Drag it, use the mouse wheel over it, or click its percentage number and type a value. It is saved with the song, goes into exports, and can be changed by automation notes and **Undo**.

## Listen at another volume

**Playback Volume** in the upper control row next to the **Mixer** is how loud you hear RibBit. It comes after the limiter and belongs to no song. It is not saved in a song, it is not in automation notes or exports, and **Undo** does not know it. RibBit remembers it for the next start. To listen more quietly while you work without changing the song or an export, use **Playback Volume**.

It runs from 0 to 100%, starts at 100%, and is a fader with a meter. The meter shows what you hear at the end, including **Metro** and the other song. A click alone moves nothing: a drag moves the fader from where it stands. The tooltip shows the number; there is no value box to type into. Turn the mouse wheel over it to change it by 1 for each notch, or use the arrow keys when it has the keyboard. Press Escape while you drag to bring back the value from before the press. A double click mutes it to 0%, and another double click brings back the volume from before. A drag, the wheel or a key to another volume forgets the volume from before. At 0%, turning further down changes nothing. Option-click, or Alt-click on Windows, is an ordinary click here. RibBit never starts muted.

## Mute and solo tracks

**MUTE** and **SOLO** are in each track's strip in the **Mixer**, beside its fader and under its number. Each strip of four tracks has the same two buttons for those four tracks together.

- **MUTE** silences the track, or all four tracks of a strip of four.
- **SOLO** silences every track that is not on **SOLO**, or not in a strip of four that is on **SOLO**. It lights up yellow.
- The words on the buttons and a bar show when each is on, so colour is not the only sign.
- **MUTE** wins over **SOLO**, on a track or on four tracks. A track on both is silent, and a track in a strip on **MUTE** is silent even if its track or strip is on **SOLO**. While any track or strip of four is on **SOLO**, you hear only tracks that are on **SOLO** or belong to a strip on **SOLO**, and that are not muted.
- Several tracks and strips of four can be on **SOLO** together. Each press is one undo step.
- While you hold a copy or the second corner in the **Note Grid**, **MUTE** and **SOLO** do nothing.

Every silent track has the same crossed-out loudspeaker sign in the **Note Grid** and in the **Mixer**, including tracks silenced because another track or strip is on **SOLO**, or because their strip of four is on **MUTE**. The whole row of a silent track fades to half its strength in the **Note Grid**, including its empty cells, notes, tails and stops. That happens with its own **MUTE**, the **MUTE** of its four tracks, and **SOLO** on another track or strip. While the song plays, the **Note Grid** and **Mixer** marks follow **MUTE** and **SOLO** as automation changes them; after **Stop** they show the song again. The selection, cursor and playhead keep their full strength. A tooltip and a screen reader say why the track is silent: it is muted, it is muted together with its four tracks, or another track or strip is on **SOLO**. A track that can be heard has no sign, also when its fader is at 0.

![A close-up of the Note Grid from 0.1.0-test.65 with track 14 muted. Its entire row, including empty cells and notes, fades to half strength, and a crossed-out loudspeaker stands under the track number. The other rows keep full strength, and empty cells are filled with no outline.](../images/silent-track.png)

**MUTE** and **SOLO** also silence taps, copies placed with a right click, keyboard keys, the **Step** buttons, **Hold to hear**, choosing a sound or waveform, and pitch previews from dragging or the mouse wheel. They do not change the notes. **MUTE**, **SOLO**, and the faders of tracks and of four tracks are saved with the song and can be undone. Sends and effects follow the faders, **MUTE** and **SOLO** of the track and of its four tracks.

## What the Mixer does not change

**MUTE**, **SOLO**, and the faders of tracks and of four tracks do not change note tails or pattern chips. Sends and effects do not change them either. The limiter is always on in playback and export. It keeps the output below full scale, so a loud song does not clip. To listen more quietly without changing the song, use **Playback Volume**.

[Back to the RibBit manual](../manual.md)
