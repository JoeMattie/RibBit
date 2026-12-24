# iConsequence

A free pattern sequencer with a built-in synthesizer. Windows first, then iPad and Android.

It is at an early stage: areas marked "Coming later" do nothing yet.

## Try it on Windows

You need 64-bit Windows 10 (version 1607 or later) or Windows 11. There is nothing to install.

1. Sign in to GitHub, open the **Actions** tab, and choose the newest **Build** run with a green tick.
2. Under **Artifacts**, download **iConsequence-Windows**. Builds are kept for 14 days.
3. Right-click the zip and choose **Extract All**. Don't start the app from inside the zip.
4. Open the new folder and start **iConsequence**.
5. Windows warns that it "protected your PC", because the app isn't signed. Choose **More info**, then **Run anyway**. Each new version asks once.

**Windows 10 is not tested automatically.** GitHub has no Windows 10 machines, so every build is tested on Windows Server 2022, the closest one it has. We also check that the app asks for nothing that Windows 10 lacks, as far as Microsoft documents it. Only a real Windows 10 PC can prove that it runs there, so please [report](../../issues) what you see.

If the sound crackles, open **Sound settings** at the bottom of the page and choose a larger buffer. The line at the bottom shows the device, the buffer, the delay and how often the sound dropped out.

## Build it

You need CMake 3.25 or later, a C++20 compiler and Python 3.

```sh
git submodule update --init --depth 1
cmake --preset app
cmake --build --preset app
ctest --preset app
```

Everything except the screens and the sound device also builds without JUCE, with the preset `dev`. [AGENTS.md](AGENTS.md) has more commands, [docs/architecture.md](docs/architecture.md) explains how the parts fit together, and [app/README.md](app/README.md) covers the screens.

## Licence

The code in this repository is under [Apache-2.0](LICENSE). See also [NOTICE](NOTICE).

Apache-2.0 covers only the code in this repository. JUCE is not included and is not covered. It is fetched separately from its makers, who offer it under the AGPLv3 or the JUCE licence. Anyone who builds this app must choose one and follow it. Our released apps use JUCE under the JUCE 9 Starter licence.

The licences of the other code inside the app come with every download, and are in the app under **About**.

Want to help? Start with [CONTRIBUTING.md](CONTRIBUTING.md).
