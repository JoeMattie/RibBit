# Automation: let the sound change while the song plays

An automation note sits on the back of a pattern. It makes no sound. When playback reaches its step, it gives new values to the controls it holds, while the saved settings of the song stay as they are.

![The RibBit main window from 0.1.0-test.55 with pattern 03 in the bottom row of column 5 turned over to its purple back, over the invented test song Pond at midnight. The front notes show faintly behind the slots. An armed automation note at track 13, step 1 is red and says Volume. In the upper control row, Record is grey at the left, and Arm this note, lit red, stands in the place of Velocity and reads "Armed: move any control". The list at the bottom left under "This note changes" shows "Master, Volume 66%" with an × button. Volume beside the Mixer shows 100% for listening and is not coloured; the song's own Master stays at 100% while the note is armed, and the note holds 66% for Master. An orange dot and "Not saved" stand beside the song title. The Pattern Grid chips show the colours of notes and instruments. The rest of the controls are in the new order: Record, Track, All, Drag: Move, Velocity, Glide, Automation and Volume above; Cut, Copy, Paste, Options, Shuffle %, Slower, Faster and Tempo below; Mixer at the right.](../images/automation-armed.png)

## Turn the pattern over

Click **Automation** in the upper control row. The pattern turns over. Its back slots are purple, and the notes of the front stay faintly visible. Click **Automation** again for the front.

Turning the pattern over ends a recording at once. On the back, **Record** is grey, and keys sound but write nothing.

## Make an automation note

1. Click a slot on the back and press **Add note** in the left shelf, or double-click the slot. **Add note** stands where **Stop note** stands on the front.
2. A click on an empty slot only selects it. A double-click puts an automation note there.
3. Select an automation note to see its changes at the bottom left of the left shelf, in place of the pitch buttons. Its tooltip lists every control and its value. In its slot it says what it changes, such as **Cutoff**, or how many controls it changes when there is more than one. Press **×** beside a change to take that control out again.

An automation note makes no sound and changes nothing until the song reaches its step.

## Arm it and move controls

1. Select the automation note at the cursor and press **Arm this note**. The button stands where **Velocity** stands on the front.
2. Move a control. It goes into the note, not into the song. While the note is armed, the note is red and each control it changes has a purple edge. The list at the bottom left shows what it holds.
3. Press the button again when you are done; it then says **Armed: move any control**. Arming also ends when the cursor, the selection, the column or the side changes, or when the note is erased or undone.

Almost every control can go into a note: the controls of the Synth panel, including **Arp**, its five pitches and **Speed**, each track's **Volume**, **MUTE** and **SOLO**, and **Master** volume. **Volume** beside the **Mixer** is only for listening and cannot go into a note; automation and **Undo** do not know it. While a note is armed, move a control to put it into the note. It also goes in when it is at its end already. A tap on a control puts nothing into the note, because it moves nothing. While the song is stopped, keys sound as the armed note has them.

While a note is armed, the song keeps its own settings. Moving **Tempo** or **Shuffle %**, another sound, **Drum**, copying a sound, saving a sound under a name, another own wave than the one that the oscillator has, a wave drawing, what a track sends to an effect, and the settings of an effect are refused with a message. The colour of an instrument, the title of the song and **Instrument Track Lock Mode** still change the song as always. With Instrument Track Lock Mode on, a change to one of the pattern's own four tracks goes along when the pattern moves to another row.

## How long a change lasts

- A change holds until another automation note changes the same control, or until you change that control by hand. A double-click on a control after an automation note has changed it brings back the saved value at once, without an Undo step, and that value holds until the next automation note for the control.
- **Play**, a jump and the song starting over begin as if the song had played up to there. In a loop, changes stay.
- If two automation notes on the same step change one control, the lower track counts.
- After **Stop**, a key sounds as the song is saved.

## Glide an automation note

Turn on **Glide** for an automation note at the cursor, as for a note on the front. The controls arrive at their new values on the step of the note. With Glide, they slide there evenly from the last automation note before it that changes the same control, also in an earlier column. If there is none, they start at the start of its own column with the setting of the song. The wave, **Sub octave**, **MUTE** and **SOLO** do not slide. **Tune** and **Fine** pass through whole values.

If an automation note with **Glide** stands on step 1 of a column that is looped, its control jumps at each return and does not slide.

## Copy, move and erase

**Copy**, **Cut**, **Paste**, **Clear**, **Rotate**, Backspace, **Clone**, dragging, Shift with an arrow and a right-click work on the side that is in view. Each side keeps what was copied there. **CLONE**, **REPEAT** and **DELETE** take both sides of a pattern along.

## Exported files

WAV and MP3 files sound like playback, including a track that only an automation note opens. A MIDI file also contains such a track, but a MIDI file has no automation.

## Limits

- If an automation note switches **Arp** on, the five pitches are still grey in a later automation note. Switch **Arp** on in that one too.
- Nobody has tried automation by hand on Windows, with a touch screen or with a real MIDI keyboard. Please tell us if something does not work as you expect.

See [Screen and controls](controls.md#two-rows-of-controls) for where the controls stand, and [Notes, stops, and tails](notes-and-sound.md) for the difference between the front and the back of a pattern.

[Back to the RibBit manual](../manual.md)
