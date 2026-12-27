<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/images/ribbit-logo-dark.svg">
  <img alt="RibBit logo" src="docs/images/ribbit-logo-light.svg" width="672">
</picture>

# RibBit

A free, open-source pattern sequencer with a built-in synthesizer for Windows and Mac, with iPad and Android planned after them. Write patterns of notes with the mouse, computer keyboard or a MIDI keyboard, arrange them in a song, shape the sounds and mix up to 16 tracks, then export WAV or MP3.

**RibBit is early and may have bugs.** Test releases save songs and your own sounds (see [Test it on Windows](#test-it-on-windows)).

**Download:** [Download RibBit 0.1.0-test.46, the newest Windows test build](https://github.com/JoeMattie/RibBit/releases/tag/0.1.0-test.46) for 64-bit Windows 10 (version 1607 or later) or Windows 11. The zip needs no installer. The zip for Mac is not for testers yet.

![The RibBit main window: at the top left the RibBit logo, made of small squares with thin gaps between them, the song title Pond at midnight, Song and Save; beside them the Pattern Grid with four rows of patterns and 18 whole numbered columns, 16 of them with patterns, and part of the next column at the right, where patterns and empty slots can stand in any row, the four rows numbered 1-4, 5-8, 9-12 and 13-16, and each pattern is a small picture of its own 32 steps and 4 tracks in the colours of its notes, dark when few slots are filled and brighter with more; pattern 03 in the bottom row of column 5 is chosen with a green frame. Below is the Note Grid, with 16 tracks and 32 steps of small raised keys for the patterns of column 5, and solid black lines after tracks 4, 8 and 12; low notes are dark and high notes are light, louder notes stand higher, notes have borders in the colour of the instrument, a tail behind each note, in its own colour, shows how long it rings and how it fades, and all stop marks are grey. Below the Note Grid are the two rows of controls: Play, with a green outline, is right after To start in the upper row. Undo and Redo are right after Loop, followed by Velocity, Glide, Tempo and Volume, with Volume at 100% and the big Mixer button at the right end of both rows. In the lower row, to the right of the button grid, are Cut, Copy, Paste, Shuffle %, Slower, Faster, Track, All, Drag: Move and Options. The button grid at the bottom left has four rows: Clear, with a red outline, Clone, Clone → and two Step buttons on the first row; two Rotate buttons, Select, Break and Stop note on the second row; and ten pitch buttons below. A Synth strip showing instrument 1, the Kick sound and Set notes, and a piano keyboard with a small overview above it are beside it. The chosen pattern in the Pattern Grid and the frame and track number 13 of the selected slot are RibBit green.](docs/images/main-window.png)

## What it can do

- **Patterns and songs:** make patterns of 4 tracks and 32 steps, with four patterns playing together in four rows: 16 tracks in all. Slots in the Pattern Grid are as big as slots in the Note Grid, the buttons beside it are taller, and the Note Grid is slightly less tall to make room. A long song opens with 18 whole columns and part of the next one at the edge. After the mouse wheel or a drag to the edge, the Pattern Grid stays exactly where it stops, also with a column cut off at the side, and a click on a cut column brings all of it into view. While the song plays, the grid follows the music, with the playing column and the one after it in view, until you scroll away from the column that plays, except while the last column plays or while the screen stays at a chosen empty slot or a right-click copy. In test 45 and earlier, the grid slid on by itself until the columns fitted. The Pattern Grid also stays where you scrolled it when you remove or move another column, or write a note into an empty row. In test 46 and earlier, it could jump to the chosen column then. Arrange them in the Pattern Grid, drag patterns and columns, copy a pattern by dragging with Ctrl or the middle mouse button, right-click an empty slot to put a copy of the chosen pattern there and select it, then right-click another empty slot to copy the selected copy with your changes, right-click a pattern to take it out, group columns, and clone or repeat patterns. Each pattern brightens as more of its slots are filled, with full colour from 26 filled slots on; a note fills its own slot and those after it where it still rings. If you take out the copy you just made with a right click or **DELETE**, the pattern you copied from is selected again, as after Undo, unless you have selected something else since.
- **Songs from all your folders:** the list in the SONG window shows songs from the Songs folder and from every other folder where you saved or opened a song, also after a restart. An export does not add its folder, and folders inside a folder or beyond the 50 most recently used are left out. A song from another folder shows its folder below its name, and songs with the same name in different folders stay apart. If a folder is gone, open the SONG window again when it is back.
- **Editing notes:** enter notes in the Note Grid or with the clickable piano, the **Keytar**'s two rows of keys, the computer keyboard or a MIDI keyboard. To write notes with the computer keyboard, turn on **Computer** and **Write**. **Computer** is off at first. With **Keytar** on, **Z**, **A** and **F** play C, E and G. On the piano, the letters stay as they are. The dark keys of both rows are the same black, and above them is a small overview that is a copy of them, with no gaps, light and dark keys by root and scale, and a gold dot on every C. Move or copy notes by dragging. During a drag of notes, press or release Ctrl (on a Mac also Option) at any time. If the key is down when you let go, the notes are cloned; if not, the **Drag: Move** or **Drag: Copy** setting decides. The box around the place where the notes will land is white when they move and red when they are cloned. Right-click an empty slot to place and select a copy, change pitch with the mouse wheel or right button, cut, copy, paste or transpose selected notes, or use **Stop note** to put a stop on every selected track and end a chord. Drag across empty space or hold Shift to draw a selection box: it has one plain outline around the slots it selects, red while you draw it and green when you let go. The button grid at the bottom left has four rows: **Clear**, **Clone**, **Clone →** and both **Step** buttons; both **Rotate** buttons, **Select**, **Break** and **Stop note**; and ten buttons that move notes up or down. **Clone** puts a copy of what is selected on the pointer in a red box, and a click in the Note Grid places it. The copy stops at the edges of the grid, so the whole selection stays inside. Escape, a right-click or a second press on **Clone** puts the copy away, and clicking the slot where the original is ends **Clone** and changes nothing. **Clone →** copies the selection right behind itself, over what is there, also an **END**. Each press goes on to the right, and each press that changes the pattern is one undo step. What does not fit at step 32 is left out and is not selected. **Select** marks the slot of the cursor, then a click, **Step** or the arrow keys marks a second slot, and a second press on **Select** selects everything between them on every track. A click or drag stops at the edges of the grid, and **Step** and the arrow keys stop at the edges and do not wrap. Escape or a right-click brings back what was selected before. Selecting changes no notes and is not an undo step. While **Clone** or **Select** waits, its button is red and most other editing buttons are grey, including Undo, Redo, Cut, Copy, Paste, Track, All, Glide and Set notes. The song plays on, and the Note Grid stays on the same column until you finish. The piano still sounds but writes nothing, and Play works. In test 46, MUTE, SOLO and Velocity do nothing while **Clone** or **Select** waits, although they are not grey; they work again when you finish or press Escape. Choosing another pattern, column or row, **GROUP**, or opening a panel, window or **Options** ends both. The first row of the button grid, **Clear**, **Clone**, **Clone →** and both **Step** buttons, works while the Mixer is open, and Escape first ends **Clone** or **Select** and then closes the Mixer.
- **MIDI keyboards:** connect a MIDI keyboard before you start RibBit. Its keys play the current instrument, and with **Write** on they write notes and chords in the Note Grid like the keys on the screen; several keyboards play side by side. How hard you hit a key sets the velocity of its note, and the Velocity slider does not change it. Keys below C-0 and above C-7 do nothing. A new key press counts only while RibBit is in front, with no question, SONG window or export open, and a key press that reaches RibBit more than a second late does nothing. While you type a number, such as Tempo or a volume in the Mixer, MIDI keys still play, and with **Write** on they also write notes. New key presses do nothing while a menu or the system's file window is open. A key pressed right after it closes counts at once, so a note played then is not lost. If RibBit cannot use a keyboard, it says so, and the last line of Sound settings shows what your keyboard sent last. Knobs, pedals, the pitch wheel and other messages do nothing yet. The Sonicware ELZ_1 has been tried on Windows: its keys, velocity and chords worked.
- **Sounds:** choose from 21 built-in sounds, edit them in the Synth panel, and save your own presets as `.bit` files. Every wave except **Hiss** and **Clap** has a **Width** control beside **Glide**, from 5 to 50%. At 50% the wave is as it always was, and lower values make the first half of each cycle shorter, which sounds thinner. Up to 0.1.0-test.46, only **Pulse** has a Width. The old Square, Pulse 25, Pulse 12 and Pulse 6 waves are now Pulse at 50, 25, 12.5 and 6.25%, and old songs and sounds open with those widths and sound as before. With any other Width, versions that do not know it warn that the file comes from a newer version, play the nearest old wave or the plain one, and ask for a new name at the first Save so your file stays as it is.
- **Volume and mixer:** **Volume**, between **Tempo** and **Mixer**, is the volume of the whole song. It is the same as **Master** in the mixer, so both always show the same number and move together. Drag the slider, click it to jump there, double-click it for 100%, turn the mouse wheel over it, or click its number to type one. One drag is one undo step, and so is a double-click; one **Undo** brings back exactly the volume from before. A right-click on **Volume** moves it too, as on **Tempo**; **Undo** brings it back. As with **Master**, the volume is saved with the song, and an export is as loud as you have set it. **Mixer** sets the volume of each of the 16 tracks and Master, with MUTE and SOLO and a clear sign on every silent track. MUTE lights grey and SOLO yellow.
- **Playing:** start and stop, loop, shuffle and jump by tapping a pattern or column; hold several keys at once to hear them together, up to 4 keys in a pattern row. With **Write** on, keys held together write a chord on one step, ordered by pitch, and one Undo removes the chord. Turning a sound control in the Synth panel does not end the chord you hold: hold C and E, turn **Width** and press G, and all three notes are on the same step. Undo goes back one part at a time: first G, then the turn, then C and E. Undo and Redo of that turn do not end the chord either: hold C and E, turn **Width**, press **Undo** and then G, and G joins C and E. In test 46, a change of **Volume**, **Tempo** or **Velocity** while a key is down still ends the chord, and so does Undo or Redo of such a change, so the next key can replace one of its notes. Undo brings the note back. This will change in a later build. With **Auto step** on, if you hold a chord on a MIDI keyboard and undo a turned control, **Velocity** jumps to how hard you hit the lowest key, and the next note from the keys on the screen then gets that velocity. For separate melody steps, turn on **Auto step** behind **Options** first. It is off at first. Then play keys in quick succession, also when the next key goes down before the last one goes up. Each melody note has its own Undo step. Preview notes in the Note Grid while the song plays without taking any notes away from it, though a keyboard key takes over its assigned track and can cut short a sounding song note.
- **Undo and recovery:** **Undo** and **Redo** are directly to the right of **Loop**, also while the Mixer, the Synth panel, Sound settings or About is open. Undo and redo cover up to 100 song changes, keeping the column that plays and the one on screen, with Undo of a right-click copy leaving the Pattern Grid where it is; save `.rib` song files and recover unsaved work after a crash.
- **Export:** export a song as WAV (16 or 24 bits) or, on Windows, MP3; a Mac cannot make MP3 files yet.
- **Look:** notes show pitch with their fill, instrument with their border and velocity with their height; 99 instrument colours, stops joined to their notes, and notes and stops drawn as small raised keys; **Play** has a green outline and **Clear** a red one, and solid black lines separate the four patterns of tracks in the Note Grid.

This is a short overview. The [RibBit manual](docs/manual.md) lists everything that works now in detail and is kept up to date.

## What is coming (not built yet)

- **Exporting songs as MIDI**, and as MP3 on a Mac.
- **Live recording**, with **SLOW** and **METRO**.
- Further ahead are an effects rack and automation, and later a step sequencer inside a sound and drawing your own waveforms.
- iPad and Android versions, after Windows and Mac.

The [feature spec](docs/spec/feature-spec.md) describes what the first version must do; [docs/architecture.md](docs/architecture.md) explains how the parts fit together.

## Test it on Windows

Test builds are pre-releases on the [Releases](https://github.com/JoeMattie/RibBit/releases) page. The newest pre-release is the one to try. Test builds are for 64-bit Windows 10 (version 1607 or later) or Windows 11. There is nothing to install.

1. Open the newest release. Its text says what is new, what is missing and what is known to be wrong.
2. Under **Assets**, download the zip whose name ends in **Windows.zip**.
3. Close RibBit if it is open.
4. Right-click the zip and choose **Extract All**. Windows suggests a new folder with the name of the zip at the end of the path. Take that last part away, so that the path ends with a folder you keep, such as Music. Then you get a folder called RibBit in there. Don't start the app from inside the zip.
5. Open the folder RibBit and start **RibBit**.
6. Open **Options** at the right end of the lower row, choose **About**, and check that it shows the same version as the release and the first 7 characters of the commit shown in the release text.

Do the same with the next release, and it goes over this one. If Windows asks, let it replace the files. The folders of releases before 0.1.0-test.23 have the version in their names, so they stay beside it. Your songs and your own sounds are in the folders `Songs` and `Sounds` beside `RibBit.exe` (or in `Documents\RibBit` if RibBit cannot save beside itself, for example in Program Files), and unpacking does not touch them. If you unpack the new release into another folder instead, it brings them over from the old one, sometimes after asking. Do not keep the folder in Downloads, because Windows can be set to delete old files there. Removing the folder also removes the songs and your own sounds stored in it. Songs and sounds in `Documents\RibBit` remain there.

On Windows, if RibBit could read a song from outside the RibBit folder only in part, Save, Save as and Export project file will not replace any existing file inside the RibBit folder, including Songs and Exports, because it could be the only complete copy. Choose a name that is not taken.

The app isn't signed yet, so Windows may stop it with a warning. The warning is there for good reason, because Windows cannot tell who made the file. If you are not sure that yours came from that release, delete it and download it again from the Releases page of this repository, or ask in an issue. For a security hole, do not use a public issue: report it privately through GitHub's private vulnerability reporting, as [SECURITY.md](SECURITY.md) says.

The zip for Mac is not for testers yet. By default, macOS does not simply open a downloaded app that isn't signed and notarized. [Builds for testers](docs/test-builds.md) explains this, and how a release is made.

**Windows 10 is not tested automatically.** GitHub has no Windows 10 machines, so every build is tested on Windows Server 2022, the closest one it has. We also check that the app asks for nothing that Windows 10 lacks, as far as Microsoft documents it. Only a real Windows 10 PC can prove that it runs there, so please [report](../../issues) what you see, with the version and commit from **About**. For a security hole, report it privately through GitHub's private vulnerability reporting, not in a public issue, as [SECURITY.md](SECURITY.md) says.

If the sound crackles, open **Options** and choose **Sound settings**, then choose a larger buffer. **Sound settings** shows the device, the buffer, the delay and how often the sound dropped out.

Please report bugs and other problems on the [issues page](../../issues), with the version and commit from **About**. Do not report security holes in a public issue: report them privately through GitHub's private vulnerability reporting, as [SECURITY.md](SECURITY.md) says.

## Build it

You need CMake 3.25 or later, a C++20 compiler and Python 3.

`main` is RibBit and can save songs. It may differ from the newest test release. To build from the same source as the test release, check out the tag of the newest release before the submodule step; replace `<release-tag>` with the tag shown on the [Releases](https://github.com/JoeMattie/RibBit/releases) page:

```sh
git fetch --tags
git checkout <release-tag>
git submodule update --init --depth 1
cmake --preset app
cmake --build --preset app
ctest --preset app
```

Everything except the screens and the sound device also builds and runs its tests without JUCE:

```sh
cmake --preset release
cmake --build --preset release
ctest --preset release
```

On a Mac with Apple silicon, [app/mac/README.md](app/mac/README.md) shows how to make and open the Mac app. The hosted builds run the tests on Windows and on a Mac. The `dev` preset builds the same libraries and tests in Debug, without the app; `app-release` builds the app in Release. [AGENTS.md](AGENTS.md) has more commands, including the `memory-check` and `thread-check` presets, [docs/architecture.md](docs/architecture.md) explains how the parts fit together, and [app/README.md](app/README.md) covers the screens.

## Where to read more

- [RibBit manual](docs/manual.md): everything that works now, in detail.
- [Feature spec](docs/spec/feature-spec.md): what RibBit must do.
- [Architecture](docs/architecture.md): how the parts fit together.
- [Stack and licence decision](docs/decisions/stack-and-licence.md): why JUCE and Apache-2.0.
- [Builds for testers](docs/test-builds.md): how a release is cut for Windows and Mac.
- [Contributing](CONTRIBUTING.md): how to help, and the rules for changes.
- [Security](SECURITY.md): how to report a security hole privately.

## Licence

The code in this repository is under [Apache-2.0](LICENSE). The RibBit name, the frog and the logo are Joe Mattie's and are not part of the free licence; only the code is free, and a changed version of the app needs its own name and picture. See [NOTICE](NOTICE).

Apache-2.0 covers only the code in this repository. JUCE is not included and is not covered. It is fetched separately from its makers, who offer it under the AGPLv3 or the JUCE licence. Anyone who builds this app must choose one and follow it. Our released apps use JUCE under the JUCE 9 Starter licence.

The licences of the other code inside the app come with every download, and are in the app under **About**.

Want to help? Start with [CONTRIBUTING.md](CONTRIBUTING.md).
