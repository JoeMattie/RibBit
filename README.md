# iConsequence

A free pattern sequencer with a built-in synthesizer. Windows first, then iPad and Android.

It is at an early stage: areas marked "Coming later" do nothing yet.

## What works now

The 0.1.0-test.5 Windows test build (a candidate until it is published on the Releases page) has:

- One pattern, with 8 tracks and 32 steps.
- 21 built-in sounds, including drums and chord sounds. The Synth page lets you choose a sound, change its controls, and save your own presets for the session.
- A piano keyboard you can click, and computer keys that play it when **Computer** is on. **Write** puts played notes into the grid.
- Note tools to cut, copy, paste, clear, add a stop or a pattern break, transpose by a semitone or an octave, and rotate. Drag notes to move or copy them, or drag across empty grid space to select a box. **Track** and **All** select a whole track or the pattern. Undo and redo cover the last 100 song changes, but not preset management: they cannot bring back a preset that was replaced or deleted.
- Right-click a filled slot to erase it, or right-click an empty slot to place a copy of the note at the cursor.
- Transport controls: **To start**, **Play**, **Stop**, **Loop**, step forward and back, tempo, shuffle and velocity.
- Switches for **Auto step**, **Gaps erase**, **From start**, **Hear tap**, **Hear step**, **Vel. to all** and **Tap jumps**, plus a **Playhead** style button.
- Sound through your computer's sound device. The line at the bottom shows the device, the buffer, the delay and how many times the sound dropped out; **Sound settings** chooses the buffer.
- **About**, which shows the version, the commit and the licences.

There is **one pattern and no saving**: your song and your own presets are gone when you close the app.

## What is coming (not built yet)

The screens marked **Coming later** in the window are placeholders:

- **Files**: open and save songs, and export WAV, MP3 or MIDI.
- **Songs**: more patterns and arranging them into a song.

Also not built yet: a mixer with a volume for each track and the master, mute and solo; note lengths with hold marks; and live recording. Further ahead are an effects rack and automation. The [feature spec](docs/spec/feature-spec.md) describes what the first version must do; [docs/architecture.md](docs/architecture.md) explains how the parts fit together.

## Test it on Windows

Builds for testers are on the [Releases](../../releases) page. The 0.1.0-test.5 Windows build described above is a candidate until it is published there; until then, the newest release there is older and does not have the 21 sounds or the Synth page. You need a GitHub account that can see this repository, and 64-bit Windows 10 (version 1607 or later) or Windows 11. There is nothing to install.

1. Open the release you were sent. Its text says what is new, what is missing and what is known to be wrong.
2. Under **Assets**, download the zip whose name ends in **Windows.zip**.
3. Right-click the zip and choose **Extract All**. Don't start the app from inside the zip.
4. Open the new folder and start **iConsequence**.
5. Choose **About** at the bottom right, and check that it shows the same version and commit as the release.

The app isn't signed yet, so Windows may stop it with a warning. The warning is there for good reason, because Windows cannot tell who made the file. If you are not sure that yours came from the release you were sent, delete it and ask the maintainer.

The zip for Mac is not for testers yet. By default, macOS does not simply open a downloaded app that isn't signed and notarized. [Builds for testers](docs/test-builds.md) explains this, and how a release is made.

**Windows 10 is not tested automatically.** GitHub has no Windows 10 machines, so every build is tested on Windows Server 2022, the closest one it has. We also check that the app asks for nothing that Windows 10 lacks, as far as Microsoft documents it. Only a real Windows 10 PC can prove that it runs there, so please [report](../../issues) what you see, with the version and commit from **About**.

If the sound crackles, open **Sound settings** at the bottom of the page and choose a larger buffer. The line at the bottom shows the device, the buffer, the delay and how often the sound dropped out.

## Build it

You need CMake 3.25 or later, a C++20 compiler and Python 3.

`main` does not have the 0.1.0-test.5 synth page or right-click editing yet. Check out the 0.1.0-test.5 candidate commit first, then build:

```sh
git fetch origin
git checkout 1cbf1f2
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
