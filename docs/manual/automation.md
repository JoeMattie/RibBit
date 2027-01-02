---
type: how-to
title: "Automation: let the sound change while the song plays"
tags: [automation, effects]
---

# Automation: let the sound change while the song plays

An automation note sits on the back of a pattern. It makes no sound. When playback reaches its step, it gives new values to the controls it holds, while the saved settings of the song stay as they are.

## Turn the pattern over

Click **Automation** on the editing bar. The pattern turns over. Its back slots are purple, and the notes of the front stay faintly visible. Click **Automation** again for the front.

The back shows automation notes in purple. The keys can preview the sound.

Open **RACK** with **Mixer** off to edit automation below the rack. Each four-track group has eight effect places. Keep a separate copy before you automate FX 5 to FX 8. Even a change for an empty place [requires a newer reader](saving.md#save-a-song).

## Make an automation note

1. Select an empty slot on the back and click **New** between the grids (or double-click an empty slot) to add an automation event. If pressing **T** does nothing after leaving Piano ([#1799](https://github.com/JoeMattie/RibBit/issues/1799)), click **New**.
2. Check that a purple note appears.
3. Click an automation note to see what it changes. Its slot says what it changes, such as **Cutoff**, or how many controls it changes when there is more than one. The detail panel at the bottom left—below **Break** and **Metro**—has room for each control, its value, and any condition. Its tooltip lists them too. Press **×** beside an entry to remove it individually. Piano keeps **Auto Step**.
4. The **Edit** panel and the **Mixer** show the same values. Each control that the note changes has a purple edge and stands at the value of the note. The controls the note does not change stay as the song has them. If the note changes another instrument than the open one, that instrument opens. When you turn back to the front of the pattern, your instrument from before is open again.

![An empty Automation cell selected with New between the grids, Break and Metro at the lower left, and WRITE beside Follow in the top row.](../images/automation-new.png)

You do not need **Write** on to see or edit controls the note already holds. Turn a purple control to change the note. Right-click a purple control to take it out of the note. This includes the oscillator buttons **1** to **4** when they have a purple edge, the points on the small screen and in the spectrum of **Voodoo FX 3000** (EQ), its **Type** slider on any band when it has a purple edge, and its purple **Edit** button. A right click on a purple **Type**, **Freq**, **Gain**, **Q**, **Slope**, **Shift** or **Threshold** slider takes only that setting out of the note. A right click on a purple **Stereo**, **Middle** or **Sides** key takes the part out too; **Solo** is live only and never goes into a note. **Band** only chooses which band the pedal shows, so it is never purple and never in a note. A right click on a purple point takes its band out. If a selected note changes a band that the pedal does not show, **Edit** has a purple edge; a right click on it takes those changes out of the note. One **Undo** brings them back. In the Synth panel, when you switch **Sync** in an automation note, the **Length** or **Speed** that no longer counts leaves the note too. It stays when another automation note switches back to it without a value of its own. A note from an older song may still hold such a value until you press the × beside it. A right-click on a purple **Sync** takes the **Length** or **Speed** with it only when nothing else keeps it counting. For an effect in the **Mixer**, both values stay in the note, and the list says "only with Sync on" or "only with Sync off" for the two **Speeds** of **Dolphin Jumper** (Pumper) and of **Milkshake** (Tremolo), and for **Gap** of **Deep Ocean** (Reverb). Beside **Gain** of a **Voodoo FX 3000** (EQ) band that is on a pass or off, or that another note makes so, the list says "only with Shelf or Bell"; beside **Slope** it says "only with a Pass", beside **Shift** "only with a Shelf", and other settings of a band that is off say "not while Type is Off".

An automation note makes no sound and changes nothing until the song reaches its step.

![The automation side with track 13 step 1 selected, showing purple glide lines over faint notes and the expanded detail panel with cutoff and resonance and individual remove buttons.](../images/automation-selected.png)

## Edit automation points

1. In the **Automation Grid**, click a purple note that contains a control change.
2. Click **Graph** between the grids. A colored line above the grid shows each automated control in the pattern.
3. Click a control name above the lines to highlight it.
4. Double-click in the graph to add a point for the highlighted control.
5. Drag a point up or down to change its value. Drag it sideways to snap it to another step.

You can edit points during playback. The graph stays open when you switch back to the **Note Grid**. Click **×** at the top right of the graph to close it.

![The graph above the Automation Grid shows four controls. Instrument 7, Cutoff is highlighted in cyan, with points at steps 1, 9, and 25.](../images/automation-graph.png)

## Record a control change

Piano and Automation share the **WRITE** button beside **Follow** in the top row. You can reach it with the **FX Shelf** open. Changing the selection, switching grids, or stopping playback keeps **WRITE** as you set it. Opening, reopening, or recovering a song turns **WRITE** off; after opening a saved song, choosing **New** leaves **WRITE** off.

Finish drawing a wave first. Turning on **Write** on a new automation note cancels an unfinished stroke. When **Undo** removes a new automation note, **Redo** restores the note without restoring canceled wave strokes; if you change **Width** between strokes, a canceled stroke can still return ([#1671](https://github.com/JoeMattie/RibBit/issues/1671)).

1. Choose the write track by its number.
2. Turn on **WRITE** beside **Follow**. In Automation, you can audition sounds with the keys while recording changes by moving controls.
3. With **Follow** off or playback stopped, select a step and drag a control or pedal. The drag edits the selected step.
4. To record live, turn on **Follow** and **Write** and press **Play**. **Follow** moves the cursor with playback in either grid (even with **Write** off), catches up mid-loop, and stays on when you switch grids.
5. Drag a pedal or synth control during playback to record changes on each passing step. Unchanged values leave empty steps alone.
6. Pause between two sweeps. Stop and listen back for a steady value during the pause. Shared notes can glide or jump instead.

With **Write** on in Automation during playback, you hear each change immediately. While you drag, your setting takes priority over recorded automation for that control. When you let go, recorded automation resumes.

![Follow lights green and WRITE lights red above Undo and Redo in Automation.](../images/automation-follow.png)

## Record an EQ sweep

1. Open **Voodoo FX 3000** (EQ) in the [Mixer](mixing.md#use-the-effects). A new song has one on **Master 1**.
2. In **Automation**, choose the track for the sweep.
3. Turn on **Write** and **Follow**. Press **Play**.
4. On the pedal or in the large view, drag the point for a **Bell** band upward. Keep dragging sideways across several steps as RibBit records each change.
5. Release the point. Replay the passage to hear the sweep.

## Record controls into a selected step

1. Select an automation slot at the cursor and turn on **WRITE** beside **Follow**.
2. Move a control. It goes into the automation event at the selected step, not into the song. While **Write** is on in Automation, the active event is highlighted and each control it changes has a purple edge. The detail panel at the bottom left lists what it holds.
3. Turn **Write** off when you want to edit the song's base settings again.

With **Write** on in Automation, you can audition the event's settings on the keys while stopped. Without **Write**, you can still turn or right-click a purple control that a selected note already holds. A selected note changes only the controls and sends that it already holds.

Almost every control can go into a note: the controls of the Synth panel, including **Arp**, **Pitch 1** to **Pitch 4** and **Speed**, and **Width** for **Hiss** and **Clap**; each track's **Volume**, **MUTE**, **SOLO** and **FX** send boxes; the **Volume**, **MUTE** and **SOLO** of each strip of four tracks and the settings of its eight effects; **Master** volume; and the settings of the effects in **FX 1** to **FX 8** and in the eight places on **Master**. For an effect, turn on **Write** and then move its slider, press its **On** switch, choose **Low**, **Band** or **High**, **24 dB** or a wave of **Wobble** on **Hot Toad** (Filter), press **Sync** of **Hot Toad** (Filter), **Deep Ocean** (Reverb), **Dolphin Jumper** (Pumper) or **Milkshake** (Tremolo), press **Freeze** of **Deep Ocean** (Reverb), or move a slider or point in the large view of **Voodoo FX 3000** (EQ) or **Hot Toad** (Filter), or a point on the small screen of **Voodoo FX 3000** (EQ). For **Voodoo FX 3000** (EQ), choose **Type** for any band (**Off**, **Bell**, **Low pass**, **High pass**, **Band pass**, **Low shelf** or **High shelf**) while the note is armed, and move **Slope** or **Shift** too. **Lily Echo** (Delay) puts **Left**, **Right**, **Ping-pong**, **Repeats**, **High cut**, **Tape**, **Duck** and **Volume** into the note. **Left**, **Right** and **Ping-pong** change on the step. The others slide with **Glide**. **Deep Ocean** (Reverb) puts **Length**, **Gap**, **Sync**, **Low cut**, **High cut**, **Shimmer**, **Duck**, **Volume**, **Freeze** and **On** into the note. **Length**, **Low cut**, **High cut**, **Shimmer**, **Duck** and **Volume** slide with **Glide**. **Gap**, **Sync**, **Freeze** and **On** change on the step. **Dolphin Jumper** (Pumper) puts its nine settings and **Sync** into the note. **Sidechain** and **Bass only** change on the step, without **Glide**. **Milkshake** (Tremolo) puts its **Speed**, **Depth**, **Shape** and **Stereo** into the note, with **Sync** and **On**. **Hot Rod** (Tube drive) puts its three sliders and **On** into the note. **Grand Touring** (Amp) puts **Model**, its six sliders including **Sweet spot**, and **On** into the note; **Sweet spot** and the other sliders slide with **Glide**, and **Model** changes on the step. **16-Bit Master** (Fuzz) records **Drive**, **Tone**, **Fuzz**, **Starve**, **Octave**, **Volume**, and **On**. **8-Bit Hero** (Crusher) puts **Bits**, **Rate**, **Jitter**, **Tone**, **Clean bass**, **Volume** and **On** into the note. **Bits**, **Rate**, **Jitter**, **Tone** and **Volume** slide with **Glide**, and **Clean bass** and **On** change on the step. **Hot Toad** (Filter) puts **Low**, **Band**, **High**, **24 dB**, **Cutoff**, **Resonance**, **Shape**, **Sync**, **Wobble**, **Speed**, **Follow**, **Sidechain**, **Gain** and **On** into the note. **Wobble**, **Follow**, **Cutoff**, **Resonance**, **Gain** and **Speed** in hertz slide with **Glide**. The choices, **24 dB**, **Sync**, **Speed** in steps, **Sidechain** and **On** change on the step. **The Black** (Gate) puts **Threshold**, **Attack**, **Hold**, **Release**, **Range**, **Sidechain** and **On** into the note. The sliders slide with **Glide**, and **Sidechain** and **On** change on the step. **Chick** (Maximizer) puts its three settings and **On** into the note. **The Wizard** (Distortion) puts its eight sliders, **Roll**/**Shoot**, **Sync** and **On** into the note; **Gain**, **Bass**, **Treble**, **Scoop**, **Sweet spot**, **Magic**, **Speed** in hertz, **Volume** and row **Mix** slide with **Glide**, and **Roll**/**Shoot**, **Sync** and **Speed** in steps change on the step. **Shark Bite** (Compressor) puts its five sliders, **Mix**, **Sidechain**, **Bass cut**, **Auto Gain** and **On** into the note. **Mix** and **Bass cut** slide with **Glide**, and **Sidechain** and **Auto Gain** change on the step. For row **Mix** on a four-track strip or **Master**, arm the note and move the **Mix** box in the row above the shelf. To change an effect on **Master**, press its used place in the strip to bring up its pedal or box, arm the note, and move the setting. The **Type**, **Freq**, **Gain**, **Q**, **Slope**, **Shift** and **Threshold** sliders on **Voodoo FX 3000** (EQ) go into the note too, for every band, and so do **Stereo**, **Middle** and **Sides**. **Threshold** slides with **Glide**, and the part changes on the step. Its **Band** slider only chooses which band the pedal shows, so it does not go into a note; **Solo** is live only and never goes into a note. In a note, **Pitch 1** to **Pitch 4** of the arpeggiator can be set even when **Arp** is off in the sound, because an earlier note can switch it on. The same goes for **Width** with **Hiss** and **Clap**. To put a send into a note, arm it first and move the track's **FX** box in the **Mixer**. A selected note changes only the controls and sends that it already holds. With **Glide** the amount slides, and without it, it changes on the step. Even with **Glide**, **Left**, **Right**, **Gap**, **Speed** in steps, **Clean bass** of **8-Bit Hero** (Crusher), **24 dB**, **Shape** and **Sidechain** of **Hot Toad** (Filter), **Sidechain** of **The Black** (Gate) and **Shark Bite** (Compressor), **Sidechain** and **Bass only** of **Dolphin Jumper** (Pumper), **Freeze** of **Deep Ocean** (Reverb), and switches and choices such as **On**, **Sync**, **Low**, **Band**, **High** and **Type** of a **Voodoo FX 3000** (EQ) band change on the step. In the list, an effect on **Master** is named such as **Master 1 Filter, Cutoff** or **Master 3 Maximizer, Loudness**. A control of four tracks is named such as **Tracks 5-8, Volume** or **Tracks 13-16, MUTE**, and an effect of four tracks such as **Tracks 1-4 FX 1 EQ, Band 2 Gain** or **Tracks 13-16 FX 2 Reverb, Length**. With **Instrument Track Lock Mode** on, a change to the four tracks of the pattern, including an effect of its four tracks, goes along when the pattern stands in another row and is named for the tracks of that row. **Volume** beside the **Mixer** is only for listening and cannot go into a note; automation and **Undo** do not know it. While a note is armed, move a control to put it into the note. It also goes in when it is at its end already. A tap on a control puts nothing into the note, because it moves nothing. While the song is stopped, keys sound as the armed note has them. With a selected note that is not armed, the keys still play the sound of the song.

While a note is armed, the song keeps its own settings. Moving **Tempo** or **Shuffle %**, another sound, **Drum**, copying a sound, saving a sound under a name, another own wave than the one that the oscillator has, a wave drawing, choosing or saving a preset, and adding, removing or moving an effect are refused with a message. Where an effect goes (its **Insert** or **Send** choice and its destination) belongs to the song and is not in an automation note. The kind of a band of **Voodoo FX 3000** (EQ) can go into the note. The colour of an instrument, the title of the song and **Instrument Track Lock Mode** still change the song as always. With Instrument Track Lock Mode on, a change to one of the pattern's own four tracks goes along when the pattern moves to another row.

## Automate the new pedals

1. Before you turn on **Write** in Automation, [choose a preset](mixing.md#choose-a-preset). For a repeat on demand, choose **Manual Hold** on **Fry Switch**.
2. On the back of the pattern, select an automation note and turn on shared **Write**.
3. Open the **Mixer** and press **Hold** on **Fry Switch**. The note now starts the repeat.
4. Close the **Mixer**. Select a later step and set **Hold** off to end the repeat.

The same steps work for **Stop** on **The Bubbler**. Use the pedal button to slow the record and start it again.

On the [six test 73 pedals](test-73-pedals.md), **Glide** slides numeric settings such as **Mix** and **Speed** in hertz. **Speed** in steps, **Speaker**, **Direction**, **Length**, **Every**, and switches change on the step.

## How long a change lasts

- A change holds until another automation note changes the same control, or until you change that control by hand. A double-click on a control after an automation note has changed it brings back the saved value at once, without an Undo step, and that value holds until the next automation note for the control.
- A change in the **Mixer** counts from the start of its step, before the notes on that step. This includes volumes, **MUTE**, **SOLO**, sends, and the settings and switches of effects.
- **Play**, a jump and the song starting over begin as if the song had played up to there. In a loop, changes stay.
- If two automation notes on the same step change one control, the lower track counts.
- While the song plays, the controls in the **Edit** panel and in the **Mixer** move with the automation notes. With **Glide**, they slide. After **Stop**, they show the settings of the song again. While **Write** is on in Automation, the controls show the active note.
- When you edit the song's base setting during playback, you start at the displayed value. You hear your change until the next automation note for that control. **Undo** restores the old setting.
- After **Stop**, a key sounds as the song is saved.

## Glide an automation note

**Box** and **Mic** on **Grand Touring** (Amp), the mode on **Hot Rod** (Tube drive), and **Steps** on **Milkshake** (Tremolo) change on the step. **Clean bass** on **Hot Rod** (Tube drive) and **Octave** and **Starve** on **16-Bit Master** (Fuzz) slide with **Glide**.

Automation notes cannot draw a **Dolphin Jumper** (Pumper) curve or change the length or bar heights of a **Milkshake** (Tremolo) rhythm.

Turn on **Glide** for an automation note at the cursor, as for a note on the front. The controls arrive at their new values on the step of the note. With Glide, they slide there evenly from the last automation note before it that changes the same control, also in an earlier column. If there is none, they start at the start of its own column with the setting of the song. A purple line on the back leads to each automation note with **Glide**, from the note it slides from. If the line comes from the left edge, the slide begins before this column or with the setting of the song. The lines lie under the notes. When many notes slide at once, the lines can cross, and a line can pass under a note that it does not belong to. The wave, **Sub octave**, **MUTE** and **SOLO**, including those of four tracks, do not slide. **Tune** and **Fine** pass through whole values. The settings of the effects slide by **Glide** too, except **Left**, **Right**, **Gap**, **Speed** in steps, **Clean bass** of **8-Bit Hero** (Crusher), **Freeze** of **Deep Ocean** (Reverb), **Sidechain** of **Hot Toad** (Filter), **The Black** (Gate), **Dolphin Jumper** (Pumper) and **Shark Bite** (Compressor), **Bass only** of **Dolphin Jumper** (Pumper), and the choices **24 dB**, **Shape**, **Low**, **Band** and **High** of **Hot Toad** (Filter), the **Stereo**, **Middle** or **Sides** part of an EQ band, **Model** of **Grand Touring** (Amp), **Auto Gain** of **Shark Bite** (Compressor), and **Roll**/**Shoot** and **Speed** in steps of **The Wizard** (Distortion). Switches and choices also change on the step, such as **On**, **Sync** and **Type** of a **Voodoo FX 3000** (EQ) band. Row **Mix** on a four-track strip or **Master** slides with **Glide** too.

When an effect change cannot do anything just now, the list of the note says why, such as "no Filter in FX 3 now", "only with Sync on", "only with a Pass", "only with a Shelf" or "not while Type is Off". The change stays in the note, and starts to work when an effect there can use it.

If an automation note with **Glide** stands on step 1 of a column that is looped, its control jumps at each return and does not slide.

## Place a pattern break

Press **Break** at the top left of the Automation panel (or in Piano) to place **END** at the selected step. It replaces any Piano note or stop at that step while keeping the automation event. The earliest **END** in a column stops playback for all tracks just before that step. **Undo** restores the previous contents.

## Copy, move, rotate, and erase

**Copy**, **Cut**, **Paste**, red **Delete**, **Rotate**, Backspace, **Clone**, dragging, Shift with an arrow, and right-clicking (filled clears, empty pastes) work on the side that is in view. With **Rotate** on, point inside a multi-step Automation selection to rotate with the direction pad, the mouse wheel (scroll up rotates right, down rotates left; [#1811](https://github.com/JoeMattie/RibBit/issues/1811)), or a horizontal right-drag (Escape cancels, one **Undo** reverses; starting near the edge of an empty Automation cell can redraw the selection instead, [#1812](https://github.com/JoeMattie/RibBit/issues/1812)). Leave **Rotate** on and left-drag another box to [rotate the next selection](write-notes.md#transpose-and-rotate). Each side keeps what was copied there. **CLONE**, **REPEAT**, and **Delete** in the Pattern Grid take both sides of a pattern along.

## Exported files

WAV and MP3 files sound like playback, including a track that only an automation note opens, the volume, **MUTE** and **SOLO** of four tracks together, what a track sends to an effect, and the effects on **Master**. Live-only **Solo** on **Voodoo FX 3000** (EQ) is not exported. A MIDI file also contains such a track, but a MIDI file has no automation. An exported file has no delay from **Chick** (Maximizer).

After a WAV or MP3 export, the completion dialog shows the file's integrated loudness in **LUFS** and sample peak in **dBFS**.

## Limits

- Nobody has tried automation by hand on Windows, with a touch screen or with a real MIDI keyboard. Please tell us if something does not work as you expect.

See [Screen and controls](controls.md#editing-bar) for where the controls stand, and [Notes, stops, and tails](notes-and-sound.md) for the difference between the front and the back of a pattern.

[Back to the RibBit manual](../manual.md)
