# Automation: let the sound change while the song plays

An automation note sits on the back of a pattern. It makes no sound. When playback reaches its step, it gives new values to the controls it holds, while the saved settings of the song stay as they are.

![The RibBit main window from 0.1.0-test.61 with pattern 03 in the bottom row of column 5 turned over to its purple back, over the invented test song Pond at midnight. The front notes show faintly behind the slots. An armed automation note at track 13, step 1 is red and shows 3. In the upper control row, Record is grey at the left, and Arm this note, lit red, stands in the place of Velocity and reads "Armed: move any control". The list at the bottom left under "This note changes" shows Instrument 7, Cutoff 1.2 kHz; Instrument 7, Resonance 40%; and Master, Volume 69%, each with an × button. Volume beside the Mixer shows 100% for listening and is not coloured; the song's own Master stays at 100% while the note is armed, and the note holds 69% for Master. An orange dot and "Not saved" stand beside the song title. The Pattern Grid chips show the colours of notes and instruments, and pattern 03 has a chip of clear glass over the colours of its notes. The rest of the controls are in the new order: Record, Track, All, Drag: Move, Velocity, Glide, Automation and Volume above; Cut, Copy, Paste, Options, Shuffle %, Slower, Faster and Tempo below; Mixer at the right.](../images/automation-armed.png)

## Turn the pattern over

Click **Automation** in the upper control row. The pattern turns over. Its back slots are purple, and the notes of the front stay faintly visible. Click **Automation** again for the front.

Turning the pattern over ends a recording at once. On the back, **Record** is grey, and keys sound but write nothing.

## Make an automation note

1. Click a slot on the back and press **Add note** in the left shelf, or double-click the slot. **Add note** stands where **Stop note** stands on the front.
2. A click on an empty slot only selects it. A double-click puts an automation note there.
3. Click an automation note to see what it changes. Its slot says what it changes, such as **Cutoff**, or how many controls it changes when there is more than one. The list at the bottom left of the left shelf, in place of the pitch buttons, shows each control and its value. Its tooltip lists them too. Press **×** beside a change to take that control out again.
4. The **Edit** panel and the **Mixer** show the same values. Each control that the note changes has a purple edge and stands at the value of the note. The controls the note does not change stay as the song has them. If the note changes another instrument than the open one, that instrument opens. When you turn back to the front of the pattern, your instrument from before is open again.

You do not need to arm the note to see or change what it holds. Turn a purple control to change the note. Right-click a purple control to take it out of the note. This includes the oscillator buttons **1** to **4** when they have a purple edge, the points on the curve of the large view of the **EQ**, and its purple **Edit** button. One **Undo** brings it back. In the Synth panel, when you switch **Sync** in an automation note, the **Length** or **Speed** that no longer counts leaves the note too. It stays when another automation note switches back to it without a value of its own. A note from an older song may still hold such a value until you press the × beside it. A right-click on a purple **Sync** takes the **Length** or **Speed** with it only when nothing else keeps it counting. For an effect in the **Mixer**, both values stay in the note, and the list says "only with Sync on" or "only with Sync off", as it does for the two **Speeds** of the **Pumper** and **Gap** of the **Reverb**. The keys still play the sound of the song until you press **Arm this note**.

An automation note makes no sound and changes nothing until the song reaches its step.

![The RibBit main window from 0.1.0-test.61 with pattern 03 in the bottom row of column 5 turned over to its purple back, over the invented test song Pond at midnight. The front notes show faintly behind the slots. Four automation notes stand on the back: track 13, step 1 has 2 changes and is selected in green; track 15, step 9 has 3 changes and Glide on; track 14, step 17 changes Master volume and has Glide on; track 13, step 25 changes one control and has Glide on. Purple lines lead to the notes with Glide: from track 13, step 1 to track 15, step 9, from track 15, step 9 to track 13, step 25, and from the left edge to track 14, step 17. The Synth panel is open on instrument 7, Lead. The selected note changes Cutoff and Resonance, so both controls have a purple edge and stand at the value of the note, 1.2 kHz and 40%; the controls it does not change stay as the song has them, with Arp off and Pitch 1 to Pitch 4 Off at Speed 1/16. In the upper control row, Record is grey at the left, and Arm this note stands in the place of Velocity. Automation is lit purple. The note at track 13, step 1 shows 2, and the others show 3, Vol and Cut. Pattern 03 is chosen in the bottom row of column 5 and its chip is clear glass.](../images/automation-selected.png)

![The RibBit main window from 0.1.0-test.61 with pattern 03 turned over to its purple back over the invented test song Pond at midnight, with the automation note at track 13, step 1 selected. The front notes show faintly behind the slots. The list at the bottom left under "This note changes" shows FX 1 Delay, Repeats 65%; FX 3 Filter, Cutoff 6.4 kHz; and FX 4 EQ, band 2 Gain +6.0 dB, each with an × button. The Synth panel is closed, and the controls stand as in the front view. Pattern 03 is chosen in the bottom row of column 5.](../images/automation-effects.png)

![The RibBit main window from 0.1.0-test.61 with pattern 03 in the bottom row of column 5 chosen over the invented test song Pond at midnight, with the **Mixer** open. At the top left, Song and Save are narrower, with A and B beside them and a green underline under A because the song is stopped. The Pattern Grid above shows its chips in the colours of notes and instruments, and pattern 03 has a chip of clear glass. Automation is lit purple in the upper control row, and Arm this note stands in the place of Velocity. The Mixer covers the Note Grid. Track 1's FX 3 send box has a purple edge and shows 80%, the value held by the selected automation note at track 15, step 9. Every track fader is at 80%, Master is at 100%, and Volume beside the Mixer is at 100% for listening. Below the controls, the sliding row of pedals shows Lily Echo, the Delay, the Reverb, and Hot Toad, the Filter. The left of the sends names FX 1 Delay, FX 2 Reverb, FX 3 Filter, FX 4 EQ, FX 5 Comp, FX 6 off, and empty FX 7 and FX 8.](../images/automation-send.png)

## Arm it and move controls

1. Select the automation note at the cursor and press **Arm this note**. The button stands where **Velocity** stands on the front.
2. Move a control. It goes into the note, not into the song. While the note is armed, the note is red and each control it changes has a purple edge. The list at the bottom left shows what it holds.
3. Press the button again when you are done; it then says **Armed: move any control**. Arming also ends when the cursor, the selection, the column or the side changes, or when the note is erased or undone.

You need **Arm this note** only to put more controls into the note, and to hear the note on the keys while the song is stopped. You can turn or right-click a purple control of a selected note without arming it. A selected note changes only the controls and sends that it already holds.

Almost every control can go into a note: the controls of the Synth panel, including **Arp**, **Pitch 1** to **Pitch 4** and **Speed**; each track's **Volume**, **MUTE**, **SOLO** and **FX** send boxes; **Master** volume; and the settings of the effects in **FX 1** to **FX 8** and in the four places on **Master**. For an effect, press **Arm this note** and then move its slider, press its **On** switch, choose **Low**, **Band** or **High** of a filter, press **Sync** of a reverb or of a **Pumper**, or move a slider or point in the large view of the **EQ** or the filter. The **Pumper** also puts its seven settings and **Sync** into the note. The **Tube drive** puts its three sliders and **On** into the note. The **Gate** puts its four settings and **On** into the note. The **Maximizer** puts its three settings and **On** into the note. To change an effect on **Master**, press its used place in the strip to bring up its pedal or box, arm the note, and move the setting. The five **Gain** sliders on the **Voodoo FX 3000** pedal of the **EQ** go into the note too. To put a send into a note, arm it first and move the track's **FX** box in the **Mixer**. A selected note changes only the controls and sends that it already holds. With **Glide** the amount slides, and without it, it changes on the step. Only **Left**, **Right**, **Gap** and **Speed** of the effects change on the step also with **Glide**, and so do switches and choices, because echoes would bend in pitch on the way. In the list, an effect on **Master** is named such as **Master 1 Filter, Cutoff** or **Master 3 Maximizer, Loudness**. **Volume** beside the **Mixer** is only for listening and cannot go into a note; automation and **Undo** do not know it. While a note is armed, move a control to put it into the note. It also goes in when it is at its end already. A tap on a control puts nothing into the note, because it moves nothing. While the song is stopped, keys sound as the armed note has them. With a selected note that is not armed, the keys still play the sound of the song.

While a note is armed, the song keeps its own settings. Moving **Tempo** or **Shuffle %**, another sound, **Drum**, copying a sound, saving a sound under a name, another own wave than the one that the oscillator has, a wave drawing, adding or removing an effect, and changing which kind a band of an EQ is are refused with a message. The colour of an instrument, the title of the song and **Instrument Track Lock Mode** still change the song as always. With Instrument Track Lock Mode on, a change to one of the pattern's own four tracks goes along when the pattern moves to another row.

## How long a change lasts

- A change holds until another automation note changes the same control, or until you change that control by hand. A double-click on a control after an automation note has changed it brings back the saved value at once, without an Undo step, and that value holds until the next automation note for the control.
- **Play**, a jump and the song starting over begin as if the song had played up to there. In a loop, changes stay.
- If two automation notes on the same step change one control, the lower track counts.
- While the song plays, the controls in the **Edit** panel and in the **Mixer** move with the automation notes. With **Glide**, they slide. After **Stop**, they show the settings of the song again. If you turn a control that automation moves while it plays, you begin at the value that you see and you change the song itself; you hear your value until the next automation note, and one **Undo** brings the old setting back. A control that you hold stays under your hand. While **Arm this note** is on, the controls show that note.
- After **Stop**, a key sounds as the song is saved.

## Glide an automation note

Turn on **Glide** for an automation note at the cursor, as for a note on the front. The controls arrive at their new values on the step of the note. With Glide, they slide there evenly from the last automation note before it that changes the same control, also in an earlier column. If there is none, they start at the start of its own column with the setting of the song. A purple line on the back leads to each automation note with **Glide**, from the note it slides from. If the line comes from the left edge, the slide begins before this column or with the setting of the song. The lines lie under the notes. When many notes slide at once, the lines can cross, and a line can pass under a note that it does not belong to. The wave, **Sub octave**, **MUTE** and **SOLO** do not slide. **Tune** and **Fine** pass through whole values. The settings of the effects slide by **Glide** too, except **Left**, **Right**, **Gap** and **Speed** of the effects, which change on the step. Switches and choices also change on the step, such as **On** and **Sync**.

When an effect change cannot do anything just now, the list of the note says why, such as "no Filter in FX 3 now" or "only with Sync on". The change stays in the note, and starts to work when an effect there can use it.

If an automation note with **Glide** stands on step 1 of a column that is looped, its control jumps at each return and does not slide.

## Copy, move and erase

**Copy**, **Cut**, **Paste**, **Clear**, **Rotate**, Backspace, **Clone**, dragging, Shift with an arrow and a right-click work on the side that is in view. Each side keeps what was copied there. **CLONE**, **REPEAT** and **DELETE** take both sides of a pattern along.

## Exported files

WAV and MP3 files sound like playback, including a track that only an automation note opens, what a track sends to an effect, and the effects on **Master**. A MIDI file also contains such a track, but a MIDI file has no automation. An exported file has no delay from a **Maximizer**.

## Limits

- If an automation note switches **Arp** on, **Pitch 1** to **Pitch 4** are still grey in a later automation note. Switch **Arp** on in that one too.
- **Pass**, **Shelf** and **Bell** of an **EQ** can't go into an automation note yet.
- If an automation note changes an effect on the same step as a note, that note still begins with the old setting for a blink. If you hear it, put the automation note one step earlier.
- Nobody has tried automation by hand on Windows, with a touch screen or with a real MIDI keyboard. Please tell us if something does not work as you expect.

See [Screen and controls](controls.md#two-rows-of-controls) for where the controls stand, and [Notes, stops, and tails](notes-and-sound.md) for the difference between the front and the back of a pattern.

[Back to the RibBit manual](../manual.md)
