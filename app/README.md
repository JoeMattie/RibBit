# The app

One window, one page, no scrolling. The page is always **1280 by 800 units** and is scaled as a whole to fit the window, so your area always has the same size and nothing reflows.

| Folder | What goes there | Size in units |
|---|---|---|
| `grid` | 8 tracks by 32 steps, cursor, selection, playhead | 1264 x 328 |
| `controls` | Transport, tempo, shuffle, note tools, undo | 1264 x 104 |
| `keyboard` | Piano keys | 912 x 140 |
| `synth` | Slim strip: instrument choice and an Edit button. Edit opens a [large panel](#large-panels) | 912 x 56 |
| `options` | Nine toggles and the playhead style, in two columns of five 44 unit rows | 344 x 240 |
| `songs` | Patterns, order, track volume | 976 x 88 |
| `files` | New, open, save, export | 280 x 88 |
| `look` | Shared colours, sizes, fonts and button style | |
| `shell` | Window, page layout, command line | |
| `standalone` | The program's starting point | |

## Filling an area

Work only inside your folder.

1. Replace the placeholder drawing in your `...Area.cpp`. Keep the class name and its constructor.
2. Add new `.cpp` files to your folder's `..._sources.cpp`. Nothing else needs to know about them.
3. Take every colour, size and font from `look/Look.h`.
4. Make anything a finger taps at least `look::size::touchTarget` units high and wide where it fits.
5. Never let colour alone carry a meaning. Add a label, shape or fill.
6. Format your files with `xcrun clang-format -i <files>`. The style is in `app/.clang-format`.
7. Give each control a title with `setTitle`, so screen readers can name it.

If your area needs a different size, ask the owner of `shell`. The sizes are all in `shell/PageLayout.cpp`.

## Large panels

When an area is too small for something, such as every synth setting, open a large panel:

```cpp
context.panels.openPanel("Edit instrument", std::make_unique<SynthEditor>(context));
```

It covers the keyboard, synth strip, options and sound bar. The grid and all the controls stay visible and usable. The panel draws the title and a Close button, and your content gets 1248 x 172 units. Escape closes it too. Only one panel is open at a time.

## Tests

Put an area's tests in `tests/<area>/`, with a `CMakeLists.txt` that says which files they are. It is found by itself, so there is no shared file to edit.

```cmake
iconsequence_app_test(grid SOURCES GridAreaTest.cpp)
```

This makes the program `app_grid_tests`, using doctest. JUCE is ready before the first test runs, so tests can create components.

## Building and checking

```sh
git submodule update --init --depth 1
cmake -S app -B build/app -DCMAKE_BUILD_TYPE=Release
cmake --build build/app --target iConsequence -j3
```

These two checks open no Dock icon and never take the keyboard focus. On a Mac the program is `iConsequence.app/Contents/MacOS/iConsequence`, inside `build/app/iConsequence_artefacts/Release`.

```sh
iConsequence --picture=page.png                  # Draws the page to a file and exits
iConsequence --picture=page.png --size=1920x1200 # The same, larger
iConsequence --open-and-close                    # Opens the real window, then quits
```

Both exit with 0 when they work and 1 when they do not.

## Why the folders are arranged like this

`app` is a [JUCE module](../external/JUCE/docs/JUCE%20Module%20Format.md). JUCE's CMake build has no Android support, so an Android app will need JUCE's other project tool, the Projucer. Both tools read modules in the same way, so both will find these files without a second list. That is why each `app_<area>.cpp` pulls in one `<area>_sources.cpp`, and why a new area needs a new `app_<area>.cpp` here.
