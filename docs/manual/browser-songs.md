---
type: how-to
title: Save, transfer, and export songs in the browser
tags: [browser, songs, recovery, export, MIDI]
---

# Save, transfer, and export songs in the browser

Use the [browser window](https://joemattie.github.io/RibBit/) for `.rib` songs. For `.ribweb` projects, [open the file in Classic](browser-projects.md).

## Recover songs X and Y

Work in one tab. RibBit saves songs X and Y automatically in this browser profile on this device. To resume, reopen the site in the same profile. RibBit restores both songs and shows the one you last used.

**Download each song you want to keep before you clear site data.** Local recovery gives you no version history. **Save** updates the browser copy without writing to the file you opened.

If a warning says another tab changed the session, download your work in each tab before you reload either one. If storage is full or blocked, download your songs before you free space or change site permissions. If RibBit cannot restore the session, automatic saving stays off for that session.

## Download a song for the desktop app

1. Select **X** or **Y** to show the song you want.
2. Press **Song**, then **Download**.
3. Choose **Project**. Check your downloads for the `.rib` file.
4. In a compatible desktop build, [open the downloaded song](saving.md#open-a-song).

## Open a desktop song in the browser

Keep the original file. A newer desktop build may save features that the published browser version cannot read.

1. On the desktop, [export a project file](saving.md#export-project-file) or use an existing `.rib` file up to 8 MiB.
2. In the browser, select the song to replace. Download a copy first if you want to keep it.
3. Press **Song**, then **Open**. If RibBit asks about unsaved changes, choose **Open** to continue or **Cancel** to go back.
4. Choose the `.rib` file. Wait for the grids to update before you edit.

## Export audio or notes

1. Show the song you want to export. Make sure it contains notes.
2. Press **Song**, then **Download**, then **Export**.
3. Under **Kind of file**, choose **WAV** for audio or **MIDI** for notes without the synth sounds.
4. For WAV, choose 16-bit or 24-bit audio. Let the last sounds fade out or stop at the last step for a loop.
5. Press **Export**. Check your downloads for the `.wav` or `.mid` file.

## Connect a MIDI keyboard

Use the HTTPS site in a browser that supports Web MIDI. You can export a MIDI file without keyboard access.

1. Connect your keyboard. Scroll below the sequencer.
2. Press **Connect MIDI keyboard**. Allow MIDI access when the browser asks.
3. Check for the keyboard name beside the button. If access was denied, allow MIDI in the site's permissions and try again.
4. Keep the RibBit tab visible and focused while you play. To check the inputs, open **Options**, then **Settings**, then **MIDI**.
