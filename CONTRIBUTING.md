# Helping with RibBit

**Bug reports and ideas are always welcome.** Open an issue. For a bug, say what you did, what happened, what you expected, which version of Windows or macOS you have, and the version and commit that the app shows under **About**. For a sound problem, open **Options**, choose **Sound settings**, and add what it shows.

**For now, bug reports and ideas in issues are welcome, while changes to the code have to wait a little.** For the first weeks, only Joe and Louie can open pull requests, because it is not clear yet whether JUCE licence covers volunteers.

Please do not report security holes in public issues. Report them privately through GitHub's private vulnerability reporting, as [SECURITY.md](SECURITY.md) says.

## Changing code

You don't need JUCE, or a licence for it, to work on the rest:

```sh
cmake --preset dev
cmake --build --preset dev
ctest --preset dev
```

Before you open a pull request:

- Read [AGENTS.md](AGENTS.md). Its rules for code and content apply to people too.
- Add a test for what you change, and run all the tests.
- Use only your own work. Copy nothing from other apps: no code, sounds, presets, artwork or text. Code under the GPL or LGPL cannot be used.
- Say what you did not test.

Your contribution is under [Apache-2.0](LICENSE), like the rest of the code. The RibBit name, the frog and the logo are Joe Mattie's and are not part of the free licence; only the code is free, and a changed version of the app needs its own name and picture (see [NOTICE](NOTICE)).

## What the hosted builds do

Each pull request that changes code is built and tested on Windows, and the finished app can be downloaded from its run. For a pull request from outside, the run starts only after a maintainer approves it. Nothing is tested on a Mac there, so if you have one, run the tests on it as the [README](README.md#build-it) shows. Please test on your own computer first.
