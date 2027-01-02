---
type: how-to
title: Mix tracks
tags: [mixer, effects]
---

# Mix tracks

These steps cover RibBit 0.1.84 on desktop. Shared **Write** sits right of **Options** with its own red outline beside the green **Automation**, **RACK**, and **Mixer** cluster, so you can toggle it even while editing Automation with the FX Shelf open. **Automation**, **RACK**, and **Mixer** switch independently inside that green outline. Two stacked green and red units mark **RACK**. The lower row has the same green outline, with a green musical note and two red waves for **Instrument Edit**. The **FX Shelf** frog gains a red border and a red tongue when selected. See [Browser window](browser-window.md) for the web controls.

Use **Mixer** for faders, mute, and solo. Open **RACK** for shared sends, group effects, and Master effects. See [Tracks, sounds, and mixing](tracks-and-sounds.md) for the order in which the controls affect the sound.

![RibBit 0.1.83 Mixer with track 1 selected and the Note Grid above the faders.](../images/mixer.png)

See [the six pedals added in test 73](test-73-pedals.md) for controls, pictures, and presets.

Double-click an occupied slot in **RACK** to turn the effect off or on.

When you use a through-zero flanger on **Send**, RibBit accounts for the delay when it times the metronome and trims the WAV export.

## Watch a pedal during playback

1. Open **RACK**. Leave **Mixer** off to keep the grid visible.
2. Find the **Master** column on the right.
3. Press **+** in an empty slot.
4. Choose **Fry Switch** (Stutter).
5. Select the **Manual Hold** preset.
6. Press **Play**.
7. When you hear a hit, press **Hold**. The playhead crosses the waveform on each repeat.
8. Press **Hold** again to release the slice.

