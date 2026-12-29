# Song window and files

This reference describes the **SONG** window, saving and opening, deleting, export details, file locations, and recovery copies. For the steps to save or export, see [Save, open, and export songs](saving.md). For recovery steps, see [Recover unsaved or missing songs](recovery.md).

## Song window layout

Click **Song** at the top left, or press Escape when nothing else is open or under way. The **SONG** window opens over the grid.

On the left are the title and author fields, the **New**, **Save** (which becomes **Rename** after you type another title, or **Save (Current)** while another song is chosen), **Save new** (which becomes red **Overwrite** when the title is taken or another song is selected, or **Save New Version** in Version mode), **Export project file**, **Export WAV, MP3 or MIDI**, and **Save picture** buttons, and the square picture of the shown song.

Under the buttons is a square picture, in place of the old comment field. It shows every column of the song as a grid of pattern chips. Every chip keeps the shape it has in the **Pattern Grid**; only its size changes. What the song does not fill is plain black, and the song stays in the middle. The chips show the colours of notes and instruments; a pattern with arp notes has a chip of metal, and a pattern with automation notes a chip of clear glass. It updates as the song changes and keeps the last picture until the new one is ready. Typing a title or author does not redraw it. It is not saved and is not an undo step. Comments that songs already have stay in their files, but the window does not show them.

On the right is a folder browser with a path, the folders and songs of one folder on disk, and **Version mode** beside **Gallery** and **List**, with **Close** at the right. Folders appear by name, then songs newest first. By default songs show as a gallery of pictures of their chips, four in a row; **List** switches to the list and **Gallery** goes back, and RibBit remembers which you chose. A picture shows the song as it was last saved. A song that cannot be read just then, or that is only in the cloud, shows a sign of a note instead of its picture; open the folder again when it can be read to see the picture. The window begins in the folder of the open song. For a song that was never saved, it begins in the chosen **Songs** folder, or in RibBit's usual `Songs` folder if none is chosen.

Click a song once to see its title, author, and picture on the left before you open it. Your own song stays open meanwhile. While another song is chosen, **Save** is called **Save (Current)** and saves your open song, never the one you clicked; both exports are grey, and a song only in the cloud is not downloaded by the click. **Save picture** saves the picture that is shown beside the file of that song; it is grey when there is no picture of that song to show. **Cancel** or Escape goes back to your open song and its folder. If you use a screen reader in the gallery and scroll, go to a song again before you press it; it may be another one than the one you last heard.

## Versions of a song

In the **SONG** window, tick **Version mode** beside **Gallery** and **List**. All versions of a song, such as "Bus v1" and "Bus v2", are then one entry, with the name without the number, the date of the newest version and how many versions there are. It is off at first, and RibBit remembers your choice.

- **Open**, the picture and **Overwrite** mean the newest version. When an older version is open, the entry says which, such as "v3 open, newest v7", and counts as the open song; **Open** goes to the newest one.
- **Save New Version** stands where **Save new** would be grey. It saves your song as a new file with the next number, and you go on with that one. The version before stays as you last saved it. A double click makes one version.
- If you move an entry, all its versions move. **Delete** first lists every version by name, and deletes all of them together.
- **Rename** changes the name of all versions when you change the words before the number, and a line says how many files that is before you press it. A new number is only for the open file. If the folder already has versions of the new name, **Rename** is grey; with another number as well, only the open file gets the name.
- To open an older version, switch **Version mode** off. If a rename of all versions stops in the middle, switch **Version mode** off and give the remaining files the new name one by one.
- In **Version mode**, a song counts as a version when only the number in its name differs. Look at the names in a folder before you move a song there or give it a new number: two songs can become one entry. All files stay.

![The SONG window from 0.1.0-test.61 over the RibBit main window, in List view. The title on the left is Pond at midnight v3, with New, Save, Save New Version, Export project file, Export WAV, MP3 or MIDI and Save picture, and the square song picture of pattern chips with the colours of notes and instruments, each chip keeping its Pattern Grid shape on a plain black surround. Save is grey; the other buttons are lit. On the right, Version mode is ticked, Gallery and List are beside it with List chosen, and Close is at the right. The path shows /Users/Shared/RibBitDocs/Documents/RibBit/Songs. Below it are the folder above, then Band, then Pond at midnight chosen in green with Open now, 3 versions and its date; Night bus has 2 versions and its date, and First light has its date. Open and Delete are grey for Pond at midnight, and Cancel is beside Open. Behind the window, pattern 03 is chosen in the bottom row of column 5.](../images/version-mode.png)

