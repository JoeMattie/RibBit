---
type: how-to
title: Save, open, and export songs
tags: [songs, export]
---

# Save, open, and export songs

For browser songs, see [Save, transfer, and export songs in the browser](browser-songs.md). For `.ribweb` files, see [Save and reopen Classic projects](browser-projects.md).

Desktop songs are `.rib` files. Use the **SONG** window to open or save them, and to export audio, MIDI or a copy of the project. For every rule about the **SONG** window and file locations, see [Song window and files](song-window.md).

Test 72 and older warn about songs with [any of the six new pedals](test-73-pedals.md) or their automation. They play without the parts they cannot read. **Save** asks for a new name to protect the original.

If you share a song with someone on test 71 or earlier, check the [file versions](version-notes.md#file-versions) before you save a **Dolphin Jumper** (Pumper) curve of your own.

## Open a song

1. Click **Song** at the top left, or press Escape when nothing else is open or under way.
2. Go to the folder that holds the song. Double-click a folder to enter it, double-click ".." to go up, or type a path and press Return.
3. Click the song, then click **Open**, press Return, or double-click the song.

A click only chooses. **Open** or a double-click opens the song and closes the **SONG** window. The **Pattern Grid** and **Note Grid** then show the song. Opening a song, reopening it at launch, or recovering it turns **Write** off so you can play along without changing the song; turn **Write** on to record. Opening a file in the other slot also stops recording because **X** and **Y** share **Write**, while playback and **Follow** continue. If the song does not open, or you press **Cancel**, the window stays and the current song stays open.

If your open song has unsaved changes, **Open** warns you first and names both songs. **Save and open** saves them and opens the other song, **Lose changes** opens it without saving, and **Cancel** changes nothing. Escape is Cancel. If saving fails, nothing is opened.

Click a song once to see its title, author, and picture before you open it. Your own song stays open meanwhile. **Save (Current)** saves the open song, never the one you clicked. **Cancel** or Escape goes back to your open song.

A song file dropped on the window or on the app also opens. While a song is opening, the last one chosen wins. To move a song into a folder, drag it there.

![The SONG window from 0.1.0-test.82 in gallery view, showing Pond at midnight (Open now), First light, Night bus, and _template alongside Band and Loops, with New from File, Set Default, and Default template: _template along the bottom.](../images/song-window.png)

The open song says "Open now" in the gallery or list, also under another name that links to it. **Open** and **Delete** are grey for it. Opening the open song again no longer returns to its last saved state.

## Start a new song or use a template

1. Click **Song**, then click **New**. Press Ctrl+N, or Cmd+N on a Mac, from the main page.
2. If the current song has unsaved changes, answer **Save changes?** with **Save**, **Don't save**, or **Cancel**.

RibBit creates `_template.rib` in your default `Songs` folder only if the file is missing. An upgrade keeps your existing file, even if it has five instruments. Startup and **New** load your default template as a detached untitled song. The built-in template has one empty pattern, 00, in the top row of its first column, [six color-coded instruments](sounds.md#starter-instruments), 120 beats per minute, no shuffle, track faders at 60%, and a flat **Voodoo FX 3000** (EQ) on **Master 1** that changes nothing until you move a band. **New** stops playback. After opening a saved song, choosing **New** leaves **Write** off.

- **Set a custom default template:** Select any song in the **SONG** window and click **Set Default** to use it for startup and **New**. Select `_template` and click **Set Default** to use your local template again. If a custom default is missing or damaged, RibBit falls back cleanly to the built-in starter song.
- **Start from any song without overwriting it:** Select any song or template in the **SONG** window and click **New from File**. RibBit opens a fresh untitled song with that file's contents so saving never overwrites the source file.

## Save a song

**Keep a separate copy before you save. Test 77 and earlier cannot open a song with any nonzero Offset.** Set every note’s **Offset** back to **0** to remove this requirement.

Other settings can still require reader 34 or 35. Test 76 and earlier refuse both. See [file versions](version-notes.md#file-versions).

1. Click **Save** in the **SONG** window, or press Ctrl+S. On a Mac, press Cmd+S.
2. The first time you use the **Save** below the logo or Ctrl+S, choose a place and a name. RibBit suggests the song title. In the **SONG** window, **Save** puts a new song straight into the folder that you see, under its title. If another song in that folder already has that title, **Save** is grey there and only **Overwrite** works.
3. For later saves, RibBit writes over the song's own file without asking.

A dot beside the song title means there are unsaved changes. Undoing back to the saved song removes the dot if that state is still in the file. Saving does not interrupt playback. When another song is chosen in the **SONG** window, the button says **Save (Current)** and saves the open song into its own file, never the song you clicked. Without unsaved changes **Save (Current)** is grey, and the Save shortcut does nothing either.

A **Save** that you press while RibBit is busy is remembered. It goes ahead when the other action is over, and it belongs to the song in which you pressed it. This also holds for **Save** and **Save as** right after the start, while RibBit looks for unsaved songs from a crash. If you press **Save** while another song is on its way or while RibBit closes, your song is saved first, also after **Lose changes** or **Don't save**. While something has to wait, RibBit says what it waits for, such as a drive that does not answer.

Two songs can be open at once in **X** and **Y**; see [Use two songs at once](two-songs.md). Closing RibBit asks about both songs.

If another program changed the file since you opened or saved it, **Save** asks before replacing it. If the file is read-only, RibBit says it cannot be saved over it and offers **Save as**. If the file is gone, **Save** writes it again. If RibBit said when the song opened that Roll and the arpeggiator have changed and some sounds may be a little different, **Save** asks for a new name and place, and the old file stays as it was. A recovered song with such sounds does the same.

### Rename a song

To rename a song, type another title in the **SONG** window. **Save** turns into **Rename**. Press it to save the song and give its file the new name. A song has one name: its title is the name of its file, also in the WAV, MP3 and MIDI files that you make. If an older song had another title, you now see the name of its file.

**Rename** never replaces another song. The signs `\ / : * ? " < > |` cannot be typed or pasted into a title. **Rename** is grey with a short reason beside **Cancel** when the title is empty, too long, ends with a dot, is a name Windows keeps for itself, names another song in the folder, is a file that may not be replaced, or this song cannot be renamed now. If the title differs from another song only in capitals or accents, such as "CAFÉ" and "Café", it counts as the same name. Return in the title field presses **Save**, never **Rename** or **Overwrite**. Until you press **Rename**, **Save new**, or **Overwrite**, Ctrl+S (Cmd+S on a Mac) saves under the old name. **Save new** uses the title that you typed.

### Save new and Overwrite

In the **SONG** window, **Save new** saves your song under the title that you type, in the folder that you see, and goes on with that file. The old file stays as it was. It is grey while the title is the same as the song's own title and the song's own folder is shown.

When another song in the folder has that name, or when another song is selected in the gallery or list, **Save new** changes to **Overwrite** in red. It asks first and names both songs, such as "Replace “Tram” with your song “Bus”?". **Cancel** changes nothing. If the song that is replaced has the same name as yours, the question names both alike; the one in the folder that you see is replaced. Afterwards the open song is the one in that file. A title that you typed and did not use stays when you click another song. Closing the window with Escape before you press **Rename**, **Save new**, or **Overwrite** forgets it. Do not begin a title with a dot: the song is saved, but Finder on a Mac does not show the file.

For the window of the system, press Ctrl+Shift+S, or Cmd+Shift+S on a Mac. It asks for a new name and place, suggests the title that you typed, and goes on in the new file. Save as under another name makes no copy of the old file, and the old file stays under its own name. After you save under a name that replaces an old 8-track song file, RibBit first keeps a copy of the old file beside it, named such as `Night loop (8 tracks).rib`, and says where. If that copy cannot be made, the save stops and the old file stays as it was. A song saved with this version cannot be opened by test 30 or older.

If you press **Save** while **Save new** or **Save as** is still being written, it waits and goes into the new file with your newest changes. If you press **Save new** again with another title while one is still being written, you get both files. If the save fails, RibBit says so, the old file stays as it was, and the changes stay unsaved in the open song. If the drive goes away during **Save as**, **Save new**, or **Overwrite** so that the new file is not there in the end, RibBit says so and offers to try again. If **Keep trying** does not finish a save whose new file was only half written, wait until RibBit says the song was not saved, then press **Try again**. Wait until RibBit says that the song is saved before you pull out a USB stick, on Windows or on a Mac.

### Versions of a song

In the **SONG** window, tick **Version mode** beside **Gallery** and **List**. All versions of a song, such as "Bus v1" and "Bus v2", are then one entry, with the date of the newest version and how many versions there are. It is off at first, and RibBit remembers your choice.

- **Save New Version** saves your song as a new file with the next number, and you go on with that one. The version before stays as you last saved it. A double click makes one version.
- **Open**, the picture and **Overwrite** mean the newest version. When an older version is open, the entry says which, such as "v3 open, newest v7", and **Open** goes to the newest one.
- If you move an entry, all its versions move. **Delete** first lists every version by name, and deletes all of them. **Rename** changes the name of all versions when you change the words before the number, and a line says how many files that is before you press it. A new number is only for the open file. If the folder already has versions of the new name, **Rename** is grey.
- To open an older version, switch **Version mode** off. If a rename of all versions stopped in the middle, switch **Version mode** off and give the remaining files the new name one by one.

See [Versions of a song](song-window.md#versions-of-a-song) for the full rules.

When **Instrument Track Lock Mode** has changed the instruments of your notes, the first **Save** also keeps the old song beside it, named such as `Night loop (before lock mode).rib`; see [Old songs](song-window.md#old-songs).

## Export a copy or audio

### Export project file

Click **Export project file** in the **SONG** window. RibBit writes a copy of the song as an ordinary `.rib` file that you can send to someone. You keep working in your own file, and the unsaved dot stays as it was. Test 30 or older cannot open a project file exported with this version.

### Export WAV, MP3 or MIDI

1. Click **Export WAV, MP3 or MIDI** in the **SONG** window.
2. Choose the kind: WAV with 16 or 24 bits, MP3 in High, Medium, or Small file quality, or **MIDI, only the notes**. MP3 uses about 2.4, 1.4, or 1 MB per minute, against 10.6 MB per minute for 16-bit WAV.
3. For WAV or MP3, choose whether the last sounds fade out or the file stops exactly at the last step. For a loop, choose WAV and stop exactly at the last step, because an MP3 begins with a very short silence. MIDI has no ending choice.
4. Choose the name and place.
5. Wait for the progress box. Click **Cancel** or press Escape to stop; no file is left behind.
6. When the export finishes, the completion dialog shows the file and its folder, and below the folder line the whole-song integrated loudness in **LUFS** and sample peak in **dBFS**. Click **Show in folder** to open the folder, or **OK** to close the dialog.

RibBit remembers your export choices, also after a restart. WAV, MP3 and MIDI each keep their own choice. An MP3 also has the picture of the song as its cover, the same one as **Save picture** makes. Music players show it beside the title and the author. A WAV has no cover.

After a WAV or MP3 export, the completion dialog shows the exported file's whole-song integrated loudness in **LUFS**, measured by BS.1770-4 with gating, and its sample peak in **dBFS**, right below the folder line. Both are rounded to one decimal place. If the file has no integrated reading, such as a file shorter than 0.4 seconds or quieter than -70 LUFS, the line says `-- LUFS`. A `Left out` line, when present, follows below. MIDI exports do not show loudness or peak.

**MIDI** preserves [note offsets](write-notes.md#delay-a-note) within shuffled steps. WAV export trims the processing delay of a through-zero flanger on **Send**.

**MIDI** writes the notes of the song for another music program, not the sounds. Each instrument on each track gets a track of its own, with a name such as "T1 02 Lead". Notes, breaks, glides and **Shuffle %** are as the song plays them, and muted or silent tracks are left out. The tempo is in the file and in its name, such as `Night bus 120 BPM.mid`. Its track names begin with the track number from 1 to 16, then the instrument number and name. MIDI carries only the notes that you typed: **Tune**, **Fine**, the oscillators, **Chord** and **Roll** of an old sound, drawn waves and automation do not change the file. An arp note is the exception: the file holds its whole chord for the length of the note. A plain note stays one note there, also when its instrument has **Arp** on. The four pitches of an instrument with **Arp** on stay out. A glide to the same pitch only makes the note longer, and its change in loudness is lost. A note before a glide to another pitch is 25 ticks longer, an eighth of a step, so that the two overlap and a synth in mono mode can slide. A sound that dies away by itself keeps its note until the next note or stop. **Length** does not shorten a note in the file; when it is over before a glide note comes, that note starts anew, as in playback.

![The Export completion dialog from 0.1.0-test.71 over the SONG window, after exporting Pond at midnight as a WAV file. The title bar shows RibBit 0.1.0-test.71. The SONG window is in gallery view with the title Pond at midnight, an empty author field, the buttons New, Save, Save new, Export project file, Export WAV, MP3 or MIDI and Save picture, and the path /Users/Shared/RibBitDocs/Documents/RibBit/Songs. The dialog reads Exported "Pond at midnight.wav". It is in the folder "Exports". Integrated loudness: -15.1 LUFS, Peak: -3.0 dBFS. It has OK and Show in folder at the right, and it dims the page behind it.](../images/export-complete.png)

MIDI files work on Windows and on a Mac. In Ableton Live, drag the file into the Arrangement. In FL Studio, use File > Import > MIDI file with **Create one channel per track**, then choose an instrument for each track. Nobody has tried opening a MIDI file from RibBit in another music program yet, so these steps come from the programs' own manuals. Does everything arrive? Please tell us. With more than 16 tracks, the message after the export says that FL Studio may join some of them.

MP3 works on Windows with the encoder that comes with it. On a Mac so far, RibBit cannot make MP3 files yet, so MP3 is greyed out and the window says why. On Windows N editions, such as Windows 10 Pro N, MP3 is greyed out because the edition has no MP3 encoder. RibBit says so, and a button opens Microsoft's page about the Media Feature Pack. While MP3 is greyed out, an export leaves the remembered kind alone, so the window begins with MP3 again once an encoder is available.

Playback stops when a WAV or MP3 export starts. A MIDI export leaves the song playing. Audio exports use the track faders, **MUTE** and **SOLO**, the faders, **MUTE** and **SOLO** of each four tracks together, the row **Mix** of their effects, the effects of each four tracks together, the **Volume** of all four oscillators, each oscillator's **Output Volume** and **Pan**, the sends to the eight effects, the effects themselves, the row **Mix** and the effects on **Master**, and **Master** volume. They do not use **Playback Volume**. They wait up to 10 seconds for the last echo and reverb. An exported file has no delay from **Chick** (Maximizer). They name the tracks left out because of **MUTE** or **SOLO**. RibBit refuses an export before showing choices when the song has no notes, when every track with notes is muted or silent because of **SOLO**, or when notes have no instrument. A song whose **Master** is at 0, or whose tracks with notes all have volume at 0 or are silent because of **MUTE** or **SOLO**, can still be exported as MIDI; for WAV and MP3, RibBit says after you choose the kind that nothing can be heard, and gives the reason: "Master is at 0 in the Mixer, so nothing can be heard" or "All tracks with notes have their volume at 0, or are silent because of MUTE or SOLO." A song that renders silent for another reason, such as an instrument's own volume at 0, is refused after the name is asked with "Nothing in this song can be heard." The unsaved dot does not change.

An export as sound, MIDI or picture never replaces the file behind a link. If the name you chose is a link, RibBit says so and offers another place. Exports start in the folder chosen in **Settings** > **Folders**, or in the usual **Exports** folder beside the songs. Songs in a chosen folder outside RibBit's own folders get no spare copies.

## Song picture

The **SONG** window shows a square picture under its buttons, in place of the old comment field: the picture of the open song, or of another song you click once in the gallery or list. The picture shows every column of the song as a grid of pattern chips. Every chip keeps the shape it has in the **Pattern Grid**; only its size changes. What the song does not fill is plain black, and the song stays in the middle. The chips show the colours of notes and instruments; a pattern with arp notes has a chip of metal, and a pattern with automation notes a chip of clear glass. It updates as the song changes and keeps the last picture until the new one is ready. Changing the title or author does not redraw it. The picture is not saved and is not an undo step. The same picture is the cover of an MP3 file.

**Save picture** saves the picture of the song that is shown as a PNG file of 936 by 936 pixels, beside the file of the song and with the same name. It asks before it replaces a file, and **Show in folder** takes you to it. It is grey when there is no picture of the song to show: when the song has no file, and when the picture of the chosen song cannot be shown. Only **Save picture** ever writes a PNG file; **Delete**, **Rename**, **Save new**, **Overwrite**, and the system save window leave it alone.

Comments that songs already have stay in their files, but the window does not show them.

[Back to the RibBit manual](../manual.md)
