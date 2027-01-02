# The app

The [browser window](../docs/manual/browser-window.md) shares the desktop app's `PageView` and `AppModel`. [The browser host](browser/desktop.cpp) uses [local recovery](browser/site/recovery.js) for songs X and Y. Its [Song menu](browser/desktop/song.cpp) opens and downloads native `.rib` files and offers WAV and MIDI export. [Web MIDI input](browser/site/midi.js) requires browser support, HTTPS, and permission. [Classic](https://joemattie.github.io/RibBit/classic/) uses the separate [web editor](../web/) for `.ribweb` projects.

Desktop and browser builds read [the version](../cmake/VERSION) at build time. Check each build separately. The [Hotkey Hover Guide](shell/KeyGuide.cpp) follows visible controls and skips the direction pad's **4** and **5** badges.

In [PageView](shell/PageView.cpp), the five columns across the top right hold **Group**, **Play**, **Loop**, **Follow**, and **WRITE**. **Follow** uses the same style as **Loop**. The wider **Playback Volume** spans three columns, with **Undo** below **Follow** and **Redo** below **WRITE**.

One window, one page, no scrolling. The page is always **1280 by 800 units** and is scaled as a whole to fit the window, so your area always has the same size and nothing reflows. The smallest window is 960 by 600, or smaller on a screen without room for that, or if it opened on one. Look at your area in the 960 by 600 size too.

