# Assign a MIDI knob to a sound slider

Use a knob that sends its position as an absolute MIDI Control Change (CC) value from 0 to 127. Relative encoders send changes instead of positions. Two-position switches alternate between two values. Neither works for this task. RibBit ignores CC 32, 64, and 120 through 127.

## Control Pan

1. [Connect a MIDI keyboard](sound-and-midi.md#connect-a-midi-keyboard).
2. Choose **Edit** to open the sound editor.
3. Choose **Knobs**. This button appears only if RibBit detects a keyboard or remembers an assignment.
4. Select **Pan** under **OUTPUT**. RibBit asks you to turn a knob.

   ![Pan selected at Centre. The prompt above the sliders asks for three positions for Pan.](../images/midi-pan.png)

5. Turn one knob through three different positions. Repeated values do not count. **Pan** now shows **Knob** and the controller number.
6. Choose **Done**.

## Pick up the slider value

Turn the knob slowly. The hollow ring shows the knob position while the filled dot marks the slider value. If **Pan** is at **Centre** and the ring is to the left, turn right until the ring reaches or crosses the dot.

**Pan** now follows the knob. Try reversing direction. RibBit smooths large moves on numerical sliders and follows the latest position even during a reversal. **Undo** can interrupt a move.

After you reconnect the keyboard, pick up the value again. If the slider still waits, check the controller number and channel in **Settings** > **MIDI**.

## Check, replace, or remove an assignment

1. Choose **Knobs** in the sound editor.
2. Select the assigned slider. The line above the sliders identifies the keyboard, controller number, and MIDI channel.

   ![Pan shows Knob 74. The source is Keyboard A on channel 2. Take off and Done appear beside the message.](../images/midi-source.png)

3. To replace the assignment, turn another knob on the same keyboard through three different positions. To remove the assignment, choose **Take off**.
4. Choose **Done**.

RibBit remembers the slider by keyboard name, MIDI channel, and controller number after a restart. The assignment stays in local settings. If you move a song or a saved sound to another computer, assign the knob there.
