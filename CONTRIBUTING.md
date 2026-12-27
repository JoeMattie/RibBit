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

Each pull request that changes code is built and tested on Windows. The finished Windows app can be downloaded from the run called **Build**. There, one machine builds and three share the tests, and the check called **Windows** stands for all of them. If a test fails that has nothing to do with the change, choose **Re-run failed jobs** within a day. Only the machine with that test starts again, without a new build. For a pull request from outside, the runs start only after a maintainer approves them. Please test on your own computer first, as the [README](README.md#build-it) shows.

The run called **Mac tests** does not belong to pull requests. It runs all tests on a Mac with Apple silicon after merges to `main`, and tests only the newest state when several merges come close together. Maintainers can also start it by hand for a branch. If GitHub has no Mac free for 15 minutes, it fails without testing anything, and the next merge or a start by hand tries again.
