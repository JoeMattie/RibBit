---
type: how-to
title: Play notes with the keyboard
tags: [keyboard, pads]
---

# Play notes with the keyboard

The keyboard at the bottom right plays the current instrument and, with **Write** on, writes notes into the **Note Grid**. This page covers the piano, **Pads**, the **Keytar** rows, computer keys, MIDI keys, **Write**, and chords. To record notes while the song plays, see [Record notes while the song plays](recording.md). For connecting a MIDI keyboard and choosing the audio device, see [Set up sound and MIDI keyboards](sound-and-midi.md).

## Play and write with Write

Shared **WRITE** sits beside **Follow** in the top row. Solid red writes notes in Piano or control changes in Automation. An unlit pencil outline means you can play without changing the song. A new song starts with **WRITE** on; opening a song, reopening it at launch, or recovering it turns **WRITE** off so you can play along safely (after opening a saved song, choosing **New** also leaves **WRITE** off). Changing the selection, switching grids, or stopping playback keeps **WRITE** as you set it.

- With **Write** on, pressing a key writes a note at the cursor in the **Note Grid** and plays it.
- With **Write** off, pressing a key plays it and changes no note.
- Switching **Write** lets go of nothing. A key held before you switch it on is not written, and a held key keeps its track. New keys follow the new setting.
- Pressing a key whose instrument number has no sound does nothing, with **Write** on or off, and RibBit says "Choose a sound first."
- To write notes on the steps where you hear them while the song plays, see [Record notes while the song plays](recording.md).

A key on the screen takes over the track of the cursor until the song's next note or stop on that track. It can cut short a note of the song that is already sounding on that track. While you hold a key, its note plays for as long as you hold it, or until its sound's **Length** ends.

## Use the piano

The Piano overview shows standard black key positions for **C Major** and **Off**. Other scales keep their layouts.

The playing panel has four equal columns, giving wider room for preset names. **Set Notes**, **Pads**, **Computer Keys**, and **Keytar** stack in its rightmost column. The keyboard icon keeps the accessible name **Computer Keys**.

