# Mix tracks

Use the **Mixer** to set the volume of each track and of the whole song, and to mute or solo tracks. For how tracks, instruments, and volumes relate, see [Tracks, sounds, and mixing](tracks-and-sounds.md).

![With RibBit 0.1.0-test.53 in the title bar, the Mixer panel is open over a test song. It has a volume fader and percentage for each of the 16 tracks and for Master, with a MUTE and a SOLO button beside each track's fader under its number. The Pattern Grid is above with four rows and 18 whole numbered columns, 16 with patterns, and the Note Grid below with solid black lines after tracks 4, 8, and 12, glass-topped notes, coloured tails, and grey stops. The two control rows remain visible above: Record, Track, All, Drag: Move, Velocity, Glide, Automation and Volume in the upper row; Cut, Copy, Paste, Options, Shuffle %, Slower, Faster and Tempo in the lower row; Mixer at the right; and all four sliders equally long. The first two rows of the left shelf stay visible beside the Mixer: To start, Play, Loop, Undo, and Redo above Clear, Clone, Clone →, and the two Step buttons. In the test song, each track is at 80%, Volume and Master are at 100%, MUTE is on for tracks 2 and 7, and SOLO is on for tracks 5 and 7. Every track except track 5 shows the crossed-out loudspeaker sign for a silent track.](../images/mixer.png)

## Open the Mixer

Click **Mixer**, the large button at the right end of the control rows. The **Mixer** opens over the lower part of the page. The song and all 16 tracks stay in view above it.

The button is lit while the **Mixer** is open. Click it again or press Escape to close it. The first two rows of the left shelf remain in reach while the **Mixer** is open. Escape first ends **Clone** or **Select** if either is waiting, then closes the **Mixer**.

## Set track volume

1. Open the **Mixer**.
2. Drag a track's fader up or down.

Each track has a fader from 0 to 100%, shown as a percentage under the track number. A new song starts every track at 60%. The tracks of an old song keep their own volume. You hear a fader while you move it, also during playback. One drag is one undo step. Two faders held at the same time are one undo step together.

To set a value without dragging, click the track's percentage number and type a value. A double click returns a track fader to 60%. With the fader selected, the up and down arrow keys move it, and the mouse wheel turns it. Each press or step is undoable.

Track volume belongs to the track. It affects every instrument played on that track. A track fades out and in without a click, and its notes keep playing underneath, so the track returns in time. Press Escape while you are dragging a fader to get the value from before the press back; whatever is open stays open.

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

**MUTE** and **SOLO** also silence taps, copies placed with a right click, keyboard keys, the **Step** buttons, **Hold to hear**, choosing a sound or waveform, and pitch previews from dragging or the mouse wheel. They do not change the notes. **MUTE**, **SOLO**, and track volumes are saved with the song and can be undone.

## What the Mixer does not change

**MUTE**, **SOLO**, and the faders do not change note tails or pattern chips. The limiter is always on in playback and export. It keeps the output below full scale, so a loud song does not clip. To listen more quietly without changing the song, use the volume of your computer.

[Back to the RibBit manual](../manual.md)
