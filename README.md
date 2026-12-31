<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/images/ribbit-logo-dark.svg">
  <img alt="RibBit logo" src="docs/images/ribbit-logo-light.svg" width="672">
</picture>

# RibBit

RibBit is a free, open-source pattern sequencer and synthesizer for Windows and Mac, with iPad and Android planned later. Write notes, arrange patterns, shape sounds, mix, and export WAV, MIDI, or MP3 on Windows.

**RibBit is early and may have bugs.** Test builds save songs and sounds.

[Download RibBit 0.1.0-test.76 for 64-bit Windows](https://github.com/JoeMattie/RibBit/releases/tag/0.1.0-test.76), for Windows 10 version 1607 or later or Windows 11. The Mac zip is not for testers yet: it is signed and checked by Apple, but nobody has opened a downloaded copy yet.

![RibBit main window.](docs/images/main-window.png)

![Test 76 Mixer with the Note Grid above the faders. Track 13 is selected and track 1 is muted.](docs/images/mixer.png)

**Start here:** [First song](docs/manual/first-song.md) · [RibBit manual](docs/manual.md) · [Windows setup](#test-it-on-windows) · [Recover songs](docs/manual/recovery.md)

## What it can do

Try the first [context bar](docs/manual/controls.md#editing-bar). Edit notes above the Mixer faders. Press **SENDS** for effect levels and again to return.

- **Patterns and songs:** Write 4-track, 32-step patterns and play four at once, 16 tracks. Copy, clone, and move patterns in the [Pattern Grid](docs/manual/patterns.md).
- **Notes and keyboards:** Enter and edit notes with the piano, Keytar, computer, or MIDI keyboard. See [Write and edit notes](docs/manual/write-notes.md), [Move, copy, and change notes](docs/manual/copy-notes.md), and [Set up sound and MIDI keyboards](docs/manual/sound-and-midi.md).
- [Shape 21 sounds](docs/manual/sounds.md) and [mix 16 tracks](docs/manual/mixing.md). [Assign a MIDI knob to Pan](docs/manual/midi-knobs.md) or [watch eight pedals react to your music](docs/manual/pedal-displays.md). See [test 76 changes and known issues](docs/manual/version-notes.md).
- **Playback, files, and recovery:** Play and loop in [Play and loop a song](docs/manual/playback.md). Save and export songs in [Save, open, and export songs](docs/manual/saving.md), with LUFS and peak after audio export, and recover work in [Recover unsaved or missing songs](docs/manual/recovery.md).

## Test it on Windows

Test builds are pre-releases on the [Releases](https://github.com/JoeMattie/RibBit/releases) page.

1. Read the release notes on what is new, missing, and wrong.
2. Under **Assets**, download **RibBit-0.1.0-test.76-Windows.zip**.
3. Close RibBit.
4. Right-click the zip, choose **Extract All**, and keep it in a folder such as `Music`, not inside the zip.
5. Open the RibBit folder and start RibBit.
6. Check the title bar and **Options** > **About** for the release version and the first 7 characters of its commit.

Unpacking a release over the same folder keeps your songs and updates files. Songs and your own sounds are in `Songs` and `Sounds` beside `RibBit.exe`, or in `Documents\RibBit` if it cannot save beside itself. Your skins are in `Documents\RibBit\Skins`; RibBit also reads `Skins` beside `RibBit.exe`, such as on a USB stick. Do not keep it in Downloads, where Windows deletes old files. Removing the folder removes its songs and sounds.

If RibBit read a song outside its folder only partly, Save, Save as, and Export project file will not replace a file inside its folder, even the only complete copy. Choose a new name.

Windows may warn the app is unsigned. Download only from that page. Report security holes privately, as [SECURITY.md](SECURITY.md) says, not in a public issue.

Choose a songs folder outside the app folder so a new installation can find your songs. [Builds for testers](docs/test-builds.md) explains how releases are made.

**Windows 10 is not tested automatically.** Hosted builds test on Windows Server 2022. Please [report](https://github.com/JoeMattie/RibBit/issues) what you see, with version and commit.

If the sound crackles, choose a larger buffer in **Options** > **Settings**. Report bugs on the [issues page](https://github.com/JoeMattie/RibBit/issues).

## Build it

You need CMake 3.25 or later, a C++20 compiler, and Python 3.

`main` is RibBit and can save songs. To build a test release, check out its tag:

```sh
git fetch --tags
git checkout <release-tag>
git submodule update --init --depth 1
cmake --preset app
cmake --build --preset app
ctest --preset app
```

Everything except screens and sound builds and tests without JUCE:

```sh
cmake --preset release
cmake --build --preset release
ctest --preset release
```

On Apple silicon, [app/mac/README.md](app/mac/README.md) shows how to make the Mac app. [AGENTS.md](AGENTS.md) lists commands, and [docs/architecture.md](docs/architecture.md) explains the parts.

## Where to read more

- [RibBit manual](docs/manual.md): task-based help and references.
- [Feature spec](docs/spec/feature-spec.md): what RibBit must do.
- [Stack and licence decision](docs/decisions/stack-and-licence.md): why JUCE and Apache-2.0.
- [Contributing](CONTRIBUTING.md): how to help.
- [Security](SECURITY.md): how to report a security hole privately.

## Licence

The code is under [Apache-2.0](LICENSE). The RibBit name, frog, and logo belong to Joe Mattie and are not part of the free licence. A changed version needs its own name and picture. See [NOTICE](NOTICE).

JUCE is not included or covered. It is fetched separately under the AGPLv3 or the JUCE licence, and builders must choose one and follow it. Our released apps use the JUCE 9 Starter licence. Other licences come with every download and are under **About**.