The piano is shown by default. Click a white or black key to play it. The **Octave** buttons move the visible keys by one octave. [Instrument Edit](sounds.md#choose-a-sound) and Piano share this range. Change it in either view.

1. Turn off **Keytar** and **Pads**.
2. Choose **Root** beside the keyboard overview.
3. Open **Scale or chord** and choose a scale. Play the white keys to stay in the scale. Use the black keys for the missing pitches.

For example, choose **C** and **Hungarian Minor**. Between E♭ and F♯, the two black keys play E and F. Choose **Off** for the standard piano layout. Only Keytar has a **Scale only** switch.

![RibBit 0.1.87 main window with Piano in C Major, the four-column playing panel at lower left, and WRITE beside Follow in the top row.](../images/main-window.png)

With **Computer Keys** on in the rightmost column of the playing panel, the computer keyboard plays the on-screen piano on the lowest two rows of letters, as the **Keytar** rows do. Letters appear on the keys that the computer keys play. The letters follow the same sequence of pitches from the first C in view, even when the key colours change. With the standard layout, they play these keys.

- Z, X, C, V, B, N, M, comma, period, and slash play the white keys from the first C in view.
- S, D, G, H, J, L, and semicolon play the black keys between them.
- A, F, and K play nothing.
- The key at the place of `[` moves down an octave, and the key at the place of `]` moves up an octave. They still do this while **Computer Keys** is off.
- Only the place of a key counts, so the layout works on a different keyboard language. The letters on the piano show what stands there. On a German keyboard, Ü and + change the octave. The number pad plays nothing.
- With Shift, Ctrl, Alt, or Cmd held, the computer keys play nothing, so shortcuts keep working. After a shortcut such as Ctrl+Z, a letter that is still held does nothing until you let go and press it again.

**Computer Keys** is off at first. The app remembers it.

## Play and save a pad setup

Keep a separate copy before you save custom assignments. Test 76 and earlier cannot open the new file.

1. Turn off **Write** to try sounds without changing notes.
2. Choose **Pads** in the rightmost column of the playing panel, below **Set Notes**. Pads 1 to 8 fill the bottom row. Pads 9 to 16 fill the top row.
3. With **Instrument Track Lock Mode** off, right-click a pad. Choose an instrument from the song. Several pads can use the same instrument. See [Set in Instrument Edit](sounds.md#choose-a-sound) to change just the original pad. Use **Undo** or **Redo** to change an assignment back.
4. Play a pad. Each pad plays middle C (MIDI pitch 60), regardless of scale or octave. The preset arrows now change the sound of the last pad you heard.
5. Save the song. Its assignments return when you reopen it. Choose **Pads** again to return to Piano and restore the piano instrument for the preset controls.

![Pads below the Note Grid. Pad 1 plays Kick and pad 2 plays Snare.](../images/pads.png)

With **Computer Keys** on, use `ZXCVBNM,` for the bottom row and `ASDFGHJK` for the top row. A MIDI keyboard uses notes 36 to 43 and 44 to 51 respectively.

With **Write** on and Track Lock off, pad chords start on the cursor row. [Check the recorded hits and stops](recording.md#record-pads). With [Track Lock](tracks-and-sounds.md#instrument-track-lock-mode) on, pad 1 uses track 1 and instrument 1, and so on through 16. Turn the lock off to restore the saved assignments.

## Use the Keytar rows

Choose **Keytar** at the bottom of the rightmost playing column, below **Computer Keys**. It replaces Piano or Pads. Turn both **Keytar** and **Pads** off to return to Piano.

When you switch **Keytar** through macOS Accessibility, the instrument strip and **Options** show the same state. The keyboard layout and the notes you play change together.

With **Scale only** off, each row has all 12 notes without a gap, so a chord keeps the same shape wherever you play it. A top key is 5 semitones above the bottom key to its left and 4 above the one to its right. Each key shows its note name. Every C has a gold circle. The dark keys in both rows are the same black with a thin grey edge.

Above the keys is a small overview of the whole keyboard from C-0 to C-7. It shows the bottom keys for each semitone and the top keys on the lines between them, with no gaps, light and dark keys, and a gold dot on every C. A green frame shows the keys in view. Keys outside the frame are less bright, and their dots stay gold. Drag on the overview to bring keys into view.

With **Computer Keys** on and **Scale only** off, Keytar uses these keys.

- Z, X, C, V, B, N, M, comma, period, and slash play the bottom row from the C on.
- A, S, D, F, G, H, J, K, L, and semicolon play the top row from the E on.
- The key at the place of `[` moves down an octave, and the key at the place of `]` moves up an octave, as on the piano.
- Z, A, and F play C, E, and G on a US keyboard layout.

With **Keytar** on and **Scale only** off, a MIDI keyboard plays the two rows, too. Its white keys play the bottom row, one semitone each. Its black keys play the top row, each 5 semitones above the white key to its left. Between B and C and between E and F there is no black key; those top notes are in the bottom row, 5 white keys to the right. The C with MIDI number 48 plays the first C in view, so the **Octave** buttons, `[` and `]`, move the MIDI keyboard with the screen. Keys that would lie below C-0 or above C-7 do nothing. Nobody has tried this with a real MIDI keyboard yet. If you have one, please tell us how it plays.

With **Keytar** on, a key that you hold stays green when you change the octave, as long as one of the two rows shows its note.

1. Turn on **Keytar**. Choose **Root** beside the keyboard overview. The root appears in bold on both rows.
2. Open **Scale or chord**. Choose one of the [62 scales by family](controls.md#keytar-scales-and-chords), **7**, **Maj7**, **Min7**, or **Off**. The chosen notes appear as light keys. **Off** lights every key.
3. To hide the other keys on both rows, turn on **Scale only**. Turn it off to restore both chromatic rows.

**Hungarian Minor** belongs to **Double harmonic**. Its notes are 0, 2, 3, 6, 7, 8, and 11 semitones above the root. Keytar starts in C Major and remembers your root and selection when you upgrade.

With **Scale only** on, computer keys and MIDI keys follow the visible rows. If you change the scale or octave while holding a key, its note sounds until you release it.

![Test 79 Keytar with C Major and Scale only selected. Both rows omit notes outside the scale.](../images/two-rows.png)

## Hold several keys and write chords

Keys held together sound together, with **Write** on or off. This works on the piano, the **Keytar** rows, the computer keys, and MIDI keys. On Windows, several fingers on a touch screen hold several keys at once. Nobody has tried this on a real touch screen yet, so please tell us how it goes. The mouse plays one key and counts as one held key. Live recording also writes chords: hold several keys while you record, and each one gets a row of its own, up to four; see [Record notes while the song plays](recording.md). Nobody has tried chords in **Follow**, or the arpeggiator, by hand on Windows, with a touch screen or with a real MIDI keyboard.

If **Arp** is on for the current instrument, keys that you hold together are one arp note on the track of the cursor. The lowest key is the note itself and comes first; up to four keys above it become its other pitches. With **Write** on, the chord is stored in that one note, which keeps the five lowest keys. [Use the arpeggiator and arp notes](sounds.md#use-the-arpeggiator-and-arp-notes) explains it. With **Arp** off, the rules below apply.

A track plays one note at a time, so each held key gets its own track. The first key sounds on the track of the cursor. Each further key takes the next track in the same pattern row that no key holds, wrapping to the first after the last. A row has 4 tracks, so 4 keys sound together. A fifth key is silent, does not stay down on the screen, and writes nothing. There is no message. A key that found all tracks held stays silent until it is pressed again, even if another key goes up meanwhile. A new key pressed after one of the 4 keys goes up begins the next chord at once.

On Windows, a long press with a finger or a pen is no right click any more. Use the buttons instead: **DELETE** for a pattern, **Change colour...** in the list of an instrument's number, and the × beside a control of an automation note.

A finger or the mouse that slides from key to key stays on its track. Letting go of a key ends only its note. Moving the cursor leaves held notes where they are, and the next key looks for a free track from the new cursor row, so more than 4 keys can sound after moving to another row. Each note gets the current instrument and velocity when its key goes down. **MUTE**, **SOLO**, and the track fader count for the note on its track.

A finger or the mouse that slides onto a key whose number has no instrument stays on the key it came from. That key sounds on and stays down until the finger goes up or slides to a key that can play.

### Write a chord

With **Write** on and **Arp** off for the instrument, keys held together write a chord on the step of the first key, in the pattern on screen at that moment.

- The chord puts up to 4 notes on the tracks of its pattern row, in pitch order. The lowest note goes on the track of the cursor, and the others go on the next tracks in that row.
- Keys added while another key is held join the same chord. Holding C and tapping E and then G puts all three in the chord.
- A second press of the same pitch does not write it twice.
- The chord replaces whatever is in its slots: a note, a stop, a glide note, or an **END** mark. When an **END** mark goes, the pattern gets longer up to the first **END** left on any track. Tracks that the chord does not need stay as they are.
- One chord is one undo step. Undo removes the chord and restores everything it replaced.
- The cursor stays on the lowest note while the keys are held. With **Auto step** on, the cursor moves one step when the last key goes up or the next chord begins.

When the keys go up, the selection becomes as tall as the chord that was played, on the tracks of its pattern row. With **Auto step** on, the selection is on the next step, so **Stop note** ends all notes of the chord. Without **Auto step**, the pitch buttons, **Copy**, **Cut**, and **Delete** work on the whole chord. **Stop note** while the keys are held works the same as after they go up. A larger manual selection is replaced to fit what the keys played. **Step** and **Break** after a chord use the track of its lowest note. A chord that goes round in its row, such as one on tracks 3, 4 and 1, selects all 4 tracks; **Stop note** and **Delete** then also replace what is on track 2, and **Undo** brings it back.

### What ends a chord

Moving the cursor, changing the selection, pressing in the **Note Grid**, **Clone**, **Select**, choosing another pattern, or changing a note, the playing order, a pattern, or an instrument ends the chord as it is. So do **Glide**, Paste, and the other edit buttons. The cursor does not move on after it. The next key begins a new chord at the cursor, even when older keys are still held.

These changes do not end the chord:

- The controls of the Synth panel, **Tempo**, **Shuffle %**, **Playback Volume**, a track fader in the **Mixer**, **MUTE**, and **SOLO**.
- A change of **Velocity**. **Velocity** changes the note at the cursor, or every selected note with **Vel. to all**, and the keys pressed afterward get that velocity.
- Undo and Redo of any of these changes. The chord goes on too. If Undo or Redo brings another column on screen, the chord always ends. While you hold a chord, **Velocity** follows Undo and Redo only when they change the note at the cursor.

Undo of notes written by the chord ends the chord and takes out what the keys wrote, or only the last part of it. The keys sound on, and the next key begins a new chord at the cursor. If other notes of the chord are left, the new one takes the place of the lowest, and one more Undo restores it.

**Stop note**, **Break**, and switching **Write** end the chord as if its keys went up. **Stop note** goes on all tracks that were selected when you pressed it.

### Write a melody without gaps

1. Turn on **Auto step** behind **Options**.
2. Play keys in quick succession. The next key can go down before the last key comes up.

When a held key goes up and a newer key went down at most 100 ms before that, and the newer key went down more than 50 ms after the press before it, the newer key becomes the next note. The chord ends without the newer key, and the newer key begins the next chord there with its own undo step. With **Auto step** on, the cursor moves one step between them. The newer note appears in the **Note Grid** once RibBit knows where it belongs, after about 0.13 seconds at most.

Keys that go down at most 50 ms after each other stay in one chord. Three keys that go down while three others go up make two chords with three notes each. With **Auto step** off, the newer note writes over the older one at the cursor, as a single key does.

A finger or the mouse that slides alone with **Write** on writes each key it crosses, each on its own step when **Auto step** is on. If other keys of the chord are held, it changes only its own note, and what that note replaced comes back if nothing else takes its slot.

While something is dragged in the **Note Grid**, keys still sound together and write nothing, also with **Write** on.

### When held keys are released

Stop, switching between Piano, Keytar, and Pads, opening another song, and another window coming to the front release every held key, whether a letter, a finger, a MIDI key, or the mouse holds it, and whether **Write** is on or off. A key that is still held then plays and writes nothing until you press it again or slide off and back on. A held computer letter also ends when the computer keyboard changes.

With **Write** off, playing keys changes no note and adds no undo step.

[Back to the RibBit manual](../manual.md)
