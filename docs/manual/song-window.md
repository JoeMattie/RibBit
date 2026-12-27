# Song window and files

This reference describes the **SONG** window, saving and opening, deleting, export details, file locations, and recovery copies. For the steps to save or export, see [Save, open, and export songs](saving.md). For recovery steps, see [Recover unsaved or missing songs](recovery.md).

## Song window layout

Click **Song** at the top left, or press Ctrl+O. On a Mac, press Cmd+O. The **SONG** window opens over the grid.

On the left are the title and author fields, the **New**, **Save**, **Save as**, **Export project file**, and **Export WAV or MP3** buttons, and the open song's picture or comment area.

On `main`, a square picture of the open song stands under the buttons, in place of the comment field. The picture shows every column of the song as a grid of pattern chips. It updates as the song changes and keeps the last picture until the new one is ready. Typing a title or author does not redraw it. It is not saved and is not an undo step. Comments that songs already have stay in their files, but the window no longer shows a comment field. In test 48, the window shows the comment field there and has no song picture.

On the right is a folder browser with a path and the folders and songs of one folder on disk. Folders appear by name, then songs newest first. The window begins in the folder of the open song, or in the **Songs** folder if the song was never saved.

| Action | Result |
| --- | --- |
| Click | Chooses a row and nothing else. The open song stays open and nothing is written. |
| **Open**, Return, or double click on a folder | Goes into the folder. |
| **Open**, Return, or double click on a song | Opens the song and closes the **SONG** window. |
| Arrow beside the path | Goes up one folder, choosing the folder it came from. From the top of a drive it shows the list of drives. |
| Type or paste a path, then Return | Goes to that folder. The path of a song goes to its folder with that song chosen and does not open it. |
| **Cancel** | Goes back to the open song and its folder. Escape or the close button closes the window. |

The list of drives does not refresh by itself when a USB stick is plugged in. Go into any drive and up again to see it. On a Mac, macOS asks for permission the first time you go to a place such as Desktop, Documents, Downloads, a USB drive, or a network drive, and says why RibBit asks. Folders cannot be deleted here. Shortcuts and Finder aliases do not show. Real links to folders and songs do.

The open song says "Open now" in every row that leads to it, also under another name that links to it. **Open** and **Delete** are grey while such a row is chosen. Opening the open song again no longer returns to its last saved state.

A double click opens a song only when both clicks are on it. The clicks right after a double click do nothing in the folder that has just opened.

### Slow or missing drives

A drive that is slow or gone does not hold up the window. The list says "Reading…", and after five seconds it says that the drive does not answer. You can go on with another folder. If a drive stops answering while RibBit opens or deletes a song on it, **Save**, **Open**, and closing RibBit wait until it answers. If you have to force RibBit to close, press **Recover** at the next start. If a folder cannot be shown, the list says why.

## Save, New, and Open rules

