<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/images/ribbit-logo-dark.svg">
  <img alt="RibBit logo" src="docs/images/ribbit-logo-light.svg" width="672">
</picture>

# RibBit

A free pattern sequencer with a built-in synthesizer. Windows and Mac first, side by side, then iPad and Android.

It is at an early stage. RibBit is not public yet. Test releases save songs and your own sounds (see [Test it on Windows](#test-it-on-windows)).

![The RibBit main window: the Songs area with boxes for a short song of repeated patterns, an eight-track, 32-step grid with notes filled by pitch and bordered by instrument, stop marks joined to the notes they end by lines in the same colours, and a crossed-out loudspeaker beside track 2 for its silent row, transport and note tools, a Synth strip showing instrument 8 and the Clap sound, a piano keyboard, and Mixer, Sound settings and About at the bottom. The Files area at the top left shows the song title Pond at midnight, a dot and Not saved for unsaved changes, Song and Save.](docs/images/main-window.png)

## What works now

The [RibBit 0.1.0-test.24](https://github.com/JoeMattie/iConsequence/releases/tag/0.1.0-test.24) release has:

- Patterns of 8 tracks and 32 steps, arranged into a song.
- **Songs** area: one box for each position. **NEW** adds an empty pattern, **CLONE** adds a copy you can change on its own, **REPEAT** plays the same pattern once more so an edit changes both, and **DELETE** takes a position out of the song; undo brings it back. Drag a box to move it, or use the up and down arrows to choose another pattern number for this position; the left and right arrows scroll the song. On touchscreens, hold a box for 0.3 seconds before dragging. **GROUP** selects several positions so you can loop, copy, paste or delete them together. Tap a box while the song plays and playback goes there when the step ends. With **Loop** on, the group repeats, or the position on screen.
- 21 built-in sounds, including drums and chord sounds; each track can play a different one. The Synth panel lets you choose a sound, change its controls, and save your own presets. Your own presets are kept as `.bit` files in `Documents/RibBit/Sounds`; you can rename or delete your own sounds from the list. Deleting a sound of your own in the Synth panel is permanent: **Delete** changes to **Really delete?** in the same place, and the question above the buttons shows the sound's whole name, such as **Really delete “Alfa”?**, also when the name is long. A press on **Really delete?** counts only if it began when the question had been there for half a second; it then removes the file directly, so it is gone for good and not in the Recycle Bin or Trash. **Rename** stays in its place beside it and does nothing while the question is there, so a click there after a click on **Delete** deletes nothing; the question goes away after four seconds without an answer, or when another sound is chosen. Your own sounds are never replaced without a click on **Replace**. **Rename** and **Delete** act on the sound marked in the list, while **Replace** acts on the sound whose name is typed. While an earlier change of a sound is still being saved, its name cannot be used for another sound, and the app says so. If you give up renaming a sound, you can use the new name again without starting the app again. In a song that was opened again, the app finds a sound of your own by its name: **Rename** and **Delete** work for a sound that you changed with **Replace**, but if you renamed the sound and gave its old name to another one, **Replace**, **Rename** and **Delete** act on the other one, so read the name in the question or in the name field. Renaming a sound leaves another instrument alone that only has the same name. A sound made with a newer version that this version can read says so when it is loaded, while one it cannot read never appears in the list and the app reports it once, until the list of unreadable files changes. A note that is still sounding keeps its old sound when you choose another.
- **Set notes** is in the instrument row, between the right arrow and **Copy**, under the grid and at the top of the Synth panel. It gives all selected notes the current instrument in one Undo step; choosing an instrument alone changes no note, and the notes stay selected. Pitch, velocity and glide stay, while empty slots, stops and breaks do not change. Notes whose instrument the song does not have get the current one too. If no instrument has the current number, nothing changes and the app says "Choose a sound first." The button is grey while no note is selected; when all selected notes already have that instrument, there is no undo step. It makes no sound. While the song plays, each changed note uses the new instrument from its next start, except a glide note that takes over a held note, which keeps the held sound's instrument.
- Each sound has **Tune** and **Fine**: Fine moves it by up to a semitone in hundredths of a semitone, shown like `+8 ct`, and adds to Tune; a sound saved before Fine gets 0. Each sound also has a **Length** control under **Envelope**: when it is on, each note of that sound ends by itself after the set time, as a stop there would, in milliseconds or in steps when **Length sync** is on. An earlier stop still releases the note first, and so does the next note unless it has glide on and the note before it is still held: then the sound slides to the new pitch and its Length time starts again. A Release fade can continue afterward. **Length** is Off by default.
- A piano keyboard you can click, and computer keys that play it when **Computer** is on. **Write** puts played notes into the grid.
- Note tools to cut, copy, paste, clear, add a stop or a pattern break, transpose by a semitone or an octave, and rotate. Drag notes to move or copy them, or drag across empty grid space to select a box. To move a note, with the Move/Copy button on Move, drag it with the left button without clicking it first, or wait a moment after the click; on Copy, the same drag copies it. To clone a note whatever the Move/Copy button says, click it, press it again right away and drag, or hold Ctrl (on a Mac also Option) before you drag. Hold Shift to draw a selection box that starts on a filled slot. **Track** and **All** select a whole track or the pattern. Undo and redo cover the last 100 song changes, but not preset management: they cannot bring back a preset file that was replaced or deleted.
- A note rings until the next note or a stop on its track. With a sound's **Length** on, it ends after that time if nothing ends it sooner; an earlier stop still releases it, and so does the next note unless it is a glide note taking over a held one, which carries the sound on and starts its Length time again. Its Release fade can continue after a stop, another note, or when Length ends the note. There are no hold marks. Cutting, clearing or undoing a note while it sounds lets it ring until the next note or stop, or until its Length is over.
- Press a note in the grid to hear it for as long as you hold it, or until its Length is over if the sound has one, also while the song plays, when **Hear tap** is on. With **Hear tap** off, tapping is silent. While the song plays, the pressed note plays on its own track and the song's next note or stop there takes over; if that next note is a glide note, the held sound slides to its pitch and keeps its own instrument. MUTE silences taps too, and so does another track's SOLO unless this track is on SOLO as well; with two unmuted tracks on SOLO, both still sound.
- Drag a note up or down with the right mouse button to change its pitch. Hold Shift to move by octaves. Each new pitch is heard as you drag, also while the song plays and with **Hear tap** off, provided the track is not silent; MUTE silences that preview too, and so does another track's SOLO unless this track is on SOLO as well. With two unmuted tracks on SOLO, both still preview. The song changes only when you let go; it is one undo step, and Escape cancels it.
- Turn the mouse wheel over a note to change its pitch: a semitone for each notch, or an octave with Shift. The note does not have to be selected. Each new pitch is heard, also while the song plays and with **Hear tap** off, provided the track is not silent. One turn over one note is one undo step; it ends when the pointer leaves the note, the wheel rests for a second, you press on the grid, or anything else changes the song.
- Carry a stop out of a note: drag the note sideways with the right mouse button. A stop follows the pointer and lands on the slot where you let go, also on another track. If there is a note or a pattern break there, the stop replaces it. The note you started from stays as it is. Dropping the stop is one undo step when it changes something; dropping it on another stop changes nothing and adds no undo step, so pressing Undo afterward takes back the previous edit. Escape, or letting go outside the grid or on the slot where you started, changes nothing.
- Right-click a filled slot to erase it. A right click erases only when you let go without dragging. Right-click an empty slot to place a copy of the whole selection: its top left corner goes into the slot you clicked, **Gaps erase** (on at first) decides whether its empty slots erase what is there, and the selection stays where it was so you can place several copies in a row. Each copy that changes the pattern is one undo step; a copy that changes nothing adds no undo step, so pressing Undo afterward takes back the previous edit. A copy that overlaps its selection can change what the next right-click copies; at the right or bottom edge, anything that does not fit is left out. A selection with no note or stop, such as one that holds only a pattern break, copies nothing.
- Transport controls: **To start**, **Play**, **Stop**, **Loop**, step forward and back, tempo, shuffle and velocity.
- Switches for **Auto step**, **Gaps erase**, **From start**, **Hear tap**, **Hear step**, **Vel. to all** and **Tap jumps**, plus a **Playhead** style button.
- Sound through your computer's sound device. The line at the bottom shows the device, the buffer, the delay and how many times the sound dropped out; **Sound settings** chooses the buffer. Changing the sound device or the buffer size while the song plays no longer clicks, and neither does closing the app. If your sound device has a delay of more than 0.2 seconds, as some wireless headphones have, the sound may still be cut off when you change the device or the buffer size or close the app. When the computer is close to its limit, a line under **Play** shows the percentage of what the computer can do, from 60% up. When the sound keeps dropping out under a heavy load, the line says to try a larger buffer in **Sound settings** or fewer notes at once. The app stops nothing and changes no setting. Open panels and the **SONG** window cover the line; **Sound settings** shows its own copy.
- **Mixer** at the bottom, next to **Sound settings**, opens a mixer with a volume fader for each of the 8 tracks and one for the whole song (**Master**). You hear a fader while you move it, also while the song plays, and one drag is one undo step. Double-click a fader for the volume of a new song, or click its number to type one.
- **MUTE** and **SOLO** for each track are in the mixer, under its fader. MUTE lights up red and SOLO yellow, with the words and a bar as well, so colour is not the only sign. A muted track is silent. While any track is on SOLO, you hear only tracks on SOLO that are not muted, so MUTE wins over SOLO. A track fades out and in quickly without a click, and its notes go on underneath, so it comes back in time. Each press is one undo step. The grid and the mixer mark every silent track with the same crossed-out loudspeaker sign, including tracks silenced because another one is on SOLO; empty slots on a silent track are hollow. A tooltip and a screen reader say why the track is silent: it is muted, or another track is on SOLO. A track that is heard has no sign, also when its fader is at 0. They also silence taps, piano keys, the Step buttons, Hold to hear and the preview of a pitch changed by dragging or the mouse wheel.
- A note's fill shows its **pitch** and its border shows its **instrument**. There are 20 instrument colours before they repeat, the instrument's number in the Synth strip has the same colour, and the number stays on every note, so colour is not the only sign. The text, glide mark and loudness bar on a note are white or near black, whichever is easier to read on its fill.
- A line runs from a note to the stop that ends it, in the colours of the note. The stop takes the same fill and border; a stop that ends no note is grey. No line crosses a pattern break. The line is worked out from the pattern, so it is not saved and not an undo step.
- **Files** area and **Song** window: the corner shows the song title, a dot for unsaved changes, and **Song** and **Save** buttons. **Song** opens the SONG window with the title, author and comment fields, **New**, **Open**, **Save**, **Save as**, **Export project file**, **Export WAV**, and the list of songs in the Songs folder, newest first. Save asks for a name and place the first time, suggesting the title, and after that writes over the same file without asking, unless another program has changed that file since the song was opened or saved here; then Save asks again before replacing it. Save also asks for a new name when the song was opened from a newer version or from a damaged file that was repaired. Save as asks for a new name and goes on in the new file. **Open other** opens a song from anywhere else, and a song file can be dropped on the window. Once a song is open, whether from **Open**, a double click in the list or **Open other**, the SONG window closes and the grid shows the song. The same goes for Ctrl+O and a song dropped on the app. If the song does not open or you press Cancel, the window stays. **Delete** asks first, and its answer counts only after the question has been there for half a second, as for every answer that throws something away; it then asks the system to move the file to the Recycle Bin on Windows or the Trash on Mac. When the system will not put it there, for example because recycling is switched off for a Windows drive, the song stays where it is and the app says so; on Windows, this guard stops the delete only when Windows says beforehand that it will not recycle the file. If the drive holding the song has gone away when Delete runs, the app can take the missing file for deleted and show no message, though the song is still on the drive. The one case we know of where Windows does not say beforehand and a song may still be deleted for good is a song larger than the whole Recycle Bin on Windows, and nobody has tried that. **Export project file** writes a copy to send to someone, an ordinary `.rib` file; you keep working in your own file and the dot stays as it was. **Export WAV** asks for a name and place and writes the whole song as a 16-bit WAV file, and the last sounds fade out. It names the tracks with notes left out because of MUTE or SOLO. It refuses a song before asking for a name when it has no notes, when every track with notes is muted or silent because of SOLO, when the notes have no instrument, or when Master's volume is at 0 or every track with notes has its volume at 0; a song that renders silent for another reason, such as an instrument's own volume at 0, is refused after the name is asked. Playback stops when the export starts, and the box shows the percentage with Cancel; Cancel or Escape stops it and leaves no file. At the end, **Show in folder** takes you to the file, and the dot stays as it was.
- **Files and recovery:** songs are `.rib` files and your own sounds are `.bit` files. Songs are kept in `RibBit/Songs` inside your Documents folder, and Save as can put one anywhere else; your own sounds are in `RibBit/Sounds`. Exports start in `RibBit/Exports` the first time, and in the last folder used for an export after that. The folders are made when first needed. While a song has unsaved changes, the app writes a recovery copy on this computer, usually at most about 10 seconds behind; it waits about five seconds after a change before writing a copy, and a slow drive can take longer. If recovery copies cannot be written, for example because the disk is full, the app warns once and keeps trying, and copies can then be further behind until one is written again. Recovery needs a completed copy: if the app stops before the first copy is finished, a new song has nothing to recover. If the app stops before you save and a completed copy is there, the next start offers to recover that song, delete the copy or leave it for later. A recovered song opens with the unsaved dot, and its first Save offers Save as before it replaces the original file. Recovery copies and settings live in the app's own `PatternSequencer` folders on this computer, not in Documents; on Windows, recovery copies are in Local AppData and settings are in Roaming AppData.
- **About**, which shows the RibBit logo, the version, the commit and the licences.

![A close-up of the grid: the first 16 steps of a beat, with notes filled by pitch and bordered by instrument, stop marks joined to the notes they end by lines in the same colours, and a crossed-out loudspeaker beside track 2 for its silent row.](docs/images/grid-close-up.png)

![The Synth panel open for the Major Pad sound: its controls in groups from Wave to Output, with the grid and transport still visible above. Under Sound, Fine is +8 ct; under Envelope, Length sync is On and Length is 4 steps, and the name shows Major Pad (changed).](docs/images/sound-panel.png)

![The Mixer panel open: a volume fader and percentage for each of the eight tracks and for Master, with a MUTE and a SOLO button under each track's fader, and the song's grid and transport still visible above. MUTE is red and on for tracks 2 and 7; SOLO is yellow and on for tracks 5 and 7; tracks 1, 2, 3, 4, 6, 7 and 8 show the crossed-out loudspeaker sign for a silent track.](docs/images/mixer.png)

![The SONG window below the top row: Title Pond at midnight, an empty Author field and a comment, buttons for New, Save, Save as and Export project file, and the list of songs newest first with Pond at midnight selected; Open, Open other and Delete are below.](docs/images/song-window.png)

![The About panel: the RibBit logo above buttons for Licence of our code, Notice and Other people's code, then the version and commit below them, and the licence text beside them.](docs/images/about.png)

Pictures are drawn by the app itself without opening a window, from `main` at commit `9ff2e5c1`, in the same page drawing that `RibBit --picture=page.png` uses, and saved with its `savePicture` path (see [app/README.md](app/README.md)). The song was built with the app's own editing commands, using eight of its built-in sounds; the main window has track 2 muted so the grid shows a silent track, the mixer picture has the mixer panel open with MUTE on tracks 2 and 7 and SOLO on tracks 5 and 7, the Synth panel picture has Major Pad open with Fine at +8 ct, Length sync on and Length set to 4 steps, the SONG window picture has made-up songs in its list, the About picture shows the About panel, and the close-up is a crop of the main window picture. The main window and Synth panel pictures predate **Set notes** and do not show it; they will be redrawn later.

## What is coming (not built yet)

- **Exporting songs as MP3 or MIDI**: MP3 and MIDI export are not built yet; the Windows MP3 writer exists in code.
- **Live recording**, with **SLOW** and **METRO**.
- Further ahead are an effects rack and automation, and later a step sequencer inside a sound and drawing your own waveforms.
- iPad and Android versions, after Windows and Mac.

The [feature spec](docs/spec/feature-spec.md) describes what the first version must do; [docs/architecture.md](docs/architecture.md) explains how the parts fit together.

## Test it on Windows

Test builds are on the [Releases](https://github.com/JoeMattie/iConsequence/releases) page. The newest release is the one to try. The repository is private for now, so you need a GitHub account that can see it. Test builds are for 64-bit Windows 10 (version 1607 or later) or Windows 11. There is nothing to install.

1. Open the newest release. Its text says what is new, what is missing and what is known to be wrong.
2. Under **Assets**, download the zip whose name ends in **Windows.zip**.
3. Close RibBit if it is open.
4. Right-click the zip and choose **Extract All**. Windows suggests a new folder with the name of the zip at the end of the path. Take that last part away, so that the path ends with a folder you keep, such as Downloads. Then you get a folder called RibBit in there. Don't start the app from inside the zip.
5. Open the folder RibBit and start **RibBit**.
6. Choose **About** at the bottom right, and check that it shows the same version as the release and the first 7 characters of the commit shown in the release text.

Do the same with the next release, and it goes over this one. If Windows asks, let it replace the files. The folders of releases before 0.1.0-test.23 have the version in their names, so they stay beside it. Your songs and your own sounds are in `Documents\RibBit`, and unpacking does not touch them.

The app isn't signed yet, so Windows may stop it with a warning. The warning is there for good reason, because Windows cannot tell who made the file. If you are not sure that yours came from that release, delete it and ask the maintainer.

The zip for Mac is not for testers yet. By default, macOS does not simply open a downloaded app that isn't signed and notarized. [Builds for testers](docs/test-builds.md) explains this, and how a release is made.

**Windows 10 is not tested automatically.** GitHub has no Windows 10 machines, so every build is tested on Windows Server 2022, the closest one it has. We also check that the app asks for nothing that Windows 10 lacks, as far as Microsoft documents it. Only a real Windows 10 PC can prove that it runs there, so please [report](../../issues) what you see, with the version and commit from **About**.

If the sound crackles, open **Sound settings** at the bottom of the page and choose a larger buffer. The line at the bottom shows the device, the buffer, the delay and how often the sound dropped out.

## Build it

You need CMake 3.25 or later, a C++20 compiler and Python 3.

`main` is RibBit and can save songs. It may differ from the newest test release. To build from the same source as the test release, check out the tag of the newest release before the submodule step; replace `<release-tag>` with the tag shown on the [Releases](https://github.com/JoeMattie/iConsequence/releases) page:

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

On a Mac with Apple silicon, [app/mac/README.md](app/mac/README.md) shows how to make and open the Mac app. The hosted builds test on Windows only, so please run the tests on a Mac if you have one. The `dev` preset builds the same libraries and tests in Debug, without the app; `app-release` builds the app in Release. [AGENTS.md](AGENTS.md) has more commands, including the `memory-check` and `thread-check` presets, [docs/architecture.md](docs/architecture.md) explains how the parts fit together, and [app/README.md](app/README.md) covers the screens.

## Where to read more

- [Feature spec](docs/spec/feature-spec.md): what RibBit must do.
- [Architecture](docs/architecture.md): how the parts fit together.
- [Stack and licence decision](docs/decisions/stack-and-licence.md): why JUCE and Apache-2.0.
- [Builds for testers](docs/test-builds.md): how a release is cut for Windows and Mac.
- [Contributing](CONTRIBUTING.md): how to help, and the rules for changes.

## Licence

The code in this repository is under [Apache-2.0](LICENSE). See also [NOTICE](NOTICE).

Apache-2.0 covers only the code in this repository. JUCE is not included and is not covered. It is fetched separately from its makers, who offer it under the AGPLv3 or the JUCE licence. Anyone who builds this app must choose one and follow it. Our released apps use JUCE under the JUCE 9 Starter licence.

The licences of the other code inside the app come with every download, and are in the app under **About**.

Want to help? Start with [CONTRIBUTING.md](CONTRIBUTING.md).
