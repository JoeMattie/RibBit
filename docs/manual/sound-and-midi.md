---
type: how-to
title: Set up sound and MIDI keyboards
tags: [sound, MIDI]
---

# Set up sound and MIDI keyboards

These steps cover the desktop app. In the browser, [follow these steps to connect a MIDI keyboard](browser-songs.md#connect-a-midi-keyboard).

Use **Settings** to choose the audio device and buffer, check for dropouts, see MIDI keyboard information, choose the folders for songs, exports, sounds and presets, and change the colours with skins. For playing and writing notes with the keyboard or MIDI keys, see [Play notes with the keyboard](keyboards.md).

## Open Settings

1. Click **Options** on the editing bar.
2. Click **Settings**.
3. Click **Sound**, **MIDI**, **Folders**, **Skins**, or [**MCP**](mcp.md) at the top of the panel for that section. **Sound** is open at first.

**Settings** and **About** close the **Options** switches and open their panel. **Help** opens the manual instead. Escape or the close button closes the panel. Tab and Shift+Tab move around inside the open panel. The panel covers the whole lower control row, including **Options** and **Tempo**; close it to reach those.

## Choose the sound device and buffer

1. Open **Settings** and choose **Sound**.
2. Choose the output device and the buffer size.
3. Play the song and check the delay and dropout count.

**Sound** shows the device, the buffer, the delay, and how many times the sound dropped out. Choose a larger buffer if the sound crackles or drops out under a heavy load. **Reset dropouts** sets the count back to zero.

Changing the sound device or buffer while the song plays does not click, and neither does closing the app. If your sound device has a delay of more than 0.2 seconds, as some wireless headphones have, sound may still be cut off when you change the device or buffer or close the app.

## Check for sound trouble

If there is no sound, or the computer is close to its limit or cannot keep up, the top left of the main window shows the warning in place of the song's name.

- **Close to the limit**: the message shows the percentage of what the computer can do. It appears when the load is 60% or more for two seconds and stays until the load has been below 50% for two seconds. It can therefore show 50% to 59% while it clears. The percentage is the real load from the last second.
- **Sound is dropping out**: after repeated dropouts under load, the message suggests a larger buffer or fewer notes at once. It stays for five seconds after the last dropout.
- **No sound**: the message says what is wrong with the sound device.

The **Sound** section of Settings shows the full status and the warning too. When the sound keeps dropping out under a heavy load, it suggests a larger buffer or fewer notes at once. RibBit stops nothing and changes no setting.

## Choose the folders for songs, exports, sounds and presets

**Settings** > **Folders** has rows for **Songs**, **Exports**, **Sounds** and **Presets**. Press **Choose…** on a row to choose that folder, or **Usual folder** to go back to the usual folder. No file is moved.

New songs go to the chosen Songs folder, and the **SONG** window begins there. In the **SONG** window, a **Usual folder** row leads to RibBit's own `Songs` folder, and **Chosen folder** leads back; you can drop a song on either row to move it. New exports go to the chosen Exports folder. New sounds go to the chosen Sounds folder, and the sound list shows the sounds of both folders; no file moves. New presets for effects go to the chosen Presets folder, in a folder for each kind of effect inside it, and the preset lists show the presets of both folders. Your own presets are files in `Effects`, in one folder for each kind of effect, such as `Filter` and `Reverb`; the chosen folder works the same way. A folder inside the usual Sounds or `Effects` folder cannot be chosen, and neither can a folder that holds one of them; sounds and presets can share another folder. After another choice, the sounds or presets of the folder before stay in the list until RibBit closes. If a chosen folder is not there when RibBit starts, such as on a stick that is out, a message says so, and new files go to the usual folder until it is back. As soon as it is back, RibBit uses it again for songs, exports, new sounds and new presets. If RibBit cannot read a chosen Sounds or Presets folder, it says so, and new files of that kind go to the usual folder until it can be read. Songs in a chosen folder outside RibBit's own folders get no spare copies. **Skins** is the fourth section: it chooses the colours of the whole app, holds your own skins, and has the switch **Instrument colour in the notes**. See [Change the colours with skins](skins.md). See [Settings, Help, and About](controls.md#settings-help-and-about) for the picture and the details, and [Song window and files](song-window.md#file-locations) for the full rules.

## Connect a MIDI keyboard

Connect a MIDI keyboard before or after you start RibBit, and turn it on. Its keys play the current instrument or the assigned pads. With **Write** on, they write notes and chords in the **Note Grid** like the keys on the screen. Several MIDI keyboards play side by side. A keyboard plugged in while RibBit runs works at once, also while the song plays. An unplugged keyboard ends its notes and goes on working when it is plugged in again. MIDI keys work while **Computer Keys** is off, while someone types text, and with Shift, Ctrl, or Cmd held.

- In [Pads](keyboards.md#play-and-save-a-pad-setup), MIDI notes 36 to 51 trigger pads 1 to 16 at pitch 60.
- With Piano selected, MIDI note 36 is C-0, 60 is C-2 (middle C), and 120 is C-7. Keys below or above these do nothing. With **Keytar** on, a MIDI keyboard plays the two rows of keys instead; see [Use the Keytar rows](keyboards.md#use-the-keytar-rows). In both cases, keys that would lie below C-0 or above C-7 do nothing.
- How hard you hit a key sets the velocity of its note, from 1 to 127. The **Velocity** slider does not change it.
- A new key press counts only while RibBit is in front, with no question, **SONG** window, menu, system file window, or export open. A key press that reaches RibBit more than one second late does nothing. A key pressed just before a menu or system file window closes can count once it closes, and a key pressed right after it closes counts at once.
- While you type a number, such as **Tempo** or a volume in the **Mixer**, MIDI keys still play. With **Write** on, they also write notes.
- When another program is in front, a held key ends its note and new key presses do nothing until RibBit returns.
- Unplugging a keyboard ends its notes.
- If RibBit cannot use a keyboard, for example because another program is using it, it says so and tries again when it comes to the front.
- [Assign an absolute MIDI knob to a sound slider](midi-knobs.md). The pitch wheel, sustain pedal, Start, and Stop do not control sliders. **Settings** > **MIDI** shows what came last from a keyboard, such as "Last from Keyboard A: knob 74, value 53 (channel 12)", and leaves out the clock.
- The Sonicware ELZ_1 has been tried on Windows: its keys, velocity, and chords worked.

### Keyboard names

The **MIDI** section of **Settings** has a field under **MIDI keyboard** that names every MIDI keyboard that RibBit hears. It also names a keyboard it cannot use, with a note that another program may be using it, and one that was unplugged or switched off, as no longer connected, until it returns. Long names are shortened in the middle on screen, but the tooltip and screen reader give the whole name. With no keyboards, the field says "None connected".

Test 74 used simulated MIDI input for knob assignments. Nobody has tried a real MIDI keyboard with **Keytar** on. Nobody has used automation, the effect automation, the oscillators, wave drawing, chords in **Follow**, the arpeggiator and its slow speeds, the pedals, the Pumper, the Tremolo, the EQ, compressor, Tube drive, Amp, **16-Bit Master** (Fuzz), Gate or Maximizer, the large views of the compressor, filter, EQ, delay and reverb, the four-track strips, the effects on **Master**, the two songs X and Y, oscillator **Solo**, sound **Save**, effect **Save** and **Save as**, **Instrument colour in the notes**, skins, song versions, sound folders or their new folder actions, preset folders, the level meters or **Rec. wipes** with a real MIDI keyboard. Nobody has tried these features by hand on Windows or with a real touch screen or pen. Nobody has listened to the arpeggio changes, the pedals, the compressor, the Pumper, the Tremolo, the Tube drive, the Amp, **16-Bit Master** (Fuzz), the Gate, the Maximizer or an effect change sliding in an automation note by ear yet. If you have a real MIDI keyboard or a touch screen, please tell us how it goes.

## If a MIDI keyboard does not play

1. Open **Settings** and choose **MIDI**. Check the keyboard field and the MIDI line.
2. Make sure RibBit is in front and no question, **SONG** window, menu, or system file window is open.
3. If another program is using the keyboard, close that program or bring RibBit to the front.
4. Unplug and reconnect the keyboard.
5. Check the last message from the keyboard. If it shows knob, pedal, pitch wheel, or clock messages, those messages do not play notes yet.

[Back to the RibBit manual](../manual.md)
