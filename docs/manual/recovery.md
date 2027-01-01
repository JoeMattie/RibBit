# Recover unsaved or missing songs

These steps cover the desktop app. In the browser, [follow these steps to recover songs X and Y](browser-songs.md#recover-songs-x-and-y).

RibBit keeps recovery copies of unsaved work and, on Windows, spare copies of saved songs, your own sounds and your own presets for effects. This page shows how to use them. For file locations and the complete rules, see [Song window and files](song-window.md#recovery-copies) and [Spare copies on Windows](song-window.md#spare-copies-on-windows).

## Recover a song after a crash or force quit

1. Start RibBit again.
2. If RibBit offers to recover a song, choose **Recover**. If two songs were open, recovery covers both and each returns to its own place. Unsaved work whose file is open in the other song comes back without a file, and **Save** asks for a new name.
3. Check the song. It opens with the unsaved dot and with **Write** off so you can play along without changing it.
4. Click **Save**, or press Ctrl+Shift+S (Cmd+Shift+S on a Mac) to choose another name and place.

While a song has unsaved changes, RibBit writes a recovery copy on this computer, usually at most about 10 seconds behind. It waits about five seconds after a change before writing a copy, and a slow drive can take longer. If recovery copies cannot be written, for example because the disk is full, RibBit warns once and keeps trying. Copies can then be further behind until one is written again. Recovery needs a completed copy. If RibBit stops before the first copy is finished, a new song has nothing to recover.

If the app stops before you save and a completed copy is there, the next start offers to recover that song, delete the copy, or leave it for later. If several unsaved copies are left after crashes, RibBit offers the newest one first. The others come after **Later** or **Delete**, or at the next start. Nothing is deleted before you say so. A recovered song opens with the unsaved dot, and its first **Save** offers **Save as** before it replaces the original file, or the copy of that file if it was brought over. If the file is gone, **Save** writes it again without a question. On Windows, for a song in RibBit's own `Songs` folder, **Save** asks for a name, as before. Right before the save writes, RibBit looks once more whether the path still leads to the same file. If not, nothing is saved, and **Try again** begins with a new look. A recovered song never replaces a different song that has its name now: **Save** asks for a name and begins beside the app. A recovery copy also remembers whether **Instrument Track Lock Mode** was switched since the last Save. After a crash or a start, both songs are stopped.

If a drive stops answering while RibBit opens or deletes a song on it, **Save**, **Open**, and closing RibBit wait until it answers. If you have to force RibBit to close, press **Recover** at the next start. **Save** also waits while RibBit looks at the disk before an export, **Overwrite** or **Delete**, and saves right after that.

Recovery copies and settings live in RibBit's own `PatternSequencer` folders on this computer, not in **Documents**. On Windows, recovery copies are in Local AppData and settings are in Roaming AppData.

## Bring back missing songs or sounds on Windows

On Windows, RibBit keeps a spare copy of each saved song, each sound of your own and each of your own presets for effects when there is room. Songs in a chosen folder outside RibBit's own folders get no spare copies. The copies can take up 100 MB in all, not counting copies moved to the `missing` folder. If there is no room for more, RibBit says so and saves your songs as usual.

1. Start RibBit.
2. If a folder is gone, or at least half of the songs or your own sounds in it are gone, and RibBit has a spare copy of any of them, RibBit offers to bring back the copies it has.
3. Choose **Bring back** to return them to the folder without replacing anything. Choose **Later** to be asked again at the next start.

If only a few songs or sounds are gone, or you delete one in RibBit, RibBit asks nothing and moves its spare copy, if it has one, into the `missing` folder. The folder is `%LOCALAPPDATA%\PatternSequencer\Spare\missing`.

1. Start RibBit, wait a few seconds, and close it so that it notices what is gone.
2. Open `missing` and look in the newest dated folder first. Each folder is named for the day RibBit noticed the loss, such as `2026-12-25`. A second folder from the same day ends with a space and 2, such as `2026-12-25 2`.
3. Each dated folder holds `Songs`, `Sounds`, `Effects`, or more than one. Find the file by name.
4. Copy the `.rib` file from `Songs` into the active `Songs` folder, the `.bit` file from `Sounds` into the active `Sounds` folder, and a `.pedal` file from `Effects/<kind>` into the same kind folder in the active `Effects` folder.
5. Start RibBit again in the same way, with the same launch configuration.

On Windows, when RibBit saves beside `RibBit.exe`, copy into `Songs` or `Sounds` beside `RibBit.exe`. If that folder is read-only and Documents is writable, RibBit reads songs and sounds from both folders. Copy into the writable `Songs` or `Sounds` folder under Documents that RibBit shows for new saves. If RibBit uses Documents, for example because it is in Program Files, copy into `Songs` or `Sounds` under `Documents\RibBit`. RibBit keeps using that folder on later starts, even when it says nothing about where it saves songs. A start with no message does not mean it uses the folder beside `RibBit.exe`. On a Mac, the folder is always `RibBit` inside Documents.

A spare copy is removed only when you choose **Delete the copies** or when you save the song again, because the new state replaces it. A song saved outside RibBit's folder, or in a chosen folder outside RibBit's own folders, has no spare copy, and exports have none. Own skins are not songs or sounds: they stay in Documents, in `RibBit\Skins`, and have no spare copies or bring-back. Your own presets for effects have spare copies, and they come along when you change to a newer RibBit, as your songs and sounds do. If you run RibBit from a USB stick, only what you saved on this computer has a copy here. The folders are made when first needed.

## Bring songs from an older app copy on Windows

When a new copy of RibBit has no songs or sounds beside it, it brings them over from the copy that you used last, such as `Documents\RibBit`, and says how many, for example "Brought over 3 songs and 1 sound." Your own presets for effects come along too. The old folder stays as it is, with your exports in it.

RibBit usually brings them without asking if its own `Songs` folder is new or empty. It asks first when that folder already holds songs or when the app is on a USB stick. Answer **No** to keep them in the old folder. RibBit does not ask about those songs again, and it says where they stay.

[Back to the RibBit manual](../manual.md)