| Action | Result |
| --- | --- |
| Click | Chooses a row and nothing else. The open song stays open and nothing is written. |
| **Open**, Return, or double click on a folder | Goes into the folder. |
| **Open**, Return, or double click on a song | Opens the song and closes the **SONG** window. |
| **"..", the first entry in the gallery and in the list** | The folder above. Double-click it, or press Return on it, to go there. The folder you came from is chosen then. From the top of a drive it leads to the list of drives, which has no ".." |
| **Usual folder** or **Chosen folder** | When a Songs folder of your own is chosen, leads between RibBit's usual `Songs` folder and the chosen one. You can drop a song on either row to move it. |
| **Drag a song onto a folder** | Moves its file there. A drag begins after 10 pixels, and Escape ends it. Drop a song on ".." to move it into the folder above. The view scrolls when the pointer is near its upper or lower edge. |
| Arrow keys in the gallery | Walk through the pictures. Return or a double-click opens the chosen folder or song. |
| Type or paste a path, then Return | Goes to that folder. The path of a song goes to its folder with that song chosen and does not open it. |
| **Cancel** | Goes back to the open song and its folder. Escape or the close button closes the window. |

Moving never replaces a song. If the folder already has a song with that name, nothing moves, and RibBit says so beside **Cancel**. Capital letters make no difference. After a move, a line beside **Cancel** says where it went; if it cannot move, the line says why. The open song can be moved, too: it stays open with its unsaved changes, and **Save** goes to its new place. A song stays where it is if the folder is on another drive, if another program uses the song, if RibBit may not change the folder, or if the row is only a link to a song. Folders cannot be dragged, and a finger scrolls.

The list of drives does not refresh by itself when a USB stick is plugged in. Go into any drive and up again to see it. On a Mac, macOS asks for permission the first time you go to a place such as Desktop, Documents, Downloads, a USB drive, or a network drive, and says why RibBit asks. Folders cannot be deleted here. Shortcuts and Finder aliases do not show. Real links to folders and songs do.

The open song says "Open now" in every row or picture that leads to it, also under another name that links to it. **Open** and **Delete** are grey while such a row or picture is chosen. Opening the open song again no longer returns to its last saved state.

A double click opens a song only when both clicks are on it. The clicks right after a double click do nothing in the folder that has just opened.

### Slow or missing drives

A drive that is slow or gone does not hold up the window. The list says "Reading…", and after five seconds it says that the drive does not answer. You can go on with another folder. If a drive stops answering while RibBit opens or deletes a song on it, **Save**, **Open**, and closing RibBit wait until it answers. If you have to force RibBit to close, press **Recover** at the next start. If a folder cannot be shown, the list says why.

If a USB stick or a network drive goes away during **Save as**, **Save new**, or **Overwrite**, **Keep trying** can finish a save whose new file was already whole when the drive went out. When the file was only half written, RibBit says that the song was not saved; press **Try again** then. A **Save** pressed while RibBit waits for a slow folder is remembered and goes ahead when the folder answers, in the song where it was pressed. While something waits, RibBit says what it waits for, such as the other action, or that a drive does not answer.

## Save, New, and Open rules