See [all eight pedal displays](pedal-displays.md) and [known display limits](version-notes.md#display-limits).

## Open the Mixer

1. Click **Mixer** at the right end of the bar between the grids. The active grid stays editable above the faders.
2. Click a strip number to choose the write track. Try **M** for mute or **S** for solo. Silent strips dim. The letters remain visible.
3. Press **RACK** to replace the grid with send amounts. Click an effect name at the left to see its pedal.
4. Close **Mixer** to edit the grid below the rack. Close **RACK** for the full grid. Press the frog button to hide the pedal shelf. The guitar highlight clears when you return to the keys.

![With Mixer and RACK open, track 13 sends 35% to Delay and 60% to EQ.](../images/sends.png)

![FX 1 Delay routes to FX 2 Reverb. Both pedals appear below the send amounts and faders.](../images/send-pedals.png)

## Edit notes below the rack

1. Leave **Mixer** off. Press **RACK** beside **Automation**.
2. Choose a note below the effects or press **Automation** to edit control changes.
3. Press **RACK** again for the full grid.

![RACK above the notes without faders. Tracks 1 to 4 have Fuzz in FX 5 and Reverb in FX 8.](../images/rack.png)

Tab and screen readers move through **Automation**, **RACK**, then **Mixer**. Activate **Mixer** again to close the faders. With both panels open, **Automation** still selects the grid you see when you close a panel.

A large pedal display remembers whether **RACK** was open underneath. Open **Shark Bite** over the grid. Press **RACK** to see the rack, then press it again for the selected grid. In Automation, Escape can close Mixer while preserving a hidden delay display.

## Set track volume

1. Open the **Mixer**.
2. Drag a track's fader up or down.

Each track has a wide, upright glass fader on a raised, hand-painted plate. The number beside it gives the volume from 0 to 100 without a percent sign. Track, four-track group, and **Master** faders show 25% at halfway (while **Playback Volume** at top right shows 50% at halfway; meter scaling is unchanged). A new song starts every track at 60%. The tracks of an old song keep their own volume. You hear a fader while you move it, also during playback. One drag is one undo step. Two faders held at the same time are one undo step together.

To set a value without dragging, click the number box and type a value. You can also drag up or down on the number box to move the fader; a plain click still opens typing. A double click on the fader returns a track to 60%. With the fader selected, the up and down arrow keys move it, and the mouse wheel changes it by 1 for each notch. Each press or notch is undoable. The faders of four tracks and **Master** work the same way, with their own raised plates and number boxes.

Track volume belongs to the track. It affects every instrument played on that track. A track fades out and in without a click, and its notes keep playing underneath, so the track returns in time. Press Escape while you are dragging a fader to get the value from before the press back; whatever is open stays open.

## Set the volume of four tracks

The **Mixer** has a strip behind tracks 4, 8, 12 and 16. It sets the volume of those four tracks together, with a fader from 0 to 100%. A grey outline runs around each four tracks and their strip. Where their own column stands, such as **1-4**, the outline is as wide as that column, so you see at once which strip is for four tracks.

- A new song starts every strip of four tracks at 100%. Drag its fader, click its percentage number and type a value, use the mouse wheel, or use the arrow keys. A double click returns it to 100%. One drag is one undo step.
- The faders and buttons of the single tracks stay as they are. The fader of four tracks does not move them.
- The four tracks go through the effects of their own strip together, then through this fader, then to **Master**. What a track sends to an effect on **Send** does not go through the effects of its four tracks, unless that Send effect is routed to those four tracks. An effect on **Insert** is part of the track before its four-track strip. An effect on the four tracks still does the same work as before, and the echoes and reverb of those four tracks get quieter with the fader.
- The strip has its own **MUTE** and **SOLO** for those four tracks together, and its own meter. See [Read the meters](#read-the-meters) and [Mute and solo tracks](#mute-and-solo-tracks).
- Automation notes can change its **Volume**, **MUTE**, **SOLO** and the settings of its eight effects. With **Glide**, its volume slides; **MUTE**, **SOLO** and switches and choices change on the step. With **Instrument Track Lock Mode** on, a change to the four tracks of a pattern goes along when the pattern stands in another row. It then counts for the four tracks of that row.

## Read the meters

Each track fader, each fader of four tracks, and **Master** also shows a level meter. Small coloured blocks light up behind the fader setting, and the blocks show how loud the sound is right now.

- On a track, the blocks show the sound after the fader, **MUTE** and **SOLO**. They fall when you turn the fader down, and a track that is muted or silent through another track's solo shows none. One ordinary loud note at full velocity comes close to the white line. Drums and chords can go over it, and that is fine.
- On a strip of four tracks, the blocks show those four tracks together, after their faders and before **Master**. A strip that is muted, or whose four tracks are silent through **SOLO**, shows none.
- On **Master**, the blocks show the whole song before the limiter. When they reach the top, RibBit is about to limit the song. If they stay there, turn **Master** or some tracks down.
- Marks beside each bar stand at -6, -12 and -24 dB below the top of that bar. A double click still returns a fader to its usual setting: 60% for a track, and 100% for a strip of four tracks and for **Master**.
- During playback, controls follow automation and slide with **Glide**. The tooltip opens as the control moves. After **Stop**, the control shows the song's setting again.
- If you change a base setting, you hear your value until the next automation note for that control. **Undo** restores the old setting. When you [record with **Write**](automation.md#record-a-control-change), you hear your changes immediately. Recorded automation for that control resumes when you let go.

## Use the effects

With **RACK** open, every track has eight send boxes, **FX 1** to **FX 8**, above its fader. They say how much of the track goes to each of eight effects, which all tracks share. A box that belongs to an empty effect place is grey and does nothing.

For an effect on **Insert**, the box says how much of the track goes through it. At 100% all of the track goes through, at 50% half of it does, and at 0% the track is unchanged. With **Hot Toad** (Filter), the filtered part is what you hear. With the others, only the part that goes through is changed. A delay or reverb on **Insert** gives each track its own echoes or reverb.

For an effect on **Send**, the track stays whole, and the box says how much of a copy goes into the effect. The effect changes or adds to that copy, and the result goes to the effect's destination. At 0%, nothing goes in. A new **Deep Ocean** (Reverb) or **Lily Echo** (Delay) starts on **Send**. Every other effect starts on **Insert**.

While an effect that is there is on and no track has an amount for it, every send box of its row shows a faint **0%**. An amount in an automation note counts too, so the zeros do not come and go while the song plays. Drag in one of the boxes to send a track to the effect; once a track has an amount, the other boxes of that row are empty again.

A new song starts with **Lily Echo** (Delay) in **FX 1**. You can remove it or choose another effect there. For echoes, check that Delay is present and on. Raise the track’s **FX 1** amount from 0%. Lower it for less echo.

To set an exact value on a pedal, turn the mouse wheel over its slider, or click the slider and press the arrow keys. Both go by one. Only over **Gap** of the reverb does the wheel go by 5 ms; the arrow keys still go by 1 ms there. An effect slider has no place to type a value.

The effects stand under the editing bar. The six buttons **SENDS**, **Master**, **1-4**, **5-8**, **9-12** and **13-16** at the left of the row choose which rack of effects you see. **SENDS** shows the shared effects. **Master** shows the eight effects of the whole song. **1-4**, **5-8**, **9-12** and **13-16** show the eight effects of those four tracks together. A click on **1-4**, **5-8**, **9-12**, **13-16** or **Master** above the columns at the top of the **Mixer**, or on the heading of a column or a free part of it, chooses that rack as well. The chosen button is lit and the strip whose effects are shown has a green frame. If **Undo** changes an effect that is out of view, its rack and effect come into view.

At the left of the sends, **FX 1** to **FX 8** are buttons: each shows its number and the short name of the effect there, such as **1 Delay**, or a plus when it is empty. A click on a plus opens the list of effects, and a click on an effect shows its pedal. A press on a used place above **Master** or above a four-track strip shows that rack too and slides to its effect. In every rack, the place of an effect is a sign of red glass. It glows while the effect is on, and the light behind its name goes out when the effect is off. When a click leads to a pedal that is in view already, the edge of the pedal lights up for a moment.

Between the effect name and the preset row is the routing box. For every effect in **FX 1** to **FX 8**, press it to choose **Insert**, **Send to Master**, **Send to 1-4**, **Send to 5-8**, **Send to 9-12**, **Send to 13-16**, or **Send to FX** with another effect on **Send**, such as **Send to FX 2 - Deep Ocean** (Reverb). Only another effect on **Send** can be a destination, and the effect cannot go into itself.

On **Insert**, each track goes through the effect in the order of its place. On **Send**, the tracks stay whole and a copy goes through it. What comes out goes to **Master**, to the four tracks (through their effects, fader and **MUTE**), or into another effect on **Send**. All of what comes into another effect on **Send** goes through it. A choice that would lead round in a circle is grey and says why. The route moves with its effect to another place among **FX 1** to **FX 8**, and returns to **Master** when the effect leaves those places or is taken out. One **Undo** takes a change back. A preset does not change where an effect goes, and the route is not in an automation note.

![The Mixer from 0.1.0-test.71 with the routing box of FX 3 **Hot Toad** (Filter) open. The box says **Insert**, and the menu shows **Insert** chosen, **Send to Master**, **Send to 1-4**, **Send to 5-8**, **Send to 9-12**, **Send to 13-16**, **Send to FX 1 - Lily Echo** (Delay) and **Send to FX 2 - Deep Ocean** (Reverb). The Pattern Grid stays above with pattern 03 in the bottom row of column 5 chosen. The sends, faders in their cutouts, percentage boxes, **MUTE** and **SOLO** buttons and **Master** stay in view around the menu. Below it, the effect shelf shows the wider **Deep Ocean** (Reverb) with On lit green, Length 2.4 s, Gap 20 ms, Low cut 200 Hz, High cut 6.3 kHz, Shimmer 35%, Duck 40% and Volume 70%, Sync and Freeze dark, and **Hot Toad** (Filter) with Low chosen, **24 dB** lit, Cutoff 1.2 kHz, Resonance 40%, the Ramp wave chosen, Sync lit, Wobble +35%, Speed 4 steps, Follow +40%, Sidechain Track 2 and Gain +2.5 dB. The effect bar shows **FX 3** over **Hot Toad** (Filter), and the six rack buttons at the left have **FX 1-8** lit. The menu is the app's own open menu window placed over the app picture at its on-screen position.](../images/routing-list.png)

Press the plus in an empty place to see each pedal name and effect type. The [six pedals added in test 73](test-73-pedals.md) appear in every rack. Only four-track strips and **Master** also offer **Chick** (Maximizer). Press the cross to remove a pedal. The track amounts stay in place for its replacement. **Undo** restores the previous effect.

Use Up and Down to skip the headings. Press Return to choose a pedal.

![The group pedal list has four headings. Space & Movement and Drive & Tone are on the left. Sound Tools and Lo-Fi & Special FX are on the right.](../images/effect-list.png)

Drag an effect to another place by its pedal, by its used place above a fader, or by its name **FX 1** to **FX 8** beside the sends. An empty place takes it. If another effect already stands there, the two change places. Its settings, its preset, what automation notes change, its route among **FX 1** to **FX 8**, and, among **FX 1** to **FX 8**, the amounts of the tracks go along. For an effect moved between four-track strips and **Master**, its row **Mix** goes along. Moving it into **FX 1** to **FX 8** sets its separate row **Mix** back to 100%. While you drag an effect, the place among the pedals that takes it says both names, where there is room. Hold it over a button of a rack for a moment to bring that rack into view. With a finger, hold a pedal for a moment first. **Escape** stops a drag, and one **Undo** takes it back. While an automation note is armed, dropping an effect in another place is refused with a message. **Chick** (Maximizer) cannot stand in **FX 1** to **FX 8**. With a mouse, dragging a pedal no longer moves the row of pedals; use the wheel, the bar below, or drag between two pedals. With a finger, a swipe still moves the row.

![The Mixer from 0.1.0-test.71 with the song playing and the FX 1-8 rack chosen, while the FX 1 **Lily Echo** (Delay) pedal is dragged by its body to the empty **Master 8** place. The old FX 1 button is dim, the old pedal is still in view and dimmed, and the places that can take it have a green edge; empty Master 8 has a green fill with Delay in it, and a small picture of the pedal hangs at the pointer near the Master column. At the left of the sends are the FX 1-8 buttons, with 1 Delay to 8 Tremolo, and the routing box says Send to FX 2. Tracks 1-4 have **Grand Touring** (Amp), **Milkshake** (Tremolo), **16-Bit Master** (Fuzz) and **Chick** (Maximizer) in their first eight places, and Tracks 13-16 have **Deep Ocean** (Reverb) in their second place. Master has **Hot Rod** (Tube drive) in Master 1, **The Black** (Gate) in Master 2, **Chick** (Maximizer) in Master 3, **Hot Toad** (Filter) in Master 5 and **Deep Ocean** (Reverb) in Master 7; Master 4 and 6 are empty, and Master 8 takes the dragged Delay. Every used place glows red. Track 2 and track 7 are muted and Tracks 9-12 are muted together, so their MUTE buttons glow warm bone-white, while every SOLO button is dark. Each fader sits in its cutout with its percentage box and MUTE and SOLO buttons beside it. Pattern 03 in the bottom row of column 5 is chosen and playing.](../images/effect-drag.png)

A large view stays open while you use other effects, also those of another strip. You can turn **Hot Toad** (Filter) on **1-4**, for example, and see in the spectrum of **Voodoo FX 3000** (EQ) on **Master** what it does. While a large view is open, a click on the name of its effect at the left of the sends, such as **13-16 FX 4**, shows its pedal. Press **Edit**, or the screen or dial of another effect with a large view, to see that one instead; a click on the small screen of **Voodoo FX 3000** (EQ) does not open it. Press the same screen or **Edit** again, **All FX** above **Master**, or Escape to close it. The same holds for the large view of **Lily Echo** (Delay), **Deep Ocean** (Reverb) and **Shark Bite** (Compressor), and of **Hot Toad** (Filter) and **Voodoo FX 3000** (EQ) in any rack that holds it.

A pedal is wider than a box. When the effects of a rack need more room than there is, its row slides sideways. Use the bar below them, use the wheel beside the controls, or drag between two pedals. With a mouse, dragging a pedal itself no longer slides the row. With a finger, a swipe slides the row, and you hold a pedal for a moment to take it. A drag sideways that begins on an upright slider of a pedal does nothing; begin beside the controls to slide the effects.

### Set the row Mix on four-track strips and Master

Beside a preset on the FX Shelf, drag **Mix** or output **Volume** left or down to decrease it. Drag right or up to increase it. Click **Mix** to type a percentage. **Mix** blends the processed and original sound. **Volume** adjusts the effect output. The track fader sets the level of the track.

![Grand Touring on tracks 1 to 4. Mix reads 100% and output Volume reads 0.0 dB beside the preset.](../images/mix-volume.png)

On a four-track strip (**1-4**, **5-8**, **9-12** or **13-16**) and on **Master**, the box beside the effect name in the row above the shelf can show **Mix**, with a percentage from 0% to 100%. The separate row control starts at 100%. If the pedal has its own **Mix** slider, the box shows that value. It blends the dry sound with the effect's wet sound, and matches their latency so that the dry side waits for an effect that is a few samples late. At 0% you hear the dry sound; at 100% you hear the effect; at 50% you hear half of each, in time.

The **SENDS** rack has no row **Mix** box. There, the box beside the effect name is the routing box for **Insert** or **Send**, and a track's **FX** send boxes or its **Insert** amount set how much of that track goes through the effect. On a four-track strip and on **Master**, all the sound goes through each place in order, so the box sets the row **Mix**.

- Drag up or down on the box, or turn the mouse wheel over it, to change **Mix** in 1% steps. Click the percentage and type a number from 0 to 100. A double click returns it to 100%, and Escape cancels a drag or typing.
- **Final Bell II**, **Couch Co-Op**, **Astro-Matic**, and **The Bubbler** link the box to the pedal's **Mix** slider. **4xAA** and **Fry Switch** use the row box alone.
- **Shark Bite** (Compressor) uses the same **Mix** as its pedal. The row box and the pedal's **Mix** slider stay linked both ways, and a gliding automation note moves both. **Shark Bite**'s preset keeps **Mix**.
- **Chick** (Maximizer), **Lily Echo** (Delay) and **Deep Ocean** (Reverb) have no row **Mix**. Their box stays a grey, disabled **Insert**. **Chick** has no **Mix**, so peaks cannot pass above **Ceiling**; **Lily Echo** and **Deep Ocean** blend with **Volume** on their pedals. The tooltip says why.
- A preset leaves a separate row **Mix** unchanged. A preset that includes a pedal **Mix** setting changes the linked box too. One drag or typed value is one **Undo** step.
- On a four-track strip and on **Master**, row **Mix** goes into an automation note while the note is armed: the box gets a purple edge and can move with **Glide**. A right click on a purple box takes it out of the note. Moving an effect between four-track strips and **Master** keeps its **Mix**; moving it into **FX 1** to **FX 8** resets it to 100%.

![The Mixer from 0.1.0-test.71 with the Tracks 1-4 rack chosen, while the test song Pond at midnight is stopped with pattern 03 in the bottom row of column 5 chosen and the E-5 note at track 13, step 1 selected. The 1-4 rack button is lit green and the strip has a green frame. The row above the shelf shows 1-4 FX 1 over Hot Rod (Tube drive), the green Mix box at 50%, and No preset; Save is grey and Save as is lit. The shelf shows FX 1 **Hot Rod** (Tube drive) with On lit green, Drive 65%, Tone 50% and Volume 0.0 dB; FX 2 **Milkshake** (Tremolo) with On lit green, Speed 2 steps, Sync lit, Depth 60%, Shape 0% and Stereo 30%; and part of FX 3 **16-Bit Master** (Fuzz) at the right edge. In the sends, track 1 shows 60% to FX 1, 50% to FX 3, 100% to FX 4 and 40% to FX 5; track 2 shows 35% to FX 2, 100% to FX 3 and 80% to FX 5; track 5 shows 50% to FX 1; track 7 shows 30% to FX 2; track 13 shows 35% to FX 1 and 60% to FX 4. Every track is at 80%, every strip of four tracks and Master are at 100%, every fader sits in its cutout with its percentage box, and every MUTE and SOLO button is dark. The other strips and Master show empty places. The Pattern Grid chips show the colours of notes and instruments.](../images/mix-strip.png)

![The Mixer from 0.1.0-test.71 with the Master rack chosen, while the test song Pond at midnight is stopped with pattern 03 in the bottom row of column 5 chosen and the E-5 note at track 13, step 1 selected. The Master rack button is lit green and the Master column has a green frame. The row above the shelf shows Master 1 over Shark Bite (Compressor), the green Mix box at 55%, and No preset. The shelf shows **Shark Bite** (Compressor) in Master 1 with On lit green, Threshold -18 dB, Ratio 4:1, Attack 10 ms, Release 150 ms, Gain +2.0 dB, Mix 55%, Sidechain Off, Bass cut 120 Hz, Auto Gain lit amber and Edit; the pedal's Mix slider shows 55%, linked to the row Mix box. The other Master places are empty. Every track is at 80%, every strip of four tracks and Master are at 100%, every fader sits in its cutout with its percentage box, and every MUTE and SOLO button is dark. In the sends, track 1 shows 60% to FX 1, 50% to FX 3, 100% to FX 4 and 40% to FX 5; track 2 shows 35% to FX 2, 100% to FX 3 and 80% to FX 5; track 5 shows 50% to FX 1; track 7 shows 30% to FX 2; track 13 shows 35% to FX 1 and 60% to FX 4. The Pattern Grid chips show the colours of notes and instruments.](../images/mix-master.png)

![The Mixer from 0.1.0-test.71 with the Master rack chosen, while the test song Pond at midnight is stopped with pattern 03 in the bottom row of column 5 chosen and the E-5 note at track 13, step 1 selected. Master 1 holds **Lily Echo** (Delay), Master 2 holds **Deep Ocean** (Reverb) and Master 3 holds **Chick** (Maximizer), as the used places above Master show as Delay, Reverb and Max. Master 1 Lily Echo (Delay) is chosen, and the box beside its name is a grey disabled Insert, not a Mix box. The effect row shows Master 1 over Lily Echo (Delay), Insert, No preset, Save grey and Save as lit. The shelf shows **Lily Echo** (Delay) in Master 1 with On lit green, Ping-pong lit, Left 3 steps, Right 5 steps, Repeats 45%, High cut 6.3 kHz, Tape 30%, Duck 40% and Volume 70%, and **Deep Ocean** (Reverb) in Master 2 with On lit green, Length 2.4 s, Gap 20 ms, Low cut 200 Hz, High cut 6.3 kHz, Shimmer 35%, Duck 40% and Volume 70%, Sync and Freeze dark; Chick is off to the right. Deep Ocean and Chick show the same disabled Insert box. Every track is at 80%, every strip of four tracks and Master are at 100%, every fader sits in its cutout with its percentage box, and every MUTE and SOLO button is dark. The Pattern Grid chips show the colours of notes and instruments.](../images/mix-insert.png)

### Choose a preset

Each of the 20 pedals has 15 factory presets in **Defaults**. The original 141 presets keep their order and settings. The 159 additions bring the total to 300. When you reopen a song, a new preset name can match the saved settings. The sound stays the same.

Above the pedals is a row that shows the place over both names of the effect you touched last, such as **FX 2** over **Hot Toad** (Filter) or **Tracks 1-4 FX 1** over **Voodoo FX 3000** (EQ). Its arrows go to the effect before or after it in the same rack, and a press on the name brings that pedal into view. The tooltips of places also give the place and both names. Between the effect name and the preset row stands the routing box. The same row shows the preset of that effect. Its arrows try one preset after another, and a press on the preset name opens the list of all presets for this effect; the list heading and side name both kinds, such as **Deep Ocean** (Reverb).

In the list, press a preset to choose it. The list stays open, so you can try another one. To close the list, click **Back to the pedals**, click the preset name again, or press Escape. Switching racks or effects also closes it. Each effect has presets, such as **Small room** and **Cathedral** for **Deep Ocean** (Reverb), or **Telephone** and **Under water** for **Hot Toad** (Filter). The presets of **Hot Toad** (Filter) each have their own **Gain**. A preset changes only the settings of the effect: it does not change whether the effect is on, where its sound goes, and it does not change how much of each track goes there, or the separate row **Mix** on a four-track strip or **Master**. For **Shark Bite** (Compressor), a preset keeps **Mix**, and it never changes **Sidechain**. A preset of **Hot Toad** (Filter), **The Black** (Gate) or **Dolphin Jumper** (Pumper) leaves **Sidechain** as it is too. A preset of **Dolphin Jumper** (Pumper) includes **Bass only** and any curve of your own. One **Undo** takes it back. After you change a setting by hand, the name says "(changed)". A song does not store which preset an effect had; when you open it, the row shows the preset with exactly the same settings, or **No preset**. You cannot choose or save a preset while an automation note is armed.

**Save** and **Save as** stand beside the preset name. **Save** writes at once only into a preset of yours that you have chosen or saved for this effect since you opened the song. Otherwise it asks for a name first. **Save as** always asks for a name and puts the preset into the folder that is open in the list, or into **My presets**.

The list of presets has your own folders below **Defaults**. **New folder** makes another one. For one of your own presets or folders, **Rename** and **Delete** change or remove it. A new preset goes into the folder that is open, or into **My presets**. You cannot drag a preset into another folder yet.

Your own presets for effects are files in the `Effects` folder, with one folder for each kind of effect inside it. In **Settings** > **Folders**, the **Presets** row chooses another folder for them. See [Set up sound and MIDI keyboards](sound-and-midi.md#choose-the-folders-for-songs-exports-sounds-and-presets). Your presets have spare copies on Windows, and they come along when you change to a newer RibBit, as your songs and sounds do.

![The effect row of the Mixer from 0.1.0-test.71 with the presets for Deep Ocean (Reverb) open. At the top left, Song and Save are narrower, with A and B beside them and A lit green with a dark underline because the song is stopped. At the left of the sends are the FX 1-8 buttons, with used places glowing red. Each fader sits in its recessed cutout with its dark percentage box, **MUTE** and **SOLO** beside it, and every MUTE and SOLO button is dark glass. The row above the shelf shows the place FX 2 over Deep Ocean (Reverb), the routing box Send to Master, and the Pond hall preset with arrows on both sides; the title has an orange dot and Not saved. Below, the list stands in the place of the pedals: the FOLDERS column has Defaults, My presets chosen in green, and Rooms. The heading says "My presets, 2 PRESETS FOR DEEP OCEAN (REVERB)", with Bright room and Pond hall; Pond hall is chosen in green. At the right are **Back to the pedals**, **New folder**, **Rename** and **Delete**, under "For Deep Ocean (Reverb)". The six rack buttons are at the left, FX 1-8 is chosen, and the Pattern Grid, send boxes, faders, MUTE and SOLO buttons and Playback Volume remain above. Pattern 03 in the bottom row of column 5 is chosen.](../images/presets.png)

![A close-up of the effect row and effect shelf at the bottom of the Mixer from 0.1.0-test.71. At the top are the arrows and the place over both names of the touched effect, FX 1 over Lily Echo (Delay), the routing box Send to FX 2, the small hotkeys field, the preset row with No preset and its arrows, Slower, Faster, Tempo and the Mixer button. At the left end of the shelf are the six rack buttons, with FX 1-8 lit. The pedals in view are: FX 1 **Lily Echo** (Delay), a pedal of green glass, with On lit green, Ping-pong lit, Left 3 steps, Right 5 steps, Repeats 45%, High cut 6.3 kHz, Tape 30%, Duck 40% and Volume 70%; and the wider FX 2 **Deep Ocean** (Reverb), a brass-framed window onto the sea, with On lit green, Length 2.4 s, Gap 20 ms, Low cut 200 Hz, High cut 6.3 kHz, Shimmer 35%, Duck 40% and Volume 70%, Sync and Freeze dark below the glass, fish and a manta swimming with bubbles, and the needle up; its right edge is clipped at the right edge of the picture. The Delay pedal has a cross at the right to take it out, and each slider moves between two rubber lips. The small bar below the row slides the rest of the places into view.](../images/effect-settings.png)

![The **Lily Echo** (Delay) pedal from 0.1.0-test.71, cropped to just the pedal. It is of green glass, with the lights in its tube showing the echoes, and it has On lit green, Ping-pong lit, Left 3 steps, Right 5 steps, Repeats 45%, High cut 6.3 kHz, Tape 30%, Duck 40% and Volume 70%.](../images/pedal-delay.png)

![The **Hot Toad** (Filter) pedal from 0.1.0-test.71, cropped to just the pedal, while the song plays. It is wider, of mint enamel. Its small screen shows the curve and, behind it, the sound that comes out of the filter. It has On lit green, Low chosen, **24 dB** on, Cutoff 1.2 kHz, Resonance 40%, the Ramp wave chosen, Sync lit, Wobble +35%, Speed 4 steps, Follow +40%, Sidechain Track 2 and Gain +2.5 dB.](../images/pedal-filter.png)

![The **Shark Bite** (Compressor) pedal from 0.1.0-test.71, cropped to just the pedal, while a loud pattern plays. It is a wider nose of a plane with the mouth of a shark. Its radar glows with the amount it makes the sound quieter at this moment, with rings for 3, 6 and 12 dB. Its eight settings show Threshold -30 dB, Ratio 10:1, Attack 1 ms, Release 500 ms, Gain +12.0 dB, Mix 70%, Sidechain Track 1 and Bass cut 120 Hz, with On lit green, **Auto Gain** lit amber and Edit at the right to open the large view.](../images/pedal-compressor.png)

![The **Deep Ocean** (Reverb) pedal from 0.1.0-test.71, cropped to just the pedal, while the song plays. It is wider, a brass-framed window into the ocean, with fish, a manta and bubbles swimming, and a gauge with the needle up. It has On lit green, Length 2.4 s, Gap 20 ms, Low cut 200 Hz, High cut 6.3 kHz, Shimmer 35%, Duck 40% and Volume 70%, with Sync and Freeze dark below the glass.](../images/pedal-reverb.png)

Each effect has a button **On**. Off, it takes nothing in, in exports too, and what it holds rings out. Its settings and what the tracks send there stay. When a reverb is switched off, it rings out. A filter is gone at once.

The effects with pedals are listed below. The [test 73 reference](test-73-pedals.md) covers **Final Bell II** (Ring mod), **Couch Co-Op** (Chorus), **4xAA** (Tiny speaker), **Fry Switch** (Stutter), **Astro-Matic** (Flanger), and **The Bubbler** (Vinyl). The app shows both names together in the list behind a plus, in tooltips, in the row above the pedals, and in the heading and side of the preset list. Beside the sends it keeps short names, such as **1 Delay**, **5 Comp** and **1 Dist**; a send may shorten **Compressor** to **Comp**, **Tube drive** to **Drive**, **Distortion** to **Dist** and **Maximizer** to **Max**. This manual pairs each pedal with its kind to help you learn them:
- **Lily Echo** (Delay) is a pedal of green glass. The lights in its tube are its echoes: above the middle they show on the left, below it on the right. While the song plays, each light comes on when you hear that echo. After **Stop**, the lights go on until the last one has gone out, and then all of them shine again. While the song stands still, all of them shine and show how the echoes will come. Its **Ping-pong** button, **Tape** and **Duck** sliders are new, and it is wider than before.
- **Deep Ocean** (Reverb) is a brass-framed window onto the sea, with **Sync** and **Freeze** below the glass. Fish, a manta and bubbles swim in its window while the song plays; they rest when it stops, when the reverb is off, and when your computer is set to show less movement. The needle of its gauge shows how loud the reverb is at this moment.
- **Hot Toad** (Filter) is of mint enamel. Its small screen shows which tones it lets through, and **Cutoff** moves sideways. While the song plays, the screen shows the sound that comes out behind the curve, and the curve moves with **Wobble** and **Follow**.
- **Voodoo FX 3000** (EQ) is a wider circuit board with a small orange screen and four keys **Solo**, **Stereo**, **Middle** and **Sides** below it. While the song plays, the screen shows the sound that comes out below the curve, and the frog on its chip opens its mouth on loud beats.
- **The Wizard** (Distortion) is a wider pinball machine, 672 units across, with a pinball table screen and three red, blue and yellow bumpers. Its arcade keys are **Roll**, **Shoot** and **Sync**, and its eight sliders stand across the playfield.
- **Shark Bite** (Compressor) is a wider nose of a plane with the mouth of a shark. Its radar shows how much it makes the sound quieter at this moment, with rings for 3, 6 and 12 dB, its **Auto Gain** button sits left of **Edit**, and the radar or **Edit** opens its large view.
- **Dolphin Jumper** (Pumper) is a car stereo with nine keys and three pictures on its screen: the pump view, a spectrum and the frogs. It is wider than before.
- **Hot Rod** (Tube drive) is a red pedal with flames and chrome. While the song plays, the three flaps of its engine open with each hit, and more **Drive** opens them wider. After **Stop**, the flaps go on until its sound has ended.
- **Grand Touring** (Amp) is the inside of an old car, with leather, wood and steel. Its flick lever switches it on and off, its green lamp shows when it is on, and its screen shows the chosen model, such as **American tweed**. Its gauge shows how loud the sound comes out at this moment.
- **16-Bit Master** (Fuzz) is a black console with a wide screen where a frog sits on a wave of pixels. The screen shines while the effect is on.
- **8-Bit Hero** (Crusher) is a grey box with a screen of two pixel frogs on a wave, which gets as coarse as the sound.
- **The Black** (Gate) is a black pedal with two doors.
- **Milkshake** (Tremolo) is a small diner at night. Its neon tube is lit while the effect is on, and glows with the wave while the song plays. With **Steps** on, the screen shows the rhythm as neon bars. With **Steps** off, it shows how loud each side is, as **Depth**, **Shape** and **Stereo** make them.
- **Chick** (Maximizer) is the front of a red racing car. Its yellow gauge has a line for every 2 dB, and its needle shows how much of the peaks it holds back at this moment.

**Lily Echo** (Delay) has these controls:

- **Left** and **Right** set the time from a sound to its echo on each side, from ¼ to 16 steps. The parts of a step are ⅓ and ⅔ for triplets, and ¾ and 1½ for dotted times. Four steps are one beat. With **Ping-pong** on, **Left** is the time to the first echo, on the left, and to each next echo on the left. **Right** is the time from each left echo to the next echo on the right.
- **Ping-pong** is a button above the sliders. On, each echo jumps to the other side, and the first one is on the left after **Left**. Off, each side has echoes of its own.
- **Repeats** sets how loud each echo is compared with the one before it, from 0 to 90%. At 0% there is only one echo.
- **High cut** makes everything above its frequency quieter, and more so with each echo.
- **Tape** goes from 0 to 100%. The echoes come from an old tape machine: they wobble and get rounder, and more so with each echo. At 0% there is no wear.
- **Duck** goes from 0 to 100%. The echoes step back while somebody plays into the delay, and come up in the gaps. At 0% they stay as they are.
- **Volume** sets how loud the echoes are.

The **Left**, **Right**, **Ping-pong**, **Repeats**, **High cut**, **Tape**, **Duck** and **Volume** settings go into automation notes. **Left**, **Right** and **Ping-pong** change on the step. The others slide with **Glide**.

Press the tube of **Lily Echo** (Delay) to see its echoes above the faders, on a line of 32 steps. Those of the left side stand up, and those of the right side hang down. Each echo is as tall as it is loud. While the song plays, the sound runs along the line, and each echo lights up when you hear it. On the pedal, each light in the tube comes on when you hear that echo too. After **Stop**, the lights go on until the last one has gone out, then all shine again; while the song stands still, all shine and show how the echoes will come. Drag **L** or **R** sideways to change the time of that side in steps and parts of a step from ¼ to 16, and up or down for **Volume**. Drag one of the small points up or down for **Repeats**. With **Ping-pong** on, **R** stands at the first echo on the right, and its label gives the time after **L**. A double click on a point brings back its usual values. After you press a point, the arrow keys move it. The points go into automation notes too. Press the tube again, **All FX** above **Master**, or Escape to close the large view.

![The large view of **Lily Echo** (Delay) from 0.1.0-test.71, open over the Mixer while the song plays. The Pattern Grid stays above with four rows and 18 whole numbered columns, 16 with patterns; pattern 03 in the bottom row of column 7 is chosen and its chip is clear glass. The plot is a line of 32 steps, with Sound at 0 and marks at 4, 8, 12, 16, 20, 24 and 28 steps, and 32 steps at the right. Left echo points stand above the middle and Right echo points hang below it: L is at 3 steps, R is at 8 steps, which is 5 steps after L, and the small Repeats points stand at 11 and 16 steps, with 3 steps, 5 steps after L and Repeats 45% beside them. The grey shape is the sound that runs along the line, and the gold echo bars light up as the sound reaches them. In the send row for FX 1, track 1 shows 60%, track 5 shows 50% and track 13 shows 35%; every track fader is at 80%, every four-track fader is at 100%, Master shows 70% while the automation note moves it, and Playback Volume is at 100%. Each track, four-track and Master fader sits in its cutout with its percentage box, MUTE and SOLO beside it, and every MUTE and SOLO button is dark. The **FX 1-8** rack stays chosen, and at the left beside the sends only the **1 Delay** place stays shown. The effect bar names **FX 1** over **Lily Echo** (Delay) and its routing box says **Send to FX 2**; its button above Master says ‹ All FX. Below, the sliding row shows FX 1 Lily Echo (Delay), with On lit green, Ping-pong lit, Left 3 steps, Right 5 steps, Repeats 45%, High cut 6.3 kHz, Tape 30%, Duck 40% and Volume 70%; and the wider FX 2 Deep Ocean (Reverb), with On lit green, Length 2.4 s, Gap 20 ms, Low cut 200 Hz, High cut 6.3 kHz, Shimmer 35%, Duck 40% and Volume 70%, Sync and Freeze dark below the glass, fish and a manta swimming with bubbles, and the needle up, with its right edge at the right edge of the window. The left shelf shows Stop lit, and the two control rows stay in view.](../images/delay-large.png)

**Deep Ocean** (Reverb) makes a track sound as if it were in a room:

- **Length** sets how long the reverb of a sound rings, from 0.2 to 5 seconds. A longer one is also a larger room.
- **Gap** sets the time from a sound to its reverb, from 0 to 250 ms. With **Sync** on, Gap is in steps from 0.1 to 2 steps and follows the tempo. A short **Gap** in milliseconds is easier to set by hand, because short times have more of the slider's way. RibBit starts a reverb when Gap says. A reverb needs 5 to 22 ms to make its first sound, more with a longer **Length**. If Gap is shorter than that, the reverb begins as soon as it can. Songs from test 55 can sound a little different: their reverb now begins up to 22 ms earlier, more with a longer **Length**, but never by more than its Gap. With Gap at 0, nothing changes.
- **Low cut** makes everything below its frequency quieter in the reverb, and **High cut** does the same above its frequency.
- **Shimmer** goes from 0 to 100%. A share of the reverb comes back an octave higher, again and again. A little adds light above the sound, and 100% makes a rising cloud. **Length** still says how long it all rings, and **High cut** darkens the risen tones too. While **Freeze** is on, Shimmer rests.
- **Duck** goes from 0 to 100%. The reverb steps back while somebody plays into it, and comes up in the gaps. At 0% it stays as it is.
- **Freeze** is a button beside **Sync** below the glass. While it is on, the reverb holds the sound that is in it at that moment, and new notes play dry over it. Length, Gap, Low cut and High cut do nothing to the held sound, while Volume and Duck still work. Press **Freeze** again to let it ring out with **Length**. **Freeze** goes off at **Stop**, at the end of the song and at a new **Play**. A press by hand is live only and is not saved in the song, and a song always opens with **Freeze** off. An automation note can switch it on and off, and that is saved and in the export.
- **Volume** sets how loud the reverb is.

The **Length**, **Gap**, **Sync**, **Low cut**, **High cut**, **Shimmer**, **Duck**, **Volume**, **Freeze** and **On** settings go into automation notes. **Length**, **Low cut**, **High cut**, **Shimmer**, **Duck** and **Volume** slide with **Glide**. **Gap**, **Sync**, **Freeze** and **On** change on the step. A preset includes **Shimmer** and **Duck** and has no **Freeze**. A new **Deep Ocean** (Reverb) starts on **Send**. On **Insert**, each track gets its own reverb, so a gate or filter in a later place works on each track's reverb.

Press the round dial of **Deep Ocean** (Reverb) to see its water on a line of time above the faders. While the song plays, the sound runs through the **Gap** and turns into waves that get flatter. Drag the first point sideways for **Gap**, and up or down for **Volume**. Drag the second point sideways for **Length**. A double click on a point brings back its usual values. After you press a point, the arrow keys move it. The points go into automation notes too. The large view shows **Gap**, **Length** and **Volume**; **Shimmer** and **Duck** are on the pedal. Press the dial again, **All FX** above **Master**, or Escape to close the large view.

![The large view of **Deep Ocean** (Reverb) from 0.1.0-test.71, open over the Mixer while the song plays. The Pattern Grid stays above with four rows and 18 whole numbered columns, 16 with patterns; pattern 03 in the bottom row of column 7 is chosen and its chip is clear glass. The plot is a line of time from Sound to 5 s, with marks at 10 ms, 50, 100, 250, 500 ms, 1 s, 2, 3, 4 and 5 s. The first point stands at Gap 20 ms and Volume 70%, the second at Length 2.4 s, and the plot shows the sound passing the Gap and turning into waves that get flatter. In the send row for FX 2, track 2 shows 35% and track 7 shows 30%; every track fader is at 80%, every four-track fader is at 100%, Master shows 70% while the automation note moves it, and Playback Volume is at 100%. Each track, four-track and Master fader sits in its cutout with its percentage box, MUTE and SOLO beside it, and every MUTE and SOLO button is dark. The **FX 1-8** rack stays chosen, and at the left beside the sends only the **2 Reverb** place stays shown. The effect bar names **FX 2** over **Deep Ocean** (Reverb) and its routing box says **Send to Master**; its button above Master says ‹ All FX. Below, the sliding row shows FX 1 Lily Echo (Delay), with On lit green, Ping-pong lit, Left 3 steps, Right 5 steps, Repeats 45%, High cut 6.3 kHz, Tape 30%, Duck 40% and Volume 70%; and FX 2 Deep Ocean (Reverb), with On lit green, Length 2.4 s, Gap 20 ms, Low cut 200 Hz, High cut 6.3 kHz, Shimmer 35%, Duck 40% and Volume 70%, Sync and Freeze dark below the glass, fish and a manta swimming with bubbles, and the needle up. The left shelf shows Stop lit, and the two control rows stay in view.](../images/reverb-large.png)

**Hot Toad** (Filter) works on whole tracks:

- **Low** makes a track darker, **High** takes its low sounds away, and **Band** leaves only what is near **Cutoff**.
- **24 dB** makes the cut twice as steep, from 12 dB to 24 dB per octave. **Low** and **High** cut twice as steeply, and **Band** does it on both sides. It starts off.
- **Cutoff** sets where the filter works, from 20 Hz to 18 kHz. A new one starts at 1 kHz.
- **Resonance** makes what is near **Cutoff** louder, from 0 to 100%, up to a whistle. A new one starts at 20%.
- **Wobble** swings **Cutoff** around its place by itself, from -100 to +100%. At +100% it swings four octaves each way; below 0% the wave is upside down. Its usual value is 0%.
- **Shape** chooses the wave of **Wobble**: Sine, Ramp, Square or Random. Ramp falls and jumps back up, and below 0% it rises instead. Its usual value is Sine.
- **Speed** with **Sync**: with **Sync** on, **Speed** is from ¼ to 128 steps, including ⅓, ⅔, ¾, 1⅓, 1½ and 2⅔, and four steps are one beat. With **Sync** off it is from 0.05 to 20 Hz. Both values stay when you switch **Sync**. Its usual value is 4 steps, or 5 Hz without **Sync**. Waves of up to 16 steps with **Sync** on begin with each pattern. Longer waves and all waves without **Sync** count from the start of the song.
- **Follow** moves **Cutoff** with the loudness, from -100 to +100%. Above 0% the filter opens as the sound gets louder, and below 0% it closes. At 100% it opens five octaves above -6 dB, evenly in between, and it starts at 0%.
- **Sidechain** chooses what **Follow** listens to, from **Track 1** to **Track 16**, or **Off**. With **Off**, it hears all the tracks that go through the filter together. With a track, only that track decides. It listens before the track's fader, **MUTE**, **SOLO** and effects, so a muted track can move it. Its usual value is **Off**. A preset never changes **Sidechain**.
- **Gain** makes what comes out of the filter louder, from 0 to +24 dB, in steps of 0.5 dB. A new filter starts at +2.5 dB, as its **Darker** preset does. A double click on the slider returns it to 0 dB. For a track at 50%, only the half that goes through the filter gets louder.

**Wobble** and **Follow** add to **Cutoff** and to automation notes, and everything stops at 20 Hz and 18 kHz.

Press the screen of **Hot Toad** (Filter) to see its curve above the faders. The curve shows the filter without **Gain**, and it moves live with **Wobble**, **Follow** and automation notes. Behind it, a grey shape shows the tones that come out of the filter at the moment when you hear them, with **Gain**. Drag the point sideways for **Cutoff**, and up or down for **Resonance**. The mouse wheel over the point, or a drag with the right button, changes only **Resonance**. A double click brings back the usual **Cutoff** and **Resonance**, 1 kHz and 20%, while the type, **24 dB**, **Wobble**, **Follow** and **Gain** stay. After you press the point, the arrow keys move it. In the large view the point stays where the hand has put **Cutoff** and **Resonance**, and the curve swings around it. Press the screen again, **All FX** above **Master**, or Escape to close the large view.

The **Low**, **Band** and **High** choices, **24 dB**, **Cutoff**, **Resonance**, **Shape**, **Sync**, **Wobble**, **Speed**, **Follow**, **Sidechain**, **Gain** and **On** go into automation notes. **Wobble**, **Follow**, **Cutoff**, **Resonance**, **Gain** and **Speed** in hertz slide with **Glide**. **24 dB**, **Low**, **Band**, **High**, **Shape**, **Sync**, **Speed** in steps, **Sidechain** and **On** change on the step.

![The large view of **Hot Toad** (Filter) from 0.1.0-test.71, open over the Mixer while the song plays. The Pattern Grid stays above with four rows and 18 whole numbered columns, 16 with patterns; pattern 07 in the bottom row of column 6 is chosen and its chip shows the colours of its notes and instruments. The plot runs from 20 Hz to 20 kHz with marks from -12 to +12 dB, with a green curve that moves with Wobble and Follow and one green point at Cutoff 1.2 kHz and Resonance 40%. Behind the curve, a grey shape shows the tones that come out of the filter while the song plays. In the send row for FX 3, track 1 shows 80% and track 2 shows 100%; every track fader is at 80%, every four-track fader is at 100%, Master shows 70% while the automation note moves it, and Playback Volume is at 100%. Each track, four-track and Master fader sits in its cutout with its percentage box, MUTE and SOLO beside it, and every MUTE and SOLO button is dark. The **FX 1-8** rack stays chosen, and at the left beside the sends only the **3 Filter** place stays shown. The effect bar names **FX 3** over **Hot Toad** (Filter) and its routing box says **Insert**; its button above Master says ‹ All FX. Below, the sliding row shows part of FX 2 Deep Ocean (Reverb), with On lit green, Length 2.4 s, Gap 20 ms, Low cut 200 Hz, High cut 6.3 kHz, Shimmer 35%, Duck 40% and Volume 70%, Sync and Freeze dark below the glass, fish and a manta swimming with bubbles, and the needle up; and FX 3 Hot Toad (Filter), with On lit green, Low chosen, **24 dB** on, Cutoff 1.2 kHz, Resonance 40%, the Ramp wave chosen, Sync lit, Wobble +35%, Speed 4 steps, Follow +40%, Sidechain Track 2 and Gain +2.5 dB. The left shelf shows Stop lit, and the two control rows stay in view.](../images/filter-large.png)

Every effect in **FX 1** to **FX 8** stands on **Insert** or **Send**. Effects on **Insert** work one after another for each track in the order of their places, from **FX 1** to **FX 8**. A delay or reverb on **Insert** keeps its echoes or reverb with each track. Effects on **Send** get a copy of the tracks after the track fader, **MUTE** and **SOLO**, after the effects on **Insert**, and after the four-track fader, **MUTE** and **SOLO**, but before the four-track effects. Their result goes to **Master**, to four tracks (through their effects, fader and **MUTE**), or into another effect on **Send**. What comes into another effect on **Send** goes through all of it. A **Send** effect routed to four tracks goes through their effects, fader and **MUTE** before **Master**. The four-track fader, **MUTE** and **SOLO** also work on what comes back into that strip. The effects of **Master** work after everything else, from Master 1 down to Master 8, before **Master** volume and the limiter. The effects follow the volume, **MUTE** and **SOLO** of the track; the echoes, and the **Gap** of a reverb with **Sync** on, follow the tempo and **½ Speed**. WAV and MP3 files have all the effects too, including **8-Bit Hero** (Crusher), **Dolphin Jumper** (Pumper), **Hot Rod** (Tube drive), **Grand Touring** (Amp), **16-Bit Master** (Fuzz), **The Black** (Gate), **Milkshake** (Tremolo) and the effects of **Master**, and wait until the last echo and reverb are over, for 10 seconds at most.

**Voodoo FX 3000** (EQ) is a circuit board with five bands. Its pedal has seven sliders: **Band**, **Type**, **Freq**, **Gain**, **Q**, **Slope** or **Shift**, and **Threshold**. **Band** chooses one of the five bands, from 1 to 5, and the other sliders change it. **Band** is only a choice of which band the pedal shows: it is not a setting of its own, so it does not go into an automation note and has no purple edge. Every band can be **Off**, **Bell**, **Low pass**, **High pass**, **Band pass**, **Low shelf** or **High shelf**. **Freq** runs from 20 Hz to 20 kHz, **Gain** from -18 to +18 dB, and **Q** from 0.3 to 10. A higher **Q** makes the band narrower. **High pass** and **Low pass** take away the tones below or above the frequency, **Band pass** leaves only what is near it, **Low shelf** and **High shelf** change everything below or above it, and **Bell** changes only what is near it. **Off** keeps the band's settings and changes nothing. A band set to a pass has no **Gain**, so that slider is grey; an **Off** band greys its sliders too. **Slope** is for **Low pass**, **High pass** and **Band pass**: 12, 24, 36 or 48 dB per octave, and a **Band pass** uses it on each side. A higher **Slope** takes away more beyond the frequency; **Q** lifts the edge equally at every **Slope**. **Shift** is for **Low shelf** and **High shelf**, from -100 to 100%. Above 0 it makes a hill beside the frequency, below 0 a valley, and more **Gain** makes both larger. **Slope** and **Shift** share the sixth slider, whichever fits the type of the band; without a pass or a shelf, that slider is grey and says off. Each EQ remembers its chosen band, and the mouse, mouse wheel, a finger or the arrow keys work on its sliders.

**Threshold** is the seventh slider. A Shelf or Bell band can rest at 0 dB and move toward its **Gain** only while its tones are louder than **Threshold**. It runs from -60 to 0 dB, or **Off**, and starts **Off**. The orange curve on the pedal and in the large view moves live with that reaction, and a fainter target line shows the full **Gain** behind it. The four keys beside **Edit** choose the part of the stereo sound that the band changes: **Stereo** shapes both sides, **Middle** shapes only what both ears share, and **Sides** shapes only the stereo width. In the large view, a small **M** or **S** badge marks a band set to **Middle** or **Sides**. **Solo** is live only: it isolates the chosen band before **Gain** so you can hear what it catches, and it is not saved, undone, automated or exported.

The small screen shows the real curve, and it is dark while the pedal is off. While the EQ is on, the small screen has a point for each of the five bands. A click on a point chooses its band on the pedal, and a drag changes **Freq** and **Gain**. A drag with the right button changes **Q**: right or up for more, left or down for less. The wheel over a point changes **Q** too, and a double-click sets the band's gain to 0 dB. With **Write** and **Follow** on in Automation, [record a sweep](automation.md#record-an-eq-sweep) across several steps in one drag. A band that is **Off** has a faint point, and a press on it shows the band on the pedal; the band keeps its settings and nothing moves it while it is off. While the song plays, the screen also shows the sound that comes out below the curve, and the frog on its chip opens its mouth on loud beats. Press **Edit** or click the frog on the chip to open the spectrum above the pedals. The send boxes, faders and pedals stay where they are. Press **Edit** or the frog again, **All FX** above **Master**, or Escape to close the spectrum. A click on the small screen does not open it. The arrow keys work on the sliders and in the large view, not on the small screen. A drag that begins on the lit small screen or on the frog does not drag the pedal. The curve in the large view runs across a plot from 20 Hz to 20 kHz and -18 to +18 dB, with five numbered points. A press on a point chooses its band on the pedal. Drag a point: left and right is **Freq**, up and down is **Gain**. The wheel over a point, or a drag with the right mouse button, changes **Q**. A drag with the right button sideways changes **Q** too: right or up for more, left or down for less. A double-click sets the gain of a point to 0 dB. After you press a point, the arrow keys move it. Behind the curve, a grey shape shows how loud each tone comes out of the pedal at the moment when you hear it. It moves only while the spectrum is open.

The **Type**, **Freq**, **Gain**, **Q**, **Slope**, **Shift** and **Threshold** sliders go into automation notes too, for every band, and so do **Stereo**, **Middle** and **Sides**. To put a setting of a band into a note, arm the note and move one of those sliders or a point, or change the **Type** or part of any band. **Solo** never goes into a note. While an automation note is armed, a right-click on a purple point takes its band out of the note, a right-click on a purple slider takes only that setting out, and a right-click on **Type** takes only the type out. If a selected automation note changes a band that the pedal does not show, **Edit** has a purple edge. A right click on **Edit** takes those changes out of the note. Beside **Gain** of a band that is on a pass or off, or that another note makes so, the list says "only with Shelf or Bell"; beside **Slope** it says "only with a Pass", beside **Shift** "only with a Shelf", and other settings of a band that is off say "not while Type is Off".

![The **Voodoo FX 3000** (EQ) pedal from 0.1.0-test.71, cropped to just the pedal, while the song plays. It is a wider circuit board with a small orange screen that shows the real curve of the EQ, a point for each band with the band that is off faint, and below it the sound that comes out. Its title shows **FX 1** and EQ, with On lit green, seven sliders showing Band 1, Type Low shelf, Freq 100 Hz, Gain +4.0 dB, Q 0.7, Shift 0% and Threshold -24 dB, Edit, a cross at the right, and the **Solo**, **Stereo**, **Middle** and **Sides** keys with **Middle** lit orange.](../images/pedal-eq.png)

![The large view of **Voodoo FX 3000** (EQ) from 0.1.0-test.71, open above the pedals over the Mixer while the song plays. The Pattern Grid stays above with four rows and 18 whole numbered columns, 16 with patterns; pattern 07 in the bottom row of column 6 is chosen and its chip shows the colours of its notes and instruments. The EQ curve runs across a plot from 20 Hz to 20 kHz and -18 to +18 dB, with five numbered points; point 3 is chosen in green for Band 3 Band pass at 1 kHz, point 4 is faint for Band 4 Off at 4 kHz, point 1 has a small **M** badge for **Middle** and point 2 a small **S** badge for **Sides**. Behind the curve, a grey shape shows the tones that come out of the EQ while the song plays. In the send row for FX 4, track 1 shows 100% and track 13 shows 60%; every track fader is at 80%, every four-track fader is at 100%, Master shows 70% while the automation note moves it, and Playback Volume is at 100%. Each track, four-track and Master fader sits in its cutout with its percentage box, MUTE and SOLO beside it, and every MUTE and SOLO button is dark. The **FX 1-8** rack stays chosen, and at the left beside the sends only the **4 EQ** place stays shown. The effect bar names **FX 4** over **Voodoo FX 3000** (EQ) and its routing box says **Insert**; its button says ‹ All FX. Below, the pedals stay in view: part of FX 3 **Hot Toad** (Filter), with Low chosen, **24 dB** on, Cutoff 1.2 kHz, Resonance 40%, the Ramp wave chosen, Sync lit, Wobble +35%, Speed 4 steps, Follow +40%, Sidechain Track 2 and Gain +2.5 dB; and FX 4 **Voodoo FX 3000** (EQ) with its small screen points, the **Solo**, **Stereo**, **Middle** and **Sides** keys with **Stereo** lit orange, and sliders showing Band 3, Type Band pass, Freq 1 kHz, Gain off, Q 1.0, Slope 36 dB and Threshold off. The left shelf shows Stop lit, and the two control rows stay in view.](../images/eq-large.png)

**Shark Bite** (Compressor) makes the loud parts of tracks quieter. All tracks that go through it are squashed together, so a bass makes room for a kick. For one track by itself, use a compressor of its own. Its row of sends says **Comp** and its pedal has eight sliders. Turn up its **FX** on the tracks, and lower **Threshold** until loud sounds get quieter. **Ratio** says how much quieter, **Attack** and **Release** say how fast it takes hold and lets go, and **Gain** makes everything louder again. It starts at Threshold -9 dB, Ratio 4:1, Attack 10 ms, Release 150 ms, Gain 0.0 dB, Mix 100%, Sidechain Off, Bass cut Off and Auto Gain Off. The thresholds run from -36 to 0 dB, Ratio from 1:1 to 20:1, Attack from 1 to 100 ms, Release from 20 to 2000 ms, Gain from 0 to +24 dB, Mix from 0 to 100%, and Bass cut from 30 to 500 Hz or **Off**.

**Bass cut** filters low frequencies out of what the compressor listens to, its own input or its **Sidechain** track, while leaving the audio itself untouched. A loud kick therefore no longer pumps the rest of the mix. **Auto Gain** adds fixed makeup gain from **Threshold** and **Ratio** before **Mix**, while manual **Gain** stays active as trim on top, so starting mid-song matches an export. Both settings are saved in the song and in presets.

**Mix** blends the squashed sound with the sound as it came in. At 100% you hear only the squashed one, and at 0% only the sound as it came in. The radar shows how much gets quieter as if Mix were at 100%.

**Sidechain** chooses the track that decides how much gets quieter, from **Track 1** to **Track 16**, and **Off** makes the sound that goes through decide. With a sidechain, only that track decides, also when it is muted, and everything that goes through the pedal gets quieter. Send your bass through the pedal, choose the track of your kick with **Sidechain** and turn **Threshold** down. Now the bass makes room on every hit, even when the kick is muted. The track that **Sidechain** listens to is heard before its fader, **MUTE**, **SOLO** and effects. A preset of your own keeps **Mix**, **Bass cut** and **Auto Gain**, and never changes **Sidechain**. An automation note can change **Mix**, **Sidechain**, **Bass cut** and **Auto Gain** too. **Mix** and **Bass cut** slide with **Glide**, and **Sidechain** and **Auto Gain** change on the step.

Press the radar of **Shark Bite** (Compressor), or **Edit** on it, to open its large view. It shows the sound of the last four seconds, with **Mix**, **Sidechain**, **Bass cut** and **Gain** boxes and an **Auto** toggle beside **Gain**. With **Sidechain** set to a track, the graph shows the sound of that track, and the line below names it. The scrolling waveform shows the sound after **Bass cut** so the **Threshold** line matches what triggers the compressor. Orange is what the compressor takes away. The line in the picture is the **Threshold**: drag it, or turn the mouse wheel over it, and a double click brings back -9 dB. After you press the line, the arrow keys move it. The right side shows the loudest sound in the track that decides and out, and how much is squashed at this moment. Press the radar or **Edit** again, **All FX** above **Master**, or Escape to close the large view.

![The large view of **Shark Bite** (Compressor) from 0.1.0-test.71, open over the Mixer while a loud pattern plays. The Pattern Grid stays above with pattern 07 in the bottom row of column 6 chosen. The graph shows the sound of the last four seconds after **Bass cut** with the Threshold line at -30 dB, orange for what the compressor takes away, and the line below says "Loudest in Track 1 -1.7 dB, out -6.9 dB"; the squashed bar at the right shows -25.4 dB. The boxes beside the graph show Mix 70%, Sidechain Track 1, Bass cut 120 Hz, and Gain +12.0 dB with **Auto** lit green. Below, the pedal shows Threshold -30 dB, Ratio 10:1, Attack 1 ms, Release 500 ms, Gain +12.0 dB, Mix 70%, Sidechain Track 1 and Bass cut 120 Hz with **Auto Gain** lit amber, with On lit green. The **FX 1-8** rack stays chosen, and at the left beside the sends only the **1 Comp** place stays shown. The effect bar names **FX 1** over **Shark Bite** (Compressor), its routing box says **Insert**, and its button says ‹ All FX. Every four-track fader is at 100%, each fader sits in its cutout with its percentage box, MUTE and SOLO beside it, and every MUTE and SOLO button is dark. The left shelf shows Stop lit, and the two control rows stay in view.](../images/compressor-large.png)

## Use the Amp

**Grand Touring** (Amp) makes whole tracks sound as if they came out of a guitar amplifier with its loudspeaker. In the list of effects it is **Amp**. Its pedal is the inside of an old car, with leather, wood and steel. Its flick lever at the right switches it on and off by click or drag. A green lamp shows when it is on, and its screen shows the chosen model. Its gauge shows how loud the sound comes out at this moment. On **Insert**, each track goes through an amp of its own, so two tracks in the same amp do not make each other dirty. On **Send**, copies of all tracks go through one amp together. In a four-track strip, the four tracks go through it together. On **Master**, the whole song goes through one.

To use it, press the plus of an empty effect place in the **Mixer**, choose **Amp**, and drag the **FX** box of each track that should go through it. The amount is how much of the track goes through the effect: at 100% all of it does, at 50% half does, and at 0% none does.

The pedal has a flick lever for **On**, a model picker on its screen, and six sliders. They start at Gain 50%, Bass 50%, Mid 50%, Sweet spot 525 Hz, Treble 50% and Volume 0.0 dB. The screen has an arrow at each side and opens a list when clicked. It chooses one of eight amplifier models: **British crunch**, **Acoustic**, **American clean**, **American tweed**, **British chime**, **Metal**, **Bass** and **Tiny radio**. Each breaks up in its own way and has a loudspeaker of its own. In **Acoustic**, **Gain** stays clean and evens out loud and quiet notes instead of adding dirt.

- **Gain** goes from 0 to 100%. It goes from clean to a lot of dirt, and a soft note stays cleaner than a loud one.
- **Bass**, **Mid** and **Treble** each go from 0 to 100%. They shape the sound, and each changes a little what the others do.
- **Sweet spot** goes from 150 Hz to 4 kHz. It chooses which middle tones **Mid** boosts or cuts. With **Mid** at 50%, it changes nothing. Its usual value is 525 Hz.
- **Volume** sets how loud the track comes out, from -12 to +24 dB in steps of 0.5 dB. More **Gain** alone hardly makes a track louder.
- Choose **Standard**, **Small**, **Open**, **Wall**, or **Direct** with **Box**.
- Set **Mic** to **Near center**, **Near rim**, **Far center**, or **Far rim**.

Both selectors work with presets, **Undo**, **Redo**, and copies between X and Y. Automation notes change them on the step.

Its first eight presets, one for each model, are **Crunch**, **Acoustic**, **American clean**, **Tweed**, **Chime**, **Metal**, **Deep bass** and **Tiny radio**. The pedal has a gauge for the loudness. While the song plays, its needle moves with it. Its **Model** picker, six sliders and **On** go into automation notes. **Sweet spot** and the other sliders slide with **Glide**; **Model** changes on the step.

**Grand Touring** (Amp) makes a hi-hat or a cymbal quieter, by up to 18 dB with **Gain** at 0. Turn up **Volume** to bring it back.

![The Grand Touring (Amp) model picker in RibBit 0.1.0-test.71, open over the Mixer while the test song Pond at midnight is stopped with pattern 03 in the bottom row of column 5 chosen. The FX 6 place is chosen in the FX 1-8 rack and its pedal is below. The open menu lists British crunch, Acoustic, American clean, American tweed, British chime, Metal, Bass and Tiny radio, with American tweed ticked.](../images/amp-picker.png)

![The built-in presets for Grand Touring (Amp) in RibBit 0.1.0-test.71, open in place of the pedals over the Mixer in the same test song with FX 6 chosen. The effect row shows FX 6 over Grand Touring (Amp), Insert, and No preset. Under Defaults, 8 PRESETS FOR GRAND TOURING (AMP), are Crunch, Acoustic, American clean, Tweed, Chime, Metal, Deep bass and Tiny radio, with My presets beside them, Back to the pedals and New folder at the right.](../images/amp-presets.png)

![Grand Touring (Amp) with the American tweed model, Standard box, and Near center mic.](../images/pedal-amp.png)

## Use the Fuzz

**16-Bit Master** (Fuzz) cuts a track off hard, so that it buzzes. **Hot Rod** (Tube drive) sounds warm, and **16-Bit Master** (Fuzz) sounds thick and torn, with its lows still there, and each note sings on. The frog rides the waveform of the fuzz output. On **Insert**, each track goes through it by itself. On **Send**, copies of all tracks go through one together. In a four-track strip, the four tracks go through it together. On **Master**, the whole song goes through one.

To use it, press the plus of an empty effect place in **RACK**, choose **16-Bit Master** (Fuzz), and drag the **FX** box of each track that should go through it. The amount is how much of the track goes through the effect: at 100% all of it does, at 50% half does, and at 0% none does. On **Master**, there is no send box.

**Drive** sits above **Tone** and **Fuzz**. **Starve** and **Octave** form the bottom pair. The values fit inside the pedal. Find **Volume** in the effect row. **Octave** and **Starve** start at 0%. The other settings start at Drive 60%, Fuzz 0%, Tone 50%, and Volume 0.0 dB.

- **Drive** goes from 0 to 100%. It makes the sound thicker and holds each note longer. At 0% the sound stays as it was.
- **Fuzz** goes from 0 to 100%, from smooth to torn. With more of it, a note tears and breaks up.
- Raise **Octave** from 0% to 100% to mix in a higher octave.
- Raise **Starve** from 0% to 100% for the sound of a dying battery.
- **Tone** goes from 0 to 100%, from dark to bright. Halfway, the tones in the middle are quieter.
- **Volume** sets how loud the track comes out, from -12 to +24 dB in steps of 0.5 dB. More **Drive** alone hardly makes it louder.

Its first eight presets are **Thick**, **A little**, **Endless**, **Heavy**, **Bright**, **Rough**, **Torn** and **All the way**. The six sliders and **On** go into automation notes.

Songs made with the earlier Fuzz sound different now. A quiet track comes out louder than before, and one with its fader all the way up a little quieter.

![16-Bit Master (Fuzz) with Octave below Fuzz and Starve below Tone.](../images/pedal-fuzz.png)

## Use the Crusher

**8-Bit Hero** (Crusher) makes a track or the whole song rough and small, like an old game console. In the list of effects it is **Crusher**. Strong hits make the frog jump. **Rate** changes how the hills scroll. On **Insert**, each track goes through a Crusher of its own. On **Send**, copies of all tracks go through one together. In a four-track strip, the four tracks go through it together. On **Master**, the whole song goes through one.

To use it, press the plus of an empty effect place in the **Mixer**, choose **8-Bit Hero** (Crusher), and drag the **FX** box of each track that should go through it. The amount is how much of the track goes through the effect: at 100% all of it does, at 50% half does, and at 0% none does.

The pedal has **On** and six sliders. They start at Bits 4, Rate 8 kHz, Jitter 0%, Tone 70%, Clean bass Off and Volume 0.0 dB.

- **Bits** goes from 1 to 16 and sets how many steps of loudness each sample has. At 16, all the steps are kept. Fewer bits make the sound rougher.
- **Rate** goes from 1 to 48 kHz and sets how many samples each second there are. At 48 kHz, all are kept. A lower rate makes the sound rougher and duller.
- **Jitter** goes from 0 to 100%. It shakes the moments at which **Rate** takes its samples, so the false tones of a low **Rate** turn into a soft noise. At a **Rate** of 48 kHz it does nothing. Its usual value is 0%.
- **Tone** goes from 0 to 100%. It takes the sharpest edge off the top. At 100%, none of it is taken away. Its usual value is 70%.
- **Clean bass** is **Off**, or a frequency from 60 to 500 Hz. Below that frequency the sound stays clean, and the rest gets crushed. Its usual value is **Off**.
- **Volume** sets how loud the track comes out, from -12 to +24 dB in steps of 0.5 dB.

Open **Defaults** to try **12-bit sampler**, **8-bit console**, **Clean sub crush**, **4-bit grit**, **Lo-fi radio**, **Jitter dust**, and **Broken chip**. Choose **Usual** to restore the starting settings.

![Earlier Crusher view with Usual and seven other presets under Defaults.](../images/crusher-large.png)

The six sliders and **On** go into automation notes. **Bits**, **Rate**, **Jitter**, **Tone** and **Volume** slide with **Glide**, and **Clean bass** changes on the step.

![8-Bit Hero (Crusher) with the frog above the hills, Bits at 6, and Rate at 12 kHz.](../images/pedal-crusher.png)

## Use the Distortion

**The Wizard** (Distortion) pairs hard-edged rock and metal distortion with a phaser inside its feedback loop. In the list of effects it is **Distortion**, and beside the sends it says **Dist**. Its pedal is a 672-unit pinball machine with eight sliders, keys **Roll**, **Shoot** and **Sync**, and red, blue and yellow bumpers. On **Insert**, each track goes through it by itself. On **Send**, copies of all tracks go through one together. In a four-track strip, the four tracks go through it together. On **Master**, the whole song goes through one. It works in **FX 1** to **FX 8**, on four-track strips and on **Master**.

To use it, press the plus of an empty effect place in the **Mixer**, choose **The Wizard** (Distortion), and drag the **FX** box of each track that should go through it on **Insert**, or choose its **Send** route. The amount is how much of the track goes through the effect: at 100% all of it does, at 50% half does, and at 0% none does. On a four-track strip or **Master**, the row **Mix** blends its dry and wet sound.

The eight sliders start at Gain 60%, Bass 50%, Treble 50%, Scoop 0%, Sweet spot 525 Hz, Magic 0%, Speed 4 steps with **Sync** on, and Volume 0.0 dB.

- **Gain** goes from 0 to 100%. It pushes the sound from clean to hard-edged rock and metal distortion. At 0% the distortion stays clean. With **Magic** above 0%, **Gain** at 0% gives a clean phaser.
- **Bass** and **Treble** each go from 0 to 100%. At 50% they are flat; below 50% they cut the low or high tones, and above 50% they boost them.
- **Scoop** goes from -100% to +100%. Above 0% it cuts the middle tones around **Sweet spot**, and below 0% it lifts them.
- **Sweet spot** goes from 150 Hz to 4 kHz, starting at 525 Hz. It chooses the middle tones that **Scoop** shapes, and where the phaser rests.
- **Magic** goes from 0 to 100%. It deepens the phaser notches and feedback around the distortion. At 0% it is distortion alone.
- **Roll** sweeps the phaser evenly. Select **Shoot** and play several notes close together. Each note can launch a ball while earlier balls keep bouncing. Collisions move the phaser.
- **Speed** with **Sync** on is from ¼ to 16 steps, and four steps are one beat. With **Sync** off it is from 0.1 to 20 Hz. Both values stay when you switch **Sync**. Its usual value is 4 steps, or 1.0 Hz without **Sync**.
- **Volume** goes from -12 to +24 dB in steps of 0.5 dB. More **Gain** alone hardly makes it louder.

In **Shoot**, bumper lights flash on impact. Reduced motion hides the balls and lights. [Dense input can suppress collisions](https://github.com/JoeMattie/RibBit/issues/1548). [Balls can launch early on a shared Send](https://github.com/JoeMattie/RibBit/issues/1549).

The first seven presets for **The Wizard** are **Crunch**, **Scooped wall**, **Mid bite**, **Clean phaser**, **Talking dirt**, **Pinball lead** and **Wild wizard**. The eight sliders, **Roll**/**Shoot**, **Sync** and **On** go into automation notes, and so does row **Mix** on a four-track strip or **Master**. **Gain**, **Bass**, **Treble**, **Scoop**, **Sweet spot**, **Magic**, **Speed** in hertz, **Volume** and row **Mix** slide with **Glide**. **Roll**/**Shoot**, **Sync** and **Speed** in steps change on the step.

![The **Wizard** (Distortion) pedal from 0.1.0-test.71, cropped to just the pedal, while the song plays. It is a wider pinball machine, 672 units across, with a pinball table screen and three red, blue and yellow bumpers, and a star at the bottom. Its eight sliders show Gain 75%, Bass 45%, Treble 60%, Scoop -20%, Sweet spot 920 Hz, Magic 75%, Speed 4 steps and Volume 0.0 dB. The keys show **Roll** dark, **Shoot** lit yellow and **Sync** lit cyan, with **On** lit green, **FX 1 Distortion** at the left and a cross at the right to take it out.](../images/pedal-distortion.png)

![The built-in presets for The Wizard (Distortion) in RibBit 0.1.0-test.71, open in place of the pedals over the Mixer while the test song Pond at midnight is stopped with pattern 03 in the bottom row of column 5 chosen and the E-5 note at track 13, step 1 selected. The FX 1-8 rack is chosen; at the left of the sends the compact boxes show 1 Dist, 2 Reverb, 3 Filter, 4 EQ, 5 Comp, 6 Amp, 7 Crusher and 8 Tremolo. The effect row shows FX 1 over The Wizard (Distortion), Insert, and Crunch. Under Defaults, 7 PRESETS FOR THE WIZARD (DISTORTION), are Crunch, Scooped wall, Mid bite, Clean phaser, Talking dirt, Pinball lead and Wild wizard, with My presets beside them, Back to the pedals and New folder at the right.](../images/distortion-presets.png)

## Use the Tube drive

**Hot Rod** (Tube drive) makes a track warm or really dirty, like a tube amplifier turned up too far. In the list of effects it is **Tube drive**, and beside the sends it says **Drive**. The pedal is red, with flames and chrome. On **Insert**, each track goes through it by itself. On **Send**, copies of all tracks go through one together. On **Master**, the whole song goes through one.

To use it, press the plus of an empty effect place in the **Mixer**, choose **Tube drive**, and drag the **Drive** box of each track that should go through it. The amount is how much of the track goes through the effect: at 100% all of it does, at 50% half does, and at 0% none does.

Choose **Tube**, **Tape**, or **Transistor** with the keys below the sliders. To keep low notes clean, raise **Clean bass** from **Off** to a frequency between 60 and 500 Hz.

The other three sliders set the drive, tone, and level.

- **Drive** sets how warm or dirty the sound is, from 0 to 100%. At 0% the sound stays as it was. Its usual value is 40%.
- **Tone** sets how bright the dirt is, from 0 to 100%. Its usual value is 50%.
- **Volume** sets how loud the track comes out, from -12 to +24 dB in steps of 0.5 dB. Its usual value is 0 dB. More **Drive** alone hardly makes a track louder.

The three flaps of the engine open with **Drive**. While the song plays, they open with each hit, and the more **Drive**, the wider they open. After **Stop**, the flaps go on until its sound has ended. Automation notes can change all four sliders, the mode, and **On**.

A hi-hat or cymbal can get up to 10 dB quieter in the Tube drive, and a bass with its fader very low gets quieter too. Turn up **Volume** to bring it back.

![Hot Rod (Tube drive) with Clean bass off and Tube selected beside Tape and Transistor.](../images/pedal-tube-drive.png)

## Use the Gate

**The Black** (Gate) cuts the tails of sounds, so drums get tight. In the list of effects it is **Gate**. You hear a track or the song only once it is louder than **Threshold**. Its pedal is black, with two doors. The doors in its window stand as far open as the gate at this moment, with green light between them; when the gate is closed, the doors stay slightly open when **Range** is not **Full**. While the effect is off, they are shut.

On **Insert**, each track has a gate of its own, so a loud kick never opens the gate of a quiet pad. On **Send**, copies of all tracks go through one gate together. Drag the Gate box of each track that should go through it. The amount is how much of the track goes through the gate: at 100% all of it does, at 50% half does, and at 0% none does. In a four-track strip, the four tracks go through the gate together. On **Master**, one gate counts for the whole song, and there is no send box.

The pedal has **On** and six settings. They start at Threshold -18 dB, Attack 1 ms, Hold 20 ms, Release 50 ms, Range Full and Sidechain Off.

- **Threshold** goes from -60 to 0 dB. The gate opens when the sound is louder than this. At 0 dB, a track or the song fills its level meter. The gate then stays open until the sound has been 6 dB below **Threshold** for as long as **Hold** says, and then begins to close. If you turn a track down, turn **Threshold** down with it.
- **Attack** goes from 1 to 100 ms. It is how long the gate takes to open when a sound begins.
- **Hold** goes from 10 to 1000 ms. It is how long the sound has to stay 6 dB below **Threshold** until the gate begins to close.
- **Release** goes from 10 to 2000 ms. It is how long the gate takes to close, until nothing is left.
- **Range** goes from 1 to 60 dB, shown as -1 to -60 dB, or **Full**. With **Range**, a closed gate turns the sound down by that amount instead of muting it completely, and the pedal doors stay slightly open to match. At **Full**, nothing is left when the gate closes. Its usual value is **Full**.
- **Sidechain** chooses the track that opens the gate, from **Track 1** to **Track 16**, or **Off**. With **Sidechain**, another track opens the gate, also while that track is muted. It listens before that track's fader, **MUTE**, **SOLO** and effects. Its usual value is **Off**. A preset keeps **Range** and never changes **Sidechain**.

On **Insert**, the gate works in the order of its place in **FX 1** to **FX 8**. A delay or reverb on **Insert** in a later place processes the gated sound per track. On **Master**, it stands in its place in the chain of Master effects. A gate in a four-track strip works on those four tracks together.

A track that is turned down may no longer open its gate; lower **Threshold** with it. A sound that begins slowly, such as a pad, loses its beginning in the gate; a lower **Threshold** helps. If you press **Play** while a note still rings, its gate is already open, so the first note begins without **Attack**. You hear that only with a long **Attack**.

The six settings and **On** go into automation notes. **Threshold**, **Attack**, **Hold**, **Release** and **Range** slide with **Glide**. **Sidechain** and **On** change on the step.

![**The Black** (Gate) from 0.1.0-test.71, cropped to just the pedal, while the song plays. It is wider, a black pedal with a window of two doors standing open and green light showing between them. It shows FX 1 Gate, On lit green, Threshold -18 dB, Attack 1 ms, Hold 20 ms, Release 50 ms, Range -24 dB, Sidechain Track 2, and a cross at the right to take it out.](../images/pedal-gate.png)

## Use the Tremolo

**Milkshake** (Tremolo) makes a track or the whole song louder and quieter in an even wave, from a soft swing to a hard chop. In the list of effects it is **Tremolo**. It is loud on the beat. With **Reverse** on, it is loud where the first note of each wave begins, in both directions. **Dolphin Jumper** (Pumper) is down on the beat and comes back. The pedal is a small diner at night. Its neon tube is lit while the effect is on, and glows with the wave while the song plays. With **Steps** on, the screen shows the rhythm as neon bars. With **Steps** off, it shows how loud each side is, as **Depth**, **Shape** and **Stereo** make them. On **Insert**, each track goes through it by itself. On **Send**, copies of all tracks go through one together. In a four-track strip, the four tracks go through it together. On **Master**, the whole song goes through one. On **Insert**, an effect in a later place processes it in order; a delay or reverb on **Send** gets a copy after it, so an echo of it does not sway again.

To use it, press the plus of an empty effect place in the **Mixer**, choose **Tremolo**, and drag the **Tremolo** box of each track that should go through it. The amount is how much of the track goes through the effect: at 100% all of it does, at 50% half does, and at 0% none does. On **Master**, there is no send box.

The pedal has **On** and these settings. A new one starts at Speed 2 steps with **Sync** on, Depth 60%, Shape 0% and Stereo 30%.

- **Speed** sets how long one wave is. With **Sync** on it is from 1 to 16 steps, and four steps are one beat. With **Sync** off it is how many waves there are in a second, from 0.5 to 20 Hz. Both values stay when you switch **Sync**. Its usual value is 2 steps, or 5 Hz without **Sync**.
- **Depth** sets how far the sound goes down between the waves, from 0 to 100%. At 0% nothing changes, and at 100% there is silence between the waves. Its usual value is 60%.
- **Shape** sets how the wave moves, from 0 to 100%. At 0% it swings softly, and at 100% it is chopped into loud and quiet. Its usual value is 0%.
- **Stereo** sets how much later the right side comes, from 0 to 100%. At 0% both sides move together, and at 100% one side is loud when the other is quiet. Its usual value is 30%.

It also works while the song stands still, so you can play through it. A key played within 0.2 s of the last sound, or while something still rings, can begin quiet. That is how a tremolo works. With a hard **Shape** and **Stereo** above 50%, it cuts off the beginning of a note on the right side.

The settings, **Sync** and **On** go into automation notes. The effect's **On** works as on every effect: off, it takes nothing in and its settings and sends stay; a click on the dial does the same on the pedal.

### Draw a rhythm

1. On **Milkshake** (Tremolo), turn on **Steps**.
2. Click the oval screen to open **16-step Rhythm**.
3. Choose **4**, **8**, **12**, or **16** under **Length**.
4. Drag across the bars to paint levels from 0% to 100%. Right-click a bar for 0%. Double-click it for 100%.
5. Press **Play**. The mint marker follows the current step.

At 0%, the sound dips by the full **Depth**. At 100%, it passes unchanged. For a quick fill, choose **All 100%**, **Alternating**, or **Clear**. For a complete preset, try **Trance gate** or **Ping-pong chop**. Automation notes can switch **Steps** on or off. The length and levels stay with the song.

![Milkshake (Tremolo) with Steps on and pink bars in the oval screen.](../images/pedal-tremolo.png)

![Milkshake (Tremolo) with all 16 steps visible and the mint playhead on step 6.](../images/tremolo-view.png)

## Use the Pumper

**Dolphin Jumper** (Pumper) makes tracks quieter and louder again in time with the song, as if a kick pushed them away. In the list of effects it is **Pumper**. With **Reverse** on, it runs backwards too, so its lowest point is where the note on the beat begins. The pedal is a car stereo with nine keys, one dial, one pad and the key **View** below the dial. The pedal shows **Dolphin Jumper** on its screen and has no FX number on it. The short name beside the sends, the place in the row above the pedals, tooltips and a screen reader still name its place and kind, such as **FX 5** over **Dolphin Jumper** (Pumper).

### Add a Pumper

1. Open the **Mixer** and press the plus of an empty effect place.
2. Choose **Pumper**.
3. Drag the **FX** box of each track that should be dipped. The amount is how much of the track goes through **Dolphin Jumper** (Pumper): at 100% all of the track is dipped, and at 0% none of it is.
4. Press **Play**. With **Sidechain** off, it works only while the song plays: without playing, keys, taps, **Step** and **Hold to hear** do not dip. With **Sidechain** on, each note of the chosen track starts one dip, also while the track is muted and also when you play a key on that track while the song stands still. When you press **Stop**, the sound comes back within 0.15 seconds; if it was holding a note down, its tail comes back for a moment, like a soft note. WAV and MP3 exports include it, because they play the song.

The pedal has the key **View** where **On** was, and a **Sync** switch, besides its nine settings. A click on the dial switches the effect on and off. While the effect is on, the dial stands out and its ring is lit. While it is off, the dial is pushed in, its ring is dark, and dragging it does nothing. Press one of the nine keys to choose a setting, and drag the dial in a straight line to change it: up or right for more, down or left for less. No turn around the dial is needed. To bring back the start value of a setting, double-click its key or its number at the top right. For **Sidechain** and **Bass only**, that start value is **Off**. A double-click on the dial does not do that any more. Press Escape while you drag to bring back the value and the mark from before the press. On the pad, up and down change the value by one small step, and left and right choose the setting before or after. Hold up or down to go on. The lit key shows the setting that the dial changes.

A new **Dolphin Jumper** (Pumper) starts with the pump view. It shows one round of the pumping: the line says how much sound gets through, the two small triangles mark the beat, and your sound is bright where you hear it and faint where the pumping takes it away. While the song plays, a small box rides on the line. Turn **Shift** and the dip moves away from the beat, so a note that it hid can be heard. **View** goes through three pictures: the pump view, a spectrum, and the frogs. Then it begins again. RibBit remembers your choice for all **Dolphin Jumper** (Pumper) pedals on this computer. In the spectrum view, bars show the sound that comes out of the pedal, with low tones at the left and high tones at the right. A bar jumps up with each sound and falls. With **Bass only**, just the bars at the left go down with the dip. A dot on a bar floats for a moment, so that you can see how high it was. The loudest sound of the last few seconds fills the height. When the computer is set to show less movement, there are no dots. In the frogs view, frogs jump while the song plays, and the bars beside them show how much of the sound comes through; they rest when the computer is set to show less movement. After **Stop**, the screen keeps the picture it had, and **Play** goes on from there. While the effect is off, its screen shows only its name, dimmed.

At the right of the screen stand the chosen track below a small drum, and the frequency below a small curve. The drum flashes with each note of the track in **Sidechain**. Click the drum or the track to choose **Sidechain**. Click the curve or the frequency to choose **Bass only**. A double-click on either switches its setting off. The value of the setting that you have chosen stands above them, such as **Depth 70%**.

While the song plays, the blue rings of the pedal glow with its beat. In songs with more than 180 beats a minute, or when the computer is set to show less movement, they shine evenly.

The nine settings are:

- **Depth** sets how far the sound goes down. At 0% it changes nothing, and at 100% there is silence. Its usual value is 70%.
- **Speed** sets the time from one dip to the next. With **Sync** on it is from ¼ to 16 steps. The parts of a step are ⅓ and ⅔ for triplets, and ¾ and 1½ for dotted times. Four steps are one beat, and with shuffle the parts of a step share its time. With **Sync** off it is from 0.5 to 10 Hz. Its usual value is 4 steps, or 2 Hz without **Sync**. With a **Sidechain**, **Speed** says how long a dip takes.
- **Attack** sets how long the sound takes to go down, as a percent of the time from one dip to the next. Its usual value is 2%. Without **Shift**, it is all the way down exactly on the beat. With a **Sidechain**, it begins to go down with the note.
- **Hold** sets how long the sound stays down, as a percent of that time. Its usual value is 0%, from 0 to 50%.
- **Release** sets how long the sound takes to come back, as a percent of that time. Its usual value is 60%, from 0 to 100%.
- **Shape** sets how the sound comes back. At 0% most of it comes back early, at 50% it comes back evenly, and at 100% most of it comes back late. Its usual value is 50%.
- **Shift** moves each dip against the beat, or against the note in a **Sidechain**, as a percent of the time from one dip to the next. Below 0% the dip comes earlier, and above 0% it comes later. Its usual value is 0%, from -50% to +50%.
- **Sidechain** chooses the track whose notes start the dips, from **Track 1** to **Track 16**, or **Off**. Its usual value is **Off**. Each note on that track starts one dip, also when the track is muted, and also when you play it by hand while the song stands still. With **Off**, the beat starts the dips. A preset never changes **Sidechain**.
- **Bass only** (called **Bass** on the key) goes from **Off** to a frequency from 60 to 500 Hz. Off, all of the sound goes down. At a frequency, only the tones below it go down in each dip, so a bass makes room for a kick and still keeps its bright tones. Its usual value is **Off**. A preset includes **Bass only** and any curve of your own.

**Sync** makes **Speed** follow the tempo, in steps. Off, **Speed** is in hertz. Both values stay when you switch it. The effect's **On** works as on every effect: off, it takes nothing in and its settings and sends stay; a click on the dial does the same on the pedal.

The nine settings, the **Sync** switch and **On** also go into automation notes. In a note, **Depth**, **Attack**, **Hold**, **Release**, **Shape** and **Shift** slide with **Glide**. **Speed** in steps changes on the step, because a sliding time would bend the sound. **Sidechain** and **Bass only** also change on the step, without **Glide**. Switch **Sync** in the note to choose which **Speed** counts. Both values stay in the note, and the list says "only with Sync on" or "only with Sync off". The **View** key is not in a note. The **On** switch changes on the step, and a click on the dial also switches the effect.

### Draw a dip

1. Click the dot-matrix screen of **Dolphin Jumper** (Pumper) to open **Own Curve**.
2. Start with **Smooth**, **Tight**, or **Double**.
3. Drag a point sideways to change the timing. Drag it down for a deeper dip.
4. Double-click the line to add a point. The curve holds up to eight points.
5. To remove a point, right-click it. Both endpoints stay in place.

Choose **Use sliders** to leave the curve. Moving **Attack**, **Hold**, **Release**, or **Shape** also returns to the sliders. Automation notes cannot change the points. A song or preset with your own curve needs [version 32](version-notes.md#file-versions).

![Dolphin Jumper (Pumper) with the pump view on its blue dot-matrix screen.](../images/pedal-pumper.png)

![Dolphin Jumper (Pumper) with Double selected and six points in Own Curve.](../images/pumper-view.png)


![The **Dolphin Jumper** (Pumper) pedal from 0.1.0-test.71 after one click on View, cropped to just the pedal, while the song plays and the effect is on. The screen shows the spectrum of the sound that comes out of the pedal, as bars from low tones at the left to high tones at the right, with brighter dots floating above some bars. The dial stands out with its ring lit, View is lit blue, Depth is lit, and the keys are Depth, Speed, Attack, Hold, Release, Shape, Shift, Sidechain and Bass, with Sync at the right. At the right of the screen are the small drum above Track 2 and the small curve above 120 Hz.](../images/pedal-pumper-spectrum.png)
![The **Dolphin Jumper** (Pumper) pedal from 0.1.0-test.71 after a second click on View, cropped to just the pedal, while the song plays and the effect is on. The screen shows the frogs instead of the spectrum, with the bars beside them showing how much sound comes through. The dial stands out with its ring lit, View is lit blue, Depth is lit, and the keys are Depth, Speed, Attack, Hold, Release, Shape, Shift, Sidechain and Bass, with Sync at the right. At the right of the screen are the small drum above Track 2 and the small curve above 120 Hz.](../images/pedal-pumper-frogs.png)

![The **Dolphin Jumper** (Pumper) pedal from 0.1.0-test.71, cropped to just the pedal, while the song plays and the effect is off. The dial is pushed in with a dark ring, the key says View, and the screen shows only the dimmed name Dolphin Jumper. Depth 70%, Track 2, 120 Hz and the keys stay, with Sync lit.](../images/pedal-pumper-off.png)

### Try two Pumper settings

1. **Make a bass or pad dip on every beat.** Put **Dolphin Jumper** (Pumper) in an empty effect place and send only the bass or pad track to it at 100%, leaving the kick out. Set **Depth** to 70%, **Sync** on, **Speed** 4 steps, **Attack** 2%, **Hold** 0%, **Release** 60%, **Shape** 50% and **Shift** 0%. Press **Play**. The track dips on each beat and swells back. Lower **Depth** for a gentler dip, or raise **Release** for a longer swell.
2. **Make a slow pulse on a pad.** Set **Sync** on, **Speed** 8 steps, **Depth** 40%, **Attack** 15%, **Hold** 5%, **Release** 80%, **Shape** 35% and **Shift** 0%. Press **Play**. The sound eases down and comes back over two beats. To make the dip arrive early before each beat, set **Shift** to -20%. To make it arrive late, set **Shift** to 20%.
3. **Let a kick start the dips.** Send your bass through **Dolphin Jumper** (Pumper) and choose the track of your kick with **Sidechain**. Each note of the kick starts one dip, also when the kick is muted. To keep the bass bright tones above the dip, choose **Bass only** and set it below 120 Hz.

While an automation note is armed, each track's **Volume**, **MUTE** and **SOLO**, each four-track strip's **Volume**, **MUTE** and **SOLO**, each track's **FX** send boxes, **Master** volume, the eight places on **Master**, the eight places of each four-track strip, and the sliders, **On** switches and choices of the effects go into the note. With **Instrument Track Lock Mode** on, a change to the volume, **MUTE**, **SOLO** or an effect of the pattern's own four tracks goes along when the pattern stands in another row. It then counts for the four tracks of that row. To put a send or an effect setting into a note, arm the note first and move the control in the **Mixer**, or on a pedal or box in the **Master** rack; a selected note changes only the controls and sends it already holds. To put a setting of an EQ band into a note, arm the note and move its **Type**, **Freq**, **Gain**, **Q**, **Slope** or **Shift** slider, or a point in its spectrum. **Band** only chooses which band the pedal shows, so it does not go into a note. To put the kind of any band into a note, arm the note and choose **Type**. If a selected note changes a band that the pedal does not show, **Edit** has a purple edge, and a right click on **Edit** takes those changes out of the note. To put a **Dolphin Jumper** (Pumper) setting into a note, arm the note and move one of its nine settings, its **Sync** switch or its **On** switch. To put a **Milkshake** (Tremolo) setting into a note, arm the note and move its **Speed**, **Depth**, **Shape** or **Stereo**, its **Sync** switch or its **On** switch. To put **Mix** or **Sidechain** of **Shark Bite** (Compressor) into a note, arm the note and move its **Mix** or **Sidechain** slider. To put row **Mix** of a four-track strip or **Master** effect into a note, arm the note and move the **Mix** box in the row above the shelf. To put a **Wizard** (Distortion) setting into a note, arm the note and move one of its eight sliders, **Roll**/**Shoot**, **Sync** or **On**. The settings of **8-Bit Hero** (Crusher), **Deep Ocean** (Reverb), **The Black** (Gate), **Grand Touring** (Amp) and **Hot Toad** (Filter) go into notes in the same way; see [Automation](automation.md). Adding, removing or moving an effect is refused while armed, and RibBit says why. Arm still works while the **Mixer** is open. **Playback Volume** at the top right is only for listening and never goes into a note.

Nobody has listened to **Deep Ocean** (Reverb), **Hot Toad** (Filter), **Voodoo FX 3000** (EQ), **Shark Bite** (Compressor), **Dolphin Jumper** (Pumper), **Hot Rod** (Tube drive), **Grand Touring** (Amp), **16-Bit Master** (Fuzz), **8-Bit Hero** (Crusher), **The Wizard** (Distortion), **The Black** (Gate), **Milkshake** (Tremolo) or **Chick** (Maximizer) by ear yet, or to effect changes sliding in an automation note; the tests and trials measured them. Nobody has tried the pedals, the effects on **Master**, two songs, or automation by hand on Windows, with a touch screen, a pen, a real USB stick or a real MIDI keyboard. Please tell us if something does not work as you expect.

## Use effects on four tracks

Keep a separate copy before you use FX 5 to FX 8 on a group. [Even automation alone changes the file format](saving.md#save-a-song).

Open **Mixer**, then **RACK**. Each group of four tracks has eight places above its fader. Press **+** in an empty place. You can choose any shared effect or **Chick** (Maximizer). The eight places on **Master** and the eight shared **SENDS** keep their existing limits.

The four tracks pass through their group effects in order after their individual inserts and before the group fader. A shared Send bypasses the group unless you route it there.

Press a used place in a four-track strip to show that rack and slide to its pedal or box, or press one of the buttons **1-4**, **5-8**, **9-12** or **13-16** at the left of the effects. A click on **1-4**, **5-8**, **9-12** or **13-16** above the columns at the top of the **Mixer** chooses that rack too. The strip whose effects are shown has a green frame. The effects work like those of **FX 1** to **FX 8**, including presets, large views and automation. All four tracks pass through FX 1 to FX 8 in order; there is no amount for a single track, because all four go through together. Unlike **FX 1** to **FX 8**, there is no routing choice here. The box beside the effect name is **Mix** for effects that have one, and a grey, disabled **Insert** for **Chick** (Maximizer), **Lily Echo** (Delay) and **Deep Ocean** (Reverb).

## Use Master effects

Above the **Master** volume fader are eight places for effects of the whole song, **Master 1** to **Master 8**. Every track, and everything that comes back from the eight effects, goes through them from Master 1 down to Master 8, before the **Master** volume and the limiter. A new song has a flat **Voodoo FX 3000** (EQ) on **Master 1**. It changes nothing until you move a band, and it shows you the spectrum of the whole song. You can take it out like any other effect. Above the fader of **Master**, each place stands beside its number, and the name of an effect that is off is dimmed.

Press the plus in one of the eight places and choose an effect. The same effects are there, and **Chick** (Maximizer) can stand there and in the places of a four-track strip, but not in **FX 1** to **FX 8**. On **Master**, the box beside the effect name is **Mix** for effects that have one; **Chick**, **Lily Echo** and **Deep Ocean** keep a grey, disabled **Insert** instead. Press a used place in the strip to show the **Master** rack and slide to its pedal or box, press the **Master** button at the left end of the effects row, or click **Master** above the columns at the top of the **Mixer** to show the rack. Their pedals and boxes stand in the **Master** rack, not after FX 8. All the large views open for them too: press the pedal of **Lily Echo** (Delay) or **Deep Ocean** (Reverb) on **Master**, or **Edit** on it, exactly as in **FX 1** to **FX 8**. The cross on the pedal or box takes the effect out.

The whole song goes through each of these effects once. The metronome does not go through them. WAV and MP3 exports include them, like playback. After a WAV or MP3 export finishes, its completion dialog shows the exported file's whole-song integrated loudness in **LUFS** and its sample peak in **dBFS**. Automation notes can change their settings; see [Automation](automation.md).

Each **Chick** (Maximizer) in a place on **Master** or on four tracks makes the whole song's playback 3 ms late, including the keys that you play. An exported file is not late.

## Use the Maximizer

**Chick** (Maximizer) makes the whole song as loud as other music, without crackling. In the list of effects it is **Maximizer**. It is only for the eight places on **Master** and the eight places of a four-track strip, never in **FX 1** to **FX 8**. Its place shows **Max**, and the pedal is the front of a red racing car. Its yellow gauge has a line for every 2 dB, and its needle shows how much of the peaks it holds back at this moment. The pedal is titled **Master 1 Maximizer** or **Tracks 1-4 FX 1 Maximizer**. It turns the song up with **Loudness** and holds back only the peaks that would get above **Ceiling**.

The pedal has **On** and three sliders. They start at Loudness +6.0 dB, Ceiling -1.0 dB and Release 150 ms.

- **Loudness** goes from 0 to +24 dB in steps of 0.5 dB. It is how much louder the song gets. Only the peaks that would get above **Ceiling** are held back.
- **Ceiling** goes from -12 to -1 dB in steps of 0.5 dB. It is how loud the highest peaks can get, as they are in an export.
- **Release** goes from 10 to 1000 ms. It is how long the Maximizer takes to let go after a peak. A short one is louder and rougher, a long one is calmer.

The three sliders and **On** go into automation notes.

Watch **LUFS (3s)** on **Chick** (Maximizer) for loudness over the last three seconds. The export dialog measures the whole file.

Press **Compare** to hear the bypassed signal at matched loudness. Compare resets on **Stop**, at the end of the song, or when you switch songs. Compare affects only live playback. Songs, presets, and exports ignore it.

![Chick (Maximizer) on Master 1 with a reading of -7.3 LUFS above Compare.](../images/pedal-maximizer.png)

## Set the master volume

The **Master** fader at the right end of the **Mixer** sets the volume of the whole song from 0 to 100%. It starts at 100%. A double click returns it to 100%. Drag it, drag up or down on its number box, use the mouse wheel over it, or click its number box and type a value. It is saved with the song, goes into exports, and can be changed by automation notes and **Undo**.

## Listen at another volume

**Playback Volume** at the top right is how loud you hear RibBit. It comes after the limiter and belongs to no song. It is not saved in a song, it is not in automation notes or exports, and **Undo** does not know it. RibBit remembers it for the next start. To listen more quietly while you work without changing the song or an export, use **Playback Volume**.

It runs from 0 to 100%, starts at 100%, and is a fader with a meter. The meter shows what you hear at the end, including **Metro** and the other song. A click alone moves nothing: a drag moves the fader from where it stands. The tooltip shows the number; there is no value box to type into. Turn the mouse wheel over it to change it by 1 for each notch, or use the arrow keys when it has the keyboard. Press Escape while you drag to bring back the value from before the press. A double click mutes it to 0%, and another double click brings back the volume from before. A drag, the wheel or a key to another volume forgets the volume from before. At 0%, turning further down changes nothing. Option-click, or Alt-click on Windows, is an ordinary click here. RibBit never starts muted.

## Mute and solo tracks

The angled frosted-glass **M** (mute) and **S** (solo) switches sit below the volume number on each track and four-track strip. Off, the letters glow cyan on dark glass. On, the glass glows indigo and the letters turn dark.

- **MUTE** silences the track, or all four tracks of a strip of four.
- **SOLO** silences tracks outside the soloed tracks and strips.
- **MUTE** wins over **SOLO**, on a track or on four tracks. A track on both is silent, and a track in a strip on **MUTE** is silent even if its track or strip is on **SOLO**. While any track or strip of four is on **SOLO**, you hear only tracks that are on **SOLO** or belong to a strip on **SOLO**, and that are not muted.
- Several tracks and strips of four can be on **SOLO** together. Each press is one undo step.
- While you hold a copy or the second corner in the **Note Grid**, **MUTE** and **SOLO** do nothing.

Every silent track has the same crossed-out loudspeaker sign in the **Note Grid** and in the **Mixer**, including tracks silenced because another track or strip is on **SOLO**, or because their strip of four is on **MUTE**. The whole row of a silent track fades to half its strength in the **Note Grid**, including its empty cells, notes, tails and stops. That happens with its own **MUTE**, the **MUTE** of its four tracks, and **SOLO** on another track or strip. While the song plays, the **Note Grid** and **Mixer** marks follow **MUTE** and **SOLO** as automation changes them; after **Stop** they show the song again. The selection, cursor and playhead keep their full strength. A tooltip and a screen reader say why the track is silent: it is muted, it is muted together with its four tracks, or another track or strip is on **SOLO**. A track that can be heard has no sign, also when its fader is at 0.

![A close-up of the Note Grid from 0.1.0-test.71 with track 14 muted. Its entire row, including empty cells and notes, fades to half strength, and a crossed-out loudspeaker stands under the track number. The other rows keep full strength, and empty cells are filled with no outline.](../images/silent-track.png)

**MUTE** and **SOLO** also silence taps, copies placed with a right click, keyboard keys, the **Step** buttons, **Hold to hear**, choosing a sound or waveform, and pitch previews from the mouse wheel. They do not change the notes. **MUTE**, **SOLO**, and the faders of tracks and of four tracks are saved with the song and can be undone. Sends follow the faders, **MUTE** and **SOLO** of the track and of its four tracks. Effects on **Insert** follow the track's fader, **MUTE** and **SOLO**, and come before the four-track effects and fader.

## What the Mixer does not change

**MUTE**, **SOLO**, and the faders of tracks and of four tracks do not change note tails or pattern chips. Sends and effects do not change them either. The limiter is always on in playback and export. It keeps the output below full scale, so a loud song does not clip. To listen more quietly without changing the song, use **Playback Volume**.

[Back to the RibBit manual](../manual.md)
