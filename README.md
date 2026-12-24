# iConsequence

A free pattern sequencer with a built-in synthesizer. Windows first, then iPad and Android.

It is at an early stage: areas marked "Coming later" do nothing yet.

## Test it on Windows

There is no public download yet. A maintainer chooses one build for testers and sends each of them a link to that exact run, with the commit it was made from. Such a run always belongs to a branch whose name starts with `windows-build/`. You need 64-bit Windows 10 (version 1607 or later) or Windows 11. There is nothing to install.

1. Open the link you were sent, and check that the page names a `windows-build/` branch and the same commit. Don't take a build from another run: many of them hold unfinished or unreviewed work under the same name.
2. Under **Artifacts**, download **iConsequence-Windows**. You need a GitHub account that can see this repository. Each build is deleted after 14 days.
3. Right-click the zip and choose **Extract All**. Don't start the app from inside the zip.
4. Open the new folder and start **iConsequence**.
5. Choose **About** at the bottom right, and check that it shows the commit you were sent.

The app isn't signed yet, so Windows may stop it with a warning. The warning is there for good reason, because Windows cannot tell who made the file. If you are not sure that yours is the build you were sent, delete it and ask the maintainer.

**Windows 10 is not tested automatically.** GitHub has no Windows 10 machines, so every build is tested on Windows Server 2022, the closest one it has. We also check that the app asks for nothing that Windows 10 lacks, as far as Microsoft documents it. Only a real Windows 10 PC can prove that it runs there, so please [report](../../issues) what you see, with the version and commit from **About**.

[How a build for testers is made](docs/test-builds.md), for Windows and for Mac, has its own page.

If the sound crackles, open **Sound settings** at the bottom of the page and choose a larger buffer. The line at the bottom shows the device, the buffer, the delay and how often the sound dropped out.

## Build it

You need CMake 3.25 or later, a C++20 compiler and Python 3.

```sh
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

The hosted builds test on Windows only, so please run these on a Mac if you have one. The preset `dev` does the same as a Debug build. [AGENTS.md](AGENTS.md) has more commands, [docs/architecture.md](docs/architecture.md) explains how the parts fit together, and [app/README.md](app/README.md) covers the screens.

## Licence

The code in this repository is under [Apache-2.0](LICENSE). See also [NOTICE](NOTICE).

Apache-2.0 covers only the code in this repository. JUCE is not included and is not covered. It is fetched separately from its makers, who offer it under the AGPLv3 or the JUCE licence. Anyone who builds this app must choose one and follow it. Our released apps use JUCE under the JUCE 9 Starter licence.

The licences of the other code inside the app come with every download, and are in the app under **About**.

Want to help? Start with [CONTRIBUTING.md](CONTRIBUTING.md).
