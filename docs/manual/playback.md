# Play and loop a song

This page covers playback, looping, jumping to a pattern or step, tempo, shuffle, **½ Speed**, **Reverse**, **Metro**, and the playhead. For arranging patterns, see [Copy and arrange patterns](patterns.md). To record notes while the song plays, see [Record notes while the song plays](recording.md).

## Start and stop playback

1. Click **To start** in the first row of the left shelf to go to the beginning, or to the end while the song plays backwards.
2. Click **Play** in the same first row of the left shelf.
3. Click **Stop**, which replaces **Play** while the song runs.

The space bar toggles play and stop too, including while the **Mixer**, Synth panel, **Settings**, or **About** is open. While the **Mixer** covers the Note Grid, the buttons and keys that change or select notes are off, and piano keys sound but write nothing. Undo, Redo and a recording go on.

When **½ Speed** is on, the button says **Play ½** while stopped and **Stop ½** while playing. **Play** starts from step 1 of the column on screen when **From start** is on behind **Options**. **From start** is on at first. With **From start** off, **Play** carries on from where you stopped. It plays the step that was playing when you stopped from its beginning. Earlier notes do not restart. After you choose another pattern, **Play** starts at step 1 of that pattern. After **To start**, it starts at the beginning of the song, or at the end while the song plays backwards.

Stop lets sounding notes fade out with their own **Release**. A new **Play** cuts off the previous sound and starts from the chosen step.

## Loop a column or a group

Click **Loop** in the first row of the left shelf to turn looping on and off.

- With **Loop** off, the song plays every column from left to right and returns to the first column after the last one.
- With **Loop** on and no group selected, the column on screen repeats. **NEW**, **CLONE**, and **REPEAT** bring a new column to the screen, so the loop follows that column after the current column ends.
- With **Loop** on and a group selected, the columns in the group repeat. The bar over the group numbers ends with repeat signs on the looped column.
- If the column or group contains a column with a pattern break on step 1, playback skips that column. If no column in the playing order can play, playback stops or does not start and RibBit says why.

To loop a group of columns, select the group with **GROUP**, then turn **Loop** on. Clicking a pattern or column number inside the group keeps the group looping. Clicking outside the group ends the group and loops the tapped column.

## Jump to a pattern or a step

Click a pattern or the number of a column while the song plays. Playback moves there when the current step ends. It keeps its place in the pattern: after step 9 comes step 10 of the tapped column. If that column has no step 10 to play, or is skipped, playback starts at step 1 of the next playable column. Notes that are already sounding carry on.

Turn on **Tap jumps** behind **Options** to jump by clicking a slot in the **Note Grid** during playback. Clicking a slot makes playback jump to that step of the pattern on screen. If that pattern has a pattern break on that step or earlier, on any track, there is no jump and playback carries on in order. The rest of the click still selects the slot and moves the cursor. Tapping a slot during playback does not jump when **Tap jumps** is off.

Clicking an empty slot while the song plays selects it and shows its column without moving playback. The screen stays there until something fills the slot, you click a pattern or column number, you use **To start**, **Stop** and **Play**, **Paste clone** or **Paste repeat**, a click in the **Note Grid** with **Tap jumps** on moves the playhead, or Undo or Redo shows another column. With **Loop** on and no group, a click on an empty slot in another column moves the music there when the playing column ends. **NEW** can fill the selected empty slot. The group clicks after **GROUP** do not count as clicks that make the screen follow the music again.

## Change tempo and shuffle

**Tempo** is in the lower control row next to the **Mixer**, below **Playback Volume**. It runs from 40 to 280 beats per minute and starts at 120. Drag the slider, click to jump to a value, turn the mouse wheel over it to change it by 1 for each notch, or click the number to type one. A double click returns it to 120. **Slower** and **Faster** are under **Glide** and **Automation** in the lower control row and change the tempo by one beat per minute. Tempo belongs to the song.