- **Title and file name** are separate. The title is stored in the song and only suggests the first file name.
- **Unsaved changes** are marked with a dot beside the title. Undoing back to the saved song removes the dot if that state is still in the file.
- **What counts as a change** is anything stored in the `.rib` file. Moving the cursor, playing, and app settings do not count.
- **New, Open, or closing the app with unsaved changes** asks "Save changes to *title*?" with **Save**, **Don't save**, and **Cancel**. If saving fails, the song stays open.
- **Save** asks for a name and place the first time, suggesting the title. After that it writes over the same file without asking, unless another program has changed the file since the song was opened or saved here. Then **Save** asks again before replacing it.
- **Save** also asks for a new name when the song was opened from a newer version or from a damaged file that was repaired.
- **Save as** asks for a new name and place and goes on in the new file.
- **Choosing a name that exists** makes the system's save window ask before replacing it.
- **File changed on disk** is detected by its checksum. **Save** says so and offers **Save as** or **Replace**.
- **Read-only file**: **Save** becomes **Save as**. **Gone file**: **Save** writes it again.
- **Drive cannot rename safely**: on some Mac drives, such as USB sticks in ExFAT or FAT32 format, RibBit writes nothing, exports included. It says so before starting and asks for another place: "Files cannot be saved safely on this drive. Save somewhere else, then copy the finished file here in Finder." For an own sound there is no place chooser, so the message says that a song keeps the sounds it uses.
- **Empty song** may be saved because its sounds can be worth keeping.
- **While playing**, Save does not interrupt playback. New and Open stop it.
- **Opening fails or is cancelled**: the current song stays open and unchanged, and the **SONG** window stays. RibBit says why.
- **More song files arrive** while one is being opened: the last one is open at the end. A failed file can be tried again at once.
- **While another song is chosen** in the list, **Save** and Ctrl+S still save the open song into its own file.
- **Ctrl+O** or Cmd+O opens the **SONG** window with the keyboard in the list. A song file can be dropped on the window or on the app. Once a song opens, the **SONG** window closes and the **Pattern Grid** and **Note Grid** show the song.
- **Question timing**: see [Questions and answers](shortcuts.md#questions-and-answers).

### Save as on a slow drive in test 48

In test 48, after **Save as** on a slow drive, wait for the message that starts with "Saved" and the new name before you save again. If you save again too soon, the second save can go into the old file. On `main`, a Save during a Save as waits for the Save as to finish and goes into the new file. If the Save as fails, the old file stays as it was, the changes stay unsaved, and RibBit says so.

### Replace prompts and failed replacements

Usually, if RibBit cannot read a file that you save or export over, it says so with **Try again**, **Other name**, and **Cancel** instead of asking whether to replace it. There are two exceptions:

- With a typed name without `.rib` that matches an existing file in Save as or Export project file.
- With **Save** over the song's own file.

In both exceptions RibBit says the file was not saved, with **Try again**, **Other place**, and **Cancel**. After **Try again**, it asks before replacing whatever is in the file by then. Plain **Save** does not ask if the file still holds what RibBit last opened or saved there.

On Windows, if a song came from outside the RibBit folder and RibBit could read it only in part, **Save**, **Save as**, and **Export project file** refuse to replace any existing file anywhere inside the RibBit folder, including **Songs** and **Exports**, because any of them could be the only complete copy. Choose a name that is not taken. Such a song also keeps two files that must stay as they are: the old one and the one brought over from it, even after a crash and a new start. Once it has a file of its own, **Save** goes on in that one.

### Old songs

Your old songs open here and sound as before. When a save replaces an old song file, RibBit first keeps the old file as a copy named such as **Night loop (8 tracks).rib**, and says where. Test 30 and older can still open that copy. **Save as** under another name makes no copy, and the old file stays under its own name. If the copy cannot be made, the save stops and the old file stays as it was. A song saved with this version cannot be opened by test 30 or older.

## Delete a song or link

**Delete** in the **SONG** window asks first. Its answer counts only after the question has been there for half a second, as for every answer that changes something. Then it asks the system to move the file to the Recycle Bin on Windows or the Trash on Mac.

- When the system will not put it there, for example because recycling is switched off for a Windows drive, the song stays where it is and RibBit says so. On Windows, this guard stops the delete only when Windows says beforehand that it will not recycle the file.
- If the song has changed since the question appeared, or its drive has gone away or another one is in its place, nothing is deleted and RibBit says so.
- The open song is never deleted. **Open** and **Delete** are grey for every row of the open song.
- A link to another song goes into the Recycle Bin alone, and its song stays.
- The one known case where Windows does not say beforehand and a song may still be deleted for good is a song larger than the whole Recycle Bin on Windows. This has not been tried.

## Export WAV or MP3

**Export WAV or MP3** opens a small window with the export choices. Only the quality of the chosen kind shows.

| Choice | Options |
| --- | --- |
| Kind | WAV with 16 or 24 bits, or MP3 in High, Medium, or Small file quality. MP3 uses about 2.4, 1.4, or 1 MB per minute, against 10.6 MB per minute for 16-bit WAV. |
| Ending | The last sounds fade out, or the file stops exactly at the last step for a loop. |

RibBit remembers your choices, also after a restart. WAV and MP3 each keep their own quality. While MP3 is greyed out, an export leaves the remembered kind alone, so the window begins with MP3 again once an encoder is available. For a loop, choose WAV and stop exactly at the last step, because an MP3 begins with a very short silence.

MP3 works on Windows with the encoder that comes with Windows. Where there is none, as on every Mac so far, MP3 is greyed out and the window says why. On a Mac, RibBit cannot make MP3 files yet. The N editions of Windows, such as Windows 10 Pro N, say "This edition of Windows has no MP3 encoder" and need Microsoft's free Media Feature Pack. A button there opens Microsoft's page about it.

After the choices, RibBit asks for a name and place and writes the whole song. It names the tracks with notes left out because of **MUTE** or **SOLO**. It refuses a song before showing the export choices when:

- The song has no notes.
- Every track with notes is muted or silent because of **SOLO**.
- The notes have no instrument.
- Master's volume is at 0, or every track with notes has its volume at 0.

A song that renders silent for another reason, such as an instrument's own volume at 0, is refused after the name is asked. Playback stops when the export starts. The box shows the percentage with **Cancel**. **Cancel** or Escape stops the export and leaves no file. At the end, **Show in folder** takes you to the file. The unsaved dot stays as it was. **Export project file** writes a temporary copy to send; see [Save, open, and export songs](saving.md#export-project-file).

## File locations

Songs are `.rib` files and your own sounds are `.bit` files.

| System | Where RibBit keeps files |
| --- | --- |
| Windows | `Songs` beside `RibBit.exe`, your own sounds in `Sounds`, and exports in `Exports`. You can move the whole folder or keep it on a USB stick. |
| Windows when it cannot save beside itself | For example, when started inside its zip or from Program Files, files go to `RibBit` inside your Documents folder, and RibBit says so. |
| Mac | Always `RibBit` inside Documents. |

**Save as** can put a song anywhere else, and exports start in the last folder used for one. On Windows, when a new copy of the app has no songs or sounds beside it, it brings them over from the copy that you used last, such as `Documents\RibBit`, and says how many, for example "Brought over 3 songs and 1 sound." The old folder stays as it is, with your exports in it. It usually brings them without asking if its own `Songs` folder is new or empty. It asks first when that folder already holds songs, or when the app is on a USB stick. See [Bring songs from an older app copy on Windows](recovery.md#bring-songs-from-an-older-app-copy-on-windows).

If a folder beside `RibBit.exe` already holds your songs and sounds but is read-only and Documents is writable, RibBit reads songs and sounds from both folders. Copy into `Songs` or `Sounds` under the writable folder in Documents that RibBit shows for new saves. If RibBit uses Documents, for example because it is in Program Files, copy into `Songs` or `Sounds` under `Documents\RibBit`. RibBit keeps using that folder on later starts, even when it says nothing about where it saves songs. A start with no message does not mean it uses the folder beside `RibBit.exe`. On a Mac, the folder is always `RibBit` inside Documents. Start RibBit again in the same way, with the same launch configuration.

## Recovery copies

While a song has unsaved changes, RibBit writes a recovery copy on this computer, usually at most about 10 seconds behind. It waits about five seconds after a change before writing a copy, and a slow drive can take longer. If recovery copies cannot be written, for example because the disk is full, RibBit warns once and keeps trying. Copies can then be further behind until one is written again.

Recovery needs a completed copy. If the app stops before the first copy is finished, a new song has nothing to recover. If the app stops before you save and a completed copy is there, the next start offers to recover that song, delete the copy, or leave it for later. A recovered song opens with the unsaved dot. Its first **Save** offers **Save as** before it replaces the original file, or the copy of that file if it was brought over.

Recovery copies and settings live in RibBit's own `PatternSequencer` folders on this computer, not in Documents. On Windows, recovery copies are in Local AppData and settings are in Roaming AppData.

Two open copies of RibBit keep each other's settings. Each saves only what it changed, so one does not undo a change in the other, except for sound settings. The sound device, its buffer, and its mode are saved together, so changing one of them in one copy can undo a choice made in the other. An older version that is open at the same time can still undo changes made here.

## Spare copies on Windows

On Windows, RibBit keeps a spare copy of each saved song and each sound of your own on this computer when there is room. The copies can take up 100 MB in all, not counting copies put aside in the `missing` folder. If there is no room for more, RibBit says so, and your songs are saved as usual.

If a folder is gone, or at least half of the songs or of your own sounds in it are gone, and RibBit has a spare copy of any of them, the next start offers to bring back the copies it has. **Bring back** puts them into the folder and replaces none. **Later** asks again at the next start.

If only a few are gone, or you delete a song or a sound in RibBit, it asks nothing and puts its copy, if RibBit has one, into the folder `missing`, in `%LOCALAPPDATA%\PatternSequencer\Spare\missing`. Start RibBit, wait a few seconds, and close it so that it notices what is gone. Look for your file by its name in `missing`, in the newest folder first and then in the older ones. Each folder is named for the day on which RibBit noticed it, such as `2026-12-25`. A second folder from that day ends with a space and `2`, such as `2026-12-25 2`. Each dated folder holds `Songs`, `Sounds`, or both. Copy the `.rib` file from `Songs` into `Songs`, and the `.bit` file from `Sounds` into `Sounds`, in the folder that RibBit uses. See [Bring back missing songs or sounds on Windows](recovery.md#bring-back-missing-songs-or-sounds-on-windows).

A copy goes only if you choose **Delete the copies** or if you save the song again, because then the copy of the new state takes its place. A song that you save outside the folder RibBit uses has no copy, and exports have none. If you run RibBit from a USB stick, only what you saved on this computer has a copy here. The folders are made when first needed.

[Back to the RibBit manual](../manual.md)
