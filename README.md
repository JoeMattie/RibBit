# iConsequence

A free pattern sequencer with a built-in synthesizer. Windows and Mac first, side by side, then iPad and Android.

It is at an early stage: the area marked "Coming later" does nothing yet.

![The iConsequence main window: the Songs area with boxes for a short song of repeated patterns, an eight-track, 32-step grid with a beat of coloured notes and grey stop marks, transport and note tools, a Synth strip showing instrument 8 and the Clap sound, a piano keyboard, and Mixer, Sound settings and About at the bottom. Files is marked Coming later.](docs/images/main-window.png)

## What works now

The newest Windows test build has:

- Patterns of 8 tracks and 32 steps, arranged into a song.
- **Songs** area: one box for each position. **NEW** adds an empty pattern, **CLONE** adds a copy you can change on its own, **REPEAT** plays the same pattern once more so an edit changes both, and **DELETE** takes a position out of the song; undo brings it back. Drag a box to move it, or use the up and down arrows to choose another pattern number for this position; the left and right arrows scroll the song. On touchscreens, hold a box for 0.3 seconds before dragging. **GROUP** selects several positions so you can loop, copy, paste or delete them together. Tap a box while the song plays and playback goes there when the step ends. With **Loop** on, the group repeats, or the position on screen.
- 21 built-in sounds, including drums and chord sounds; each track can play a different one. The Synth page lets you choose a sound, change its controls, and save your own presets for the session. A note that is still sounding keeps its old sound when you choose another.
- A piano keyboard you can click, and computer keys that play it when **Computer** is on. **Write** puts played notes into the grid.
- Note tools to cut, copy, paste, clear, add a stop or a pattern break, transpose by a semitone or an octave, and rotate. Drag notes to move or copy them, or drag across empty grid space to select a box. Hold Shift to draw a selection box that starts on a filled slot. **Track** and **All** select a whole track or the pattern. Undo and redo cover the last 100 song changes, but not preset management: they cannot bring back a preset that was replaced or deleted.
- A note rings until the next note or a stop on its track. There are no hold marks. Cutting, clearing or undoing a note while it sounds lets it ring until the next note or stop.
- Press a note in the grid to hear it for as long as you hold it, also while the song plays, when **Hear tap** is on. With **Hear tap** off, tapping is silent. While the song plays, the pressed note plays on its own track and the song's next note or stop there takes over.
- Click a note, press it again within the double-click time of your computer, hold, and drag up or down to change its pitch. Press Shift after the second press to move by octaves; holding it earlier selects cells instead. Each new pitch is heard as you drag, also while the song plays. The song changes only when you let go; it is one undo step, and Escape cancels it. Dragging is heard even with **Hear tap** off.
- Right-click a filled slot to erase it, or right-click an empty slot to place a copy of the selected note or stop. With several slots selected, only the note or stop at the cursor is copied; if that slot is empty or holds a pattern break, nothing is copied.
- Transport controls: **To start**, **Play**, **Stop**, **Loop**, step forward and back, tempo, shuffle and velocity.
- Switches for **Auto step**, **Gaps erase**, **From start**, **Hear tap**, **Hear step**, **Vel. to all** and **Tap jumps**, plus a **Playhead** style button.
- Sound through your computer's sound device. The line at the bottom shows the device, the buffer, the delay and how many times the sound dropped out; **Sound settings** chooses the buffer.
- **Mixer** at the bottom, next to **Sound settings**, opens a mixer with a volume fader for each of the 8 tracks and one for the whole song (**Master**). You hear a fader while you move it, also while the song plays, and one drag is one undo step. Double-click a fader for the volume of a new song, or click its number to type one. **MUTE** and **SOLO** are not built yet.
- **About**, which shows the version, the commit and the licences.

There is **no saving**: your song and your own presets are gone when you close the app.

![A close-up of the grid: the first 16 steps of a beat, with coloured notes and grey stop marks on eight tracks.](docs/images/grid-close-up.png)

![The Mixer panel open: a volume fader and percentage for each of the eight tracks and for Master, with the song's grid and transport still visible above.](docs/images/mixer.png)

Pictures are drawn by the app itself without opening a window, in the same page drawing that `iConsequence --picture=page.png` uses, and saved with its `savePicture` path (see [app/README.md](app/README.md)); the song was built with the app's own editing commands, using eight of its built-in sounds, the mixer picture has the mixer panel open, and the close-up is a crop of the main window picture.

## What is coming (not built yet)

The screen marked **Coming later** in the window is a placeholder:

- **Files**: open and save songs, and export WAV, MP3 or MIDI.

Also not built yet: **MUTE** and **SOLO** in the mixer; carrying a stop out of a note by dragging; and live recording. Further ahead are an effects rack and automation. The [feature spec](docs/spec/feature-spec.md) describes what the first version must do; [docs/architecture.md](docs/architecture.md) explains how the parts fit together.

## Test it on Windows

Test builds are on the [Releases](https://github.com/JoeMattie/iConsequence/releases) page. The newest release is the one to try. You need a GitHub account that can see this repository, and 64-bit Windows 10 (version 1607 or later) or Windows 11. There is nothing to install.

1. Open the newest release. Its text says what is new, what is missing and what is known to be wrong.
2. Under **Assets**, download the zip whose name ends in **Windows.zip**.
3. Right-click the zip and choose **Extract All**. Don't start the app from inside the zip.
4. Open the new folder and start **iConsequence**.
5. Choose **About** at the bottom right, and check that it shows the same version and commit as the release.

The app isn't signed yet, so Windows may stop it with a warning. The warning is there for good reason, because Windows cannot tell who made the file. If you are not sure that yours came from that release, delete it and ask the maintainer.

The zip for Mac is not for testers yet. By default, macOS does not simply open a downloaded app that isn't signed and notarized. [Builds for testers](docs/test-builds.md) explains this, and how a release is made.

**Windows 10 is not tested automatically.** GitHub has no Windows 10 machines, so every build is tested on Windows Server 2022, the closest one it has. We also check that the app asks for nothing that Windows 10 lacks, as far as Microsoft documents it. Only a real Windows 10 PC can prove that it runs there, so please [report](../../issues) what you see, with the version and commit from **About**.

If the sound crackles, open **Sound settings** at the bottom of the page and choose a larger buffer. The line at the bottom shows the device, the buffer, the delay and how often the sound dropped out.

## Build it

You need CMake 3.25 or later, a C++20 compiler and Python 3.

`main` may differ from the newest test release. To build from the same source as the test release, check out the tag of the newest release before the submodule step; replace `<release-tag>` with the tag shown on the [Releases](https://github.com/JoeMattie/iConsequence/releases) page:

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

- [Feature spec](docs/spec/feature-spec.md): what iConsequence must do.
- [Architecture](docs/architecture.md): how the parts fit together.
- [Stack and licence decision](docs/decisions/stack-and-licence.md): why JUCE and Apache-2.0.
- [Builds for testers](docs/test-builds.md): how a release is cut for Windows and Mac.
- [Contributing](CONTRIBUTING.md): how to help, and the rules for changes.

## Licence

The code in this repository is under [Apache-2.0](LICENSE). See also [NOTICE](NOTICE).

Apache-2.0 covers only the code in this repository. JUCE is not included and is not covered. It is fetched separately from its makers, who offer it under the AGPLv3 or the JUCE licence. Anyone who builds this app must choose one and follow it. Our released apps use JUCE under the JUCE 9 Starter licence.

The licences of the other code inside the app come with every download, and are in the app under **About**.

Want to help? Start with [CONTRIBUTING.md](CONTRIBUTING.md).