**Shuffle %** is in the lower control row. It runs from 0 to 100 and starts at 0. Drag the slider, click to jump, turn the mouse wheel over it to change it by 1 for each notch, or click the number to type a value. A double click returns it to 0. Shuffle moves every second step later in proportion to the value. At 100% an even step comes half a step late. Shuffle belongs to the song.

While the **Mixer** is open, **Options** and **Shuffle %** are hidden. Press **Mixer** again or Escape to get them back. **Tempo** and **Shuffle %** are saved with the song and can be undone. A right click on **Tempo** moves it too, and **Undo** brings it back. A message after a save or another action stands at the top left for a few seconds, over the logo and the song's name. There it covers no control. Click the message to dismiss it.

## Keep time with Metro

**Metro** is in the instrument row, left of **½ Speed**, and both are left of **Edit**. Click it to hear a click on every fourth step while the song plays: steps 1, 5, 9, and so on, counted from step 1 of each column. Step 1 of each column clicks a little higher. Click **Metro** again to turn it off. It is off each time you start RibBit and is not part of the song.

The click follows **Tempo** and **Shuffle %**. **Playback Volume** changes how loud it is; **MUTE**, **SOLO**, and the track faders do not. It sounds only while the song plays, and it never gets into a WAV, MP3 or MIDI file. How loud and how high the click is are first guesses. Tell us if it is too loud, too soft, or too high, or if a loud song gets quieter for a moment on each click.

## Play at half speed

**½ Speed** is in the instrument row, between **Metro** and **Reverse**. Click it to play the song at half the tempo, to record a hard part slowly. Click it again at any moment for full speed, also while the song plays.

The pitch stays the same, and what you record lands on the steps that you hear. **Metro** and **Shuffle %** slow down with the song. The song's **Tempo** does not change, and exported files are always at full speed. Half speed stays on when you open another song. It is off each time you start RibBit.

While half speed is on, **Play** says **Play ½** and **Stop** says **Stop ½**, because the **Mixer** and the Synth panel cover **½ Speed**. Close them to switch half speed off.

## Play backwards

**Reverse** is in the instrument row, between **½ Speed** and **Edit**. Click it to play the song from right to left, with each note sounding as usual. Click it again at any moment to play forwards. The song turns around where the playhead is.

A note begins at the right edge of its step and sounds until the playhead comes to the next note or **Stop note**. The triangle of **Play** points to the left while **Reverse** is on. **Play** then begins at the end of the pattern where it normally begins at its start. With the playhead on the first step of the song, it begins at the end of the song. While the song plays backwards, **To start** goes to the end of the song, or of what **Loop** repeats, and plays on from there. Before, the first step sounded for a moment.

**Reverse** works together with **½ Speed**, in loops and groups, and in both songs, **A** and **B**. It stays on when you open another song, and it is off each time you start RibBit. Playing backwards changes nothing in the song, and exported files always play forwards. **Dolphin Jumper** (Pumper) runs backwards too, with its lowest point where the note on the beat begins. **Milkshake** (Tremolo) is loud where the first note of each wave begins, in both directions. **Record** also works with **Reverse**; see [Record notes while the song plays](recording.md#record-backwards-with-reverse).

## Choose the playhead style

Behind **Options**, the **Playhead** button cycles through three styles:

1. **Line**: a thin vertical line across all tracks. It moves smoothly with the tempo and crosses a step in exactly one step's time. It accounts for the sound delay.
2. **Box**: a box around the whole column, moving one step at a time.
3. **Dash**: a short dash above track 1, moving one step at a time.

The line is the default. The app remembers your choice. The style changes at once, including during playback. The playhead is hidden while a column other than the playing column is on screen.

## Edit during playback

Most edits can be made while the song plays. Notes and breaks are heard when the playhead reaches them. Notes that are changed while sounding keep playing until the next note, stop, or **Length** end. To write notes while the song plays, see [Record notes while the song plays](recording.md).

Changes to the song's order or patterns are shown at once in the **Pattern Grid** and take effect for the sound when the current column ends. A pattern put into an empty row of the playing column joins at once, at the step that plays. A pattern taken out of the playing column keeps playing to the end of the column.

[Back to the RibBit manual](../manual.md)
