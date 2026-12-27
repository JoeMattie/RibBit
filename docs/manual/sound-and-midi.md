# Set up sound and MIDI keyboards

Use **Sound settings** to choose the audio device and buffer, check for dropouts, and see MIDI keyboard information. For playing and writing notes with the keyboard or MIDI keys, see [Play notes with the keyboard](keyboards.md).

## Open Sound settings

1. Click **Options** at the right end of the lower control row.
2. Click **Sound settings**.

**Sound settings** and **About** close the **Options** switches and open their panel. Escape or the close button closes the panel. Tab and Shift+Tab move around inside the open panel.

## Choose the sound device and buffer

1. Open **Sound settings**.
2. Choose the output device and the buffer size.
3. Play the song and check the delay and dropout count.

**Sound settings** shows the device, the buffer, the delay, and how many times the sound dropped out. Choose a larger buffer if the sound crackles or drops out under a heavy load.

Changing the sound device or buffer while the song plays does not click, and neither does closing the app. If your sound device has a delay of more than 0.2 seconds, as some wireless headphones have, sound may still be cut off when you change the device or buffer or close the app.

## Check for sound trouble

If there is no sound, or the computer is close to its limit or cannot keep up, the top left of the main window shows the warning in place of the song's name.

- **Close to the limit**: the message shows the percentage of what the computer can do. It appears when the load is 60% or more for two seconds and stays until the load has been below 50% for two seconds. It can therefore show 50% to 59% while it clears. The percentage is the real load from the last second.
- **Sound is dropping out**: after repeated dropouts under load, the message suggests a larger buffer or fewer notes at once. It stays for five seconds after the last dropout.
- **No sound**: the message says what is wrong with the sound device.

**Sound settings** shows the full status and the warning too. When the sound keeps dropping out under a heavy load, it suggests a larger buffer or fewer notes at once. RibBit stops nothing and changes no setting.

## Connect a MIDI keyboard

Connect a MIDI keyboard and turn it on. Its keys play the current instrument. With **Write** on, they write notes and chords in the **Note Grid** like the keys on the screen. Several MIDI keyboards play side by side. MIDI keys work while **Computer** is off, while someone types text, and with Shift, Ctrl, or Cmd held.

- MIDI note 36 is C-0, 60 is C-2 (middle C), and 120 is C-7. Keys below or above these do nothing.
- How hard you hit a key sets the velocity of its note, from 1 to 127. The **Velocity** slider does not change it.
- A new key press counts only while RibBit is in front, with no question, **SONG** window, menu, system file window, or export open. A key press that reaches RibBit more than one second late does nothing. A key pressed just before a menu or system file window closes can count once it closes, and a key pressed right after it closes counts at once.
- While you type a number, such as **Tempo** or a volume in the **Mixer**, MIDI keys still play. With **Write** on, they also write notes.
- When another program is in front, a held key ends its note and new key presses do nothing until RibBit returns.
- Unplugging a keyboard ends its notes.
- If RibBit cannot use a keyboard, for example because another program is using it, it says so.
- Knobs, pedals, the pitch wheel, Start, Stop, and other messages do nothing yet. **Sound settings** shows what came last from a keyboard, such as "Last from Keyboard A: knob 74, value 53 (channel 12)", and leaves out the clock.
- The Sonicware ELZ_1 has been tried on Windows: its keys, velocity, and chords worked.

### Test 48 and current main

> **Not in test 48.** On `main`, a MIDI keyboard plugged in while RibBit is running works at once, without restarting RibBit. If a keyboard cannot be opened in its first moment, RibBit tries again a second later and only then says so. If another program has the keyboard, RibBit tries again when it comes to the front. An unplugged keyboard ends its notes, and **Sound settings** names it as no longer connected until it returns.
>
> On `main`, a field beside **Buffer** in **Sound settings** names every MIDI keyboard that RibBit hears. It also names a keyboard it cannot use, with a note that another program may be using it, and one that was unplugged. Long names are shortened in the middle on screen, but the tooltip and screen reader give the whole name. With no keyboards, the field says "None connected".
>
> In test 48, connect a MIDI keyboard before you start RibBit. All keyboards connected then play, and one connected later plays after the next start. Test 48 does not have the keyboard names field beside **Buffer**.

## If a MIDI keyboard does not play

1. Open **Sound settings** and check the MIDI line or field.
2. Make sure RibBit is in front and no question, **SONG** window, menu, or system file window is open.
3. If another program is using the keyboard, close that program or bring RibBit to the front on `main`.
4. Unplug and reconnect the keyboard on `main`, or restart RibBit in test 48.
5. Check the last message from the keyboard. If it shows knob, pedal, pitch wheel, or clock messages, those messages do not play notes yet.

[Back to the RibBit manual](../manual.md)
