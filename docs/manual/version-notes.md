---
type: reference
title: Version notes and 0.1.87 changes
tags: [releases, compatibility]
---

# Version notes and 0.1.87 changes

The desktop sections cover [RibBit 0.1.87](https://github.com/JoeMattie/RibBit/releases/tag/0.1.87). The Windows ZIP is for testers. The [Mac tester warning](../test-builds.md#why-the-mac-zip-is-not-for-testers-yet) still applies.

## Browser window

These [browser window](https://joemattie.github.io/RibBit/) checks cover the 0.1.86 release cycle. Check **About** for the browser build you have. The [Pages run](https://github.com/JoeMattie/RibBit/actions/runs/53249817463) published [3d80916](https://github.com/JoeMattie/RibBit/commit/3d80916e47b0e1a3817f2ba23a5ff295c2c7ec30). The [0.1.86 desktop revision](https://github.com/JoeMattie/RibBit/commit/8c8cd6f90424580e9fb1b533c3ab94325ad39394) adds a compiler fix for the graph. Both the browser window and Classic passed checks in Chrome. The local MCP server is desktop only.

- Local recovery restores songs X and Y. **Song** opens and downloads native `.rib` files and exports WAV audio or MIDI notes. See [Browser songs and MIDI input](browser-songs.md).
- **Connect MIDI keyboard** below the sequencer enables input with Web MIDI support, HTTPS, and permission.
- Under **Options**, **Settings** shows MIDI inputs and skins. Preferences persist when browser storage is available. The system selects the audio output. The browser controls the buffer and download folder.
- **About** shows the published commit. **Help** opens the latest manual on `main` in a new tab or offers the address to copy if the page cannot open.

## First browser beta

The first beta remains available as [Classic](https://joemattie.github.io/RibBit/classic/). Use **Load** for the project saved in your browser profile or **Open** for a [downloaded `.ribweb` file](browser-projects.md).

## Changes in 0.1.87

- The desktop starter song has [six color-coded instruments](sounds.md#starter-instruments). An existing `_template.rib` or a custom default keeps its own sounds.
- The [424 factory sounds](sounds.md#choose-a-sound) run from clean to dirty in each folder. **Bass**, **Lead**, and **Pad** each add 40 chiptune sounds.
- **Instrument Edit** and [Piano](keyboards.md) share the **Octave** arrows. Returning to **Piano** keeps the instrument you selected.
- The [Pattern Grid](patterns.md#copy-a-group-of-columns) uses matching icons for **New**, **Clone**, **Repeat**, **Copy**, **Paste clone**, and **Paste repeat**.

### Desktop downloads for 0.1.87

The [Windows build](https://github.com/JoeMattie/RibBit/actions/runs/53255708026) passed for [349966b](https://github.com/JoeMattie/RibBit/commit/349966b25c8fb694ca3ea2b0a601fb5074d66696). On Mac, 177 tests passed. One test runs only in CI. Apple notarized the signed Mac app. Both ZIPs from the [release run](https://github.com/JoeMattie/RibBit/actions/runs/53259211337) matched these SHA-256 hashes.

| Download | SHA-256 |
|---|---|
| `RibBit-0.1.87-Windows.zip` | `b217e995189a14fc6917450c2983d2a0b520605fcac65de43f9e16cfe51050a5` |
| `RibBit-0.1.87-Mac.zip` | `a0155db5600a86676391ec8c4863d2b25093922ca81d986c4efe9a30ff3a5efb` |

## Changes in 0.1.86

- [**Graph** in the Automation Grid](automation.md#edit-automation-points) shows a colored line for each automated control above the grid. It stays open when you switch grids.
- Drag a point vertically to change its value or sideways to snap it to a step. Double-click to add a point for the highlighted control. You can edit during playback.
- The smaller version number lines up with the bottom of the RibBit logo.

### Desktop downloads for 0.1.86

The [Windows build](https://github.com/JoeMattie/RibBit/actions/runs/53250035685) passed. On Mac, 177 tests passed with one expected skip. Apple notarized the signed app. Both downloads from the [release run](https://github.com/JoeMattie/RibBit/actions/runs/53253386256) matched these SHA-256 hashes.

| Download | SHA-256 |
|---|---|
| `RibBit-0.1.86-Windows.zip` | `a630b2e7380182384910515d7280e8dcdaad899fb4167caaaae2ecd714780556` |
| `RibBit-0.1.86-Mac.zip` | `4edcf552da51954f7988adf096dbf3a2de3e3673e2ead3e3952559d4b82c4c49` |

## Changes in 0.1.85

- [**WRITE** sits beside **Follow**](controls.md#main-window) in the top row. **Follow** uses the same style as **Loop**. **Undo** sits below **Follow**, and **Redo** sits below **WRITE**.
- **Playback Volume** is wider. Moving **WRITE** leaves more room for the [editing commands](controls.md#editing-bar) between the grids.
- **Switch grid focus** keeps its size at the left edge of the bar. Its outline matches the active grid, green for patterns and red for notes.
- The [Pattern Grid](patterns.md#choose-patterns-columns-and-rows) shows empty cells in the partial column at the right edge so you can see where to scroll.

### Desktop downloads for 0.1.85

The [Windows build](https://github.com/JoeMattie/RibBit/actions/runs/53239905809/attempts/2) passed on the second attempt. On Mac, 177 tests passed with one expected skip. Apple notarized the signed Mac app. Both downloads from the [release run](https://github.com/JoeMattie/RibBit/actions/runs/53245418357) matched these SHA-256 hashes.

| Download | SHA-256 |
|---|---|
| `RibBit-0.1.85-Windows.zip` | `206730ae984d1b60f1bed4423bb007e98cf7edf869d58e7e0ec33cb5e943b148` |
| `RibBit-0.1.85-Mac.zip` | `e00a84c1cad09d8e92ddd21fb870b096f9fa8ef381ab64c6082b195bd90b5011` |

## Changes in 0.1.84

The [0.1.84 browser publication](https://github.com/JoeMattie/RibBit/actions/runs/53237302509) used [revision b5cd22e](https://github.com/JoeMattie/RibBit/commit/b5cd22eee6d24228fda9118d467e122d31bc1827). All 28 published files matched their expected hashes. The browser check passed in Chrome.

- During playback with [**Write** on in Automation](automation.md#record-a-control-change), you hear changes immediately. Your drag overrides recorded automation for that control until you release it. Recorded automation then resumes.
- On **Voodoo FX 3000** (EQ), you can [sweep a band across several steps](automation.md#record-an-eq-sweep) in one drag. The first automation note no longer interrupts the sweep.

### Desktop downloads for 0.1.84

The [Windows build](https://github.com/JoeMattie/RibBit/actions/runs/53235239840) passed at [commit b5cd22e](https://github.com/JoeMattie/RibBit/commit/b5cd22eee6d24228fda9118d467e122d31bc1827). On Mac, 177 tests passed with one expected MIDI skip. Apple notarized the signed Mac app. Both ZIP files from the [release run](https://github.com/JoeMattie/RibBit/actions/runs/53238268557) matched these SHA-256 hashes.

| Download | SHA-256 |
|---|---|
| `RibBit-0.1.84-Windows.zip` | `c465ae6c1afc2ded0f743bdc54a91daf8bdf21444ed5f2f3a08efef958ce2a64` |
| `RibBit-0.1.84-Mac.zip` | `5857b51689fea0b5e586673d77dac97189eae87566e0b7f2ea1c4940a2e24e0f` |

## Changes in 0.1.83

- In Notes and Automation, [leave **Rotate** on](write-notes.md#transpose-and-rotate) and left-drag successive boxes. Each new selection is ready to rotate when you release the mouse.
- The [Hotkey Hover Guide](shortcuts.md#editing-and-playback-hotkeys) follows the 0.1.83 layout, with shared **Write** right of **Options** and **Metro** below **Auto Step**. The stray **4** and **5** badges above the direction pad are gone. The keys still step left and right.
- Desktop and web share a version number. Check the logo at the top left.
- On desktop, [connect a local MCP client](mcp.md) through **Options** > **Settings** > **MCP**. The optional server listens only on `127.0.0.1`.

### Desktop MCP tools

The 93 tools cover these tasks.

- Control playback, manage songs, undo and redo edits, and use starter templates.
- Edit the Pattern Grid, Note Grid, and Automation.
- Choose factory sounds, edit instruments, and draw waves for the four-oscillator synth. Version 0.1.83 had 304 factory sounds. [Version 0.1.87](#changes-in-0187) has 424.
- Adjust the Mixer, FX racks, pedals, and routing.
- Export WAV or MP3 audio where supported and inspect live views of the app.

### Desktop release

The [Windows build](https://github.com/JoeMattie/RibBit/actions/runs/53209100917) passed at [commit 7887f9d](https://github.com/JoeMattie/RibBit/commit/7887f9d1379cba1bc1ac02b4d934c93b42443b9b). On Mac, 177 tests passed with one expected skip. Both downloads from the [publication run](https://github.com/JoeMattie/RibBit/actions/runs/53212935271) were verified.

| Download | SHA-256 |
|---|---|
| `RibBit-0.1.83-Windows.zip` | `99ada2c1302c7619cc06f169ff138d9800e03d66aeb3db835d3b756071d2a60c` |
| `RibBit-0.1.83-Mac.zip` | `0ebbd17f808e42cc4a9ee7006097bd7128cf35ca177d388cbddd75b210496692` |

## Changes in test 82

### Controls and layout

- **Playback Volume** now shows 50% halfway across the slider. The same percentage gives the same listening level. Meter scaling is unchanged, and **Master**, track, and four-track group faders still show 25% at halfway.
- The song title now sits above **Song** and **X**/**Y**, with the RibBit logo below them. Temporary notices cover only the logo so the buttons stay usable.
- The playing panel now has four equal columns and wider room for preset names. **Set Notes** replaces **Set Instrument** on the context bar and sits above **Pads**, **Computer Keys**, and **Keytar** in the rightmost column. **Instrument Edit** keeps its separate **Set** button.
- A green musical note with two red waves replaces the speaker icon for **Instrument Edit**. It keeps its accessible name, action, and selection border.
- Shared **Write** sits right of **Options** with its own red outline beside the green **Automation**, **RACK**, and **Mixer** cluster, so it stays reachable while editing Automation with the FX Shelf open. **Metro** moved below **Auto Step** in the Piano button grid (and sits beside **Break** in Automation), freeing space in the context bar.

### Grids and editing

- In either grid, right-click a filled slot without dragging to clear it on release. Right-click an empty slot to paste the selection. Undo each click separately. Other uses of a linked pattern stay intact. Clearing the last pattern in a column closes the gap, so check the slot under the pointer before pasting.
- In both grids, the selection outline stays white while you drag and turns green when you release. A red outline follows the eraser across gaps and shows where copies or linked repeats will land. Press Escape to cancel.
- Both grid toolbars now show a red **Delete** button in place of **Clear**. When unavailable commands disappear, the remaining editing buttons expand evenly to fill the space with wider click targets while keeping their order. Navigation stays fixed. **Rotate** appears for editable selections spanning multiple steps. Selecting content or using **Undo** brings commands back.
- In the Pattern Grid, press **Select** and use the on-screen or keyboard arrows to extend a white box. Press **Select** again to confirm it in green, or Escape to restore the previous selection. The first click in the Note Grid cancels the box.
- Dragging a selection box in the Pattern Grid (Shift-drag or Select-mode left-drag) now uses the same 50% midpoint rule as the Note Grid on both axes, so starting past halfway toward the next cell does not grab the starting cell.
- Turn on **Rotate** and point at a Notes or Automation selection: scroll up to rotate right or down to rotate left, wrapping within each selected track. **Undo** reverses the last wheel edit. Outside the selection or with **Rotate** off, the wheel scrolls normally.
- With **Rotate** on, right-drag horizontally inside a Notes or Automation selection: each cell width rotates the contents one step left or right, wrapping within the selection. Release to apply or press Escape to cancel. One **Undo** reverses the whole drag.

### Write, Follow, Automation, and Break

- Opening a song, reopening it at launch, or recovering it turns **Write** off so you can play along without changing the song. Opening a file in the other slot also stops recording because **X** and **Y** share **Write**. Playback and **Follow** continue. **New** and switching slots work as before.
- Piano and Automation share one **Write** switch. With **Write** on, Piano records notes; in Automation, you can audition sounds with the keys and record control changes by moving controls. Changing the selection, switching grids, or stopping playback keeps **Write** as you set it. After opening a saved song, choosing **New** leaves **Write** off.
- **Follow** moves the cursor with playback in either grid even with **Write** off, catches up mid-loop, and stays on across grid switches. With **Follow** and **Write** on, drag a pedal during playback to record changes on each passing step; unchanged values leave empty steps alone. With **Follow** off or playback stopped, the drag edits the selected step.
- Select an empty Automation cell and click **New** between the grids to add an event. The Automation detail panel has more room for values and conditions, which you can remove individually. Piano keeps **Auto Step**.
- Press **Break** in Automation or Piano to place **END** at the selected step. It replaces any Piano note or stop there while keeping automation. The earliest **END** in a column stops playback for all tracks just before that step. **Undo** restores the previous contents.

### Factory sounds and templates

- [Factory sounds](sounds.md#choose-a-sound) expand to 304 presets across seven folders: new **Crash** (48 accent drums) plus expanded **Kick** (32), **Snare** (32), **Hat** (32), **Bass** (64), **Lead** (64), and **Pad** (32).
- On first startup, RibBit creates `_template.rib` (the 5-instrument starter song) in your default `Songs` folder without overwriting your edits. Use **Set Default** in the **SONG** window to make any song your template for startup and **New**, or pick `_template` to restore it. If a custom default is missing or damaged, RibBit falls back cleanly to the built-in starter song.
- Select any song or template in the **SONG** window and click **New from File** to start a fresh untitled song from its contents without overwriting the source file.

### Known issues in test 82

- Switching from Piano to Automation, selecting an empty slot, and pressing **T** can do nothing; click **New** instead ([#1799](https://github.com/JoeMattie/RibBit/issues/1799)).
- With **Rotate** on, switching selections quickly during smooth wheel scrolling can carry a partial wheel movement into the new selection ([#1811](https://github.com/JoeMattie/RibBit/issues/1811)).
- With **Rotate** on, starting a horizontal right-drag near the edge of an empty Automation cell can redraw the selection instead of rotating it ([#1812](https://github.com/JoeMattie/RibBit/issues/1812)).

### Release checks

Published at tag `0.1.0-test.82` ([`a7c87bc`](https://github.com/JoeMattie/RibBit/commit/a7c87bc3f5625bdc9bdff93f88bfe33a87bd26ce)). The [Windows build](https://github.com/JoeMattie/RibBit/actions/runs/53191132812) passed (Build, Tests 1 to 5 of 5, and Windows), and [publication](https://github.com/JoeMattie/RibBit/actions/runs/53195638851) succeeded. The full Mac test suite passed 176 of 177 tests with 0 failures and 1 skipped (`app_midi_tests_SystemMidiTest`), covering 8,986 doctest cases and 51,427,991 assertions. An independent pre-ship Songs and template storage trial passed 5 of 5 checks with no ship-stoppers. Both public ZIP downloads matched their SHA-256 digests and passed zip integrity checks:

- Windows ZIP SHA-256: `3b89c8d4b9cd23cde12871f29bfaa183fd82c86c5c28ee0c26e70c8c281bd793`
- Signed and notarized Mac ZIP SHA-256: `e5523a7b888a0a4749061325e4cca59fa442268c94e4aeaf7c5c6e487a356b6f` (Apple notary submission `3509991f-ab6f-4c27-8a46-45eb9b81a0d4` accepted)

## Changes in test 81

### Grids and controls

- The active miniature matches its arrow. Green points up for patterns and red points down for notes. The other miniature stays white. Both selections survive a switch.
- [Options](controls.md#options) opens below its button over part of the Note Grid. Covered notes stay untouched. Escape closes the drawer.
- In either grid, [right-drag inside a multi-cell selection](copy-notes.md#paint-or-erase-a-span) to repeat whole blocks to the right. Start outside to erase with a box of the same size. Right-click copies once. Escape cancels the drag. One **Undo** restores the edit.
- [Pattern repeats](patterns.md#drag-with-the-right-mouse-button) keep their timing. If an appended column would be empty, RibBit adds a silent pattern outside the selected rows.
- Forward Delete clears the active grid selection. Deleting placements preserves linked notes. Holding Delete leaves the next pattern intact.
- Delete and Replace warnings avoid hidden controls when the window is minimized. Return still cannot confirm deletion.

### Mixer and FX Shelf

- **Automation**, **RACK**, and **Mixer** switch independently inside a green outline. Two stacked green and red units replace the **RACK** label. The lower row has the same outline. The selected **FX Shelf** frog has a red border and tongue.
- Beside a preset, drag **Mix** or output **Volume** left or down to decrease it. Drag right or up to increase it.
- Each of the 20 pedals has 15 [factory presets](mixing.md#choose-a-preset) in **Defaults**. The originals stay first. A matching name can appear when you reopen a song without changing the sound.

### Instruments and keys

- [Instruments](sounds.md#choose-a-sound) adds 120 factory sounds, 20 each in **Kick**, **Snare**, **Hat**, **Bass**, **Lead**, and **Pad**. Hold to preview. Release inside to select.
- Tab and Shift+Tab scroll the focused folder into view. Return opens it. Factory folders are read-only.
- New songs start with **Iron Heel**, **Copper Crack**, **Crisp Closed**, **Velvet Bass**, and **Copper Saw** in slots 1 to 5. Existing songs keep their assignments.
- Long instrument names have more room. A keyboard marks **Computer Keys**. A speaker replaces the guitar between **Piano** and the frog for **Instrument Edit**. Both buttons keep their screen reader names.
- [Set Instrument](write-notes.md#change-a-notes-instrument) replaces **Set notes**. Select notes, choose an instrument, then press **Set Instrument** between **Options** and **Automation**. One **Undo** restores all assignments.
- In **Instrument Edit**, **Set** confirms the choice for the original pad and respects **Track Lock**. One **Undo** restores the previous pad assignment.
- **Piano** or Escape returns to Piano, Keytar, or Pads with the previous playing target, **Computer Keys** setting, and keyboard focus.
- The Piano overview shows standard black key positions for **C Major** and **Off**. Other scales keep their layouts.

### Known folder issue

User folders that match a factory name gain **(yours)** on screen only. If you have both **Kick** and **Kick (yours)**, **Save as** can show both as **Kick (yours)** ([#1747](https://github.com/JoeMattie/RibBit/issues/1747)).

## Changes in test 80

- On Piano, **Root** and **Scale or chord** put the scale notes on white keys. Black keys fill the gaps in pitch order, so every chromatic pitch stays playable. See [Use the piano](keyboards.md#use-the-piano).
- Start on **Tempo**, **Shuffle**, or a selected note’s **Velocity** or **Offset**. Drag up to increase the value or down to decrease it. A temporary vertical slider appears. Release to keep the change or press Escape to restore the previous value. Taps and sideways drags still work. See [Change tempo and shuffle](playback.md#change-tempo-and-shuffle).
- Close **Tempo** before you drag **Shuffle** vertically on a touchscreen. A second touch can change **Tempo** while its slider is open ([#1706](https://github.com/JoeMattie/RibBit/issues/1706)).
- With **Offset** at **7/8** on steps 31 and 32, both pitch labels stay readable with or without **Glide**. If step 30 also has that delay, the labels on steps 30 and 31 can overlap ([#1712](https://github.com/JoeMattie/RibBit/issues/1712)). See [Delay a note](write-notes.md#delay-a-note).
- When you switch **Keytar** through macOS Accessibility, the instrument strip and **Options** show the same state. The keyboard layout and the notes you play change together.

## Changes in test 79

### Both grids

- The [context bar](controls.md#editing-bar) sits between the grids. The arrow points up in green for the Pattern Grid and down in red for the Note Grid.
- **Automation**, **RACK**, and **Mixer** sit at the right end of the bar. **Piano**, **Instrument Edit**, and **FX Shelf** sit beside the instrument strip below the notes. Use **Piano** in place of **Instrument Close**. In test 79, **Options** opened below the notes.
- [Left-drag](shortcuts.md#pattern-grid-keys-and-drags) from unselected empty space to select a box without Shift. Drag a note or pattern to move it. Drag inside a selection to move the group.
- Test 79 introduced a box eraser. [Test 81](#changes-in-test-81) uses that gesture to repeat.

### Note Grid

- Double-click a note to delete it on the second release. With **Hear tap** on, you hear one preview. **Undo** restores the note.
- Hold the second press of a double-click and [drag sideways to paint copies](copy-notes.md#paint-or-erase-a-span). Start on a note to copy it or on empty space to copy the previously selected single note.
- With one empty cell selected, right-click a note to erase it. With one note selected, right-click another to overwrite it. Drag or press Escape to cancel the click.
- If you hold the right button on a note and press Delete before dragging, the next note you drag over stays intact. One **Undo** restores the deleted note.
- On step 32, the pitch label and glide mark stay visible even at **7/8**. Playback timing stays the same. The [test 80 fix](#changes-in-test-80) separates the last two labels.

### Sounds and automation

- In **Instrument Edit**, press and hold either sound arrow to preview the sound immediately. Release on the arrow to select it. To cancel, drag off the arrow and release.
- In [Keytar](controls.md#keytar-scales-and-chords), **Scale or chord** groups 62 scales by family. It also offers three chords (**7**, **Maj7**, and **Min7**) and **Off**. Keytar keeps your previous selection. The name stays clear of the menu arrow.
- When you arm a new automation note, **Undo** removes it. **Redo** restores the note without restoring canceled wave strokes. If you change **Width** between strokes, a canceled stroke can still return ([#1671](https://github.com/JoeMattie/RibBit/issues/1671)).

### Release checks

The [Windows run](https://github.com/JoeMattie/RibBit/actions/runs/53125681123) passed at [9ec061d](https://github.com/JoeMattie/RibBit/commit/9ec061d8bcb7bfe8753faa6852216af1d8646518). On Mac, 175 tests passed and only `SystemMidiTest` was skipped. Current save checks passed. [Publication](https://github.com/JoeMattie/RibBit/actions/runs/53128629931) succeeded. Release checks verified both downloads and the signed, notarized Mac archive.

## Changes in test 78

**Keep a separate copy before you save. Test 77 and earlier cannot open songs with a nonzero Offset.** Reset every offset to **0** to remove the [reader 36 requirement](#file-versions).

- [Offset beside Velocity](write-notes.md#delay-a-note) delays a note by a fraction of its step after **Shuffle**. Edit the original cell. **Vel. to all** applies the delay to selected notes. One **Undo** reverses a drag. MIDI export keeps the timing.
- [Keytar](keyboards.md) adds **Hungarian Minor**. With **Scale only** on, computer and MIDI keys follow the visible rows.
- When you [record pads](recording.md#record-pads) with **Track Lock** off, another hit on the same step takes a free track if available.
- A rapid third press in the [Pattern Grid](patterns.md#drag-with-the-left-mouse-button) paints the selected patterns.
- Double-click an occupied [RACK](mixing.md) slot to switch the effect off or on. With a through-zero flanger on **Send**, RibBit accounts for the delay in metronome timing and WAV trimming.

The [Windows run](https://github.com/JoeMattie/RibBit/actions/runs/53119946866) passed 181 tests. On Mac, 175 tests passed and only `SystemMidiTest` was skipped. Current save safety checks passed. [Publication](https://github.com/JoeMattie/RibBit/actions/runs/53123114883) released the build at [d4af37b](https://github.com/JoeMattie/RibBit/commit/d4af37b60f2f7d685ff83d62a4244149958753ac). Release checks verified both downloads and the signed, notarized Mac archive.

## Known issues in test 78

These reports describe test 78. Test 79 fixes the clipped label, the extra deletion after Delete, and the automation Undo problem except for the Width case above.

### Editing and playback

- On step 32, a large **Offset** can clip the pitch label. The note still plays at the saved time. [#1667](https://github.com/JoeMattie/RibBit/issues/1667)
- Replacing the second pad in a full chord can put the stop at the cursor. Releasing a pad before a held keyboard arp can omit the stop. [#1573](https://github.com/JoeMattie/RibBit/issues/1573), [#1575](https://github.com/JoeMattie/RibBit/issues/1575)
- If the pointer briefly leaves a selected note, the next wheel turn can scroll. Pause and try again. [#1571](https://github.com/JoeMattie/RibBit/issues/1571)
- Arming a new automation note cancels an unfinished wave stroke. **Undo** can restore the stroke with the editor closed and the note still present. [#1555](https://github.com/JoeMattie/RibBit/issues/1555)
- Hold Shift until you finish the box. Releasing Shift in the first cell can move a pattern. [#1497](https://github.com/JoeMattie/RibBit/issues/1497)
- Avoid Delete as you start a right drag. It can clear a second note. [#1485](https://github.com/JoeMattie/RibBit/issues/1485)
- Move one slider at a time. Two touches can change a hidden value. [#1536](https://github.com/JoeMattie/RibBit/issues/1536)
- Automation on shared notes can glide through pauses or jump. [#1452](https://github.com/JoeMattie/RibBit/issues/1452)

### Display limits

- **16-Bit Master** (Fuzz) can miss a short first hit when output latency is high. At 200 ms, you can hear the hit while the frog stays still. [#1421](https://github.com/JoeMattie/RibBit/issues/1421)
- **Fry Switch** (Stutter) can show a moving playhead after **Fade** silences a held slice. This can happen after four steps with **Mix** at 100%, **Fade** at −100%, and **Slow down** at 0%. [#1424](https://github.com/JoeMattie/RibBit/issues/1424)
- **4xAA** (Tiny speaker) can show the previous song's peak for up to 750 ms. This affects the bars and mouths when both songs use the same slot. [#1428](https://github.com/JoeMattie/RibBit/issues/1428)

### Other known issues

- At low **Bits** or on quiet tracks at 4 bits, **8-Bit Hero** (Crusher) can delay a soft note after a loud one by 12 to 22 ms.
- On many tracks, **Deep Ocean** (Reverb) and **Lily Echo** (Delay) use more CPU and memory on **Insert** than on **Send**.
- Songs keep settings. If no preset matches exactly, the row shows **No preset**. Disarm automation to choose or save presets. You cannot drag presets between folders.
- Hi-hats and cymbals can lose up to 18 dB in **Grand Touring** (Amp) at zero **Gain**, or 10 dB in **Hot Rod** (Tube drive). Raise **Volume**.
- **Send** bypasses four-track effects unless you route the send back to those tracks.
- If **The Black** (Gate) stops opening after you lower track volume, lower **Threshold**.
- Many simultaneous notes with **All at once** and several oscillators can break up on slower computers.
- Mac exports support WAV and MIDI. **MP3** is grey.
- On a Mac, you cannot rename or move songs on ExFAT or FAT32 USB drives.
- On Windows, keep songs outside the app folder so updates can find them.
- Use a mouse for box selection in the **Note Grid**, folder drags for songs or sounds, and drag gestures to clone, repeat, or erase in the **Pattern Grid** or **Note Grid**.

## Changes in test 77

Keep a separate copy for older builds. Test 77 writes the lowest version the song needs. An effect or automation in group FX 5 to FX 8 requires song format and oldest reader 34. A custom pad assignment requires 35 for both, even with Track Lock on or with the extra group effects. Saved sounds still use up to version 8.

- [Pads](keyboards.md#play-and-save-a-pad-setup) store instrument choices per song. Track Lock temporarily uses the matching tracks. **Scale only** filters both Keytar rows. **Write** sits below **Auto Step**.
- [Preset arrows](sounds.md#choose-a-sound) work with the editor closed. Hold a sound or **In use** entry to preview. Release outside to cancel.
- [Both grids](controls.md#editing-bar) keep their selections. The first context button switches the direction pad between them. Wheel edits must start over the only selected cell.
- [RACK](mixing.md#edit-notes-below-the-rack) works without faders. Tab visits **Automation**, **RACK**, then **Mixer**. Each group holds eight effects. The pedal list has four headings. **Drive** sits above two slider pairs on **16-Bit Master**.
- **The Wizard** can launch several balls in **Shoot**. [Dense input can suppress collisions](https://github.com/JoeMattie/RibBit/issues/1548). [Balls can launch early on a shared Send](https://github.com/JoeMattie/RibBit/issues/1549). See also [pad recording limits](recording.md#record-pads).

The [Windows build](https://github.com/JoeMattie/RibBit/actions/runs/53105344965) and [publication](https://github.com/JoeMattie/RibBit/actions/runs/53108253810) used [3608f6e](https://github.com/JoeMattie/RibBit/commit/3608f6eb1296adfc2906551e4e43fbb9f3382405). On Mac, 175 tests passed. Only SystemMidi was skipped. Release checks covered current saves, 13 archive checks, both ZIP downloads, and the tag.

## Changes in test 76

The published test 76 Mac ZIP trial found no reproducible failure in the actions completed. The Mac tester warning still applies.

- The first [context bar trial](controls.md#editing-bar) keeps playback at the top right and editing tools below the grids. The logo shows shortcuts and a Help hint. **X** and **Y** identify the songs.
- [Mixer](mixing.md#open-the-mixer) leaves the active grid editable. **SENDS** switches views. Silent strips dim. Supported effects show **Mix** and output **Volume** beside the preset.
- [Select and rotate a phrase](first-song.md#4-move-the-first-note-to-the-end) or [paste across step 32](write-notes.md#paste-a-pattern-from-step-9).
- [Note and pattern gestures](shortcuts.md#pattern-grid-keys-and-drags) can replace occupied cells. **Undo** restores them. Hold Shift throughout a box selection.
- [Automation](automation.md#record-a-control-change) writes at the cursor or playhead. A single key can transpose a [live arpeggio](recording.md#transpose-a-live-arpeggio).
- The **Computer Keys** label has more space. Closing Mixer returns focus to the grid.

Test 75 and test 76 use the same file formats, up to 33 for songs and 8 for sounds.

## Changes in test 75

[Eight Mixer pedals](pedal-displays.md) now react to playback. To see a captured slice repeat, [try Manual Hold on Fry Switch](mixing.md#watch-a-pedal-during-playback).

The displays add no song or sound settings. Test 74 opens songs saved in test 75. Song format **33** and sound format **8** stay the same.

## Changes in test 74

You can [assign a MIDI knob to Pan or another sound slider](midi-knobs.md). The slider waits until the knob reaches or crosses its value. RibBit remembers assignments in local settings across restarts. Song format **33** and sound format **8** are unchanged.

Tests used simulated MIDI input and reopened the settings. Physical knob behaviour and the sound of the changes remain unverified.

## Changes in test 73

The [six new Mixer pedals](test-73-pedals.md) each have seven presets. All six work in **FX 1** to **FX 8**, on a four-track strip, or on **Master**.

- **Final Bell II** (Ring mod) follows the melody with **In-Tune Harmonics**.
- **Couch Co-Op** (Chorus) layers voices over chords. **Clean Sub** keeps the bass steady.
- **4xAA** (Tiny speaker) models five speakers. **Dying Batteries** makes fading notes sputter.
- **Fry Switch** (Stutter) repeats slices on a schedule or with **Hold**.
- **Astro-Matic** (Flanger) sweeps a delayed copy through the original sound.
- **The Bubbler** (Vinyl) adds wear, pops, and pitch bends. Its **Stop** slows the record to a halt.

## Changes in test 72

The [Mixer](mixing.md) has hand-painted raised plates, wider glowing faders, number-only volume displays, and angled **M** and **S** switches.

- [Dolphin Jumper (Pumper)](mixing.md#draw-a-dip) lets you draw a dip with up to eight points.
- [Milkshake (Tremolo)](mixing.md#draw-a-rhythm) plays a rhythm of 4, 8, 12, or 16 steps.
- [Hot Rod (Tube drive)](mixing.md#use-the-tube-drive) adds **Clean bass** and three drive modes.
- [16-Bit Master (Fuzz)](mixing.md#use-the-fuzz) adds **Octave** and **Starve**.
- [Grand Touring (Amp)](mixing.md#use-the-amp) lets you choose a cabinet and microphone position.
- [Chick (Maximizer)](mixing.md#use-the-maximizer) shows three-second loudness and lets you compare at matched loudness.
- [8-Bit Hero (Crusher)](mixing.md#use-the-crusher) adds seven presets alongside **Usual**.

## Changes in test 71

### The Wizard (Distortion) joins the Mixer

- **The Wizard** (Distortion) is a new 672-unit pinball pedal with eight sliders: **Gain**, **Bass**, **Treble**, **Scoop**, **Sweet spot**, **Magic**, **Speed** and **Volume**. It pairs hard-edge rock and metal distortion with a **Magic** phaser inside its feedback loop. Turn **Gain** to 0% with **Magic** turned up to use it as a clean phaser.
- Choose **Roll** for an even phaser sweep or **Shoot** to launch a deterministic pinball bounce on each note, with **Sync** to lock **Speed** to the song tempo in steps or run free in hertz. In **Shoot** mode, the red, blue and yellow bumper lights flash on hits. Flashing is automatically turned off when your system has reduced motion enabled.
- **The Wizard** ships with seven built-in presets: **Crunch**, **Scooped wall**, **Mid bite**, **Clean phaser**, **Talking dirt**, **Pinball lead** and **Wild wizard**. It works in **FX 1** to **FX 8** on **Insert** or **Send**, on four-track strips, and on **Master**. It supports row **Mix** on four-track strips and **Master**, and automation notes for all its controls. The eight sliders, **Speed** in hertz and row **Mix** slide with **Glide**; **Roll**/**Shoot**, **Sync** and **Speed** in steps change on the step.

### Mix in the row box for four-track strips and Master

- On four-track strips (**1-4**, **5-8**, **9-12**, **13-16**) and **Master**, the box beside the effect name in the row above the shelf controls **Mix** from 0% (dry) to 100% (wet, default), blended with matched latency across effects.
- Adjust **Mix** by dragging up or down, clicking to type a number, or scrolling the mouse wheel in 1% steps. A double click returns 100%, Escape cancels, and it supports **Undo**/**Redo** and gliding automation notes.
- **Shark Bite** (Compressor) stays linked two-way between the row **Mix** box and its pedal **Mix** slider. **Chick** (Maximizer), **Lily Echo** (Delay) and **Deep Ocean** (Reverb) keep the box disabled as **Insert**. Moving an effect between four-track strips and **Master** keeps its **Mix**, and moving it into **FX 1** to **FX 8** resets **Mix** to 100%.

### Export shows integrated LUFS and sample peak

- After exporting a WAV or MP3 file, the Export completion dialog shows the exported file's whole-song integrated loudness (**LUFS**, BS.1770-4 gated) and sample peak (**dBFS**) right below the folder line, rounded to one decimal place. If there is no integrated reading, such as for a file shorter than 0.4 seconds, it shows `-- LUFS`. MIDI export does not show loudness or peak.

## File versions

Test 82 uses the highest requirement that applies. Test 77 cannot open format 36. Test 76 and earlier cannot open any of these formats.

| Song contents | Format | Oldest reader |
| --- | --- | --- |
| An effect in group FX 5 to FX 8, or automation for one of those places alone | 34 | 34 |
| Any custom pad assignment, including with Track Lock on or with extra group effects | 35 | 35 |
| Any nonzero note offset, even with custom pads | 36 | 36 |

Returning every pad to its own instrument removes the custom map. The [file format](../spec/saving-and-export.md#versions-of-the-files) then depends on the other contents.

Tests 73 to 76 write version **33** for a song with any of the six new pedals or their automation. Other songs keep the earliest version their contents need. Own sounds stay at version **8**. In test 72 and older, the new parts are missing during playback. **Save** asks for another name.

Test 72 writes version **32** only when **Dolphin Jumper** (Pumper) uses a curve of your own. This applies to songs and `.pedal` presets. Other songs keep the lowest version their settings need. Your own sounds stay at version **8**.

Test 71 and older warn about version 32 songs and play without the custom curve. **Save** asks for a new name to protect the original. To share a slider version, choose **Use sliders** in test 72 and save a copy.

Test 71 adds file version **31** for songs. A sound of your own stays at format version **8** and keeps the version it had in test 70. A song gets version 31 with **The Wizard** (Distortion) or an automation note for it, a row **Mix** below 100% on an effect that has one, or settings for **Milkshake** (Tremolo) steps, **Hot Rod** (Tube drive) Clean bass or mode, **Grand Touring** (Amp) Box or Mic, or **16-Bit Master** (Fuzz) Octave or Starve. A song without these parts keeps the number it had in test 70. [Saving and export](../spec/saving-and-export.md#versions-of-the-files) lists every field that needs version 31.

Test 70 and older open a song with version 31 with the message "This song was made with a newer version. Some of it will be missing or sound different." They play it without the parts that they do not know, and **Save** asks for a new name, so the first file stays as it is.

Test 70 adds file version **30** for songs. A sound of your own stays at format version **8** and keeps the version it had in test 69. A song gets version 30 with a **Voodoo FX 3000** (EQ) band set to **Middle** or **Sides** or with **Threshold**, **Grand Touring** (Amp) set to **American clean**, **American tweed** or **British chime**, an automation note for **Grand Touring** **Model**, or **Shark Bite** (Compressor) with **Bass cut** or **Auto Gain**, or an automation note for any of these controls. A song without these parts keeps the number it had in test 69. [Saving and export](../spec/saving-and-export.md#versions-of-the-files) lists every field that needs version 30.

Test 69 and older open a song with version 30 with the message "This song was made with a newer version. Some of it will be missing or sound different." They play it without the parts that they do not know, and **Save** asks for a new name, so the first file stays as it is.

Test 69 adds file version **29** for songs. A sound of your own stays at format version **8** and keeps the version it had in test 68. A song gets version 29 with **8-Bit Hero** (Crusher), an effect in **FX 1** to **FX 8** on a non-default **Insert** or **Send**, a **Send** effect that goes to four tracks, **Hot Toad** (Filter) with **24 dB**, **Wobble**, **Follow** or **Sidechain**, **Deep Ocean** (Reverb) with **Shimmer** or an automation note for **Shimmer**, **Duck** or **Freeze**, **The Black** (Gate) with **Range** or **Sidechain**, or **Grand Touring** (Amp) with **Acoustic**, **Metal**, **Bass**, **Tiny radio**, or a **Sweet spot** automation note. A song without these parts keeps the number it had in test 68. [Saving and export](../spec/saving-and-export.md#versions-of-the-files) lists every field that needs version 29.

Test 68 and older open a song with version 29 with the message "This song was made with a newer version. Some of it will be missing or sound different." They play it without the parts that they do not know, and **Save** asks for a new name, so the first file stays as it is.

Test 68 adds file version **28** for songs and sound format version **8** for sounds of your own. A song gets version 28 only with a **Lily Echo** (Delay) that uses **Ping-pong**, **Duck**, **Tape** or a part of a step, a **Dolphin Jumper** (Pumper) that uses **Sidechain**, **Bass only** or a part of a step, a **Milkshake** (Tremolo) at a part of a step, an automation note that changes **Ping-pong**, **Duck** or **Tape** of **Lily Echo** (Delay), **Sidechain** or **Bass only** of **Dolphin Jumper** (Pumper), **Mix** or **Sidechain** of **Shark Bite** (Compressor), or changes **Left**, **Right** or **Speed** to a part of a step, or changes the **LFO** speed to ⅓ or ¼ step, or a song or saved sound with the **LFO** at ⅓ or ¼ step. All other songs keep the number they had in test 67. A sound of your own gets version **8** only with the **LFO** at ⅓ or ¼ step. Every other sound keeps the version it had in test 67.

Test 67 and older open a song with version 28 with the message "This song was made with a newer version. Some of it will be missing or sound different." They play it without the parts that they do not know, and **Save** asks for a new name, so the first file stays as it is. Test 67 and older say that a sound of your own with version 8 was made with a newer version.

Test 67 adds file version **27**. A song gets version 27 only with a **Shark Bite** (Compressor) whose **Mix** is below 100% or whose **Sidechain** is not **Off**, or with a **Lily Echo** (Delay) or **Deep Ocean** (Reverb) in **FX 1** to **FX 8** that goes into another of them. All other songs keep the number they had in test 66. A preset of **Shark Bite** (Compressor) keeps **Mix** but has no `sidechain`, and a preset has no route.

Test 66 and older open a song with version 27 with the message "This song was made with a newer version. Some of it will be missing or sound different." They play without **Mix**, **Sidechain** or the route, and **Save** asks for a new name, so the first file stays as it is.

Test 66 adds file version **26**. A song gets version 26 only with an EQ band whose type older builds do not know, a **Slope** other than 12 dB per octave, a **Shift** other than 0%, or an effect in **Master 5** to **Master 8**. An automation note that changes one of these also gives the song version 26. On the first band, a Low shelf and a High pass are still written as `shelf` and `pass`, and on the last band a High shelf and a Low pass are still written as `shelf` and `pass`, in notes as well, so a song with only these opens in older builds as before.

Test 65 and older open a song with version 26 with the message "This song was made with a newer version. Some of it will be missing or sound different." They play without the parts that they do not know, and **Save** asks for a new name, so the first file stays as it is. Tests 64 and 65 may also say that a song with an effect in **Master 5** to **Master 8** was damaged and repaired. The file is whole, and test 66 opens it whole with all its effects.

Test 65 adds file version **25**. A song gets version 25 only with an **Amp**, a **Fuzz** effect, a **Filter** with **Gain** other than 0 dB, or a **Tube drive** with **Volume** above +12 dB. All other songs keep the number they had in test 64.

Test 64 and older open a song with version 25 with the message "This song was made with a newer version. Some of it will be missing or sound different." They play it without the new part, and **Save** asks for a new name, so the first file stays as it is. A song with only an **Amp** or **Fuzz** in an automation note gets 25 too. Without any of these parts, a song has the version that it had before.

Test 64 adds no song file version of its own. The highest it knows is **24**, and test 63 opens every song of that build without a message.

A new song now has version **22**, because of the flat EQ on **Master 1**. Test 61 and newer know that. Test 60 and older open such a song with that message and play it without the EQ, and **Save** asks for a new name. Without the EQ, the song has the number that it had before.

A song with version 24 opens in test 62 and older with that message too. They play it without the effects of its four tracks together, and **Save** asks for a new name, so the first file stays as it is. The names of the new parts stay in the new file, because an app keeps names that it does not know, but the song's number becomes lower. Test 61 and older open a song with version 23 with that message too; they play without the volume, **MUTE** and **SOLO** of four tracks together, without the **Tremolo** and without the changed kinds of **EQ** bands in automation notes. Test 60 and older open a song with version 21 or 22 with that message as well; they play without the new effects or settings. A song with a **Pumper** has that message in test 59 and older, and one with effect settings, switches or EQ bands in automation notes has it in test 58 and older. The same file can sound a little different in older builds for the reasons described for test 61 and test 60.

## Older test builds

These changes affect test 70 and earlier builds and are kept here for readers using an older build.

- **Test 70:** **Voodoo FX 3000** (EQ) bands with **Threshold** or **Stereo**/**Middle**/**Sides**, a live-only **Solo** and a moving curve; **Grand Touring** (Amp) with eight models, a model picker, **Model** automation and eight built-in presets; **Shark Bite** (Compressor) with **Bass cut**, **Auto Gain** and their large-view controls; and file version 30.
- **Test 69:** **8-Bit Hero** (Crusher); **Insert** and **Send** on every effect in **FX 1** to **FX 8**, with routing to **Master**, four tracks or another **Send** effect; **24 dB**, **Wobble**, **Follow** and **Sidechain** on **Hot Toad** (Filter); **Shimmer**, **Duck** and **Freeze** on **Deep Ocean** (Reverb); **Range** and **Sidechain** on **The Black** (Gate); **Sweet spot** and a flick lever on **Grand Touring** (Amp); mixer faders in cutouts with bone-white **MUTE** and **SOLO**; the repaired **Lily Echo** (Delay) Ping-pong click; and file version 29.
- **Test 68:** **Lily Echo** (Delay) with **Ping-pong**, **Duck**, **Tape** and parts of a step in **Left** and **Right**; **Dolphin Jumper** (Pumper) with **Sidechain**, **Bass only**, a part of a step in **Speed**, the drum and curve at the right of its screen, and the spectrum view between pump view and frogs; **16-Bit Master** (Fuzz) with its new thick sound, pedal and eight presets; **Mix** and **Sidechain** automation on **Shark Bite** (Compressor); the faster **LFO** speeds at ⅓ and ¼ step; red-glass effect places and the pedal edge flash; repairs and shipped limits; and file versions 28 and 8.
- **Test 67:** **Mix** and **Sidechain** on **Shark Bite** (Compressor); the routing box that sends **Lily Echo** (Delay) and **Deep Ocean** (Reverb) in **FX 1** to **FX 8** to **Master** or into another of them; **FX 1** to **FX 8** as buttons; points for the bands on the small screen of **Voodoo FX 3000** (EQ) with the frog opening its large view; the pump view and **View** key of **Dolphin Jumper** (Pumper) with rings that glow with the beat; slider and fader caps that catch the pointer; repairs and shipped limits; and file version 27.
- **Test 66:** dragging effects between places; both names of an effect in the list, tooltips, row above the pedals and preset list; eight places on **Master**; every type on every band of **Voodoo FX 3000** (EQ) with **Slope** and **Shift** on the sixth slider; the **Off** faint point; the dial of **Dolphin Jumper** (Pumper) as an on/off switch; the delay lights and **Hot Rod** (Tube drive) flaps that finish their sound after **Stop**; choosing a rack by the headers above the columns; and file version 26.
- **Test 65:** the **Grand Touring** (Amp) and **16-Bit Master** (Fuzz) effects; own presets for effects with folders chooseable in **Settings** > **Folders**; **Gain** on **Hot Toad** (Filter) and **Volume** on **Hot Rod** (Tube drive) up to +24 dB; the **Milkshake** (Tremolo) and **Chick** (Maximizer) pedals; moving pedal screens and flaps; right-drag sideways for **Q** in the EQ spectrum; **Pass**, **Shelf** and **Bell** on more bands and file version 25.
- **Test 64:** **Reverse** and its recording and effect behaviour; the **Voodoo FX 3000** (EQ) pedal with **Band**, **Type**, **Freq**, **Gain** and **Q** sliders and its spectrum above the pedals; large views kept open across racks; grey outlines around each four tracks; messages moved to the top left; the flat **Voodoo FX 3000** (EQ) on **Master 1** of a new song; repairs and shipped limits.
- **Test 63:** four effects for each four tracks together; six rack buttons; the last-touched effect and preset rows, and the preset list; **The Black** (Gate) pedal; large views of **Lily Echo** (Delay) and **Deep Ocean** (Reverb) on Master and four tracks; **Playback Volume** as a fader with a meter; Save only for truly changed kept sounds; the **ARPEGGIATOR** showing a held chord; automation pitches and **Width** enabled by an earlier note; file version 24.
- **Test 62:** strips of four tracks with a fader, meter, **MUTE** and **SOLO**; buttons for the racks of effects; large views of **Lily Echo** (Delay) and **Deep Ocean** (Reverb); **Milkshake** (Tremolo); **Pass**, **Shelf** and **Bell** in automation notes; the **Dolphin Jumper** (Pumper) with frogs and a straight-line dial; file version 23.
- **Test 61:** Master effects and **Chick** (Maximizer); the **Hot Rod** (Tube drive) pedal; **The Black** (Gate); a large view of **Hot Toad** (Filter); a song remembers which saved sound each instrument uses; filled empty cells and half-strength rows for silent tracks; pedal sliders between rubber lips; repairs and shipped limits; file versions 21 and 22.
- **Test 60:** the **Dolphin Jumper** (Pumper); the **Voodoo FX 3000** (EQ) pedal, and the names **Deep Ocean** (Reverb) and **Shark Bite** (Compressor); a new effect showing 0%; **Save as** starting in the open folder; the Arp hint; Cmd+W on a Mac; repairs and shipped limits; file version 20.
- **Test 59:** effects in automation notes, with a large view of the compressor; fish and a moving needle in the reverb; dragging sounds between folders and a chosen folder for sounds; repairs and shipped limits; file versions 17 to 19. In tests 58 and 59 the compressor was called **Sound Eater**.
- **Test 58:** arpeggios with a setting for each pitch; pedals for the delay, filter, compressor and reverb; exact values on pedals and a sliding effect row; the two songs A and B; **Save** pressed while busy remembered for its own song; clearer chord and arpeggio rules on older songs; repairs and shipped limits.
- **Test 57:** a five-band EQ with a large view; a compressor; controls in the Edit and Mixer moving with automation; track sends in automation notes; clear-glass automation pattern chips; several fingers on a Windows touch screen; USB sticks on a Mac; own-skin **Automation** and **Automation page** colours; file versions 14 to 16 and skin format 2; repairs and shipped limits.
- **Test 56:** level meters in the **Mixer**; the arpeggiator starting with the note itself, **Pitch 1** to **Pitch 4** and 21 speeds; selected automation notes showing their values and Glide lines; own sound folders; Save asking for a new name after the old-sound warning; the newest unsaved copy first after a crash; a Mac that draws less; repairs and shipped limits.
- **Test 55:** a reverb and a filter in the **Mixer**; **Solo** in the oscillator group, **Save** for a sound, and the new order of the **Edit** panel; listening **Volume** apart from song **Master**; **Instrument colour in the notes** in **Settings** > **Skins**; the mouse wheel going by 1; a new song with only pattern 00; metal pattern chips and whole-song pictures that keep their shape; older RibBit warnings for the reverb and filter; repairs and shipped limits.
- **Test 54:** the arpeggiator and arp notes, including old **Roll** sounds; echoes in the **Mixer** with eight send boxes and a delay as the only kind of effect then; five skins and own skins with hue, brightness and saturation sliders; **Version mode**; sound folders with **IN USE** and **SAVED**; **Rec. wipes**; pattern chips with instrument colours; repairs and shipped limits.
- **Test 53:** automation notes on the back of patterns; up to four oscillators per sound and a chord from one note; drawing and saving your own waves; chords in **Record**; the new order of the two control rows; the chosen folder for songs; glass-topped notes; older-version compatibility; repairs and shipped limits.
- **Test 52:** **½ Speed** played the song at half tempo; recording followed the music with the cursor, kept the last note at **Stop**, and replaced a note from the same take; a MIDI keyboard played the **Keytar** rows with **Keytar** on; **Save new** and **Overwrite** joined the **SONG** window; each instrument number got a colour picker; MIDI export was added; **Help** joined **Options**; **Sound settings** became **Settings** with **Sound**, **MIDI** and **Folders**, with the export folder only.
- **Test 50:** the left shelf became five rows of five buttons; the **SONG** window gained a gallery of song pictures and song details; **Instrument Track Lock Mode** joined **Options**; the **Pattern Grid** gained right-button drags, double-click on an empty slot, boxes around patterns, and dropping between columns; later additions included **Undo** for 200 changes, wave display, and Escape during a slider drag.
- **Test 49:** drag column numbers with the middle or right button; **Clone** with arrow keys; double-click a stop; right-drag a stop into a note; **Stop note** on a held chord; MIDI keyboards plugged in while running; a **SONG** picture; **Save** during **Save as**; a dropped column comes whole into view.
- **Test 48 and earlier:** wait for the saved message after **Save as** on a slow drive; older release folders; each release collected its own changes and shipped limits.

## Picture sources

A locally re-signed copy of the verified 0.1.87 Mac app drew the new song, Instrument Edit, and Lead folder. The main window, Mixer, and both Pattern Grid views show the invented song Pond at midnight. The hidden app used an isolated home, muted playback, local MCP, and accessibility actions.

The Automation Grid, automation graph, Options, Rotate, Note Grid Paste, and MCP settings pictures come from a locally re-signed copy of the 0.1.86 Mac app. The hidden window used an isolated home, muted playback, and either a new song or the invented song Pond at midnight. The desktop MCP server and accessibility actions set up the views.

The Hotkey Hover Guide shows the 0.1.83 layout, which 0.1.84 also used. The song window picture comes from test 82 (`a7c87bc`). These pictures predate the move of **WRITE** to the top row.

The Tempo slider and delayed notes are from test 80. Keytar shows C Major with **Scale only** on in test 79.

The automation selection, Pads, rack, sends, pedal list, and Fuzz pictures use the packaged test 77 Mac app at `3608f6eb1296adfc2906551e4e43fbb9f3382405`. The hidden window used a separate home, muted sound, and invented data. The Amp controls picture remains from test 76.

Older pictures illustrate individual controls. Their surrounding bars and song letters predate test 76. The other seven [pedal displays](pedal-displays.md) come from test 75.

The two [MIDI knob pictures](midi-knobs.md) come from the packaged Mac build of test 74. The ZIP has SHA-256 `8e5f2310a3cb1c2c732f8a51784279f963f97cf4ea9cc062e47cc5c2dbe09a5e`. The app reported commit `1f90005815aa6fa7af59fcaa1260864198fdcf89` and `changed=no`. A locally signed copy drew a hidden window with sound muted. Each picture used an isolated home, a new song, and an invented assignment in settings.

The six updated pedals, both new editors, and the Crusher preset list come from the packaged Mac build of [test 72](https://github.com/JoeMattie/RibBit/releases/tag/0.1.0-test.72). The Mac ZIP has SHA-256 `79b9c9315dd4340e23cf919697a0525a9a5d3dd6c1a2c66a360a673cc1ad329b`. The app reported commit `e8d9d4d2cd13bd2890d63295f5244838155cb2bf` and `changed=no`. For capture, a locally signed copy drew the hidden window on the CPU with audio muted. The pictures use the invented song Pond at midnight in an isolated home. Earlier pictures retain their build labels and may show the old faders.

The remaining older pictures of the song window, export, large effects, sounds, keyboards, settings, and synth panels use test 71.

The close-up picture is a crop of the test 71 main window at the first 16 steps across all 16 tracks, showing the filled empty cells with no outline, the glass tops on plain notes, the metal keys and interval marks of the arp notes on track 15, and the arp tail that reaches the next note. The effect settings picture is a crop of the test 71 **Mixer** at the effect row and pedals while the song plays, showing the FX 1-8 buttons at the left of the sends, the six rack buttons, the effect bar with FX 1 over Lily Echo (Delay), the routing box Send to FX 2 and No preset, Lily Echo (Delay) with Ping-pong lit, Left 3 steps, Right 5 steps, Repeats 45%, High cut 6.3 kHz, Tape 30%, Duck 40% and Volume 70%, and the wider Deep Ocean (Reverb) with Length 2.4 s, Gap 20 ms, Low cut 200 Hz, High cut 6.3 kHz, Shimmer 35%, Duck 40% and Volume 70%, Sync and Freeze dark, and its right edge clipped at the right edge of the crop. The Pattern Grid picture is a crop of the test 71 main window at columns 1 to 18 and part of the next, showing the clear-glass chip of pattern 03 in the bottom row and the row labels 1-4, 5-8, 9-12 and 13-16 clipped at the left.

The song is the test song Pond at midnight, made with the app's built-in sounds, with 16 columns that hold patterns. For these pictures its Pattern Grid chips show the colours of notes and instruments; pattern 03 has a chip of metal because it has arp notes and of clear glass because it has automation notes. Instrument 6, **Arp**, has **Arp** on with the note itself first, Pitch 1 +4 st, Pitch 2 +7 st, Pitch 3 and Pitch 4 Off, and Speed 1/16, and track 15 of pattern 03 has four metal arp notes at steps 1, 9, 17 and 25 with their own chords. Pattern 03 has four automation notes: track 13 step 1 changes Cutoff and Resonance, track 15 step 9 changes Cutoff, Resonance and Track 1's send to FX 3, track 14 step 17 changes Master volume, and track 13 step 25 changes Cutoff; the last three have Glide on. Two sounds, **Warm Lead** and **Soft Bass**, are saved in **This song**. Unless a picture says otherwise, the four strips of four tracks are at 100% and are not muted or soloed. **FX 1** holds **Lily Echo** (Delay) on, with Ping-pong lit, Left 3 steps, Right 5 steps, Repeats 45%, High cut 6.3 kHz, Tape 30%, Duck 40% and Volume 70%, and it goes to **FX 2** so its routing box says **Send to FX 2**; **FX 2** holds **Deep Ocean** (Reverb) on, with Length 2.4 s, Gap 20 ms, Sync off, Low cut 200 Hz, High cut 6.3 kHz, Shimmer 35%, Duck 40% and Volume 70%, and goes to **Master**; **FX 3** holds **Hot Toad** (Filter) on, with Low chosen, **24 dB** on, Cutoff 1.2 kHz, Resonance 40%, the Ramp wave chosen, Sync on, Wobble +35%, Speed 4 steps, Follow +40%, Sidechain Track 2 and Gain +2.5 dB; **FX 4** holds **Voodoo FX 3000** (EQ) on, with band 1 Low shelf 100 Hz +4 dB Q 0.7 Middle Threshold -24 dB, band 2 Bell 250 Hz -4.5 dB Q 1.3 Sides Threshold -18 dB, band 3 Band pass 1 kHz Q 1.0 Slope 36 dB Stereo, band 4 Off 4 kHz -3 dB Q 1.6 and band 5 High shelf 10 kHz +5 dB Q 0.7 Stereo; **FX 5** holds **Shark Bite** (Compressor) on, with Threshold -18 dB, Ratio 4:1, Attack 10 ms, Release 150 ms, Gain +2.0 dB, Mix 100% Sidechain Off, Bass cut 120 Hz and Auto Gain on; **FX 6** holds **Grand Touring** (Amp) on, with American tweed, Gain 50%, Bass 50%, Mid 50%, Sweet spot 800 Hz, Treble 50% and Volume 0.0 dB; **FX 7** holds **8-Bit Hero** (Crusher) on as a pedal, with Bits 6, Rate 12 kHz, Jitter 30%, Tone 80%, Clean bass 220 Hz and Volume -2.0 dB; **FX 8** holds **Milkshake** (Tremolo) on, with Sync on, Speed 2 steps, Depth 60%, Shape 0% and Stereo 30%. Tracks 1, 2, 5, 7 and 13 send to them. The full window pictures show 18 whole numbered columns and part of the next. The main window, **Options**, sound list, sound folder, **Keytar**, **Clone** waiting, hotkeys guide, Synth display, **Settings** Folders, colour picker, automation-selected, arp-notes, Synth oscillators, effect list and routing list pictures have pattern 03 in the bottom row of column 5 chosen; unless a picture says otherwise, the E-5 note at track 13, step 1 is selected. The **effect settings** picture has pattern 03 in the bottom row of column 5 chosen while the song plays. The effect drag picture has pattern 03 in the bottom row of column 5 chosen while the song plays. The large view pictures of **Lily Echo** (Delay) and **Deep Ocean** (Reverb) have pattern 03 in the bottom row of column 7 chosen while the song plays. The large view pictures of **Hot Toad** (Filter), **Voodoo FX 3000** (EQ) and **Shark Bite** (Compressor) have pattern 07 in the bottom row of column 6 chosen while the song plays. In the other shelves that show the test song's filter, **Hot Toad** (Filter) shows Low chosen, 24 dB on, Cutoff 1.2 kHz, Resonance 40%, Ramp wave, Sync on, Wobble +35%, Speed 4 steps, Follow +40%, Sidechain Track 2 and Gain +2.5 dB, and **Voodoo FX 3000** (EQ) shows its small screen points, Band 1, Type Low shelf, Freq 100 Hz, Gain +4.0 dB, Q 0.7, Shift 0% and Threshold -24 dB on its seven sliders with **Middle** lit orange.

The **distortion-presets** picture uses the same test song with **The Wizard** (Distortion) in FX 1, default settings at Crunch, and its preset list open in place of the pedals while FX 1-8 is chosen and the song is stopped. Its menu names Defaults with the seven built-in presets; the compact boxes at the left of the sends show **1 Dist** to **8 Tremolo**. The **mix-strip** picture uses the same song with **Hot Rod** (Tube drive) in Tracks 1-4 FX 1 at Mix 50%, **Milkshake** (Tremolo) in FX 2, **16-Bit Master** (Fuzz) in FX 3 and **Chick** (Maximizer) in FX 4, with the 1-4 rack chosen and the row Mix box at 50%; the shelf shows FX 1 Hot Rod, FX 2 Milkshake and part of FX 3 16-Bit Master. The **mix-master** picture uses the same song with **Shark Bite** (Compressor) alone in Master 1 at Mix 55%, threshold -18 dB, ratio 4:1, attack 10 ms, release 150 ms, gain +2.0 dB, Bass cut 120 Hz and Auto Gain on, with the Master rack chosen; its row Mix box and pedal Mix slider both show 55%. The **mix-insert** picture uses the same song with **Lily Echo** (Delay) in Master 1, **Deep Ocean** (Reverb) in Master 2 and **Chick** (Maximizer) in Master 3, with Master 1 selected; its ordinary box is a grey disabled Insert instead of Mix.

The **export-complete** picture uses the same song in gallery view and shows the completion dialog after a WAV export to the temporary `Exports` folder, with whole-song integrated loudness -15.1 LUFS and sample peak -3.0 dBFS.

The **pedal-distortion** picture shows **The Wizard** (Distortion) alone in FX 1 while the song plays, at the Pinball lead setting: Gain 75%, Bass 45%, Treble 60%, Scoop -20%, Sweet spot 920 Hz, Magic 75%, Speed 4 steps with Shoot and Sync lit, and Volume 0.0 dB, with On lit green and the three pinball bumpers visible.

The test 71 pedal pictures use the same app, song, and pattern with only that effect in FX 1 and the song playing, except the Maximizer, which stands in Master 1 with the delay in FX 1; each is cropped to just that pedal. The picture of **Hot Rod** (Tube drive) has Drive 65%, Tone 50% and Volume 0.0 dB, with **Tube** selected and **Clean bass** off. The picture of **Lily Echo** (Delay) has Ping-pong lit, Left 3 steps, Right 5 steps, Repeats 45%, High cut 6.3 kHz, Tape 30%, Duck 40% and Volume 70%. The picture of **Hot Toad** (Filter) has Low chosen, 24 dB on, Cutoff 1.2 kHz, Resonance 40%, the Ramp wave chosen, Sync on, Wobble +35%, Speed 4 steps, Follow +40%, Sidechain Track 2 and Gain +2.5 dB, and its screen shows the sound that comes out behind the curve. The picture of **Shark Bite** (Compressor) uses a dense loud pattern on track 1 so the radar shows the squashing, with Threshold -30 dB, Ratio 10:1, Attack 1 ms, Release 500 ms, Gain +12.0 dB, Mix 70%, Sidechain Track 1, Bass cut 120 Hz and Auto Gain lit amber. The picture of **Deep Ocean** (Reverb) has Length 2.4 s, Gap 20 ms, Sync off, Low cut 200 Hz, High cut 6.3 kHz, Shimmer 35%, Duck 40% and Volume 70%, with Sync and Freeze dark, fish, a manta and bubbles swimming and the needle up while it plays. The picture of **Voodoo FX 3000** (EQ) has it in FX 1 with the test song's bands, showing Band 1, Type Low shelf, Freq 100 Hz, Gain +4.0 dB, Q 0.7, Shift 0% and Threshold -24 dB on its seven sliders, with **Middle** lit in its **Solo**, **Stereo**, **Middle** and **Sides** keys. Its small screen shows the curve, the sound below it, and a point for each band, with one chosen. Its title shows FX 1 EQ, and its name Voodoo FX 3000 stands on the circuit board. The picture of **Dolphin Jumper** (Pumper) has it in FX 1 with Sync on, Depth 70%, Speed 4 steps, Attack 2%, Hold 0%, Release 60%, Shape 50%, Shift 0%, Sidechain Track 2 and Bass only below 120 Hz. Its dial stands out with its ring lit. Its screen shows the pump view by default: the name Dolphin Jumper, Depth 70%, the line of how much sound gets through, the beat marks, the sound bright where it is heard and faint where it is pumped, and a small box riding on the line. At the right of the screen are a small drum above Track 2 and a small curve above 120 Hz. It has no FX number on it and no coarse grid. The key View stands where On was and is lit blue, and the keys are Depth, Speed, Attack, Hold, Release, Shape, Shift, Sidechain and Bass, with Sync at the right. The extra Pumper spectrum picture shows the same pedal after one click on View: the screen shows the bars of the spectrum, from low tones at the left to high tones at the right, with brighter dots floating above some bars, and View stays lit blue. The extra Pumper frogs picture shows the same pedal after a second click on View: the screen shows the jumping frogs and the bars beside them while the song plays, and View stays lit blue. The extra Pumper off picture shows the same pedal after a click on its dial with the effect off: the dial is pushed in with a dark ring, the key still says View, the screen shows only the dimmed name Dolphin Jumper, and Depth 70%, Track 2, 120 Hz and the keys stay, with Sync lit. The picture of **The Black** (Gate) has it in FX 1 with On, Threshold -18 dB, Attack 1 ms, Hold 20 ms, Release 50 ms, Range -24 dB and Sidechain Track 2, while the song plays; its two doors are open with green light between them. The picture of **Grand Touring** (Amp) has it in FX 1 with On lit green, a green lamp, a screen showing **American tweed** between its arrows, a flick lever at the right, Gain 50%, Bass 50%, Mid 50%, Sweet spot 800 Hz, Treble 50% and Volume 0.0 dB, and its gauge shows the loudness while the song plays. The **amp-picker** picture shows the open model list with **American tweed** ticked; the **amp-presets** picture shows the eight default presets **Crunch**, **Acoustic**, **American clean**, **Tweed**, **Chime**, **Metal**, **Deep bass** and **Tiny radio**. The picture of **Milkshake** (Tremolo) has it in FX 1 with On lit green, Speed 2 steps, Sync lit, Depth 60%, Shape 0% and Stereo 30%, with **Steps** on and pink bars on its screen. The picture of **Chick** (Maximizer) has it in Master 1 with On lit green, Loudness +6.0 dB, Ceiling -1.0 dB and Release 150 ms, and the display reads -7.3 LUFS above **Compare**. The shelf picture is a sharp crop of the same app with **Dolphin Jumper** (Pumper) in FX 1 and **Voodoo FX 3000** (EQ) in FX 2 in the Mixer, showing them side by side: the Pumper has Sidechain Track 2 and Bass only below 120 Hz, is in its pump view, with the line, beat marks, small box, small drum and curve at the right, and the key View lit blue; the EQ's small screen shows a point for each band, beside its Band, Type, Freq, Gain, Q, Shift and Threshold sliders with the Middle key lit orange. Most pedals with sliders have rubber lips beside them. The two-songs picture uses the same app with **Pond at midnight** in **A**, playing in the background, and **Night bus** in **B** on screen; **A** shows the triangle for the playing song, **B** is in view, and **Play** in **B** is stopped.

The test 71 effect drag picture shows the song playing with the FX 1-8 rack selected. The FX 1 **Lily Echo** (Delay) pedal is picked up by its body and held over the empty **Master 8** place, its old pedal and FX 1 button are dim, each place that can take it has a green edge, Master 8 has a green fill with Delay in it, and a small picture of the pedal hangs at the pointer. The routing box says **Send to FX 2**. Escape ends the drag. The routing list picture uses the same app, song and pattern with the Mixer open, FX 3 Hot Toad (Filter) shown and its routing box open. The box says Insert; the menu shows Insert chosen, Send to Master, Send to 1-4, Send to 5-8, Send to 9-12, Send to 13-16, Send to FX 1 - Lily Echo (Delay) and Send to FX 2 - Deep Ocean (Reverb). Behind it are the sends, faders in their cutouts, percentage boxes, MUTE and SOLO buttons, Master, the Pattern Grid with pattern 03 in the bottom row of column 5 chosen, and the effect shelf with Deep Ocean and Hot Toad. The other pictures use no effects on **Master**, no effects on four tracks, and their FX 1-8 rack is chosen, unless a picture says otherwise. The **presets** picture uses the same song with **Deep Ocean** (Reverb) in FX 2 and its preset list open while FX 1-8 is chosen; the title has an orange dot and Not saved, the routing box says Send to Master, the effect row shows FX 2 over Deep Ocean (Reverb), the heading says "My presets, 2 PRESETS FOR DEEP OCEAN (REVERB)", **My presets** is chosen, with **Pond hall** chosen in the list, and **Defaults** and **Rooms** beside it, under "For Deep Ocean (Reverb)". The list stays open. The large view picture of **Lily Echo** (Delay) has it in FX 1 with its large view open while the song plays; its send row shows tracks 1, 5 and 13 at 60%, 50% and 35% to FX 1, its routing box says Send to FX 2, and its plot shows L at 3 steps, R at 8 steps with 5 steps after L, and the Repeats points with Repeats 45% at Volume 70%. The large view picture of **Deep Ocean** (Reverb) has it in FX 2 with its large view open while the song plays; its send row shows track 2 at 35% and track 7 at 30% to FX 2, its routing box says Send to Master, and its plot shows Gap 20 ms, Length 2.4 s and Volume 70%. Its shelf shows the wider Lily Echo (Delay) with Ping-pong lit, Tape 30% and Duck 40% beside it. The large view picture of **Hot Toad** (Filter) has it in FX 3 with its large view open while the song plays; the send row shows track 1 at 80% and track 2 at 100% to FX 3. The large view picture of **Voodoo FX 3000** (EQ) has it in FX 4 with its spectrum open above the pedals while the song plays; the send row shows track 1 at 100% and track 13 at 60% to FX 4, its routing box says Insert, point 3 is chosen in green, point 4 is faint for the Off band, points 1 and 2 have small M and S badges, and the pedal below shows its small screen points, Band 3, Type Band pass, Freq 1 kHz, Gain off, Q 1.0, Slope 36 dB and Threshold off with Stereo lit orange. The Note Grid silent-track picture uses the same song with track 14 muted, and is a crop of the main window at the first 16 steps across all 16 tracks.

The large view picture of **Shark Bite** (Compressor) uses the same app with a dense loud pattern on track 1, the song playing, it alone in FX 1 with Threshold -30 dB, Ratio 10:1, Attack 1 ms, Release 500 ms, Gain +12.0 dB, Mix 70%, Sidechain Track 1, Bass cut 120 Hz and Auto Gain on, and its large view open. It shows the last four seconds of sound after Bass cut, the orange part taken away, the Threshold line at -30 dB, the Mix 70%, Sidechain Track 1, Bass cut 120 Hz and Gain +12.0 dB boxes with Auto lit green, the line Loudest in Track 1 -1.7 dB, out -6.9 dB, and the squashed bar at -25.4 dB at the right.

The **Clone** waiting picture uses the same app, song and pattern, with the note at track 13, step 1 selected and the copy on the pointer at track 6, step 9. The multi-pattern box picture uses the same app and song, with a box around the patterns in the top two rows of columns 1 to 5, **DELETE BOX** in the **Pattern Grid**, and pattern 00 shown in the **Note Grid**. The **SONG** window picture uses the same app in gallery view, with Pond at midnight open and chosen, the song picture in the left pane under the buttons, made-up folders Band and Loops and songs Night bus and First light beside it, and **..** as the first entry; Version mode is off and the buttons show **Save new** and **Export WAV, MP3 or MIDI**. The song picture shows every chip in the shape of the Pattern Grid on a plain black surround, the metal chip of pattern 03, and its clear glass. The hotkeys guide picture uses the same app, song and pattern, with the pointer over the small keys field left of **Cut**; every shelf button shows its key, the box over the notes names Space, the arrows, the erase keys, and Escape, and on this Mac Save, Cut, Copy, Paste, and All show Cmd with their letters, and the two Octave buttons show **[** and **]** at the top left. The Synth display picture uses the same app, song and pattern with the Synth panel open on **Lead**; the title row shows the number 7 with its pencil, Set notes, Copy, the sound name Lead, Save, Save as, Drum off, Arp off, Hold to hear and Close. **Arp** is off, **ARPEGGIATOR** shows Pitch 1 to Pitch 4 Off and Speed 1/16, **OSCILLATOR** has 1 **Saw** chosen, 1 is on, 2 to 4 Off, Solo off and Copy from... grey, **OUTPUT** shows **Volume** -6 dB and **Pan** Centre, and the rest of the panel stands in its new order with its defaults. Its display shows **Saw** with **Width** 50% above and the whole note's envelope below, with **Attack** 1 ms, **Decay** 300 ms, **Sustain** 100%, **Release** 120 ms, and 490 ms beside the envelope.

The **Settings** Folders picture uses the same app, song and pattern with **Settings** open on **Folders**. Its **Songs**, **Exports**, **Sounds** and **Presets** fields show the ends of the chosen paths `/Users/Shared/RibBitDocs/Documents/RibBit/My Songs`, `/Users/Shared/RibBitDocs/Documents/RibBit/Mixes`, `/Users/Shared/RibBitDocs/Documents/RibBit/My Sounds` and `/Users/Shared/RibBitDocs/Documents/RibBit/My Presets`, with the start of each clipped at the left, and **Choose…** and an enabled **Usual folder** beside each, and the line "Choosing another folder moves no file. The songs, sounds and presets in the usual folder can still be used." The panel covers the lower row, including **Options** and **Tempo**, the instrument row, the rest of the shelf, and the piano; **Record** is visible at the left of the upper control row and the first row of the shelf stays visible.

The **Settings** Skins picture uses the same app, song and pattern with **Settings** open on **Skins** in the light skin Daylight 2. The cards are **RibBit**, **Lavender**, **Candy**, **Gunmetal**, **Daylight**, **Daylight 2** (chosen) and **Make your own...**; below are the switch **Instrument colour in the notes**, off, **Change this skin...**, the line "Pictures of songs and the covers of MP3 files get these colours too.", and **Show in folder**. The word "Bit" in the logo is dark. The Skin page picture uses the saved own skin Daylight 2: its title row shows **‹ Skins**, **Daylight 2**, grey **Save**, **Rename**, **Delete**, **Back to Daylight** and **Close**; under **APP** are **Background**, **Panels**, **Buttons**, **Words**, **On and chosen**, **Record, Clear**, **Automation** and **Automation page**; under **NOTES** are Hues 134° to 104°, Brightness 30 to 71 and Saturation 77%; **INSTRUMENTS** has Strength 100%, and all notes are shown from low to high. The hint line reads "Click a colour to pick another one. Reset to default in the picker, or a double click on a slider, brings back what Daylight has."

The colour picker picture uses the same app, song and pattern with the picker open under instrument 7, **Lead**: **Hue** 315°, **Saturation** 44%, **Brightness** 100%, **Randomize**, and a grey **Reset to default**. It covers part of the piano and the right side of the bottom two rows of the left shelf. The automation-armed picture uses the same app, song and pattern with the pattern turned over to its purple back. Front notes show faintly behind the slots. An automation note at track 13, step 1 is armed and red. **Arm this note** stands lit red in the place of **Velocity** and reads **Armed: move any control**; **Record** is grey at the left of the upper row, and **Automation** is lit. **Playback Volume** is a fader at 100% for listening with no coloured edge, while the song's saved master volume stays at 100%. The list shows Instrument 7 Cutoff 1.2 kHz, Instrument 7 Resonance 40% and Master Volume 62%. An orange dot and **Not saved** stand beside the song title. The automation-selected picture uses the same app, song and pattern with the pattern turned over to its purple back, a selected automation note at track 13, step 1, and the Synth panel open on **Lead**. The selected note changes Cutoff and Resonance; both controls have a purple edge and show 1.2 kHz and 40%, while the rest of the panel shows the song's values with Arp off, Pitch 1 to Pitch 4 Off and Speed 1/16. Four automation notes stand on the back, and purple lines lead to the notes with Glide from track 13, step 1 to track 15, step 9, from track 15, step 9 to track 13, step 25, and from the left edge to track 14, step 17. **Automation** is lit purple and **Arm this note** stands in the place of **Velocity**. Pattern 03 is chosen in the bottom row of column 5. The automation-send picture uses the same app and song with the automation note at track 15, step 9 selected and the **Mixer** open. The note holds Cutoff, Resonance and Track 1's send to FX 3, and the **FX 3** send box of track 1 has a purple edge and shows 80%. The Pattern Grid above shows the clear glass of pattern 03, and Automation is lit purple. The left of the sends has the FX 1-8 buttons, the routing box says Send to FX 2, the effects row shows the six rack buttons and the effect bar with FX 1 over **Lily Echo** (Delay) and No preset, and the shelf shows **Lily Echo** (Delay) and the wider **Deep Ocean** (Reverb) with its right edge at the right edge of the window.

The Synth oscillators picture uses the same app, song and pattern with the Synth panel open on instrument 7, **Lead**, changed to four oscillators: 1 **Saw**, 2 **Triangle** with **Tune** +4 st and open in green with **2 is on**, 3 **Pulse** with **Tune** +7 st, and 4 **Sine** with **Tune** +12 st; **Arp** is off and **ARPEGGIATOR** shows Pitch 1 to Pitch 4 Off and Speed 1/16. **ALL FOUR** shows **Volume** -6 dB and **Glide** 1 step, **Solo** is off, and **OUTPUT** shows **Volume** -6 dB and **Pan** Centre. The display shows one cycle of **Triangle** with **Width** 50% and 490 ms.

The arp-notes picture uses the same app, song and pattern with the Synth panel open on instrument 6, **Arp**. **Arp** is lit green; **ARPEGGIATOR: A-4** shows Pitch 1 +4 st, Pitch 2 +7 st, Pitch 3 Off, Pitch 4 Off, and Speed 1/16, for the selected arp note at track 15, step 1. **ALL FOUR** shows **Volume** 0 dB and **Glide** 1 step; **OSCILLATOR** shows 1 **Saw** chosen, 1 is on, Solo off, and 2 to 4 **Off**, with **OUTPUT Volume** -6 dB and **Pan** Centre. The **Note Grid** shows pattern 03 with four metal arp notes on track 15, a line of intervals under each name, and the tail of the first arp note reaching the next note; the first is selected in green.

The wave-drawing picture uses the same app, song and pattern with the Synth panel open on instrument 7, **Lead**, while a wave is being drawn. **DRAW A WAVE** is green, and the display takes the place of the wave list and the display together, showing one smooth green cycle drawn in a single stroke. The title row shows the number 7 with its pencil, **Set notes**, **Copy**, the suggested name **Mine 1** with **Save** and **Cancel**, **Hold to hear** and **Close**. Oscillator 1 is chosen with the picture of the drawn wave, **1 is on**, Solo off, and 2 to 4 are **Off**; **ARPEGGIATOR** shows Pitch 1 to Pitch 4 Off and Speed 1/16; **Width** is 50%, **Output Volume** -6 dB and **Pan** Centre. An orange dot and **Not saved** stand beside the song title.

The **Version mode** picture uses the same app, song and pattern in the **SONG** window with **Version mode** ticked and **List** chosen. Pond at midnight **v3** is open; the list has `..`, **Band**, **Pond at midnight** in green with **Open now**, **3 versions** and its date, **Night bus** with **2 versions** and its date, and **First light** with its date. **Save New Version** is lit and **Save** is grey. The song picture keeps the chip shape of the Pattern Grid on a plain black surround. Behind the window, pattern 03 is chosen in the bottom row of column 5.