- **Title and file name** are one thing. The title is the name of the song's file, also in older songs that had another title. A song without a file has the title that was typed. A typed title is used by **Rename**, **Save new**, **Overwrite**, or **Save** of a new song in the **SONG** window. Undo does not change it. See [Rename a song](saving.md#rename-a-song) and [Save new and Overwrite](saving.md#save-new-and-overwrite).
- **Rename**: after you type another title, **Save** turns into **Rename**, which saves the song and gives its file that name. It never replaces another song. In **Version mode**, changing the words before the number renames all versions together; see [Versions of a song](#versions-of-a-song). It is grey with a short reason when the title is empty, too long, ends with a dot, is a name Windows keeps for itself, names another song in the folder (capitals and accents do not make another name), is a file that may not be replaced, or cannot be renamed now. The signs `\ / : * ? " < > |` cannot be typed or pasted. Return in the title field presses **Save**, never **Rename** or **Overwrite**. Until you press **Rename**, **Save new**, or **Overwrite**, Ctrl+S or Cmd+S saves under the old name. Closing the window with Escape before you press **Rename**, **Save new**, or **Overwrite** loses a title that you typed in the **SONG** window.
- **Save new**: saves the song under the title that is typed, into the folder that is shown, and goes on with that file. The old file stays. It is grey while the title is the same and the song's own folder is shown. In **Version mode**, it is **Save New Version** and makes the next numbered version; see [Versions of a song](#versions-of-a-song). If you press **Save new** again with another title while one is still being written, you get both files.
- **Overwrite**: in place of **Save new**, in red, when another song in the folder has that name, or when another song is selected. It asks with both names, and **Cancel** changes nothing. Afterwards the open song is the one with that file.
- **Save**: grey while there is nothing to save. In the **SONG** window, a new song goes into the folder that is shown, under its title. If the name is taken there, only **Overwrite** works. **Save** below the logo and Ctrl+S ask for a name and place the first time, suggesting the title.
- **Unsaved changes** are marked with a dot beside the title. Undoing back to the saved song removes the dot if that state is still in the file.
- **What counts as a change** is anything stored in the `.rib` file. Moving the cursor, playing, and app settings do not count.
- **New, Open, or closing the app with unsaved changes** asks before changes are lost. **New** and closing ask "Save changes to *title*?" with **Save**, **Don't save**, and **Cancel**; if saving fails, the song stays open. **Open** names both songs: "You are about to lose changes in [open song]. Save them before opening [other song]?" with **Save and open**, **Lose changes**, and **Cancel**. Escape is **Cancel**. If saving fails, nothing is opened.
- **Save as** is the window of the system, opened by Ctrl+Shift+S (Cmd+Shift+S on a Mac). It asks for a new name and place, suggests the title that was typed, and goes on in the new file.
- **Save during Save new or Save as** waits for the new file and goes into it with the newest changes. If the save fails, the old file stays as it was and the changes stay unsaved in the open song. If the drive goes away so that the new file is not there in the end, RibBit says so and offers to try again.
- **Save while busy** is remembered and belongs to the song where it was pressed. It goes ahead after the other action, also after **Lose changes** or **Don't save** and while RibBit closes. While it waits, RibBit says what it waits for. The same holds for **Save** and **Save as** right after the start while RibBit looks for unsaved songs. A song recovered then saves first, and the recovered song comes back after it.
- **Two songs, A and B:** each has its own file and unsaved changes. The same file cannot be open in both. A file open in the other song is safe from **Save as**, **Save new**, **Overwrite**, **Save New Version**, **Rename**, **Export project file**, moving, and deleting. RibBit says where it is open and offers **Show A** or **Show B**. In **Version mode**, two versions are different files. Closing asks about both songs. See [Use two songs at once](two-songs.md).
- **Choosing a name that exists** in the window of the system makes it ask before replacing it.
- **File changed on disk** is detected by its checksum. **Save** says so and offers **Save as** or **Replace**.
- **Read-only file**: RibBit says it cannot be saved over it and offers **Save as**. **Gone file**: **Save** writes it again.
- **USB sticks on a Mac**: on a USB stick in ExFAT or FAT32 format, RibBit saves songs and exports. You can also choose a folder on such a stick for your songs or exports in **Settings**. Renaming a song there does not work yet, and neither does moving a song, moving one of your own sounds to another folder, or giving a folder of your own sounds another name. Nobody has tried this with a real stick yet, so wait until RibBit says that the song is saved before you pull the stick out.
- **Drive cannot rename safely**: on other Mac drives that cannot rename safely, such as some in the network, RibBit writes nothing, exports included. A song from such a drive opens, and RibBit says at once that it cannot be saved there. When you save, it asks for another place: "Files cannot be saved safely on this drive. Save somewhere else, then copy the finished file here in Finder." The window for the new file starts in the folder for songs, and not beside the song. For an own sound there is no place chooser, so the message says that a song keeps the sounds it uses.
- **Empty song** may be saved because its sounds can be worth keeping.
- **While playing**, Save does not interrupt playback. New and Open stop it.
- **Opening fails or is cancelled**: the current song stays open and unchanged, and the **SONG** window stays. RibBit says why.
- **More song files arrive** while one is being opened: the last one is open at the end. A failed file can be tried again at once.
- **While another song is chosen** in the gallery or list, **Save (Current)** and Ctrl+S still save the open song into its own file, never the clicked song. **Save (Current)** is grey when there are no unsaved changes, and the Save shortcut does nothing then. Both exports are grey. **Save picture** saves the picture of the chosen song beside its own file, or is grey when there is no picture to show.
- **Escape** opens the **SONG** window when nothing else is open or under way, and closes it again. The keyboard is in the songs then, also after a click on **Song**. A song file can be dropped on the window or on the app. Once a song opens, the **SONG** window closes and the **Pattern Grid** and **Note Grid** show the song.
- **Question timing**: see [Questions and answers](shortcuts.md#questions-and-answers).

### Replace prompts and failed replacements

Usually, if RibBit cannot read a file that you save or export over, it says so with **Try again**, **Other name**, and **Cancel** instead of asking whether to replace it. There are two exceptions:

- With a typed name without `.rib` that matches an existing file in the system save window or Export project file.
- With **Save** over the song's own file.

In both exceptions RibBit says the file was not saved, with **Try again**, **Other place**, and **Cancel**. After **Try again**, it asks before replacing whatever is in the file by then. Plain **Save** does not ask if the file still holds what RibBit last opened or saved there.

On Windows, if a song came from outside the RibBit folder and RibBit could read it only in part, **Save**, **Save new**, **Overwrite**, the system save window, and **Export project file** refuse to replace any existing file anywhere inside the RibBit folder, including **Songs** and **Exports**, because any of them could be the only complete copy. Choose a name that is not taken. Such a song also keeps two files that must stay as they are: the old one and the one brought over from it, even after a crash and a new start. Once it has a file of its own, **Save** goes on in that one.

### Old songs

Your old songs open here and sound as before. When a save replaces an old song file, RibBit first keeps the old file as a copy named such as **Night loop (8 tracks).rib**, and says where. Test 30 and older can still open that copy. **Save new** under another name makes no copy, and the old file stays under its own name. If the copy cannot be made, the save stops and the old file stays as it was. A song saved with this version cannot be opened by test 30 or older.

**Instrument Track Lock Mode** is saved with the song. Earlier test versions say that such a song is from a newer version; if you save it there, the mode is lost. Test 52 and older open a song that has automation, more than one oscillator or a drawn wave. They play it without these, say that it was made with a newer version, and ask for a new name when you save. Test 53 and older also open a song that has effects or the arpeggiator. They play it without these, say that it was made with a newer version, and ask for a new name when you save, so your file stays as it is. In a copy that you save there, the chords of arp notes are lost. Test 54 and older open a song with a reverb or a filter without them, say that it was made with a newer version, and ask for a new name when you save. Test 55 and older open a song with one of the new arpeggiator speeds and say that it was made with a newer version. Such a sound plays there at the old usual speed, 1/64, and an automation note does not change the speed. **Save** asks for a new name there, so your file stays as it is. Test 56 and older open a song with an EQ, a compressor or a send in an automation note without these parts, and say that it was made with a newer version. **Save** asks for a new name there, so your file stays as it is. Test 58 and older open a song with an effect slider, switch or EQ band in an automation note with that newer-version message too; they play without those changes, and **Save** asks for a new name. Back in test 59 the changes are heard again, and a song without them keeps its old number. Test 59 and older open a song with a **Pumper** with that newer-version message too; they play without the **Pumper**, and **Save** asks for a new name. Back in test 60 the **Pumper** is heard again, and a song without one keeps its old number. Test 60 and older open a song with a **Tube drive**, a **Gate**, a **Maximizer**, an effect on **Master**, an automation note that changes one of these, or a song that remembers one of your saved sounds with that newer-version message too. They play without the new parts, and **Save** asks for a new name. Back in test 61 the new parts are heard again, and a song without them keeps its old number. An old song with a chord gets version 7 at its next Save here, and then counts as such a song. An old song with a **Roll** becomes the arpeggiator when it opens here. In a song from test 55 or older, the arpeggiator could begin with another pitch than the note itself, or leave the note out; now the note itself comes first. When that, a **Sub** or a second oscillator makes a sound different, RibBit says that Roll and the arpeggiator have changed and some sounds may be a little different, and names the instrument and saved sound when it opens the song. **Save** then asks for a new name, so the old file stays as it was. The same is so for an old song with a **Roll** that shows the message. An old song with a Roll counts as such a song after you save it here. When at least one note loses its instrument, the first **Save** after the mode was switched also keeps the old song beside it, named such as `Night loop (before lock mode).rib`, also when the mode is off again by then. If **Undo** brought the instruments back, there is no copy. A recovery copy remembers whether the mode was switched since the last Save. The rules for that copy are the same as for a song with 8 tracks.

If you switch on Instrument Track Lock Mode and then use **Rename** for the first save, the message that the old song is kept still shows the old name. Both files are right.

## Delete a song or link

**Delete** in the **SONG** window asks first. In **Version mode**, it first lists every version of the entry by name, and deletes all of them together. Its answer counts only after the question has been there for half a second, as for every answer that changes something. Then it asks the system to move the file to the Recycle Bin on Windows or the Trash on Mac. On Windows, **Delete** waits up to 2 seconds for a song that another program holds, such as a virus scanner.

- When the system will not put it there, for example because recycling is switched off for a Windows drive, the song stays where it is and RibBit says so. On Windows, this guard stops the delete only when Windows says beforehand that it will not recycle the file.
- If the song has changed since the question appeared, or its drive has gone away or another one is in its place, nothing is deleted and RibBit says so.
- The open song is never deleted. **Open** and **Delete** are grey for every row of the open song.
- A link to another song goes into the Recycle Bin alone, and its song stays.
- The one known case where Windows does not say beforehand and a song may still be deleted for good is a song larger than the whole Recycle Bin on Windows. This has not been tried.

## Export WAV, MP3 or MIDI

**Export WAV, MP3 or MIDI** opens a small window with the export choices. Only the choices of the chosen kind show.

| Choice | Options |
| --- | --- |
| Kind | WAV with 16 or 24 bits, MP3 in High, Medium, or Small file quality, or MIDI, only the notes. MP3 uses about 2.4, 1.4, or 1 MB per minute, against 10.6 MB per minute for 16-bit WAV. |
| Ending | For WAV and MP3: the last sounds fade out, or the file stops exactly at the last step for a loop. |

RibBit remembers your choices, also after a restart. WAV, MP3 and MIDI each keep their own choice. While MP3 is greyed out, an export leaves the remembered kind alone, so the window begins with MP3 again once an encoder is available. For a loop, choose WAV and stop exactly at the last step, because an MP3 begins with a very short silence.

An MP3 also has the picture of the song as its cover, the same one as **Save picture** makes. Music players show it beside the title and the author. A WAV has no cover.

MP3 works on Windows with the encoder that comes with Windows. Where there is none, as on every Mac so far, MP3 is greyed out and the window says why. On a Mac, RibBit cannot make MP3 files yet. The N editions of Windows, such as Windows 10 Pro N, say "This edition of Windows has no MP3 encoder" and need Microsoft's free Media Feature Pack. A button there opens Microsoft's page about it.

**MIDI** writes the notes of the song for another music program, not the sounds. The window says "MIDI carries the notes, not the sounds." Each instrument on each track gets a track of its own, named such as `T1 02 Lead`: the track number from 1 to 16, then the instrument number and name. The file holds notes, breaks, glides and **Shuffle %** as the song plays them, and its name has the tempo, such as `Night bus 120 BPM.mid`. The tempo is also in the file. It writes only the note that you typed: **Tune**, **Fine**, oscillators, **Chord** and **Roll** of an old sound, drawn waves and automation are not in the file. An arp note is the exception: the file holds its whole chord for the length of the note. A plain note stays one note there, also when its instrument has **Arp** on. The four pitches of an instrument with **Arp** on stay out. A glide to the same pitch only makes the note longer, and its change in loudness is lost. A note before a glide to another pitch is 25 ticks longer, an eighth of a step, so that the two overlap. A sound that dies away by itself keeps its note until the next note or stop. **Length** does not shorten a note in the file; when it is over before a glide note comes, that note starts anew, as in playback.

MIDI export works on Windows and on a Mac. In Ableton Live, drag the file into the Arrangement, then put an instrument on each track. In FL Studio, use File > Import > MIDI file, turn on **Create one channel per track**, set the tempo shown in the file name, then replace each instrument. Nobody has tried opening a file from RibBit in another music program yet. These steps come from their own manuals. Does everything arrive? Please tell us. A file with more than 16 tracks ends with a message that FL Studio may join some of them.

An export as sound, MIDI or picture never replaces the file behind a link. If the name you chose is a link, RibBit says so and offers another place.

After the choices, RibBit asks for a name and place and writes the whole song. It names the tracks with notes left out because of **MUTE** or **SOLO**. It refuses a song before showing the export choices when:

- The song has no notes.
- Every track with notes is muted or silent because of **SOLO**.
- The notes have no instrument.

A song whose **Master** is at 0, or whose tracks with notes all have volume at 0 or are silent because of **MUTE** or **SOLO**, can still be exported as MIDI. For WAV and MP3, RibBit says after you choose the kind that nothing can be heard, and gives the reason: "Master is at 0 in the Mixer, so nothing can be heard" or "All tracks with notes have their volume at 0, or are silent because of MUTE or SOLO." A song that renders silent for another reason, such as an instrument's own volume at 0, is refused after the name is asked with "Nothing in this song can be heard." Playback stops when a WAV or MP3 export starts; a MIDI export leaves the song playing. WAV and MP3 files include the sends and effects, and wait up to 10 seconds for the last echo and reverb. They use **Master**, not listening **Volume**. The box shows the percentage with **Cancel**. **Cancel** or Escape stops the export and leaves no file. At the end, **Show in folder** takes you to the file. The unsaved dot stays as it was. **Export project file** writes a temporary copy to send; see [Save, open, and export songs](saving.md#export-project-file).

## File locations

Songs are `.rib` files and your own sounds are `.bit` files. Your own waves are `.bit` files in the `Waves` folder inside your sounds.

| System | Where RibBit keeps files |
| --- | --- |
| Windows | `Songs`, your own sounds in `Sounds` with your own waves in `Waves` inside it, and exports in `Exports`, beside `RibBit.exe`. You can move this folder or keep it on a USB stick. Your own skins are not beside the app: they are in **Documents**, in `RibBit\Skins`, so every new version of RibBit finds them. RibBit also reads a folder `Skins` beside `RibBit.exe`; copy your skin files there for a USB stick. |
| Windows when it cannot save beside itself | For example, when started inside its zip or from Program Files, files go to `RibBit` inside your Documents folder, and RibBit says so. Your own skins are in `RibBit\Skins` there too. |
| Mac | Always `RibBit` inside Documents. Songs are in `Songs`, your own sounds in `Sounds` with your own waves in `Waves`, exports in `Exports`, and your own skins in `Skins`. |

Skins are separate from songs and sounds. A `.skin` file does not go into `Songs` or `Sounds`, and songs and sounds are not read from the folder Skins.

**Save new** and the system's save window can put a song anywhere else. In **Settings** > **Folders**, the **Songs** row chooses where new songs go, the **Exports** row chooses where new exports go, and the **Sounds** row chooses where new sounds go. All three rows show their folder with **Choose…** and **Usual folder**. No file is moved. The sound list shows the sounds of the chosen folder and of the usual one. The **SONG** window begins in the chosen Songs folder. Its **Usual folder** row leads to the usual `Songs` folder beside the app, and **Chosen folder** leads back; you can drop a song on either row to move it. New exports start in the chosen Exports folder, or in the usual `Exports` folder beside the songs if none is chosen. If a chosen folder is not there when RibBit starts, such as on a stick that is out, a message says so, and new files go to the usual folder until it is back. As soon as it is back, RibBit uses it again for songs, exports and new sounds. If RibBit cannot read a chosen Sounds folder, it says so, and new sounds go to the usual folder until it can be read. Songs in a chosen folder outside RibBit's own folders get no spare copies. On Windows, when a new copy of the app has no songs or sounds beside it, it brings them over from the copy that you used last, such as `Documents\RibBit`, and says how many, for example "Brought over 3 songs and 1 sound." The old folder stays as it is, with your exports in it. It usually brings them without asking if its own `Songs` folder is new or empty. It asks first when that folder already holds songs, or when the app is on a USB stick. See [Bring songs from an older app copy on Windows](recovery.md#bring-songs-from-an-older-app-copy-on-windows).

If a folder beside `RibBit.exe` already holds your songs and sounds but is read-only and Documents is writable, RibBit reads songs and sounds from both folders. Copy into `Songs` or `Sounds` under the writable folder in Documents that RibBit shows for new saves. If RibBit uses Documents, for example because it is in Program Files, copy into `Songs` or `Sounds` under `Documents\RibBit`. RibBit keeps using that folder on later starts, even when it says nothing about where it saves songs. A start with no message does not mean it uses the folder beside `RibBit.exe`. On a Mac, the folder is always `RibBit` inside Documents. Start RibBit again in the same way, with the same launch configuration.

## Recovery copies

While a song has unsaved changes, RibBit writes a recovery copy on this computer, usually at most about 10 seconds behind. It waits about five seconds after a change before writing a copy, and a slow drive can take longer. If recovery copies cannot be written, for example because the disk is full, RibBit warns once and keeps trying. Copies can then be further behind until one is written again.

Recovery needs a completed copy. If the app stops before the first copy is finished, a new song has nothing to recover. If the app stops before you save and a completed copy is there, the next start offers to recover that song, delete the copy, or leave it for later. If several unsaved copies are left after crashes, RibBit offers the newest one first; the others come after **Later** or **Delete**, or at the next start. Nothing is deleted before you say so. A recovered song opens with the unsaved dot. Its first **Save** offers **Save as** before it replaces the original file, or the copy of that file if it was brought over. Right before the save writes, RibBit looks once more whether the path still leads to the same file. If not, nothing is saved, and **Try again** begins with a new look. A recovered song never replaces a different song that has its name now: **Save** asks for a name and begins beside the app.

Recovery copies and settings live in RibBit's own `PatternSequencer` folders on this computer, not in Documents. On Windows, recovery copies are in Local AppData and settings are in Roaming AppData.

Two open copies of RibBit keep each other's settings. Each saves only what it changed, so one does not undo a change in the other, except for sound settings. The sound device, its buffer, and its mode are saved together, so changing one of them in one copy can undo a choice made in the other. An older version that is open at the same time can still undo changes made here.

## Spare copies on Windows

On Windows, RibBit keeps a spare copy of each saved song and each sound of your own on this computer when there is room. The copies can take up 100 MB in all, not counting copies put aside in the `missing` folder. If there is no room for more, RibBit says so, and your songs are saved as usual.

If a folder is gone, or at least half of the songs or of your own sounds in it are gone, and RibBit has a spare copy of any of them, the next start offers to bring back the copies it has. **Bring back** puts them into the folder and replaces none. **Later** asks again at the next start.

If only a few are gone, or you delete a song or a sound in RibBit, it asks nothing and puts its copy, if RibBit has one, into the folder `missing`, in `%LOCALAPPDATA%\PatternSequencer\Spare\missing`. Start RibBit, wait a few seconds, and close it so that it notices what is gone. Look for your file by its name in `missing`, in the newest folder first and then in the older ones. Each folder is named for the day on which RibBit noticed it, such as `2026-12-25`. A second folder from that day ends with a space and `2`, such as `2026-12-25 2`. Each dated folder holds `Songs`, `Sounds`, or both. Copy the `.rib` file from `Songs` into `Songs`, and the `.bit` file from `Sounds` into `Sounds`, in the folder that RibBit uses. See [Bring back missing songs or sounds on Windows](recovery.md#bring-back-missing-songs-or-sounds-on-windows).

A copy goes only if you choose **Delete the copies** or if you save the song again, because then the copy of the new state takes its place. A song that you save outside the folder RibBit uses, or in a chosen folder outside RibBit's own folders, has no copy, and exports have none. Own skins have no spare copies and are not brought over; they stay in `Documents\RibBit\Skins` through every version. If you run RibBit from a USB stick, only what you saved on this computer has a copy here. The folders are made when first needed.

If another song is saved after a **Rename** on the drive and before the spare copies hear of it, the next start can offer the old state. Nothing is lost.

[Back to the RibBit manual](../manual.md)
