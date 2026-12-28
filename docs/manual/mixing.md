# Mix tracks

Use the **Mixer** to set the volume of each track and of the whole song, to mute or solo tracks, and to send tracks to eight shared effects. For how tracks, instruments, and volumes relate, see [Tracks, sounds, and mixing](tracks-and-sounds.md).

![With RibBit 0.1.0-test.54 in the title bar, the big Mixer panel is open over the Note Grid. The Pattern Grid stays above with four rows and 18 whole numbered columns, 16 with patterns, and its chips show the colours of notes and instruments. The Mixer has eight send boxes, FX 1 to FX 8, above each track's fader, then its volume fader and percentage, with MUTE and SOLO buttons under its number, and Master at the right. Each track is at 80%, Volume and Master are at 100%, MUTE is lit grey on tracks 2 and 7, and SOLO is lit yellow on tracks 5 and 7. Every track except track 5 shows the crossed-out loudspeaker sign for a silent track. Track 1 sends 60% to FX 1, track 2 sends 35% to FX 2, track 5 sends 50% to FX 1, track 7 sends 30% to FX 2, and track 13 sends 35% to FX 1; all other send boxes are 0%. The two control rows remain visible above the effects: Record, Track, All, Drag: Move, Velocity, Glide, Automation and Volume in the upper row; Cut, Copy, Paste, Options, Shuffle %, Slower, Faster and Tempo in the lower row; Mixer at the right. The first two rows of the left shelf stay visible at the left: To start, Play, Loop, Undo, and Redo above Clear, Clone, Clone →, and the two Step buttons. Under the controls are the eight effect places: FX 1 is Delay with On lit green, Left 3 steps, Right 5 steps, Repeats 45%, High cut 6.3 kHz and Volume 70%; FX 2 is Delay with its On button dark, Left 2 steps, Right 3 steps, Repeats 30%, High cut 4 kHz and Volume 70%; FX 3 to FX 8 are empty and show a plus.](../images/mixer.png)

## Open the Mixer

Click **Mixer**, the large button at the right end of the control rows. The **Mixer** opens over the Note Grid and covers the notes. The Pattern Grid and both control rows stay in view above it, and the settings of the effects lie under the controls.

The button is lit while the **Mixer** is open. Click it again or press Escape to close it. While the **Mixer** covers the notes, the buttons and keys that change or select notes are off, and piano keys sound but write nothing. Undo and Redo work, and a recording goes on. Clone and Select cannot wait while the **Mixer** is open.

## Set track volume

1. Open the **Mixer**.
2. Drag a track's fader up or down.

Each track has a fader from 0 to 100%, shown as a percentage under the track number. A new song starts every track at 60%. The tracks of an old song keep their own volume. You hear a fader while you move it, also during playback. One drag is one undo step. Two faders held at the same time are one undo step together.

To set a value without dragging, click the track's percentage number and type a value. A double click returns a track fader to 60%. With the fader selected, the up and down arrow keys move it, and the mouse wheel turns it. Each press or step is undoable.

Track volume belongs to the track. It affects every instrument played on that track. A track fades out and in without a click, and its notes keep playing underneath, so the track returns in time. Press Escape while you are dragging a fader to get the value from before the press back; whatever is open stays open.

## Use the effects

Every track has eight send boxes, **FX 1** to **FX 8**, above its fader. They say how much of the track goes to each of eight effects, which all tracks share. A box that belongs to an empty effect place is grey and does nothing.

**FX 1** has a delay in every song. Drag the **FX 1** box of a track to the right or up, and you hear echoes in time with the song. Drag left or down for less. A double click brings the usual amount back, which is 0%. The mouse wheel over a send box and the arrow keys on it change it too. One drag is one undo step.

The effects stand under the two rows of controls. Each of the eight places shows a plus when it is empty. A plus adds a delay to that place. The cross at the right of an effect takes it out; what the tracks send there stays as it is, and **Undo** brings the effect back.

![A close-up of the eight effect places at the bottom of the Mixer from 0.1.0-test.54. FX 1 is Delay with On lit green, Left 3 steps, Right 5 steps, Repeats 45%, High cut 6.3 kHz and Volume 70%. FX 2 is Delay with its On button dark, Left 2 steps, Right 3 steps, Repeats 30%, High cut 4 kHz and Volume 70%. FX 3 to FX 8 are empty and show a plus. Each effect has a cross at the right to take it out.](../images/effect-settings.png)

A delay has these controls:

- **On** switches the effect off and on again. Off, it takes nothing in, in exports too, and the last echoes ring out. Its settings and what the tracks send there stay, and the place says "off" at the left of the sends.
- **Left** and **Right** set the time from a sound to its echo on each side, from 1 to 16 steps. Four steps are one beat.
- **Repeats** sets how loud each echo is compared with the one before it, from 0 to 90%. At 0% there is only one echo.
- **High cut** makes everything above its frequency quieter, and more so with each echo.
- **Volume** sets how loud the echoes are.

A delay is the only kind of effect in this build. The echoes follow the volume, **MUTE** and **SOLO** of the track, the tempo and **½ Speed**. WAV and MP3 files have them too, and wait until the last echo is over, for 10 seconds at most.

While an automation note is armed, **Volume**, **MUTE** and **SOLO** go into the note as before, but sends and the settings of effects cannot be changed, and RibBit says why. Arm still works while the **Mixer** is open.

Nobody has tried effects set by hand in the **Mixer** together with arp notes, or **Rec. wipes** or **½ Speed** with arp notes. Please tell us if something does not work as you expect.

## Set the master volume

The **Master** fader at the right end of the **Mixer** sets the volume of the whole song from 0 to 100%. It starts at 100%. A double click returns it to 100%.

**Volume** in the upper control row next to the **Mixer** is the same master volume. Both always show the same number and move together, with the **Mixer** open or closed. **Volume** is there to turn the song down at once, also while it plays. One **Undo** brings back the volume from before.

Drag **Volume**, click it to jump to a value, double click it for 100%, turn the mouse wheel over it, or click its number to type a value. One drag is one undo step, and so is a double click. One turn of the wheel is also one undo step. What you do on **Volume** within half a second, or within the double-click time if that is longer, may be one undo step. After that it is a step of its own. One **Undo** always brings back a volume that was there before. A right click on **Volume** moves it too, and **Undo** restores it. As with **Master**, the volume is saved with the song, and an exported file is as loud as you have set it.

## Mute and solo tracks

**MUTE** and **SOLO** are in each track's strip in the **Mixer**, beside its fader and under its number.

- **MUTE** silences the track. It lights up grey, lighter than a button that is off.
- **SOLO** silences every track that is not on solo. It lights up yellow.
- The words on the buttons and a bar show when each is on, so colour is not the only sign.
- **MUTE** wins over **SOLO**. A track on both is silent. While any track is on **SOLO**, you hear only tracks that are on **SOLO** and not muted.
- Several tracks can be on **SOLO** together. Each press is one undo step.
- While you hold a copy or the second corner in the **Note Grid**, **MUTE** and **SOLO** do nothing.

Every silent track has the same crossed-out loudspeaker sign in the **Note Grid** and in the **Mixer**, including tracks silenced because another track is on **SOLO**. Empty slots on a silent track are hollow. A tooltip and a screen reader say why the track is silent: it is muted, or another track is on **SOLO**. A track that can be heard has no sign, also when its fader is at 0.

**MUTE** and **SOLO** also silence taps, copies placed with a right click, keyboard keys, the **Step** buttons, **Hold to hear**, choosing a sound or waveform, and pitch previews from dragging or the mouse wheel. They do not change the notes. **MUTE**, **SOLO**, and track volumes are saved with the song and can be undone. Sends and echoes follow them too.

## What the Mixer does not change

**MUTE**, **SOLO**, and the faders do not change note tails or pattern chips. Sends and effects do not change them either. The limiter is always on in playback and export. It keeps the output below full scale, so a loud song does not clip. To listen more quietly without changing the song, use the volume of your computer.

[Back to the RibBit manual](../manual.md)
