<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/images/ribbit-logo-dark.svg">
  <img alt="RibBit logo" src="docs/images/ribbit-logo-light.svg" width="672">
</picture>

# RibBit

**[Open RibBit in your browser](https://joemattie.github.io/RibBit/)** · [Write your first notes](docs/manual/browser-window.md)

Arrange patterns and write notes. RibBit saves songs X and Y in this browser. [Download a `.rib` backup, open a desktop song, or export WAV or MIDI](docs/manual/browser-songs.md). MIDI keyboard input needs Web MIDI and your permission.

For earlier `.ribweb` projects, [open Classic](https://joemattie.github.io/RibBit/classic/). [Load or open a project](docs/manual/browser-projects.md) or [make a 16-step loop](docs/manual/browser-beta.md).

## Desktop test builds

RibBit is a free, open-source pattern sequencer and synthesizer for Windows and Mac. Versions for iPad and Android are planned. Test builds may have bugs. Keep backups.

[Download RibBit 0.1.87 for 64-bit Windows](https://github.com/JoeMattie/RibBit/releases/tag/0.1.87), for Windows 10 version 1607 or later or Windows 11. Apple has checked the signed Mac app. The Mac zip is still [not for testers](docs/test-builds.md#why-the-mac-zip-is-not-for-testers-yet).

![RibBit 0.1.87 Note Grid with Piano in C Major and WRITE beside Follow in the top row.](docs/images/main-window.png)

![RibBit 0.1.87 Mixer with track 1 selected above the faders.](docs/images/mixer.png)

**Start here:** [First song](docs/manual/first-song.md) · [RibBit manual](docs/manual.md) · [Windows setup](#test-it-on-windows) · [Recover songs](docs/manual/recovery.md)

## Desktop features

- Write 4-track, 32-step patterns. Arrange four at once in the [Pattern Grid](docs/manual/patterns.md).
- [Write notes](docs/manual/write-notes.md), [copy them](docs/manual/copy-notes.md), or [connect a MIDI keyboard](docs/manual/sound-and-midi.md).
- [Explore 424 factory sounds](docs/manual/sounds.md), [mix 16 tracks](docs/manual/mixing.md), [assign MIDI knobs](docs/manual/midi-knobs.md), and [watch eight pedals](docs/manual/pedal-displays.md).
- [Play and loop songs](docs/manual/playback.md). [Save songs and export WAV, MIDI, or MP3](docs/manual/saving.md) on Windows.

[Desktop 0.1.87](docs/manual/version-notes.md#changes-in-0187) starts with [six color-coded instruments](docs/manual/sounds.md#starter-instruments) in the built-in template. Browse each factory folder from clean to dirty. **Bass**, **Lead**, and **Pad** each add 40 chiptune sounds.

Change the octave in **Instrument Edit** and return to **Piano** with the same octave and instrument. The [Pattern Grid](docs/manual/patterns.md#copy-a-group-of-columns) now uses matching icons for **New**, **Clone**, **Repeat**, **Copy**, **Paste clone**, and **Paste repeat**.

On desktop, [connect a local MCP client](docs/manual/mcp.md) in **Options** > **Settings** > **MCP**. The optional server offers 93 tools on `127.0.0.1`.

**Keep a separate copy before you save. Test 77 and earlier cannot open a song with any nonzero Offset.** Set every note’s **Offset** back to **0** to remove this requirement.

## Test it on Windows

Test builds are pre-releases on the [Releases](https://github.com/JoeMattie/RibBit/releases) page.

1. Read the release notes on what is new, missing, and wrong.
2. Under **Assets**, download **RibBit-0.1.87-Windows.zip**.
3. Close RibBit.
4. Right-click the zip, choose **Extract All**, and keep it in a folder such as `Music`, not inside the zip.
5. Open the RibBit folder and start RibBit.
6. Check the title bar and **Options** > **About** for the release version and the first 7 characters of its commit.

Unpacking a release over the same folder keeps your songs and updates files. Songs and your own sounds are in `Songs` and `Sounds` beside `RibBit.exe`, or in `Documents\RibBit` if it cannot save beside itself. Your skins are in `Documents\RibBit\Skins`; RibBit also reads `Skins` beside `RibBit.exe`, such as on a USB stick. Do not keep it in Downloads, where Windows deletes old files. Removing the folder removes its songs and sounds.

If RibBit read a song outside its folder only partly, Save, Save as, and Export project file will not replace any file inside its folder; choose a new name.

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
