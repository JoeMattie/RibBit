# The app

One window, one page, no scrolling. The page is always **1280 by 800 units** and is scaled as a whole to fit the window, so your area always has the same size and nothing reflows.

| Folder | What goes there | Size in units |
|---|---|---|
| `grid` | 8 tracks by 32 steps, cursor, selection, playhead | 1264 x 328 |
| `controls` | Transport, tempo, shuffle, note tools, undo | 1264 x 104 |
| `keyboard` | Piano keys | 912 x 140 |
| `synth` | Slim strip: instrument choice and an Edit button. Edit opens a [large panel](#large-panels) | 912 x 56 |
| `mixer` | A [large panel](#large-panels): a volume fader for each of the 8 tracks, with MUTE and SOLO, and one for the whole song | 1248 x 172 |
| `options` | Seven toggles and the playhead style, in four columns of two | 344 x 240 |
| `songs` | Pattern positions in a row, and buttons that add, clone, repeat, delete and group them | 976 x 88 |
| `files` | New, open, save, export. Still a placeholder | 280 x 88 |
| `look` | Shared colours, sizes, fonts and button style | |
| `sound` | Sound device, sound bar, sound settings | |
| `about` | Which version and commit this is, the licences, and the scripts that collect both | |
| `shell` | Window, page layout, command line, what areas share | |
| `standalone` | The program's starting point, and the check of the finished download | |

## Filling an area

Work only inside your folder.

1. Replace the placeholder drawing in your `...Area.cpp`. Keep the class name and its constructor.
2. Add new `.cpp` files to your folder's `..._sources.cpp`. Nothing else needs to know about them. They are compiled as one file, so two of them cannot both have a constant or helper of the same name.
3. Take every colour, size and font from `look/Look.h`.
4. Make anything a finger taps at least `look::size::touchTarget` units high and wide where it fits.
5. Never let colour alone carry a meaning. Add a label, shape or fill.
6. Format your files with `xcrun clang-format -i <files>`. The style is in `app/.clang-format`.
7. Give each control a title with `setTitle`, so screen readers can name it.

If your area needs a different size, ask the owner of `shell`. The sizes are all in `shell/PageLayout.cpp`.

## What an area can use

Your area's constructor gets an `AppContext`, described in `shell/AppContext.h`. Keep the reference: it outlives your area.

| Member | What it is for |
|---|---|
| `editor` | The open song. Change it only with `editor.apply(...)`, so that undo works |
| `engine` | Play, stop and keys |
| `heard` | The step that is heard now. Show this one, not the engine's own playhead, which runs ahead of the ears |
| `heardChanges` | Add yourself as a change listener to redraw when `heard` moves |
| `songChanges` | Add yourself as a change listener to redraw after an edit, undo, redo or another song |
| `workspace` | The cursor, selection, shown pattern and transport. Shared by the grid, controls and keys |
| `toggles` | The switches in the options area |
| `sound` | The sound device, its delay and its dropouts |
| `settings` | Values to remember between runs that are not part of a song |
| `panels` | Large panels, below |

The shell already sends the song to the engine after every change. In a test, `AppModel` gives you a working context without a window or a sound device.

## Large panels

When an area is too small for something, such as every synth setting or the mixer, open a large panel:

```cpp
context.panels.openPanel("Edit instrument", std::make_unique<SynthEditor>(context));
```

It covers the keyboard, synth strip, options and sound bar. The grid and all the controls stay visible and usable. The panel draws the title and a Close button, and your content gets 1248 x 172 units. Escape closes it too. Only one panel is open at a time.

To use the room between the title and the Close button, let your content also be a `PanelTitleRow`, from `shell/PanelHost.h`. The component that its `titleRow()` returns is made 44 units high and as wide as the title leaves free. It belongs to your content. The synth page has its presets and buttons there.

## Tests

Put an area's tests in `tests/<area>/`, with a `CMakeLists.txt` that says which files they are. It is found by itself, so there is no shared file to edit.

```cmake
iconsequence_app_test(grid SOURCES GridAreaTest.cpp)
```

This makes the program `app_grid_tests`, using doctest. JUCE is ready before the first test runs, so tests can create components.

Each run may take 60 seconds, also while other work goes on. Name files whose tests take long after the word `SLOW` instead of `SOURCES`, and each of them gets a run of its own, such as `app_grid_tests_RedrawTest`.

## Building and checking

```sh
git submodule update --init --depth 1
cmake --preset app
cmake --build --preset app
ctest --preset app
```

These checks open no Dock icon and never take the keyboard focus. On a Mac the program is `iConsequence.app/Contents/MacOS/iConsequence`, inside `build/app/app/iConsequence_artefacts/Debug`.

```sh
iConsequence --picture=page.png                  # Draws the page to a file and exits
iConsequence --picture=page.png --size=1920x1200 # The same, larger
iConsequence --open-and-close                    # Opens the real window, then quits
iConsequence --build-info=build.txt              # Writes the version and commit to a file and exits
```

Each exits with 0 when it works and 1 when it does not. `python3 app/standalone/check_app.py <folder with the app> --commit <commit> --picture page.png` runs all three on a packed app and checks that it is made from that commit.

A build for testers can carry a version of its own: `cmake --preset app -D ICONSEQUENCE_BUILD_VERSION=0.1.0-test.2`. The hosted Windows build is described once, in `.github/actions/windows-app`.

`ctest --preset app -R package` makes the folder that people download and checks it. On Windows it also checks that the app needs nothing that Windows 10 lacks. The lists for that are in `standalone/windows10.txt`. If a new Windows file or function is refused there, look up in Microsoft's documentation when it was added before you allow it.

## Why the folders are arranged like this

`app` is a [JUCE module](../external/JUCE/docs/JUCE%20Module%20Format.md). JUCE's CMake build has no Android support, so an Android app will need JUCE's other project tool, the Projucer. Both tools read modules in the same way, so both will find these files without a second list. That is why each `app_<area>.cpp` pulls in one `<area>_sources.cpp`, and why a new area needs a new `app_<area>.cpp` here.