| Folder | What goes there in 0.1.87 | Size in units |
|---|---|---|
| `grid` | [`AutomationGraph`](../docs/manual/automation.md#edit-automation-points) draws and edits control changes for the active pattern above the grid. [Note Grid gestures](../docs/manual/shortcuts.md#mouse-gestures-in-the-note-grid) include painting and erasing. With **Rotate** on, each left drag selects a new box in Notes or Automation. The Note Grid has 16 tracks by 32 steps with solid black lines after every fourth track, cursor, selection, playhead, note colours, tails of the notes, sign for silent tracks, metal keys for notes whose instrument has Arp on, and interval lines under arp notes | 1264 x 389 |
| `controls` | `ControlsArea` lays out the [context bar](../docs/manual/controls.md#editing-bar) between the grids. The **Switch grid focus** button stays the same size at the left edge. Its outline and arrow are green for the Pattern Grid and red for the Note Grid. Both toolbars show a red **Delete** button, and visible editing commands expand evenly when unavailable ones hide. Moving **WRITE** to the top row frees space for editing commands. **Piano**, **Instrument Edit**, and **FX Shelf** sit beside the instrument strip below the notes. Two stacked green and red units mark **RACK**. The lower row has the same outline. The **FX Shelf** frog gains a red border and a red tongue when selected. A green musical note with two red waves between **Piano** and the frog opens **Instrument Edit** and keeps its screen reader name. **Options** opens directly below its button over part of the Note Grid. The drawer protects the notes it covers. Escape closes it. Drag Tempo, Shuffle, or a selected note’s Velocity or [Offset](../docs/manual/write-notes.md#delay-a-note) vertically or horizontally for a temporary slider. `LeftShelf` arranges the playing panel in four equal columns (with **Metro** below **Auto Step**, and **Set Notes** above **Pads**, **Computer Keys**, and **Keytar** in the rightmost column) and supplies the direction pad. Hover over the logo for shortcuts. | Variable |
| `keyboard` | Piano, Keytar with [62 scales, three chords, and Off](../docs/manual/keyboards.md#use-the-keytar-rows) and optional scale filtering on both rows for the display, computer keys, and MIDI, or 16 song pads, with a small overview above them. A `KeyLayout` says where the keys lie and how they are painted, and everything else is there once for both. `ComputerKeys` says which key of the computer plays which of them, with the piano on the lower two rows and `[` and `]` for the octave, and `ComputerKeyboard.h` asks the system what stands on it. `RootAndScale` has the scales for Piano and Keytar. `PianoLayout` puts scale notes on white keys and the remaining pitches on black keys. With Keytar on, `TwoRowLayout::keyOfMidi` maps a MIDI key to the two rows, and a held key stays green in whichever row shows its note | 912 x 124 |
| `midi` | The MIDI keyboards that are connected, and everything that they send. It has no place on the page: `keyboard` handles notes, `synth` maps [absolute MIDI knobs](../docs/manual/midi-knobs.md) to sound sliders, and `sound` shows the last message | |
| `synth` | [Instrument Edit](../docs/manual/sounds.md#choose-a-sound) shares the **Octave** buttons with Piano. Returning to Piano keeps the selected instrument if the slot holds a sound. Both pickers put **Copy** after the right arrow. **Set** confirms the instrument in the editor. **Set Notes** in the playing panel’s rightmost column assigns selected notes. In **Instrument Edit**, press and hold either sound arrow to preview the sound immediately. Release on the arrow to select it. To cancel, drag off the arrow and release. | Variable |
| `mixer` | **Mixer** shows faders. **RACK** shows effect sends. Double-click an occupied slot to toggle effect power. The effect row includes preset controls and supported **Mix** and output **Volume** controls. During [live automation recording](../docs/manual/automation.md#record-a-control-change), `Workspace` sends each change to `LiveEngine::hearWrite`. `MixerPanel` keeps the EQ point or slider under the pointer as the playhead advances. See [pedal displays](../docs/manual/pedal-displays.md). | Variable |
| `mcp` | The optional [desktop server](mcp/McpServer.cpp) listens on `127.0.0.1`. Its [93 tools](mcp/domains/) inspect and control the running app. [Copy the client configuration](../docs/manual/mcp.md) in Settings. | No page area |
| `options` | Ten toggles, the playhead style, and in the last row Instrument Track Lock Mode, Settings, About and Help. They are in a [drawer](#large-panels) behind the Options button. Settings opens a panel whose title row chooses Sound, MIDI, Folders, Skins, or MCP on desktop; Help opens the manual on the web | 427 x 174 |
| `songs` | [SongButton](songs/SongButton.cpp) shows matching icons for **New**, **Clone**, **Repeat**, **Copy**, **Paste clone**, and **Paste repeat**. The [Pattern Grid](../docs/manual/patterns.md#the-mouse-in-the-pattern-grid) has four rows, where patterns and whole columns can be selected and dragged, with the right button and in boxes too, and buttons that add, clone, repeat, delete and group them. [SongStrip](songs/SongStrip.cpp) draws empty cells even in a partial column at the right edge. Its chips show the note and instrument colours, a pattern with arp notes has a chip of metal, and a pattern with automation notes has a chip of clear glass. `SongPicture` draws a whole song as one square picture of its chips for the SONG window, each chip the shape of the Pattern Grid, with plain black around | 659 x 106 |
| `patterns` | The gradient, metal and glass of a pattern's chip, calculated for the chips in `songs` from its notes, automation notes, how long they ring and the colours of its instruments, and kept until they change | |
| `files` | [NewProject](files/NewProject.h) assigns six colors and sounds by name. [SongTemplate](files/SongTemplate.h) preserves existing templates. The [424 factory sounds](../synth/instruments/Factory.cpp) run from clean to dirty within each folder. **Bass**, **Lead**, and **Pad** each add 40 chiptune sounds. Song title above **Song**, **X**, and **Y** with unsaved indicators, RibBit logo below (temporary notices cover only the logo), and the [song window](#song-files) with `_template.rib`, **Set Default**, and **New from File**. | Variable |
| `look` | The colours in one value, `Skin`, except for those of the logo, and the five ready-made skins, and own skins with eight colours; `look::setColour` and `look::Palette` let the colours change while the app runs, and the `Instrument colour in the notes` setting mixes each instrument's hue into its notes. Note pitch and instrument colours, the two shades of empty cells that follow **Panels** and **Buttons** in an own skin, the silent-track sign and half-strength row, sizes, fonts and button style | |
| `sound` | Sound device, the Sound and MIDI sections of Settings with a line about MIDI keyboards, and the warning in place of the title when there is no sound or the computer cannot keep up | |
| `about` | The logo, which version and commit this is, the licences, and the scripts that collect both | |
| `logo` | The drawings of the frog and the logo, and the icon files made from them. See its [README](logo/README.md) | |
| `shell` | Window, page layout, command line, what areas share | |
| `standalone` | The program's starting point, the types of its files on a Mac, and the check of the finished download | |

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
| `toggles` | The switches behind the Options button |
| `sound` | The sound device, its delay and its dropouts |
| `midi` | Everything that MIDI keyboards send. Listen to it to use more than their keys |
| `settings` | Values to remember between runs that are not part of a song |
| `panels` | [Large panels, windows and questions](#large-panels) |
| `desk` | New, Open, Save and the rest, and every question about them |
| `ownPresets` | The sounds that the person has saved |

The shell already sends the song to the engine after every change. In a test, `AppModel` gives you a working context without a window or a sound device.

## Large panels

When an area is too small for something, such as every synth setting or the mixer, open a large panel:

```cpp
context.panels.openPanel("Edit instrument", std::make_unique<SynthEditor>(context));
```

The panel uses the space below the editing bar. Mixer also makes room for faders below the active grid.

A `PanelWithoutTitle` needs a separate control to close it. With either **Mixer** or **RACK** open, the active grid stays editable. Opening both covers the grid. Close either panel to restore the grid selected by **Automation**. The focus order is **Automation**, **RACK**, **Mixer**. Large pedal displays preserve the underlying rack state.

When even that is too small, `openWindow` works the same way and covers everything below the top row. Its content gets 1248 x 637 units. While a window is open, no key reaches the grid, the transport or the piano. Shortcuts with Cmd or Ctrl still work.

**Options** opens directly below its button over part of the Note Grid. The drawer protects the notes it covers. Escape closes it. For other small panels that belong to one button, `openDrawer` opens it right under that button and keeps the button lit. The content brings its own size. Escape and a click beside it close it, and that click does nothing else. `openDrawer` does not close the drawer on a second press; the **Options** button closes it itself.

## Song files

| Part of `files` | What it does |
|---|---|
| `SongDesk` | Decides what happens next, such as asking about unsaved changes before another song opens, and saves under a new title or replaces another song. It draws nothing |
| `SaveButtons` | Says which of Save, Save new, Save New Version and Overwrite can be used, and why one is grey. `SaveButtons.cpp` keeps the decision without a window |
| `Question.cpp` | The words of every question and message |
| `FilesArea`, `SongWindow`, `SongList`, `QuestionBox` | Show what the desk says, and pass on what the person chooses |
| `SongBrowser` | What the SONG window shows of the disk: one folder, with **..** first, or the list of drives, and in Version mode one entry for all versions of a song. It draws nothing. It reads through `FolderReader` in `songfile/storage`, and asks a drive only through that or `LatestAnswer`, so the screen never waits for one. It moves a song into a folder through `SongDesk` |
| `SongDrag`, `MovedNote` | Carries a song to a folder in the list or gallery, with Escape to end it, and says beside Cancel where it went or why it stayed. The list of sounds uses the same drag for own sounds onto own folders |
| `SongCover` | Makes the picture of the song as a JPEG, for the cover of an MP3 |
| `FolderSettings`, `ChosenFolder` | The Folders section of Settings, and the chosen folders for songs, exports and sounds. New songs go to the chosen Songs folder and the SONG window begins there, and new sounds go to the chosen Sounds folder or the usual one. While a chosen folder is not there, the usual folder takes its place and the choice stays; as soon as it is back, RibBit uses it again. Songs in a chosen folder outside RibBit's own folders get no spare copies |
| `SettingsPage`, `SoundSettings`, `MidiSettings`, `FolderSettings`, `SkinSettings`, `SkinPage`, `McpSettings` | The Settings panel with its sections Sound, MIDI, Folders, Skins, and MCP on desktop, the cards of the skins, the switch Instrument colour in the notes, and the page for an own skin |
| `LatestAnswer` | Asks something that can take long on a thread of its own. Only the answer to the last question arrives |
| `TypedPath` | Makes a whole path of what a person has typed or pasted |
| `SongFiles` | What the desk uses outside the app: folders, disk, the system's file windows and the Recycle Bin |
| `ExportChoices` | What a person can choose to export: WAV or MP3, the quality of each, MIDI, only the notes, and how the song ends. One table has the words for the settings file and the labels. `QuestionBox` shows the choices in the window before an export |
| `SoundExport`, `ExportSaver` | `SoundExport` makes the WAV or MP3 file, and `ExportSaver` saves it, as it does the picture of a song and the MIDI file that `SongDesk` writes through it. It has a thread and a `FileSaver` of its own, so saving and the recovery copies go on during an export. It names the tracks with notes left out by MUTE or SOLO |
| `SongIcons` | Reads the songs of a folder one after the other, away from the screen's thread, and draws their small pictures. It keeps them in memory only |
| `ExportBox` | Shows how far an export as sound has got, with Cancel and the names of any tracks left out. It covers the whole page until the export ends or there is a question |
| `OwnPresetsOnDisk` | Keeps the person's own sounds as files. A folder in the Sounds folder is a folder in the list; own sounds can be dragged into another own folder, and an own folder can be renamed or deleted. `SongSounds` keeps the sounds saved in the song under **This song** |
| `OwnSkins` | Keeps the person's own skins as `.skin` files. New ones go in `RibBit/Skins` in Documents on a Mac and on Windows, and the app also reads a folder Skins beside itself on Windows |
| `SharedSettings` | The app's settings in a file that all its open copies share. It writes only what this copy has changed |
| `OtherFiles` | What else has to be on the disk before the app closes. `SongDesk` finishes it first and asks about what would be lost |

On Windows, files are kept beside `RibBit.exe`: `.rib` songs in `Songs`, `.bit` own sounds in `Sounds`, and exports in `Exports`, or in `RibBit` inside the person's Documents folder when the app cannot keep them beside itself; on a Mac they are always in `RibBit` inside Documents. Own skins are `.skin` files in `RibBit/Skins` inside Documents on both, and on Windows the app also reads a folder Skins beside `RibBit.exe`, such as on a USB stick. The first export starts in the usual `Exports` folder or in the folder chosen in Settings > Folders; later exports start in the last folder used for an export. Recovery copies and settings are in the app's private `PatternSequencer` folders: on Windows, recovery copies are in Local AppData and settings in Roaming AppData. **Export project file** writes an ordinary copy of the song through `SongKeeper::saveCopy` and changes neither the open song's file nor its dot. **Export WAV, MP3 or MIDI** asks for the kind of file. WAV and MP3 ask for quality and whether the last sounds fade out or the file stops exactly at the last step; an MP3 also takes the song picture through `SongCover` as its cover. MP3 is out of reach, with the reason below the choice, where the computer has no encoder, as on every Mac. MIDI shows one line, "MIDI carries the notes, not the sounds", and `SongDesk` writes the file through `ExportSaver`; it leaves playback running. The app's settings keep the last choice; while MP3 is greyed out, an export leaves the remembered kind alone, so the window begins with MP3 again once an encoder is there. For WAV and MP3 it then asks for the name, stops playback, shows the box in the middle of the page with the percentage and Cancel, and names the tracks with notes left out by MUTE or SOLO. It refuses a song with nothing to export before asking anything, and a song that is still silent when rendered, such as with an instrument's own volume at 0, after the name is asked; an older file of the same name stays whole until the new one is finished. Like Export project file, it changes neither the open song's file nor its dot. Once a song from a file is open, the SONG window closes and the grid shows the song; if it does not open or the person cancels, the window stays. The SONG window's **Save new** saves under the typed title in the folder shown and goes on with it; in Version mode it is **Save New Version**, which makes the next numbered file. **Overwrite** takes the place of Save new in red when another song has the name or is selected, and asks with both names first.

When the dot shows, how a file is saved safely and what is left after a crash belong to the `SongKeeper` in [`songfile/storage`](../songfile/storage/SongKeeper.h), and not to the app. A song whose old sounds report that Roll and the arpeggiator have changed also keeps its original file, and its first Save asks for a new name; the newest unsaved copy is offered first after a crash.

To ask the person something about files, call `desk.ask(...)`. Questions come one at a time, over the whole page, and Escape always gives the answer that changes nothing; that answer counts at once, while every other answer counts only when the question has been there for half a second. An earlier press does nothing and starts the wait again for every answer that has to wait, including a press on another answer, a click the page refuses, or a refused Return or Escape; after any such press, the wait is as long as the system's double-click time if that is longer, up to one second, so with a slow setting a press after 0.6 seconds does nothing. When the app comes back to the front after another window, the wait starts again as after a press, for a question that was there before or came while the app was behind; the click that brings it back is too early for those answers as well, and from then on Return and Escape reach the question. If a double click or triple click brings up a question with **Cancel** or **OK** under the pointer, the extra clicks do nothing, and a quick second Return is refused too.

Use `BackgroundWork` for file work, so the screen does not wait for it. `SongKeeper` has its own two threads and does not use `BackgroundWork`. Other file work on the screen's thread includes reading settings at start and writing them about a second after a change through `SharedSettings`, which writes only what this copy has changed, so open copies keep each other's settings. The sound device, its buffer and its mode are always written together. That file work also includes making this run's own subfolder in the Recovery folder at start, trying again there when the folder could not be made (including from the once-a-second timer), and removing that subfolder at close if it is empty, not the Recovery folder. Check runs such as `--picture` do none of this: they neither read nor write settings and are given no `SongFiles`. Check runs, and tests that do not test files, use an `AppModel` without `SongFiles` when they need one. Such an `AppModel` never reads or writes song, sound or recovery files; the save and export windows can still check whether a suggested file name exists.

## Tests

Put an area's tests in `tests/<area>/`, with a `CMakeLists.txt` that says which files they are. It is found by itself, so there is no shared file to edit.

```cmake
iconsequence_app_test(grid SOURCES GridAreaTest.cpp)
```

This makes the program `app_grid_tests`, using doctest. JUCE is ready before the first test runs, so tests can create components.

Each run may take 120 seconds, also while other work goes on. Name files whose tests take long after the word `SLOW` instead of `SOURCES`, and each of them gets a run of its own, such as `app_grid_tests_RedrawTest`. Name files that measure time after the word `ALONE`. Each gets a run of its own too, and on Windows nothing runs beside it. A library names its slow test files after `SLOW_TESTS`.

## Building and checking

```sh
git submodule update --init --depth 1
cmake --preset app
cmake --build --preset app
ctest --preset app
```

These checks open no Dock icon and never take the keyboard focus. On a Mac the program is `RibBit.app/Contents/MacOS/RibBit`, inside `build/app/app/iConsequence_artefacts/Debug`.

```sh
RibBit --picture=page.png                  # Draws the page to a file and exits
RibBit --picture=page.png --size=1920x1200 # The same, larger
RibBit --open-and-close                    # Opens the real window, then quits
RibBit --build-info=build.txt              # Writes the version and commit to a file and exits
```

Each exits with 0 when it works and 1 when it does not. `python3 app/standalone/check_app.py <folder with the app> --commit <commit> --picture page.png` runs all three on a packed app and checks that it is made from that commit.

A build for testers can carry a version of its own: `cmake --preset app -D ICONSEQUENCE_BUILD_VERSION=0.1.0-test.2`. The hosted Windows build is described once, in `.github/actions/windows-app`.

`ctest --preset app -R package` makes the folder that people download and checks it. On Windows it also checks that the app needs nothing that Windows 10 lacks. The lists for that are in `standalone/windows10.txt`. If a new Windows file or function is refused there, look up in Microsoft's documentation when it was added before you allow it.

## Why the folders are arranged like this

`app` is a [JUCE module](https://github.com/juce-framework/JUCE/blob/master/docs/JUCE%20Module%20Format.md). JUCE's CMake build has no Android support, so an Android app will need JUCE's other project tool, the Projucer. Both tools read modules in the same way, so both will find these files without a second list. That is why each `app_<area>.cpp` pulls in one `<area>_sources.cpp`, and why a new area needs a new `app_<area>.cpp` here.
