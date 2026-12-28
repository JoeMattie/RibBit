# Mix tracks

Use the **Mixer** to set the volume of each track and of the whole song, to mute or solo tracks, and to send tracks to eight shared effects. For how tracks, instruments, and volumes relate, see [Tracks, sounds, and mixing](tracks-and-sounds.md).

![With RibBit 0.1.0-test.56 in the title bar, the big Mixer panel is open over the Note Grid while the song plays. The Pattern Grid stays above with four rows and 18 whole numbered columns, 16 with patterns, and its chips show the colours of notes and instruments. Pattern 03 in the bottom row of column 5 is chosen and its column plays, so the Play button in the left shelf shows Stop. The Mixer has eight send boxes, FX 1 to FX 8, above each track's fader, then its volume fader and percentage, with MUTE and SOLO buttons under its number, and Master at the right. Each track fader and Master is also a level meter: coloured blocks, green lower down and yellow higher up, stand behind the white line, and small marks stand at -6, -12 and -24 dB. The tracks that sound show blocks; MUTE is lit grey on tracks 2 and 7, which show the crossed-out loudspeaker sign for a silent track and no blocks, and no track is on SOLO. Every track is at 80%, Master is at 100%, and Volume in the upper control row is at 100% for listening. Track 1 sends 60% to FX 1 and 50% to FX 3; track 2 sends 35% to FX 2 and 100% to FX 3; track 5 sends 50% to FX 1; track 7 sends 30% to FX 2; track 13 sends 35% to FX 1; all other send boxes are 0%. The two control rows remain visible above the effects: Record, Track, All, Drag: Move, Velocity, Glide, Automation and Volume in the upper row; Cut, Copy, Paste, Options, Shuffle %, Slower, Faster and Tempo in the lower row; Mixer at the right. The first two rows of the left shelf stay visible at the left: To start, Stop, Loop, Undo, and Redo above Clear, Clone, Clone →, and the two Step buttons. Under the controls are the eight effect places: FX 1 is Delay with On lit green, Left 3 steps, Right 5 steps, Repeats 45%, High cut 6.3 kHz and Volume 70%; FX 2 is Reverb with On lit green, Length 2.4 s, Gap 20 ms with Sync off, Low cut 200 Hz, High cut 6.3 kHz and Volume 70%; FX 3 is Filter with On lit green, Low chosen, Cutoff 1.3 kHz and Resonance 40%; FX 4 is Delay with its On button dark, Left 2 steps, Right 3 steps, Repeats 30%, High cut 4 kHz and Volume 70%; FX 5 to FX 8 are empty and show a plus.](../images/mixer.png)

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
- While an automation note moves a volume during playback, the white line stays where you have set the fader and only the blocks follow the note.

## Use the effects

Every track has eight send boxes, **FX 1** to **FX 8**, above its fader. They say how much of the track goes to each of eight effects, which all tracks share. A box that belongs to an empty effect place is grey and does nothing. For a **Filter**, the box says how much of the track goes through the filter instead: at 100% you hear only the filtered sound, at 50% half the track is filtered and half stays as it was, and at 0% the track is unchanged.

**FX 1** has a delay in every song. Drag the **FX 1** box of a track to the right or up, and you hear echoes in time with the song. Drag left or down for less. A double click brings the usual amount back, which is 0%. Turn the mouse wheel over a send or a setting of an effect to change it by 1 for each notch. **High cut** goes in steps of its own, and so do the other times and frequencies of an effect. One drag is one undo step.

The effects stand under the two rows of controls. Each of the eight places shows a plus when it is empty. A plus opens a list with **Delay**, **Reverb** and **Filter**. The cross at the right of an effect takes it out; what the tracks send there stays as it is, so a new effect there is heard at once, and **Undo** brings the old effect back.

![A close-up of the eight effect places at the bottom of the Mixer from 0.1.0-test.56. FX 1 is Delay with On lit green, Left 3 steps, Right 5 steps, Repeats 45%, High cut 6.3 kHz and Volume 70%. FX 2 is Reverb with On lit green, Length 2.4 s, Gap 20 ms with Sync off, Low cut 200 Hz, High cut 6.3 kHz and Volume 70%. FX 3 is Filter with On lit green, Low chosen, Cutoff 1.3 kHz and Resonance 40%, and the line "Tracks go through this effect". FX 4 is Delay with its On button dark, Left 2 steps, Right 3 steps, Repeats 30%, High cut 4 kHz and Volume 70%. FX 5 to FX 8 are empty and show a plus. Each effect has a cross at the right to take it out.](../images/effect-settings.png)

Each effect has a button **On**. Off, it takes nothing in, in exports too, and what it holds rings out. Its settings and what the tracks send there stay. When a reverb is switched off, it rings out. A filter is gone at once.

A **Delay** has these controls:

- **Left** and **Right** set the time from a sound to its echo on each side, from 1 to 16 steps. Four steps are one beat.
- **Repeats** sets how loud each echo is compared with the one before it, from 0 to 90%. At 0% there is only one echo.
- **High cut** makes everything above its frequency quieter, and more so with each echo.
- **Volume** sets how loud the echoes are.

A **Reverb** makes a track sound as if it were in a room:

- **Length** sets how long the reverb of a sound rings, from 0.2 to 5 seconds. A longer one is also a larger room.
- **Gap** sets the time from a sound to its reverb, from 0 to 250 ms. With **Sync** on, Gap is in steps from 0.1 to 2 steps and follows the tempo. RibBit starts a reverb when Gap says. A reverb needs 5 to 22 ms to make its first sound, more with a longer **Length**. If Gap is shorter than that, the reverb begins as soon as it can. Songs from test 55 can sound a little different: their reverb now begins up to 22 ms earlier, more with a longer **Length**, but never by more than its Gap. With Gap at 0, nothing changes.
- **Low cut** makes everything below its frequency quieter in the reverb, and **High cut** does the same above its frequency.
- **Volume** sets how loud the reverb is.

A **Filter** works on whole tracks:

- **Low** makes a track darker, **High** takes its low sounds away, and **Band** leaves only what is near **Cutoff**.
- **Cutoff** sets where the filter works, from 20 Hz to 18 kHz.
- **Resonance** makes what is near **Cutoff** louder, from 0 to 100%, up to a whistle.

The filters come before all delays and reverbs, wherever their places stand. So the echoes and reverb of a filtered track are filtered too. The effects follow the volume, **MUTE** and **SOLO** of the track; the echoes, and the **Gap** of a reverb with **Sync** on, follow the tempo and **½ Speed**. WAV and MP3 files have all the effects too, and wait until the last echo and reverb are over, for 10 seconds at most.

While an automation note is armed, each track's **Volume**, **MUTE** and **SOLO**, and **Master**, go into the note as before, but sends and the settings of effects cannot be changed, and RibBit says why. Arm still works while the **Mixer** is open. **Volume** beside the **Mixer** is only for listening and never goes into a note.

Nobody has listened to the reverb and the filter by ear yet, or to the reverb with its new start. The measurements are right; please tell us how they sound to you. Nobody has tried the reverb, the filter, or the new Edit panel buttons by hand on Windows, with a touch screen or with a real MIDI keyboard. Please tell us if something does not work as you expect.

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

Every silent track has the same crossed-out loudspeaker sign in the **Note Grid** and in the **Mixer**, including tracks silenced because another track is on **SOLO**. Empty slots on a silent track are hollow. A tooltip and a screen reader say why the track is silent: it is muted, or another track is on **SOLO**. A track that can be heard has no sign, also when its fader is at 0.

**MUTE** and **SOLO** also silence taps, copies placed with a right click, keyboard keys, the **Step** buttons, **Hold to hear**, choosing a sound or waveform, and pitch previews from dragging or the mouse wheel. They do not change the notes. **MUTE**, **SOLO**, and track volumes are saved with the song and can be undone. Sends and effects follow them too.

## What the Mixer does not change

**MUTE**, **SOLO**, and the faders do not change note tails or pattern chips. Sends and effects do not change them either. The limiter is always on in playback and export. It keeps the output below full scale, so a loud song does not clip. To listen more quietly without changing the song, use **Volume**.

[Back to the RibBit manual](../manual.md)
