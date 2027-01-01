# Notes, stops, and tails

This page explains what a note holds, how a note ends, and what the **Note Grid** draws. For the steps to enter or edit notes, see [Write and edit notes](write-notes.md).

![A close-up of the Note Grid from 0.1.0-test.71: the first 16 steps across all 16 tracks, with solid black lines after tracks 4, 8, and 12. Notes and stops look like small raised keys. Empty cells are filled with a shade of the theme and have no outline. A plain note has a glass top: a soft white light lies over its upper half, below the name, and ends in a gentle curve, with a little back at the lower edge. The notes on track 15 are arp notes of an instrument with Arp on, so their keys are polished metal in the colour of the instrument, with lights for the pitches and a tiny line of intervals under each name. Notes are filled by pitch, bordered by instrument, and stand higher for louder velocities. A tail behind each note shows how long it rings and how it fades. Stops are grey and have no glass light. One plain green outline surrounds the selected slot.](../images/grid-close-up.png)

## What a note stores

A note stores five values. An arp note also stores a chord of its own.

| Value | Range and default | Meaning |
| --- | --- | --- |
| Pitch | C-0 to C-7. A new note gets the pitch of the key you press. | The note's height and fill colour. |
| Instrument | 1 to 99. A new note gets the current instrument. | The sound that plays the note. |
| Velocity | 1 to 127. A new note gets the **Velocity** slider value. | How loud the note starts. |
| [Offset](write-notes.md#delay-a-note) | 0 by default, up to 7/8 of a step. | How far into the step the note starts after **Shuffle**. |
| Glide | Off by default. | Whether the note slides from the note before it on the same track. |
| Arp chord | The note itself and up to four pitches from -84 to +84 semitones from it, or Off. Empty for a plain note. | The pitches that the arp note runs through, whatever the arpeggiator of its instrument says. The note itself always comes first. |

An arp note is still one note in one slot. It plays the note itself first and then its other pitches over and over for as long as it sounds, using the **Speed** of its instrument. With **Arp** on, keys held together write one arp note, and the lowest key is the note itself; see [Use the arpeggiator and arp notes](sounds.md#use-the-arpeggiator-and-arp-notes).

A slot holds only one item. A note, a stop, or a pattern break replaces what was in the slot. Empty slots, stops, and breaks are not notes, so **Set Notes** and transpose leave them alone.

## How a note is shown

The fill of a note shows its pitch. Low notes are darker than high notes. Neighbouring note names have different hues. A note's border shows its instrument. Each of the 99 instruments has a default colour of its own, and you can choose another for its number; see [Choose the colour of an instrument](sounds.md#choose-the-colour-of-an-instrument). The fill is only the fill: the glass top adds a white light over its upper half, below the name, ending in a gentle curve, with a little of it back at the lower edge. It is the same on a plain note; a stop has none. The height of a note shows its velocity: louder notes stand higher and softer notes lower.

When **Arp** is on for an instrument, the key of its notes is polished metal in the colour of the instrument. This replaces the plain shading of the key, also the shines at the lower corners of the face and the shading of the lip. When **Arp** is on, the lights in the metal show the pitches that play, from left to right. The higher a pitch is, the closer together they are. A note with a chord of its own has a tiny line with the intervals under its name: a dash is a pitch, and a dot is a semitone between two pitches, so major is dot dot dot dash dot dot dash. The name is 10.6 there instead of 11.5.

Empty cells are filled with the two shades of the theme and have no outline, as in the **Pattern Grid**. The selected slot uses the skin’s active colour when the Note Grid has focus and its outline colour otherwise. The cursor slot and the selection also have a frame: a selection outline stays white while you drag or extend a **Select** box and turns green (the active colour) when you release or confirm it. A red outline follows the eraser across gaps and previews copy landings. When **Backspace** or **Delete** erases something, the frame turns red for a moment and then fades back to the selection colour; see [Erase](copy-notes.md#erase).

On a silent track, the whole row fades to half its strength, including its empty cells, notes, tails and stops. The selection, cursor and playhead keep their full strength. While the song plays, these marks follow **MUTE** and **SOLO** as automation changes them, and after **Stop** they show the song again. See [Mute and solo tracks](mixing.md#mute-and-solo-tracks).

Because some instrument colours look alike or are hard to tell apart with colour vision differences, click a note to see its instrument number in the instrument row. The **Tap instr.** switch controls whether that click changes the current instrument.

## How long a note rings

At **0** offset, a note starts on the grid. A delayed note starts later in the same step. It keeps ringing until the first of these events on the same track:

- The next note.
- A stop.
- The end of the sound, if its envelope fades to silence.
- The end of the sound's **Length** time, if **Length** is on.
- The end of the pattern, after which it can carry into the next column.

An arpeggio that plays one pitch after the other runs for as long as its note would, until the next note, a stop, or the end of the pattern. Each pitch inside it starts with its own envelope and **Length**, and the pitch before rings out with its **Release**. A short **Decay** or **Length** ends only that pitch. In a song from before test 58, an arpeggio with **Sustain** at 0 or a short **Length** used to go quiet by itself; now it plays on until the next note or a stop.

Tracks are independent. A note on another track does not stop it.

There are no hold marks. A stop ends a note and starts the sound's **Release** fade. If nothing ends the note earlier, it rings until its sound fades out or its **Length** ends. Cutting, clearing, or undoing a note while it sounds lets the current sound ring until the next note, stop, or **Length** end.

### Length and Release

Each sound has a **Length** control under **Envelope**. **Length** is off by default. When it is on, each note of that sound ends by itself after the set time, in milliseconds or in steps when **Length sync** is on. A stop still ends the note earlier. The next note also ends it, unless the next note is a glide note on a still-held sound. A **Release** fade can continue after the note ends.

A long **Release** can stay audible for a moment after a stop or the next note. The tail in the **Note Grid** may end before you stop hearing the sound.

### Glide notes

A glide note does not end the note before it. Instead, the sounding note slides to the new pitch over the **Glide** time of the sound that is already playing. The sound keeps its own instrument, even if the glide note names another instrument. The glide note's **Length** time starts again.

A glide note with nothing sounding before it plays as a normal note with its own instrument. A stop, an earlier **Length** end, or a sound that has already ended leaves nothing to glide from.

## Tails and pattern colours

Each note has a tail that runs behind it for as long as the note rings. The tail has the fill colour of the note. Its strength matches how loud the note is at that moment: it grows during **Attack**, fades during **Decay**, stays at **Sustain**, and falls after release. The next note, a stop, a pattern break, or the end of the pattern cuts the tail off. Stops are always grey.

The tails update while you turn **Attack**, **Decay**, **Sustain**, **Release**, **Length**, **Tempo**, or **Shuffle %**, including during playback. The tail of an arpeggio goes to the next note, the stop, or the end of the pattern, because the arpeggio runs until then. With **Length** off, **Release** does not change a tail because the release only starts at a stop or the next note. Velocity, **Volume**, the filter, the LFO, track faders, **MUTE**, and **SOLO** do not change the tail. Tails are not saved and are not undo steps.

Each pattern chip in the **Pattern Grid** shows the colours of its notes above and the colours of its instruments below. Each note puts two colours into the chip. The places without notes take the colours of the notes only, and the instrument colours reach at most 30 percent of the way into the chip. A pattern without notes is grey. As more slots are filled, the chip becomes brighter. A note fills its own slot and the following slots where it still rings at 10 percent of its full loudness or more. A short drum hit fills one slot, and a long note can fill a whole pattern. Stops fill nothing. A pattern gets its full colours from 26 filled slots on.

A pattern with arp notes has a chip of metal. The more of its filled slots belong to arp notes, or to notes of an instrument with **Arp** on, the stronger the metal is. Shine and border cover the whole chip evenly. The higher the chords are on average, the closer together the lights are. The metal lies over the colours, and the number lies over the metal.

A pattern with automation notes is of clear glass. A little glass shows with one automation note, and all of it with 16 or more. The colours of its notes show through, and a pattern without automation notes looks as before.

![The Pattern Grid from 0.1.0-test.71, showing columns 1 to 18 and part of the next column. The row labels 1-4, 5-8, 9-12 and 13-16 are clipped at the left. The chips show the colours of notes and instruments. Pattern 03 in the bottom row of column 5 is chosen with a green frame and has a chip of clear glass because it has automation notes; the colours of its notes show through and the number 03 lies over the glass.](../images/pattern-grid.png)

With another skin, the default colours of the instruments change in the chips too, and chosen colours stay. Changes to notes, pitch and instrument update the chips at once. While you drag notes, the chip waits until you release. **Tempo**, **Shuffle %**, the colours of the instruments, **Arp**, **Pitch 1** to **Pitch 4**, **Speed**, and the sound's **Attack**, **Decay**, **Sustain**, **Release**, and **Length** update the chips about 0.15 seconds after you stop turning. Then the chips change one after the other, those in view first and from left to right, so the playhead goes on. Velocity, **MUTE**, and **SOLO** do not change a chip. With **Instrument Track Lock Mode** on, a pattern that stands in several rows shows the note lengths and the instrument colours of its topmost row in all its small pictures; what you hear is right, and so is the Note Grid.

In a picture of a whole song, every chip keeps the shape it has in the **Pattern Grid**, and only its size changes. What the song does not fill is plain black, and the song stays in the middle. Small chips have the shine of the metal, but not its border. A chip of clear glass and its colours show there too, in the gallery and on the cover of an MP3.

## Audio previews

Pressing a note in the **Note Grid** plays it if **Hear tap** is on. It sounds for as long as you hold the slot, or until its **Length** ends. With **Hear tap** off, tapping a note is silent. While the song plays, the tap sounds beside the song and does not take notes away from it. A muted track silences taps on that track, and **SOLO** on another track also silences them unless this track is also on **SOLO**.

Pressing a key on the piano or **Keytar** rows or a MIDI keyboard does more. It plays on the track of the cursor, or on its own track when several keys are held, and it can end a note of the song on that track until the song's next note or stop.

**Step** plays the notes on the step it moves to when **Hear step** is on and the song is stopped. Moving with **Step** during playback is silent.

[Back to the RibBit manual](../manual.md)
