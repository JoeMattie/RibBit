# Tracks, sounds, and mixing

This page explains how tracks, instruments, and volumes relate. For the steps to mix, see [Mix tracks](mixing.md). For the steps to edit a sound, see [Choose and shape a sound](sounds.md).

## Tracks and instruments are separate

A track is a row in the **Note Grid**. Each pattern has 4 tracks, and the four rows of a column give 16 tracks. A track plays one note at a time.

An instrument is a sound with a number from 1 to 99. Any note on any track can use any instrument. You can put Kick on track 1, a bass on track 5, and the same lead on tracks 9 and 13. Two tracks can play the same instrument at once without cutting each other off. A new song starts with instrument 1 loaded with the starting sound.

Changing an instrument's sound changes every note that uses that instrument. To change only some notes, use **Copy** beside the instrument row to make a new instrument, choose the new instrument for the notes with **Set notes**, and edit that instrument.

## Instrument Track Lock Mode

**Instrument Track Lock Mode** is behind **Options**. It belongs to the song and is off in a new song. When it is on, the track alone decides which instrument its notes play: track 1 plays instrument 1, track 2 plays instrument 2, and so on up to track 16. A note or pattern that you move, copy, or paste onto another track plays the instrument of the track where it lands. A pattern that stands in several rows stays one pattern, and each row plays it with its own instrument. While an automation note is armed on the back of a pattern, a change to one of the pattern's own four tracks goes along when the pattern moves to another row.

Switching the mode on asks first and says how many notes will change their instruments. **Undo** brings back the instruments the notes had. Switching it off changes nothing you hear: each note gets the instrument of its track, and a pattern that stands in several rows stays in the topmost one while each other row gets a copy with a new number. While the mode is on, the instrument row shows the instrument of the cursor's track, the arrows and the instrument list go to the track of the instrument on the same step, and **Set notes** and **Copy** are off.

While the song plays, a switch of the mode counts from the next column, and so do Undo and Redo of a switch. When a column in which playback noticed the switch ends, every held note ends on all tracks, also a key that is held by hand. **Play** starts anew: it ends the notes of the song, and a key held by hand goes on until it is let go.

The mode is saved with the song. See [Options](controls.md#options) and [Old songs](song-window.md#old-songs) for the copy kept when the first save replaces a song after notes have lost their instruments.

## Three volume stages

The song's volume passes through these stages:

1. **Sound and oscillator volume and pan**. **Volume** under **ALL FOUR** belongs to the whole sound, and each oscillator has its own **Output** **Volume** and **Pan** in the Synth panel. These follow the instrument to every track that plays it.
2. **Track and four-track volume**. The **Mixer** fader of a track belongs to that track. It affects every instrument played on it. Each track also has **MUTE** and **SOLO**, and its fader shows the level of the sound after the fader, **MUTE** and **SOLO** as coloured blocks behind the white line. A muted or solo-silenced track shows no blocks. Behind tracks 4, 8, 12 and 16 is a strip for those four tracks together, with four places for effects of its own, then its own fader, meter, **MUTE** and **SOLO**. The four tracks go through these effects together, after the effects that work on each track, and then through this fader. It starts at 100%, and a double click returns it to 100%.
3. **Master volume**. This is the volume of the whole song, **Master** in the **Mixer**. It is saved with the song, goes into exports, and automation notes and **Undo** know it. Its fader also shows the level of the whole song before the limiter, and its top means that RibBit is about to limit the song.

Between the tracks and **Master** are **Sends and effects**, the effects of each four tracks, and then the effects of **Master**. Each track sends 0 to 100% to each of eight shared effects, **FX 1** to **FX 8**. **Hot Toad** (Filter), **Voodoo FX 3000** (EQ), **Shark Bite** (Compressor), **Dolphin Jumper** (Pumper), **Hot Rod** (Tube drive), **Grand Touring** (Amp), **16-Bit Master** (Fuzz), **The Black** (Gate) or **Milkshake** (Tremolo) works on whole tracks: its amount is how much of the track goes through it, from 0 to 100%. These work one after another from **FX 1** to **FX 8**, and **Lily Echo** (Delay) and **Deep Ocean** (Reverb) come after them. In **FX 1** to **FX 8**, **Lily Echo** (Delay) and **Deep Ocean** (Reverb) can also go to **Master** or into another reverb or delay; the first stays heard and the second adds to it. **Shark Bite** (Compressor) has **Mix** and **Sidechain**; only the chosen track decides how much gets quieter, also when it is muted. **Dolphin Jumper** (Pumper) can start each dip from the notes of a track with **Sidechain**, and can dip only the tones below a frequency with **Bass only**. An automation note can change **Mix** and **Sidechain** of **Shark Bite** (Compressor). Each four tracks have four places of their own for effects, after the effects that work on each track and before the volume of those four tracks. What a track sends to **FX 1** to **FX 8** does not go through the effects of its four tracks. The volume of each four tracks comes after those effects, so their echoes and reverb get quieter with them. The last echoes and reverb come back before **Master** volume. The whole song then goes through the eight places on **Master**, **Master 1** to **Master 8**, from the top one down. See [Use the effects](mixing.md#use-the-effects), [Use effects on four tracks](mixing.md#use-effects-on-four-tracks) and [Use Master effects](mixing.md#use-master-effects).

When you select an automation note, the **Mixer** and the **Edit** panel show the values that the note sets. Those controls have a purple edge and stand at the value of the note. Turning one changes the note, and right-clicking it takes the control out of the note. The song's own settings stay as they are until playback reaches the note.

After the limiter, **Playback Volume** in the upper control row changes only how loud you hear RibBit. It belongs to no song and is not in automation, exports or **Undo**. RibBit remembers it.

An export follows stages 1 to 3, the sends and effects, the effects of four tracks together, and the effects on **Master**, including the volume and pan of each oscillator and of the whole sound, the faders, **MUTE** and **SOLO** of tracks and of four tracks together, sends, **Lily Echo** (Delay), **Deep Ocean** (Reverb), **Hot Toad** (Filter), **Voodoo FX 3000** (EQ), **Shark Bite** (Compressor), **Dolphin Jumper** (Pumper), **Hot Rod** (Tube drive), **Grand Touring** (Amp), **16-Bit Master** (Fuzz), **The Black** (Gate), **Milkshake** (Tremolo), **Chick** (Maximizer) and master volume. It does not know **Playback Volume**. It waits up to 10 seconds for the last echo and reverb. An exported file has no delay from **Chick** (Maximizer). To listen more quietly while you work without changing the exported file, use **Playback Volume**.

## Velocity and volume

**Velocity** belongs to a note. It sets how loud that note starts, from 1 to 127. A MIDI key sets its note's velocity from how hard you hit the key. Velocity also changes the height of a note in the **Note Grid**, so you can see the difference between loud and soft notes.

Volume belongs to a sound, a track, or the song, not to a note. **Playback Volume** changes only what you hear. Changing a volume changes the loudness after the note starts. **MUTE** and **SOLO** change only what you hear. They do not remove notes or change tails and pattern chips.

## MUTE, SOLO, and silence

**MUTE** silences its track. The **MUTE** and **SOLO** of a strip of four tracks act on all four together: its **MUTE** silences them, and its **SOLO** keeps them heard while silencing every track outside them. While any track or four-track strip is on **SOLO**, only tracks that are on **SOLO**, or belong to a strip on **SOLO**, and are not muted can be heard. **MUTE** wins over **SOLO**, on a track or on four tracks. A muted track is silent even when it is also on **SOLO**. Tracks that are silent are marked with a crossed-out loudspeaker sign in the **Note Grid** and in the **Mixer**. In the **Note Grid**, the whole row of a silent track fades to half its strength. While the song plays, these marks follow **MUTE** and **SOLO** as automation changes them, and after **Stop** they show the song again. A track with no sign is not silenced by **MUTE** or **SOLO**, even when its fader is at 0.

Tracks keep playing while muted, so a track returns in time when you unmute it. Track and four-track volume changes fade in and out without clicks. Sends and echoes follow **MUTE**, **SOLO** and the fader of the track and of its four tracks.

## Limiter

The master output always goes through a limiter in playback and export. It keeps peaks below full scale and turns down a loud mix instead of clipping it. There is no limiter button. A loud song does not show an error.

## Note tails and chips

Pattern chips show the colours of notes and instruments, and they and note tails show the sound as it comes from the pattern and the sound's envelope, **Length**, tempo, shuffle, **Arp**, its pitches, and **Speed**. Another instrument on a note changes its chip at once. The tails do not change with velocity, instrument volume, track volume, master volume, **Playback Volume**, **MUTE**, **SOLO**, filter, or LFO. The instrument colours in a chip follow the chosen skin. See [Notes, stops, and tails](notes-and-sound.md#tails-and-pattern-colours).

[Back to the RibBit manual](../manual.md)
