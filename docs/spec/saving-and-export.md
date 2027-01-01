# Saving, the project file and song export

This is part of the [RibBit feature spec](feature-spec.md). It covers saving and opening songs, our own project file, and exporting a song as MP3, WAV or MIDI. All of it is for the **first version**, unless a line says Later.

**Status:** ready to build from. Everything about our own app is a **Proposal**, except what is marked **Decided**. Decided: the app is called RibBit; our files have their endings; there are no samples; Save does not ask again; songs are [beside the app on Windows](#beside-the-app-on-windows), MUTE and SOLO are saved and count in exports; the master volume counts too; the last sounds fade out; and MIDI export writes [only the notes typed in the grid](#only-the-typed-note). The [open questions](#open-questions) each have a suggested answer, and the spec already uses it.

## In short

- **Saving:** one song is one ordinary file. Save writes over it safely, and a crash usually loses no more than about 10 seconds of work.
- **Project file:** the saved song *is* the project file. It holds the whole song, including every synth setting, so somebody else hears the same thing.
- **MP3 and WAV:** the whole song, sounding as it does in the app, without the muted tracks. The last sounds fade out, and a setting cuts them off instead.
- **MIDI:** a separate track for each row and instrument, with the notes typed in the grid placed exactly where the song plays them. The synth sound, and any chords it makes from one note, are not included.

## How to read this

The labels, and the Keep / change / skip column, are those of the [feature spec](feature-spec.md#how-to-read-this). Two additions:

- **Observed** here means seen by the worker who drove iSequence for the feature spec, or measured in the files exported then. iSequence was not opened again for this document.
- **Read** also covers the official documentation of other programs, always with a link.

Steps are counted 1 to 32 and tracks 1 to 16. In the MIDI part, "row" means one of the grid's 16 tracks, because a MIDI file has tracks of its own. In the rest, it means one of the [4 rows of patterns](feature-spec.md#2-ours-patterns-and-songs).

---

# 1. Save and load

## What iSequence does

| Feature | What it does | Evidence | Keep / change / skip |
|---|---|---|---|
| Where it is | One SONG window holds everything: title, author, comment, Save, New song, Import, Export, and the list of saved songs. | Observed | |
| Save | Type a title, and an author and comment if you like, then press Save. The song goes into the app's own list. | Observed (the fields and button); Read, [manual, p. 53][m53] | |
| Save as | There is no separate button. | Observed | |
| Load | Tap a song in the list. | Read, [manual, p. 53][m53] | |
| New song | Asks you to confirm with Yes. | Read, [manual, p. 13][m13] | |
| Empty song | A message says that the song is empty. We did not note which button brought it up. | Observed | |
| After a crash | The saved songs were still in the list. | Observed once | |
| Unsaved changes, saving over a song with the same title, automatic saving | The manual does not mention them, and we have not tried them. | Not known | |
| Its own project file (HSQ) | The manual and App Store page offer it for export, and the App Store page for import. The app has no such export button, and Import crashed. | Read, [manual, p. 53][m53] and [App Store][as]; Observed; **Possible bugs B9 and B10** in the [feature spec](feature-spec.md#possible-bugs) | |

## Ours: save and load

Everything in this section is **Proposal**, for the first version.

### The SONG window

One SONG window holds the title, the author and all the buttons. Beside them it shows [the folders and songs](#folders-and-songs) of the disk.

| Action | What ours does |
|---|---|
| New (Ctrl+N) | Starts a detached untitled song from the configured default template (`_template.rib` by default, created on first startup in the default `Songs` folder without overwriting user edits), or falls back cleanly to the built-in starter song (one empty pattern, number 00, in the top row of the first column, selected; [five starting instruments](../manual/sounds.md#choose-a-sound), 120 BPM and no shuffle) if a custom default is missing or damaged. |
| New from File | Starts a fresh untitled song from any selected song or template in the SONG window without overwriting the source file, closing the window. |
| Set Default | Sets the selected song in the SONG window as the default template for startup and **New**. Selecting `_template` restores the shipped starter template. |
| Open | Opens the song that is chosen in the SONG window. **Decided:** Escape opens and closes that window. However it was opened, the keyboard is in the songs. A song also opens when its file is dropped on the app. **Decided:** when the song is open, the SONG window closes and the grid shows the song. If the app has something to say about it, such as what was repaired, it says so then. |
| Save (Ctrl+S) | Grey while there is nothing to save. A new song goes into the folder that is shown, under its title. If the name is taken there, only Overwrite works. The Save below the logo and Ctrl+S ask for a name and place the first time, suggesting the title. **Decided:** after that it saves over the same file without asking. With another title typed, this button is **Rename**: it saves the song and gives its file that name. It never replaces another song. Return in the title field does not press it. |
| Save new | Saves the song under the title that is typed, into the folder that is shown, and goes on with that file. The old file stays. Grey while the title is the same and the song's own folder is shown. |
| Overwrite | In place of Save new, with its name in red, when another song in the folder has that name, or when another song is selected. It asks with both names, and Cancel changes nothing. Afterwards the open song is the one with that file. |
| Save as (Ctrl+Shift+S) | Opens the window of the system. Asks for a new name. From then on you work in the new file. It suggests the title that was typed. |
| Export project file | Writes a copy to send to someone. The copy is an ordinary song file. You keep working in your own file, and the dot stays as it was. The song's own file cannot be chosen here, because Save is for that. |
| Export WAV, MP3 or MIDI | Makes a [sound file](#3-mp3-and-wav) or a [MIDI file](#4-midi) of the whole song. It first asks [what kind](#choices-in-the-export-window), then for a name and place. |
| Save picture | Saves the picture of the song as a PNG file of 936 x 936 pixels, beside the file of the song and with the same name. It asks before it replaces a file. Grey while there is no picture of the song to show. |
| Delete, in the list | Asks first, then moves the file to the Recycle Bin. On Windows it waits up to 2 seconds for a song that another program holds. The answer is only about the file that was there when the app asked. If it has changed since then, or another drive has its letter by now, the app deletes nothing and says so. The same if nobody can tell, because neither the song nor its size and date can be read. If the file is gone already, the song counts as deleted. The question says that there is a [spare copy](#spare-copies) only if it is certain that there is one from this folder. |

On a Mac the shortcuts use Cmd. There is no separate Import button for songs, because Open does the job.

In the title field, Return presses Save, never Rename or Overwrite. The signs `\ / : * ? " < > |` cannot be typed or pasted. A typed title that was not used survives a click on another song and is forgotten when the window closes.

While another song is selected, its title, author and picture are shown and can only be read. **Save** is called **Save (Current)**, saves the open song to its own file, and is grey without unsaved changes. The **Save** button of the page and the shortcut do nothing then either. Both exports are grey. A song that is only in the cloud is not downloaded by a click. **Save picture** saves the picture that is shown, beside the file of that song, and is grey when there is no picture of that song to show.

Two songs can be open at once in **X** and **Y**. Each has its own file and unsaved changes. The same file cannot be open in both by any way to it. The message names where it is open and offers **Show A** or **Show B**. A file open in the other song cannot be replaced, moved, renamed or deleted by this one, including by **Save as**, **Save new**, **Overwrite**, **Save New Version**, **Rename**, **Export project file**, and when several files are handled together. In **Version mode**, two versions are different files. Closing asks about both songs. A message that only has to be read is taken as read by the close button of the window; a question with a choice stays and says that RibBit can only close after the answer. Recovery covers both and restores each to its own place; unsaved work whose file is open in the other song comes back without a file and Save asks for a new name. A **Save** pressed while RibBit is busy runs afterwards in the song where it was pressed, also after **Lose changes** or **Don't save** and while closing; while it waits, RibBit says what it waits for. See [feature-spec.md](feature-spec.md#two-songs-at-once).

### Folders and songs

**Decided:** "lets turn it into a folder browser where we dont use window's file open, but we browse songs in whatever folder we are in and we can change the path by typing it or using a .. or up arrow to go up a folder and double click to go into folders". The layout was chosen: "B on the layout, very good, can see the full image". They are a gallery of pictures, four in a row, or a list. Gallery and List beside Close switch, and RibBit remembers which one. A picture shows the song as it was last saved. A song that cannot be read, or that is only in the cloud, shows the sign of a note.

On the left is the open song. On the right is one folder with its path, its folders and its songs, and below them Open, Cancel and Delete.

| Topic | What ours does |
|---|---|
| Where it begins | In the folder of the open song, with that song chosen: the real file if it is in the list, otherwise a link to it. For a song that was never saved, in the chosen Songs folder, or the usual Songs folder if none is chosen. |
| Gallery or list | By default songs show as a gallery of pictures of their chips, four in a row; **List** switches to the list and **Gallery** goes back. RibBit remembers the choice. A picture shows the song as it was last saved. A song that cannot be read, or that is only in the cloud, shows the sign of a note. The arrow keys walk through the pictures in the gallery. |
| What shows | The folders in it by name, and the songs in it with the newest first. Capitals do not matter, "Set 2" comes before "Set 10", and an accent decides only between names that are otherwise the same. The order is that of the system for English, whatever language the computer has. Windows and a Mac differ in details, such as where й stands. On the same system, the same names always come in the same order, whatever drive they are on. Names that are no valid text come last. Other files are left out. |
| Hidden folders | Left out, such as `$Recycle.Bin` on Windows and Library on a Mac. |
| Links | A link to a folder or a song counts as one. A link to nothing is left out, also while its drive is out. Shortcuts of Windows and aliases of Finder are other files, so they do not show. |
| A song whose date cannot be read | Comes last. It is not left out. |
| A click | Chooses a row or picture, and nothing else. The open song stays as it is, and nothing is written. When another song is chosen, its title, author and picture show on the left and can only be read; see [The SONG window](#the-song-window). |
| Going into a folder | With a double click, Open or Return. The clicks that follow a double click do nothing in the next folder until the system's double-click time is over. |
| The way up | The first entry, "..", leads to the folder around it, with the one it came from chosen, and from the top of a drive to the list of drives. It stays while the drive does not answer and while a message stands in place of the songs. |
| Usual folder and Chosen folder | When a Songs folder of one's own is chosen, a row in the folder that is shown leads between the usual Songs folder and the chosen one. A song can be dropped on either row to move it. |
| Moving a song | Drag it onto a folder or onto "..". A drag begins after 10 pixels and Escape ends it; the view scrolls near its upper or lower edge. The file moves in one step of the disk, never as a copy, so it is always whole in one of the two folders. It never replaces anything; capital letters make no difference. Its recovery copy and spare copy follow. A Save during the move waits and goes to the new place. While nobody knows how a Save as ended, the open song cannot move. The open song can be moved and stays open with its unsaved changes; Save goes to its new place. A song stays where it is if the folder is on another drive, if another program uses the song, if RibBit may not change the folder, or if the row is only a link to a song. Folders cannot be dragged, and a finger scrolls. |
| The path | Can be typed or pasted, then Return. The path of a song leads to its folder with that song chosen, and does not open it. The path of another file leads to its folder. A path that does not begin at a drive counts from the folder that is shown. `~` at the beginning is the person's own folder, and quotation marks around the path do not count. |
| Drives | On Windows, every drive with a letter. On a Mac, those that Finder shows. They show at once, and each name follows when its drive has said it. |
| Cancel | Leads back to the folder of the open song, with that song chosen: the real file if it is in the list, otherwise a link to it. Escape and Close close the window. |
| The open song | Every row that leads to it says "Open now", whichever name or link that is. A second hard link is another song, because Save replaces only the one that is open. |
| After a save | The folder is read again, and what is chosen stays chosen. Save writes only the file of the open song, whatever is chosen in the list. After Save as, the folder of the new file shows. |
| Open and Delete | First the app asks the drive, in the background, whether the song is still there. If not, it says so and reads the folder again. If somebody chooses something else before the drive has answered, the song does not open any more. For every row of the open song, both buttons are grey, and the keys and a double click do nothing. Folders cannot be deleted. |
| Delete and the open song | The app never deletes the open song, whichever name or link somebody has chosen. It looks once more in the background, right before the file would go into the Recycle Bin. If the drive cannot say whether it is the open song, the file stays. Then nothing is noted for the recovery copies or the spare copies either. A link to another song goes into the Recycle Bin alone, and its song stays. |
| A double click | Opens a song only when both clicks are on it. If the first one is beside the list, or songs arrive in between and move another one under the pointer, nothing opens. |
| A drive that is slow or does not answer | Holds up only its own folder. After 0.2 seconds the list says "Reading…". After 5 seconds it says that the drive does not answer. The path, the arrow and Cancel work all the time, and an answer that comes later still shows. The screen, a save, other folders and closing the app never wait for a drive. |
| Somebody goes on before the folder is there | The app stops reading it and never shows it late. |
| Nothing can be shown | The list says why: the folder is gone, its drive is out, the system does not allow it, or reading failed. If reading fails halfway, it shows nothing rather than half a folder. |
| The top of a shared folder | Such as `\\server\music`. It shows its folders and songs even when the system cannot say what it is, as Windows does there. If the drive has gone meanwhile, the list says so. |
| What macOS asks | Whether the app may see the Desktop, Documents, Downloads, a stick or a drive in the network. Each question gives the app's reason. It comes when somebody goes to such a place for the first time. The Songs folder itself lies in Documents, so that question comes as soon as the app looks there. |
| What it changes | Looking into folders writes no file and changes none. A song moves only when somebody drags it, and goes away only with Delete. |

### Rules

| Topic | What ours does |
|---|---|
| Where songs go | On Windows, `RibBit\Songs` beside the app, or in Documents for the exceptions under [Beside the app, on Windows](#beside-the-app-on-windows). On a Mac, `RibBit\Songs` in the user's Documents folder. Exports start in `RibBit\Exports` in the same place, or in the folder chosen in **Settings** > **Folders**. Both are made when first needed. Ask the system where Documents is, because it can be moved. Should the app get another name after a release that saves songs, it goes on using the folder that is there. The app remembers the last folder used for each kind of file. **Folders** has **Songs**, **Exports**, **Sounds** and **Presets** rows, each with **Choose…** and **Usual folder**. **Usual folder** goes back to the usual folder beside the songs, and choosing another folder moves no file. It is remembered for every copy of the app. New songs go to the chosen Songs folder and the SONG window begins there. New exports go to the chosen Exports folder. New sounds go to the chosen Sounds folder, and the sound list shows the sounds of the chosen folder and of the usual one. New presets for effects go to the chosen Presets folder, in a folder for each kind of effect inside it, and the preset lists show the presets of the chosen folder and of the usual `Effects` folder. Own presets are `.pedal` files in `Effects`, in one folder for each kind of effect, such as `Filter` and `Reverb`. A folder inside the usual Sounds or `Effects` folder cannot be chosen, and neither can a folder that holds one of them; sounds and presets can share another folder. If a chosen folder is not there at the start, the app says so once and new files go to the usual folder until it is back. As soon as it is back, RibBit uses it again for songs, exports, new sounds and new presets. If RibBit cannot read a chosen Sounds or Presets folder, it says so, and new files of that kind go to the usual folder until it can be read. Songs in a chosen folder outside RibBit's own folders get no spare copies. |
| Title and file name | One thing. The title is the name of the song's file, also in older songs that had another title. A song without a file has the title that was typed. A typed title is used by **Rename**, **Save new**, **Overwrite**, or **Save** of a new song in the SONG window, and undo does not change it. |
| Rename is grey | The title is empty, too long, ends with a dot, or is a name that Windows keeps for itself. The signs `\ / : * ? " < > \|` cannot be typed or pasted. Another song in the folder has the name; capitals and accents do not make another name. The song's file may not simply be replaced, nobody knows yet how a Save as ended, or the song cannot be renamed now. A short reason shows beside Cancel. |
| Unsaved changes | A dot next to the title. Undoing back to the saved song removes it, if that is still in its file. |
| What counts as a change | Everything stored in the project file. Moving the cursor, playing, or changing an app setting does not count. |
| New or closing the app with unsaved changes | "Save changes to *title*?" with **Save**, **Don't save** and **Cancel**. If saving fails, the song stays open. |
| Open with unsaved changes | "You are about to lose changes in [open song]. Save them before opening [other song]?" with **Save and open**, **Lose changes** and **Cancel**. Escape is Cancel. When saving fails, nothing is opened. |
| Choosing a name that exists | The system's save window asks before replacing it. |
| The file changed on disk since it was opened or saved | Its checksum shows it. Save says so and offers **Save as** or **Replace**. This protects a song edited in two places. |
| Right before a save writes | Right before the save writes, the app looks once more whether the path still leads to the same file. If not, nothing is saved, and **Try again** begins with a new look. |
| The file is read-only or gone | Read-only: Save becomes Save as. Gone: Save writes it again. |
| The drive cannot rename safely | A finished file gets its name in a way that never replaces another file. On a Mac, USB sticks in ExFAT or FAT32 format cannot promise that, so RibBit looks first and then renames. Save and every export work there, and such a stick can be chosen in **Settings** for songs or exports. Rename and moving a song are still refused, and on such a stick an own sound cannot move to another folder and a folder of sounds cannot get another name. The rule stays for other drives, such as some in the network, where the app writes nothing, exports included. A song from such a drive opens, and the app says at once that it cannot be saved there. When it is saved, it says so and asks for another place: "Files cannot be saved safely on this drive. Save somewhere else, then copy the finished file here in Finder." The window for its new file starts in the folder for songs, and not beside the song. For an own sound, nobody can choose a place, so the message says that a song keeps the sounds it uses. |
| A file whose data has a second name on a stick | Delete, Rename and moving are refused without a question, and the app says what to do. After Recover, Save does not offer Replace for such a song, and Save as begins on another drive. |
| A save replaces a song file that still has 8 tracks | It opens without a message. Older versions of RibBit cannot open what is saved now. So the first Save puts a copy of the file beside it, "Night loop (8 tracks).rib", with exactly the same content. If the name is taken, a number follows, because nothing is ever replaced. Only then does it save, and it says once where the copy is. **No copy, no save:** if the copy cannot be made, the file stays as it was, and Save says why. The same goes for every other way to replace such a file: Save in "Save changes to *title*?", Save after recovery, Save as and Export project file over an old song, and a file that changed on disk. Under a new name, nothing is replaced, so it needs no copy. |
| A save after Instrument Track Lock Mode lost instruments | The first Save after the mode was switched keeps the old song beside it as "Night loop (before lock mode).rib" when at least one note loses its instrument, also when the mode is off again by then. If Undo brought the instruments back, there is no copy. A recovery copy remembers whether the mode was switched since the last Save. The rules are those for a song with 8 tracks. |
| An export to a link | An export as sound or picture never replaces the file behind a link. RibBit says that the name is a link and offers another place. |
| Empty song | May be saved, because its sounds can be worth keeping. |
| While playing | Save does not interrupt playback. New and Open stop it. |
| Opening fails, or the person cancels | The song that was open stays open and unchanged, and so does the SONG window. If it failed, the app says why. |
| More song files arrive while one is being opened | The last one is open at the end. A file that did not open can be tried again at once, also while the app still says why. |
| A double click that closes the SONG window or a question | Its second click does nothing: not to the page, not to the SONG window behind a question, and not to a question that comes next. So no click counts for the system's double-click time, one second at most. Keys count at once, and after a key closed it, clicks do too. The answers of a question also have [a rest of their own](#answers). |
| Clicks, or Return, that follow each other fast | They belong to what was there the first time. So a double or triple click on a song only opens it, and never answers "Save changes?" when that comes up under the pointer. The same goes for every panel and list, for the drawer, and for what lies behind a menu that has closed: a double click on Edit does not press Close, which comes up in the same place. A menu itself is not covered: a second click can choose something in one that has just opened under the pointer. This lasts for the system's double-click time after the last click that did something, one second at most. While a question is in front, each lost click starts that time again, so clicking on and on never answers it. A button that stays where it is, such as Mixer or Options, takes every click, and so does a field that opens inside what was clicked. Clicks in other places count at once, except in the pause after something has closed, which the row above describes, and on the answers of a question that [have to wait](#answers). A question that comes later than that, for example after a slow save, has [its own rest](#answers). A second Return within the double-click time does not answer a question that the first one brought. A key that is held down does not answer one either, if it was pressed in the app and repeats at least every two seconds. This holds for every answer, also for Cancel and for OK of a plain message. While another window is in front, the app cannot hear keys, and [a rule of its own](#answers) says what a key does that is still held afterwards. All other keys count at once, except on the answers that have to wait. |

### Answers

A question can come when nobody expects it, and a click or Return can be on its way to what stood there before. So these rules hold for every question, however late it comes:

| Topic | What ours does |
|---|---|
| Cancel, and any other answer that Escape gives | Counts at once, also while the other answers wait, because it changes no song and no file. OK of a plain message is such an answer. What the page refuses, as described above, does not reach these answers either: a click in the pause after a click has closed something, the next click of a double click, a second Return right after the one that brought the question, and a key that is held down. Escape works at once in all these cases, unless it is the key that is held. |
| Every other answer, such as Save | Counts when the press began at least half a second after the question was drawn for the first time. The next two rows say when this wait starts again. |
| A press that comes too early | Does nothing and starts the wait again, for all answers of the question that have to wait. So a run of clicks or of Return never answers, and an early click on Save does not let the next one on Don't save through. That includes clicks and keys that the page has refused, as described above. After a press, the wait is as long as the system's double-click time if that is longer than half a second, one second at most. The keyboard stays with the answer that had it before the press. So Return after an early click on Don't save still means Save. A click beside the answers does not move the keyboard either. Only a click into the list of details does, because its text can be copied. Return gives no answer from there. |
| Another window was in front, of the system or of another program | When the window of the app is in front again, the wait of the question starts again, as after a press. That goes for a question that was there before and for one that came while the window was behind. The click that brings the window back is too early as well. From then on, Return and Escape reach the question. The app cannot hear whether a key was released meanwhile, so a Return that is still held can answer, but only after such a wait. OK of a plain message has no wait, so there a held Return counts at once and can close the message unread. The same goes for Escape and what it gives. |

### Beside the app, on Windows

**Decided:** on Windows, the folders **Songs**, **Exports** and **Sounds** are beside `RibBit.exe`. The rule: "in a folder relative to the exe, like a portable exe instead of an installed program". Later, settings let a person choose another place.

Nothing else is settled there. **All that follows in this section is a Proposal,** apart from the zip, which is like this since 0.1.0-test.23.

**On a Mac nothing changes.** The three folders stay in `RibBit` in Documents, whatever folder the app is in. So every release finds the same songs, and there is nothing to bring over. The app does not keep [spare copies](#spare-copies) there either, because nobody deletes the songs together with an old release. That is easy to change if wanted on a Mac too.

Own skins are not beside the app. New ones go into the folder `RibBit/Skins` in Documents, so that every release finds them. The app also reads a folder Skins beside itself.

The folder that holds the three is the **home folder**. The app looks for it at every start, so songs come along when a person moves the folder or a USB stick gets another letter. For a new copy of the app, which has no songs or sounds beside it yet, it is the folder of the app, unless one of these is true. Then it is `RibBit` in Documents, and the app says why. The first that is true counts:

| Reason | How the app knows |
|---|---|
| It was started inside the zip | Its folder is inside the one that [Windows names for temporary files][ms-temp]. We expect programs for zips to put an app there that somebody starts without unpacking. That page does not say so, and it is not tested yet with Explorer. The app compares the folders themselves and not their names, because short names, links and other drive letters can hide where a folder is. If Windows does not tell which folder is the one for temporary files, the app acts as if it was started inside the zip, and says that it cannot tell. If somebody has chosen a whole drive for temporary files, being on it proves nothing, because other things are on it too. A second drive letter that leads to the folder for temporary files is no such drive, but that folder. |
| It is without the other files of its zip | One of the three licence texts is not beside it. So a program that somebody dragged onto the desktop makes no folders there, whatever else is beside it. |
| It is among the programs of Windows | Its folder is inside one of those that Windows names for programs, `Program Files` and `Program Files (x86)`. Usually only an administrator can write there. So the app does not even try: one start as administrator could write, and then every later start would be tied to a place where it cannot. |
| Its path is too long | More than 141 letters leave no room for a song name of 100 letters, because many parts of Windows [stop at 260][ms-paths]. If the folder has a second, longer name, that one counts. An emoji counts as two letters, and a folder inside Songs needs room too, so a path can still get longer. RibBit can save and open such a song, but a window of Windows or another program may refuse it. |
| It was started with "Run as administrator" | An administrator has [two sets of rights][ms-rights], and Windows says [whether a program has the raised one][ms-raised]. Such a start can write where a usual one cannot, and that is not only so in `Program Files`. Whoever has only one set, for example because User Account Control is off, always starts with the same rights, so this does not count. If Windows does not answer, it does not count either. After a usual start of the same person, the songs come over from Documents. If somebody else's password was typed, they do not, as described below. Nobody has tried any of this on a real computer yet. |
| It cannot write there | It tries in the home folder, where the app keeps a [note](#bringing-songs-over), and in each of the three folders that is there already. One that takes no files is enough. Because a virus scanner or a program that syncs can hold a folder for a moment, it goes on trying for a second, but only in those folders that have not taken a file yet. Only a drive that answers slowly can make that longer. Asking for rights is not enough: a stick can be write-protected, and Windows Security can protect folders. A full drive does not count, because Save says that by itself. |

**Songs beside the app never seem to be gone.** If there is a song in Songs or a sound in Sounds, or in a folder directly inside one of them, the home folder stays beside the app, and none of the reasons above counts. The one exception is an app that was certainly started inside the zip, because the folder for temporary files does not last. A folder that cannot be read counts as one with songs, and so does a link in Songs or Sounds to a drive that is out. In a folder inside them, such a link counts only if its name ends like the one of a song or a sound. An empty folder does not count, and neither does a song two folders deep or a home folder with nothing but exports. Those files stay where they are, but with one of the reasons above the app does not show them. The SONG window finds them.

| When | What the person is told, and what happens |
|---|---|
| Songs lie beside an app that was started inside the zip, because somebody has zipped the whole folder | The app says that it does not show the songs in the zip, and how to get them: choose Extract All and start RibBit from the new folder. Until then, new songs go to Documents. |
| Songs lie beside the app, but it cannot write there | It says so once at each start. One folder is enough for that, even Exports alone. The app opens these songs all the same, and the SONG window begins in their folder. Those in Documents are one path away. Save as and exports ask for a place anyway, so they begin in `RibBit` in Documents. The next copy of the app then brings the songs over from there, too. Save still replaces a file if it can, and offers Save as if not. A new sound of one's own has no window for a place, so it goes into `RibBit` in Documents as well, and the list shows the sounds from both folders. If two have the same name, the one in Documents gets a number, such as `Bass 2`. Changing a sound that lies beside the app replaces its file if it can. If that file may not be changed, the new state goes into Documents, too, and has a number from the next start on. |

**When the app says it.** One message for each thing, after the start and before any question about songs.

| What | How often |
|---|---|
| It was started inside the zip, or as administrator, or it cannot write beside the songs that are there | At each start, because new songs then go to another place than the usual one |
| The songs are in Documents for another of the reasons above | Once for each folder of the app and each reason |

**A start that does not last,** which is one inside the zip or as administrator, brings nothing over and asks nothing about songs elsewhere. The same is true when the app cannot write beside the songs that are there. There it only offers those [whose folder is gone](#spare-copies), and they go to Documents.

**Started with somebody else's password.** Somebody without the rights of an administrator can choose "Run as administrator" and type the name and password of one. Then the app runs as that administrator, and Documents are theirs: a song that is saved there is not found by the next usual start, and the person may not even be allowed to look there. That is already so today, while all songs are in Documents. The app notices it by comparing the account that it runs as with the one that the Windows session belongs to. It compares their numbers and not their names, because two accounts can have the same name. It only asks when the answer matters, because on a computer of a company another computer may have to answer. Then it makes no new home folder beside the app, also if that administrator has only one set of rights, as the built-in one usually has. It says so at the start, names the folder where songs would go, and advises to close the app and start it as usual. If Windows does not tell one of the two accounts, the app does not say anything. It never writes the names of the accounts into a file.

**Administrator protection.** Windows 11 can be set to run everything that was started as administrator under [an account that Windows makes for that][ms-protection], with Documents of its own. Then the person has typed no other password and still would not find the songs. For the app this is the same case, because the numbers of the two accounts differ. So the message does not speak of somebody else, and is the same for every start as administrator. Nobody has tried this on a real computer yet.

**What the try leaves behind.** Nothing, unless the app crashes in that moment. Then an empty `RibBit write test.tmp` stays in one of the four folders. A later start removes it in the background, because a file that another program holds can take seconds. It takes every empty file with one of these names for its own. One with something in it belongs to somebody else and stays. Either way, the app tries with the next name, such as `RibBit write test 2.tmp`. Each try changes the date of the folder. So nothing goes by the date of a folder. The app [notes itself](#remembered-places) where something was saved last.

**The zip** always holds one folder called `RibBit`, without the version, with the app and its licence texts and nothing else. So a person can close RibBit and unpack a new release over the one before. Only the program is replaced. The release text says so from 0.1.0-test.23 on.

**[Bringing songs over](#bringing-songs-over).** If there is no Songs folder beside a new copy of the app, or an empty one, songs and sounds come over from the home folder where something was saved last, at the very first start from Documents. This includes subfolders. The originals stay, and nothing is ever overwritten: if another file has the name, both stay. If there is something in the Songs folder already, or the app is on a USB stick, it asks first. Exports stay where they are. A person can also unpack the app straight into Documents. Then `RibBit.exe` is beside the songs that are there already. Both places are the same folder, and nothing is copied. One folder can have two names, so the app compares the folders themselves. If it cannot tell whether they are the same, it copies nothing either.

**[Spare copies](#spare-copies).** After each Save, the app keeps the newest state of the song in its private folder too. The copies of the songs that are in their folders take up at most 100 MB. If a home folder is gone, the app offers them. In this release, it removes no copy by itself.

### Six rules that are always true

Saving and recovery follow from these. Where the details below leave something open, the rules decide.

1. **The dot goes last.** No dot means that nothing in this song is unsaved and that the next start offers no copy of it. So the recovery copies go first, and then the dot. It stays while Save or Save as is running. After Don't save, too, the copies go first, and then the song closes.
2. **While the dot shows,** the newest recovery copy is at most about 10 seconds behind the screen. If no copy can be written, the app says so.
3. **Only complete files count.** A file is written under a temporary name, forced onto the disk, read back and compared. Only then does it get its real name, and only if no other file has that name.
4. **The old goes only when the new has been read in its place,** or when the user drops it. This holds for the file being replaced and for the recovery copies. After a crash, the app never finishes a save. It only looks whether the save had worked. If not, it puts things back.
5. **Only our own files are deleted,** and the one that the user agreed to replace. An unfinished temporary file is ours for as long as the app has it open, whatever is written into it. Any other file is ours only if it fits the checksum that the app wrote down. If it does not fit, or has no checksum, it may be somebody else's. Then it is kept, and the app says where it is. The app looks directly before it deletes. Only in the app's private folder is the name enough.
6. **If anything fails, nothing more is deleted,** apart from the temporary file of that save. The app says what happened, and tries again later.

**The known limits of rule 5.** We accept these two and do not protect against them:

- **Writing into an unfinished file.** If another program writes into our temporary file while the app has it open, that work is deleted with the file when the save fails or the export is cancelled. If the program puts its own file in the place of ours, its file is kept.
- **The moment before a deletion.** A Mac can delete a file only by its name. So a moment remains between the last look and the deletion, usually about 20 microseconds in a test on our Mac. If another program changes our file or puts its own under that random name in exactly that moment, its work is deleted.

Outside the app's private folder, everything else that somebody changed or put there before the last look is kept. Windows has neither limit: the app can [delete the file that it has open][ms-delete], and until then no other program can write to it or replace it.

### Saving a file

This is the same for songs, presets and every export. But **only Save, Save new, Overwrite, Rename and Save as** change a song's own file, the saved state, the dot and the recovery copies. An export of any kind changes none of them, and neither does saving a preset.

1. **Note.** Write a small file in the app's private folder. It holds the file's own name, two new names next to it for a temporary file and a backup, and the checksum of the file that the user agreed to replace, or "none". For Save and Save as, it also holds the newest [copy number](#recovery-copies) from when the song was copied. Other notes have no copy number.
2. **Write** the temporary file.
3. **Check.** Read it back and compare it. Then add its checksum to the note and close it. If step 2 or 3 fails or is cancelled, delete the temporary file while the app still has it open, and go to step 5. Once it is closed, nothing but the checksum shows that it is ours.
4. **Swap.** Look again: the own name must be free, or still have the file from the note. Rename that file to the backup name, and compare it there once more. Then rename the temporary file to the own name. If a file is not the one from the note, go to step 5, and then ask the user again.
5. **Settle.** Read the file that has the own name now. After a stop, a file of a save is deleted only if a whole song of this save has the song's own name at that moment, in another file.

| What has the own name | Result | What happens, in this order |
|---|---|---|
| On a stick, two files of the save lead to the same data | **Not saved** | Nothing is deleted or renamed. The recovery copies and the note stay, and the note gets a mark for the two names. The app names the file with the newest version. |
| The new file, with the checksum from step 3 | **Saved** | "Saved" is added to the note, so that this stays decided. The backup is deleted, and the temporary file if there still is one, each only if it fits its checksum in the note. If the note has a copy number, the recovery copies up to it are [dropped](#recovery-copies). The note is deleted. |
| Another file, or none, and the note already says "saved" | **Saved, and changed since** | The temporary file goes, as above. The backup and the recovery copies stay, because nobody knows whether somebody has deleted the song on purpose. The app says where the backup is, offers the copies, and deletes the note. If somebody has deleted the song or saved over it in the app, the note says so, and all of them go. |
| None, the backup is gone too, and the save replaced a file or none | **Saved**, if the temporary file fits the checksum in the note | The temporary file is now the only whole one, so it is never deleted. It gets the own name, and the rest is as after any other save. If it does not fit, or if something else takes the name just then, it stays, and the app says where it is. The recovery copies stay then, and the note is deleted. |
| Another file, or none | **Not saved** | If the name is free, the backup gets it back, even if somebody changed it. If not, the backup stays, and the app says where it is. If there still is a temporary file, it is deleted only if the old song has its name again and the note has no mark for two names, and it fits the checksum in the note. Otherwise it stays, and the app says where it is. The recovery copies stay. The note is deleted. |
| It cannot be read, or one of these steps fails | **Not finished** | The note stays. After Save or Save as, the dot stays too, until a [later save](#saving-while-you-keep-editing) works. The app says once where the files are. It settles again every 10 seconds, before the next file is written and at every start. The next file is written even if that fails, with its own note and names. The user can tell it to give up, which deletes only the note. If it cannot give up yet, the app goes on trying without asking again. |

**Step 5 is one routine for every file:** one that went well, one where a step failed, and one that a crash cut short. At a start, it comes before any recovery copy is offered. If there are several notes, the newest is settled first, and when the numbers of two folders cannot say which that is, the temporary files and the checksums in the notes do. When these cannot say it either, one version gets the name, the other one stays next to it as a second backup. The app then says where that is, that it cannot tell which one is newer, and to compare both before deleting one. While it is not finished, older ones for the same file wait. A save can also be complete while only its note does not say so. If the same file is saved again before that, by this copy of the app or by another one, that save first writes into the note that the older one was complete. Otherwise nobody could tell that later, and the backup would stay. Only when the new file has the name, it also writes that nobody needs the recovery copy of the older one any more. Delete in the app does the same, right before and right after the file goes. So if the app is stopped in between, somebody may be asked once too often. But when Save or Delete has not worked, no copy goes. Both only write that if something shows that the older save was on the same stick: its backup, or for a new file, or when the note already says "saved", the number of the drive. The mark of the home folder is not enough, because somebody can have copied the whole stick. If nothing shows it, that save counts as not finished, and the app offers its recovery copy if there is one. This is always so for a new file on a drive whose number the system does not say.

For the builder:

- **Forced onto the disk:** each step is there before the next one starts, with `FlushFileBuffers` on Windows and `F_FULLFSYNC` on a Mac. After the swap, do it once more for the new file. Lines are only added to the note, and an incomplete one does not count. A drive that only claims to have stored the data is also outside what we protect against.
- **Names:** the temporary file and the backup get a random part in their names. The backup keeps the file ending, so it can be opened by hand. On a stick in ExFAT or FAT32 format on a Mac, the temporary file gets a name that a person can open, with " new" and the file's own ending, as soon as it is whole and before the old file gets its backup name.
- **Deleting a temporary file or a backup:** open it, check that it is ours, and delete it directly after that. An unfinished file is ours because the app has had it open since making it. Any other is ours if its checksum fits. On Windows, open it [without sharing it][ms-create] for writing or deleting, and delete it through the open file. On a Mac, compare `fstat` of the open file with `lstat` of the name right before `unlink`. They must show the same file. After a check of the checksum, it must also not have changed since.
- **Renaming** must fail if the name is taken. On Windows use [MoveFileExW][ms-move] without `MOVEFILE_REPLACE_EXISTING`, and on a Mac `renamex_np` with `RENAME_EXCL`. Before step 1, ask a Mac drive whether it can: `getattrlist` with `VOL_CAP_INT_RENAME_EXCL`. If not, [do not write there](#rules), except on a drive in ExFAT or FAT32 format on a Mac: there RibBit looks first and then renames, because macOS offers nothing safer there. Never look first and then use `rename` or `std::filesystem::rename`. Another program can take the name in between, and both replace its file, the second [on Windows too][stl-rename]. The new file does not keep what the system stored with the old one, such as Finder tags or special permissions.
- **Files in use:** a virus scanner may hold a file for a moment. Try for 2 seconds before a rename or a deletion counts as failed.
- File work never runs on the sound thread.

### Saving while you keep editing

Here, a save is Save or Save as. An export also works from a copy of the song, but it changes nothing in this part.

- **A save works from a copy of the song,** so you can go on editing. Saves run one at a time, in order. Recovery copies do not wait for them, because a save to a USB stick can be slow.
- **Every edit gives the song a new state number,** never used twice. Undo and redo bring back the number of that state. A save remembers the number it copied. In the moment its note says "saved", that becomes the saved state, and its file the song's own file, unless a later save is already "saved".
- **The dot goes** when the saved state is on the screen, no save is waiting or running, and all recovery copies have been dropped. Before it drops them, the app reads the song's own file. If the song is not in there any more, because somebody has deleted or changed the file, the dot and the copies stay until the next save. While the file cannot be read, such as when its USB stick is out, they stay, too, and the app looks again. A save that is not finished also holds the dot, but only until a later one of the same song is "saved". So if a USB stick is gone, Save as to another place is enough.
- **New, Open and closing the app** wait for running saves before they look at the dot.

### Renaming a song

**Decided:** Rename in the SONG window saves the song and gives its file the new name. How it works is a Proposal.

1. **Save** the song into its own file, as under [Saving a file](#saving-a-file). If that fails, nothing is renamed.
2. **Rename** that file, in one step of the drive that never replaces another file. If that fails, the song is saved under its old name, and the app can say so and why. Once the record of the rename is written, compare the file again, and compare it under its new name after. If it is not our file after the rename, it gets its old name back, which never replaces anything, and the next Save asks. If the old name is taken by then, that file stays complete under the new name, and the message says so. If the new name cannot be read, it counts as renamed, and the next Save asks. If the app is stopped between the rename and that look, the first Save after Recover asks.

The second step also works on its own, for a song that only moves into another folder. It writes nothing into the file, and the dot stays as it was.

| Topic | What ours does |
|---|---|
| The app is stopped anywhere | The song is complete under one of the two names. |
| The new name is taken, also by a link that leads nowhere | Nothing changes. The rename itself refuses a taken name, because another program can take it right after a look. |
| Only capitals or accents are new | That is no other file, so it works. Some drives take two ways to write an accent for the same name and keep the old one. Then it counts as renamed, and the app goes on with the name that the drive has. |
| The file was deleted or changed by something else, is read-only, or must stay as it is | It is not renamed. |
| A save of this file is not finished | It is not renamed, because settling that save could put an older state back under the old name. |
| Another program has the file open | On a Mac that stops nothing. On Windows the app tries for 2 seconds. |
| Recovery copies | They belong to the file under its new name, also those from before. Before the second step, the app notes both names in the folder of the copies. After a crash, the one that is there counts, and the old one if both are. |
| Save, pressed before the answer to Rename is there | Goes into the file with its new name. Save as to the name that the window still shows is then the same as Save. |
| A link to the song | Leads to nothing afterwards, as after renaming in Explorer or Finder. |
| The title in the song | Rename writes the one that it is given, and decides nothing about it. |

### Recovery copies

| Topic | What ours does |
|---|---|
| What | An ordinary song file with a number in its name, such as `copy-12.song`. It has an ending of its own, and nothing in this folder depends on the name of the app or the ending of songs. So a later version finds what an earlier one left. None of these names changes after the first release that saves songs. A small file next to it, written first, holds the original location. It stays on this computer and is never part of a song. |
| Number | Higher than every number before it in this folder, those in the notes included. |
| Where | The app's private data folder on this computer: `%LOCALAPPDATA%\PatternSequencer\Recovery` on Windows and `~/Library/Application Support/PatternSequencer/Recovery` on a Mac. That name is also the name of the app's settings, and it stays the same when the app gets another one. Each running copy of the app has its own folder there, for recovery copies and notes, and never touches one that another copy is using. An empty folder is deleted. |
| When | In the background, within 10 seconds, whenever the dot shows and the newest copy is not the song on the screen. |
| Newer ones | Only the newest copy counts. When it has its name, the older ones are deleted. |
| Dropping the copies up to a number | One operation. From this moment none of them can get its name any more, even if it is still being written. Then those on the disk are deleted, the oldest first. Then the app looks whether they are gone. |
| When all are dropped | When the user chooses Don't save, or **Delete** at the next start, and before the [dot goes](#saving-while-you-keep-editing). Then the app has just read the song in its own file. |
| Dropping fails | The dot stays, and the app tries again. After Don't save, the song stays open: "The recovery copy could not be deleted." with **Try again**, **Cancel** and **Close anyway**. After Close anyway, the app keeps trying, without a dot on the next song. If it never works, the next start offers the copy again. |
| Next start | In each folder that is not in use, the notes are settled first. The newest unsaved copy is offered first. The others come after **Later** or **Delete**, or at the next start. If a copy is left, the app shows its title and time, and when the song's own file was saved, with **Recover**, **Delete** and **Later**. **Later** keeps it and asks again next time. Nothing is asked if the newest copy is exactly the song in its file. Then the copies are deleted, like unfinished ones. |
| After Recover | The song opens with the dot. The app goes on in that folder. The first Save asks, with Save as first, before replacing the original file when that file is still there. If it is gone, Save writes it again without a question; on Windows, for a song in RibBit's own Songs folder, Save asks for a name, as before. If that is in the folder of another copy of the app, the song can [belong to a file here](#a-recovered-song-from-the-old-folder) instead. |
| Something from before cannot be read | "Cannot be read just now" never counts as spoilt, and nothing is deleted because of it. At every start, until it can be read or is gone, the app says that there may be unsaved work it cannot read, and in which file or folder. An older copy that can be read is offered all the same, without its original file if the note of a save cannot be read. After Recover, the older copy moves to a folder of its own, because the app deletes older copies where it goes on. A folder list that cannot read an entry's kind or time still lists its name, with no time, so a copy or a folder is not hidden. A file that must stay stays protected, also when the list of saved files cannot be read and after Save as. If the facts of a copy cannot be read, nobody knows which file it came from, so Save refuses every existing file with "The app could not read which file this song came from. So it must not replace a file. Choose a name that is not taken." except a file that a save of this song made since; a free name works. The same goes for an existing file when the system cannot say whether it is the one that must stay. |
| A copy cannot be written | One clear message, once: a crash would now lose unsaved work. Work continues, and the app keeps trying. |

### Bringing songs over

**Only on Windows,** where Songs, Exports and Sounds are [beside the app](#beside-the-app-on-windows). A new release that is unpacked into another folder starts there without songs. So the app brings them over from the folder of another copy of the app. Each such folder is called a home folder here. It is the one that the program is in, or `RibBit` in Documents.

**What comes.** Songs and sounds, byte for byte and with their dates. Nothing in the old folder is changed or deleted.

| From | What the app looks through |
|---|---|
| `RibBit` in Documents, which only our app makes | Everything, except Exports. |
| The folder of a program, which can also be the desktop or the top of a USB stick | Songs and Sounds with everything inside, and those other folders where the app noted that a song or a sound was saved. Nothing else, so other people's files stay out and it does not take long. A noted folder that somebody has deleted is no error. One that nobody can open, or whose drive is out, is told. |

Links to folders are followed, but not back to a folder around them, and each folder is looked through once. A link to a drive that is out counts as a folder that cannot be read. In a noted folder outside Songs and Sounds it counts only if its name ends like the one of a song or a sound. One that leads to something deleted counts as nothing, but in the new folder its name is taken, and a song with that name gets the next one. A drive can also be out for a moment only, so the app looks once more before it takes anything behind a link for deleted. **Known limit:** if a drive goes out, comes back and goes out again during one look, the app can say that everything is here although a song behind such a link is not. Every later start looks again and offers it. If the link is in the new folder, a song behind it can come a second time.

Somebody can also unpack the program straight into `RibBit` in Documents. Then both folders are the same one, and nothing is copied. The app asks the system about that, because one folder can have several names. If the system cannot tell, nothing is copied. The app says that it could not look there, and tries again at the next start.

**Which folder.** All home folders of this user stand in one row. The one where something was saved last comes first. To bring songs into a folder counts as saving there, and so does an answer No, or to delete a song in the app. Somebody can also have copied songs into a folder by hand and only played them. Then it gets its turn when the app starts there for the first time and finds songs. Later starts do not count, so somebody can look into an old copy of the app. A start in Documents never counts. They come last if nobody has worked there since the app began to write this down. The app is done with a folder when nothing in it is missing here, or after a No. Only then does it look into the next one, at once and also at later starts. A folder that was moved or whose stick has another letter is known by its [mark](#remembered-places), as soon as the app was started there. If the new copy of the app runs from the same stick, it finds the folder under the new letter by itself.

| A folder in the row | What happens |
|---|---|
| Its drive is out | The app says at each start that it cannot be read, until it can or somebody answers **Leave them there**. It does not look into older ones before that. |
| The app was started there, but nobody has saved, brought or deleted a song or said No | Its songs come only after a question. If its drive is out, nobody has to wait for it. The app goes on as if the folder were deleted without spare copies. |
| It was deleted, and there are [spare copies](#spare-copies) | The app offers those first. Then it goes on with the next folder. |
| It was deleted without any, or another folder is in its place, such as one on another stick with the same letter | The app goes on with the next one, but from there nothing comes without asking. For a copy of the app without songs, the question says that songs that were deleted in the folder that is gone may be among them. |

**Without asking or not.** The app asks "Bring over 2 songs?" and says from where. The answers are **Bring over**, **Leave them there** and **Later**, which asks again at the next start. It brings them without asking only if an earlier start has begun to bring them and has not finished, or if all of this is true: there is no Songs folder or an empty one, the home folder is beside the app and not in Documents, the program is not on a USB stick, somebody has worked in that folder or it is the one in Documents, no folder with a later turn is gone or away as described above, no earlier start has noted a list of songs here, and nobody has ever said No on this account, neither here nor in one of the releases before. If the note of the last release cannot be read, the app cannot tell, and asks. Empty means no file and no folder in it. `.DS_Store`, `desktop.ini` and `Thumbs.db` do not count, because the system makes them by itself. A folder that cannot be read is not empty.

**What is not here.** The app tells songs apart by their content and not by their names.

- **The same content** does not come twice, whatever its name is here. But two equal files that are found together both come, and stay two. This is also true if one of them cannot be read at first.
- **A file or folder here cannot be read:** a song from there could already be in it. So a song of the same size as that file waits, or every song that is not known if it is a folder or a link to a drive that is out. The app says so and tries again at the next start.
- **The name is taken by another file:** both stay. The one that comes is called "Bus 2" and keeps its date, and the app says so. A name that is too long for the number is cut. On Windows and most Macs, "BUS" is the same name as "Bus". Files that can keep their names come first, and a real "Bus 2" keeps its own, also if it can only come at a later start.
- **Deleted here on purpose:** a song that has come once does not come again, also when somebody copied it here by hand and the app only saw it in both places. **Known limit:** the app does not see at once when somebody deletes a song in Explorer. If they had last worked in another folder that has the same song, a new release brings it from there without a question.
- **The answer No:** the songs do not come and are not offered again. The app says once where they stay, so that a person can go there in the SONG window. From then on it always asks before any song comes, also in every later release and also for songs that are saved later. This is also true if their folder is away at that moment. But then No can also mean that nobody can get them, so the app still offers the same songs from another folder. No is only about what the app has shown. If somebody saves or changes a song in the old folder while the question is open, the app asks about that one next. The same is true of a song that somebody has agreed to and that waits in a closed folder: a No to other songs leaves it out, and the app asks about it again when it can be read. While its drive is out, the folder is the same one if it has the same name in the note, also if that has a fingerprint in it. What nobody could read is not told again, but if it can be read one day, the app asks. If somebody says Yes then and it is closed again before the song has come, the app tells it once more. If the folder had no mark then and has one now, it can be another one, so the app tells and asks again. The next release takes over all of this from the last one, so nobody has to say No twice. If the app cannot note the answer, such as on a full drive, it says so and tries again before it closes. Until that works, the next start knows nothing of the No: it asks again, or it brings the songs if it does not have to ask.
- **Changed in the old folder since then:** the new state comes, too, next to the one that is here.
- **Several releases in a row:** the third one also takes over what the second one knew about the first. So it does not offer old states of songs that were changed or deleted in the second one. It notes this at its first look, also when no song has to come from the second one, some of them cannot be read or nobody answers the question. Until it is noted, the app does not look into the first one, for example because the stick with the second one is out. Otherwise a song that somebody deleted in the second one could come from the first. If somebody says No about the second one while it is out, or while its note cannot be read, nobody knows what was deleted there. Then the app does look into the first one, so that a lost stick does not lock it for ever. But nothing comes from there without a question, and the question says that songs that were deleted in the version between may be among them. There is one more exception: a song that the second one knew, and that could be the one that cannot be read there. If somebody gives that one up, the app asks about the same song from the first one, because it cannot tell whether the second one still had it.

**The note.** The app writes down what has come in `about-this-folder.txt` in the home folder. It lies there and not on the computer, because then it comes along when somebody moves the folder or puts the stick into another computer. Lines are only added to it, and an incomplete one does not count. Two copies of the app can begin it or add to it at the same moment, and no line of either is lost. On Windows only one of them can write at a time, so the other one waits, for up to two seconds. If the note is in use for longer, the line comes with the next one or at the next start. Nothing is reported as complete before all lines are in it. None of its words may change after the first release that writes it.

**What the note does not give away.** Somebody may give the folder to a friend, and most paths have the name of the user in them. So the note names a folder in Documents as `{Documents}/RibBit`, and one anywhere else in the user's folder as `{User}/Downloads/RibBit`, whatever path leads there. A path with `..` in it is made straight before that. Other parts of a path can also tell who somebody is, such as the folder of a cloud that is called like an e-mail address. So a part with an `@` or with the name of the user in it, and the folder of another user beside the own one, is written as a fingerprint in curly brackets. To find the folder again, the app looks in the folder around it for the name that has this fingerprint. The fingerprint is a keyed hash (HMAC-SHA-256). Its key is a second row of random letters, which is only in the app's private folder. Without it, nobody can calculate the name back or try which name fits. If that file is damaged and has no key any more, the app makes a new one. It then finds a folder with an old fingerprint again only by its [mark](#remembered-places), and only while it is the folder where the app looks for songs first. If not, it says that the songs are missing. Next to that are random letters that belong to this account on this computer. The app makes them once and keeps them in its private folder. So it finds the folder again on the same account, also after Documents was moved. On any other account it is another folder, even if the user there has the same name. A folder outside of both that has no fingerprint in its path, such as `D:\RibBit`, has its whole path in the note.

**What the note still gives away:** the names of the songs that were on the list, also after a No, the names of the folders inside the home folder that they are in and of other folders there in which a song was saved, the names of other folders in a whole path, such as that of a company or a stick, and the name of a computer in the network, also if that has the name of the user in it. The name of the user counts whatever its capital letters are, but only the letters without accents: `émile` is not found in the name of a folder if the user is `Émile`.

**In messages** a path has its real names. While the folder around it cannot be listed, the app cannot find the name for a fingerprint. Then it says "a folder in E:\ that cannot be listed". For a folder of another account it says "Documents/RibBit of another user or computer".

**The steps.** The app may be stopped at any moment, and the drive may be full.

1. **Only one copy of the app** on a computer brings songs over at a time.
2. **Note the whole list** of what is to come, with checksums, and from where. What could not be read is on it, too, so that it is not forgotten if that folder goes. Before this, nothing else changes. While that list has no end in the note, the next start goes on with it and with the same folder. It does so without asking if somebody has agreed or did not have to. If nothing could be read, there is only the list, and the app asks as soon as a song can come.
3. **For each file:** write it next to its place under a random name that ends in `.bringing`, so that half a file never counts as a song. Force it onto the disk, read it back and compare it. Give it the date of the original. If the drive refuses that, it has a new one. Then rename it, which fails if the name is taken. Then note its checksum.
4. **Look again** whether anything is missing, because a song may have got another name or may have been saved meanwhile. If everything on the list is here, it ends. The app then asks about what was not on it. A song that gets another name all the time is told after three times.

**The same folder** is the one with the same [mark](#remembered-places), also when it has been moved or its stick has another letter. If it had a mark, a folder without one is another folder. But an old folder can be without a mark from the beginning, because the app changes nothing in it. Then it is the same one if it is in the same place and has at least one of the songs on the list. If none of them could be read, the same place is enough. For the folder in Documents it is always enough, because no other stick can take its place. So the app also asks there if somebody has changed the only song on the list. Elsewhere, it then says that this song cannot be reached, until somebody answers No. The app asks once more if none of them could be read, or if the folder has a mark by now, because another copy of the app can lie in its place. On another account, a folder without a mark is never the same one, unless its whole path is in the note without a fingerprint. If the folder is not there, or another one is in its place, nothing comes. The app says each time what is missing, until the folder is back or somebody answers No. Only then does it look into other folders. The app checks all of this at each look and not only at the start, because somebody can put another stick in at any moment. So no song comes from another stick just because it has the right name, except in the one case that the next paragraph names as a limit.

**Only what somebody was asked about** comes with the Yes, or what was there when no question was needed. Songs count by their content. If somebody saves a song in the old folder while the question is open, or changes one before it has come, the app asks about it as soon as the others are here. The question also tells what the app could not read. This comes with the Yes, too, once it can be read: the file with that name, or whatever is in that folder. If it was the note of the old folder, the folders that only this note names belong to it. What cannot be read only later was not in the question. The app says so, and asks when it can be read. If a folder is closed later, the songs from the list that are in it stay on the list. If the app sees that another folder is in the place when somebody says Yes, nothing comes from it, and the app asks about that one. **Known limit:** without a mark, nobody can tell two sticks from each other that have one equal song. Then a file from the other one comes without a question if it has the name of one that could not be read at first.

If the app stops between the name and the note, the next start finds the file by its name and content. A half file with a random name is deleted only if the original begins with exactly what is in it. So nothing can be lost with it, whoever made it. Otherwise it stays. This is the only addition to [rule 5](#six-rules-that-are-always-true).

What cannot be read comes at a later start, such as a file that is only in the cloud. If somebody has deleted it in the old folder by then, the app says once that it could not be brought over and is not there any more. A song that finds no place does not keep the others back. If a file here, or a link to something deleted, has the name of a folder, the songs from that folder come into "Band 2". Only Songs and Sounds themselves keep their names. If the drive is full, the app stops. Each time it says how many are missing and where they are.

**When it takes long.** The app first reads all songs of a folder to find out which of them are not here, and only then copies them. This also fetches files that are only in the cloud. So the songs of a folder appear together, once the last one of them was read. The app waits for that one and does not bring the others first, because it needs all of them to give each song the right name. Somebody can work meanwhile. If the look takes longer than about a second and there are no songs here yet, the list says "Looking for your songs…" and that they can work meanwhile. It tells this to a screen reader, too.

If somebody closes the app meanwhile, it ends as soon as the file that it is reading was read. If they start it again before that, only one of the two running copies works on the songs. The other one tries again after half a minute. So no song comes twice.

### A recovered song from the old folder

After an update, the app first asks about [recovery copies](#recovery-copies) and then brings songs over. So a recovered song can belong to a file in the old folder. The list shows that folder once somebody saves or opens a song there from this copy of the app. Once that file was brought over, the song belongs to the file here.

**Only the note of this folder decides.** For each file that it brings over, the app notes the old folder, the path below it, the content, and the path here, such as "Lake 2". The last line about the old file as it is now counts, whatever somebody has done with the file here since then. If the old file is deleted, its last line counts. That two songs are equal never counts, not even if there is only one such song.

**When it looks:** after Recover, each time songs have come, and until the first save has succeeded also at each Save, Replace and Try again. The app never uses what it found before. So it also notices what another copy of the app has brought over, and what somebody has done with the file here since then. If the song belongs to another file by then, Replace asks again, with the name of that one.

**Save waits for songs that are still coming, but at most 5 seconds.** Their drive can be slow or not answer at all. Then Save says "Nothing was saved.", with **Try again** and **Other name**. Other name saves at once, while the songs go on coming. An answer that comes later writes nothing.

This changes no file. The old folder stays as it is, the file here has the saved state until somebody replaces it, and the dot and the recovery copy stay. The first Save asks before it replaces the file here, and Save as begins beside it.

| What the app finds | What happens |
|---|---|
| Nothing is noted about the file, for example after **Later**, **Leave them there** or an error | The song keeps its old file. Save asks before it replaces that one, and then says: "Saved Lake.rib, but not in the Songs folder beside the app. It is in …" |
| It was brought over, but the file here was deleted or renamed since then, or another file has its name now, also one that was brought over later from somewhere else | The song has no file any more. Save asks for a name and begins beside the app. |
| In the place of its file, or of a folder around it in the Songs folder, there is a link to something else now | The same. For a song that stays in the old folder, this counts there. Nobody has noted whether there was a link before, so each one counts as new. Capital letters alone make no difference, unless the disk has both names. A link to the folder of the app itself, or to one around it, changes nothing. |
| Something cannot be read just now | That is no answer. Save says "Nothing was saved.", with **Try again** and **Other name**. The dot and the recovery copy stay. |

**A song that could only be read in part** has two files that must stay as they are: the old one and the one that was brought over from it. Save, Save as and Export project file refuse both, also after a crash and a new start. Only the note tells which file came from the old one, and the note can be lost. When the original is outside the app's folder, Save, Save as and Export project file refuse to replace an existing file anywhere inside that folder, including Songs and Exports. A free name works. Once the song has a file of its own, Save goes on in that one.

**A song that somebody opens** in the old folder stays there, even if it was brought over, and each Save says where it went.

**Known limit:** the app does not recognise a copy that somebody has made here by hand. A recovered song then keeps its old file, and Save says so.

### Remembered places

A home folder can be moved, and a USB stick can get another drive letter. So the app remembers places inside its home folder from there, and only others by their whole path.

**The mark.** Each home folder gets some random letters in its `about-this-folder.txt` as soon as the app has to remember something in it. They tell it from another folder that has the same path at another time, such as one on another stick with the same letter.

| What | How it is remembered |
|---|---|
| The folder where Open, Save as or an export was last | In the settings. A folder elsewhere counts only for the copy of the app in which the person chose it, until that copy is moved. So after an update, Open, Save as and the exports begin in the home folder that counts now. They also never begin in the home folder of an old copy, but in the same folder of the own one, or in Songs or Exports if there is no such folder. For Save as, the same is true of a song that was opened from the old one. |
| The song that a recovery copy belongs to | In the notes of the copy, with the mark. The song is where it was if its home folder there still has the mark. If not, it is in the home folder of this program if that has the mark. If neither has it, but another folder is in the old place, the app does not suggest a file, and Save asks for a name. Once the song was brought over, it [belongs to the file here](#a-recovered-song-from-the-old-folder). |
| The home folders where songs and sounds were saved | In a small file in the app's private folder. If that fails, the app tries again until it closes, and once more then. A folder where it fails does not keep the app from noting others. A file that fails goes behind those beside it, so each has its turn. When the app closes, it tries one file after the other, until a try fails after a second or more. The window can stay open for as long as a drive that does not answer needs for that, and nothing says why. One try can ask the drive several things, and each can take that long. A song in a home folder that takes no note any more is not noted, but the app does not begin to use such a folder. The last one comes first when songs are brought over. Opening a song or exporting one does not count, because somebody who looks into an old release has not gone back to it. A start that only makes [spare copies](#spare-copies) does not count either, unless it is the first one for this folder. When the app is started in a folder that was moved, it writes down the new place, and the folder keeps its turn. The file also has every No, because the folder in which somebody said it can be gone one day. If somebody goes back to an old release after a No, nobody can tell whether it still counts for the songs there. Then the next release asks about all of them. |
| Other folders in a home folder where songs were saved | In its `about-this-folder.txt`. |

Songs that are being brought over from a stick with a mark only come from the one with the same mark, whatever its letter is. For a stick without a mark, [other rules](#bringing-songs-over) tell whether it is the same one.

**Known limit:** a save that a crash cut short is put right only in its old place. If the stick has another letter at the next start, the backup and the temporary file stay next to the song until the old letter is back. If another stick has the old letter meanwhile, nothing happens to that one, and the save waits. The note of a save has the number of the drive for this. Some drives have none, and a stick that was copied bit by bit has the same one. So the note also has the mark, if the home folder is not more than five folders above the song, and the home folder of the app gets its mark before the first save in it. The app looks no further up, because each step up costs time on a slow drive. If neither the number nor the mark tells the sticks apart, the app looks for the save on the other stick, finds nothing and drops the note. Then the first stick has the state before the save only as a backup file next to the place of the song, and nobody is told. The recovery copy is offered all the same, unless the other stick has the same new state of the song in the same place. Then the save counts as done. A temporary file that is not there proves nothing, because the wrong stick has none either. So a recovery copy only goes after the app has read the same song under its own name, or after somebody has said so.

**When the app cannot read one of its lists.** In its private folder it notes which home folders were used, which songs were deleted on purpose, and where the [spare copies](#spare-copies) belong. Another program can hold such a file for a moment, so the app tries for two seconds. If it still cannot read it, it says so, with **Try again** and **Later**, and starts all the same. Without the list it brings no songs over, asks about none, and does nothing with the spare copies, because a deleted song could come back. It never writes a new list in place of one that it could not read. The next start looks again. The same is true while it cannot list the copies of the songs about which it still has to ask.

### Spare copies

Own presets for effects have spare copies too, in the folder `Saves of presets` beside `Saves`. They come along when a new release is brought over, as sounds do.

**Only on Windows.** With the songs beside the app, somebody who deletes the folder of an old release deletes them, too. So the app's private folder has the newest state of each song and each own sound once more, with its date.

**What is kept.** The app copies a song or an own sound each time it is saved. At each start it also copies those in its home folder that have no such copy yet, or that have changed, such as the ones that were brought over. It does not do that for an app on a USB stick, because the computer may belong to somebody else. If the app runs under the account of another administrator, it keeps no copies there, changes none and asks about none, because they belong to that person. That also holds if it can write beside itself. Only a [recovery copy](#recovery-copies) of that account is offered there, because it can be the unsaved work of the last start as administrator, and nobody else would hear of it. A song that is not in the home folder has no copy, and neither does an export. If the app cannot write beside itself, new songs go into Documents, but a song that is beside the app stays there when it is saved again, and its copy belongs to that folder. A file that is only in the cloud is not fetched for a copy, and its last copy stays. If such a file has the name of a lost song and is in its place, the same size is enough for the app to take it for that song. Under another name, it also needs the same date.

**In the folder of another copy of the app.** The SONG window goes to [any folder](#folders-and-songs). So it is easy to open an old song, change it and save it, and to delete the old folder some days later. That is why a song that is saved there gets its spare copy, too. This holds for every home folder that the app has noted on this computer, whatever way led to the song. Only the song that was saved gets a copy, and not the others there. A save in a copied folder on a USB stick gets no spare copy if the app in that folder has never started on this computer, and the next copy of the app does not look for the song there. If the folder is gone one day, the question names those that have one: the songs that were saved from here, and those that the older copy of the app has kept. To save there does not count as going back to that folder, so the order in which songs are brought over stays the same. It also keeps its place among the folders with spare copies, and it gives up nothing: the state that was replaced can be the last copy of another song. So a song in the folder in use is still in a later question, and one that somebody has deleted here is still in none. The price is that the app can ask about an old state once an even older folder is gone. If the other folder is a copy of a home folder, it gets a [mark](#remembered-places) of its own at the first save or Delete there, and the next copy of the app looks there last. If the copy cannot be made at once, the app tries again until it closes, and once more then. After that, only a start of the copy of the app in that folder makes up for it.

A file that is damaged does not replace a good copy. If it is damaged right after a save, the good copy stays, and the app tries again until it closes and at the next start. A new copy counts as soon as it is complete, also if the app is stopped before it has its place. A copy that cannot be read just now is not written over either. When the state before has to stay, the app first writes it into `missing` as well. So the last copy keeps its place until the new one is complete. When a save replaces a song with 8 tracks, the [file that the app keeps](#songs-of-version-1) beside it has a copy of its own.

**In this release, the app removes no copy by itself.** A copy goes only if you choose **Delete the copies**, or if you save the song again, because then the copy of the new state takes its place. If you delete a song in RibBit, its copy goes into the folder `missing`. There it stays until somebody deletes it.

| What somebody does in the app | What happens to the copy |
|---|---|
| Save the song again | The copy of the new state takes the place of the one that this save has replaced. If another program has changed the file right after the save, that copy stays too. |
| Delete a song or an own sound | The copy from this home folder goes into `missing`. If other home folders had the same song, their copies stay. The app does not offer those from folders that were used before this one. If the song is in the folder of another copy of the app, the copy from that folder goes into `missing`. This does not count as going back to that folder, and the app can still offer the same song from any other one, because it can be a song that somebody works with here. |
| Rename an own sound | The sound gets a new copy. The one with the old name goes into `missing`. |
| Rename a song | Its copy gets the new name as well, also when several renames wait, and then the new state as after a save. If the song has left the home folder, its copy goes into `missing`. |
| Answer **Delete the copies** | Those that the question has shown go. |

In every other case, too, a copy is only put aside into `missing`, such as when another folder or another drive is in the same place. So a song can be there twice, but none is missing. Only when two copies are equal, and the app has read both a moment before, does one of them go.

**When Save cannot be sure.** Some drives do not say their number, and then another one with the same letter and a copied folder looks the same. So on a drive without a number, or with another one than the app has noted for this folder, Save puts the copy of the state before into `missing`, too. This does not happen for the drive that has the app's private folder. It also does not happen again while the app stays open, because then it knows that it has written the copy itself. So somebody who saves 200 times in an evening has one more copy, and not 200. The same state is not put aside twice.

**Which folder it was.** If the copies cannot be reached when somebody saves or deletes, such as while another copy of the app is at work, the app does it later. It remembers the mark and the drive of the home folder for that. If another one is in its place by then, nothing happens to the copies of that one.

**Room.** All copies that are not put aside may take up 100 MB together: those of this home folder, of older ones, and of those whose drive is out. If there is no room for all new ones, songs come before sounds and the newest ones first, and one that is too large keeps no smaller one away. What has a copy already keeps it, also if the song has grown since then and its new state has no room. There is room again when copies go or are put aside, for example after Delete in the app. Then a song gets its copy at the next save or start. The app says once: "No room for more spare copies". The message comes again only after there was room for such a copy in between. A song that takes up more than 100 MB on its own has no copy, and the app does not say so.

Copies in `missing`, such as those of deleted songs, and those that the app still has to ask about do not count, also not one that somebody has changed there. Nobody can say when they go, and they must not keep a new song from having a copy. So the folder `Spare` can take up more than 100 MB.

**A later release** removes the copies of missing songs after 30 days on which the app was used, and the oldest ones when there is no room. It must count these days from its own first run, and not from the date in the name of the folder. Otherwise copies that nobody has heard about would go at its first start. The code for the removal is there and has its tests, but it is switched off and still goes by the date.

**When the app asks.** At a start, after the questions about recovered songs, it looks into every home folder that it knows on this computer. If at least half of the songs of a folder are gone since the last look, it asks: "Bring back 3 songs and 1 sound?" It does not matter whether the folder is gone, empty or new. What it counts are the copies: a song that has none, such as one that somebody has put there since the last start, counts neither as there nor as gone. The folders Songs and Sounds are counted apart. So one song that is gone out of one or two is enough. Songs of the same folder that were missing already are part of the question, as long as their copies are there. If another running copy of the app is at work with the copies, this one looks again after half a minute. It does the same once if a folder is gone and its copies cannot be put together for the question just now. If that still does not work, it goes on to an older folder, and the question about that one says that songs that somebody has deleted can be among these. So the app can offer a song that somebody has deleted in Explorer. That is better than losing another one. Those that nobody has answered about yet count as gone, too. While the app cannot look for a song and that could change whether it asks, it decides nothing and looks again. If somebody has only given the folder Songs another name, the app does not find the songs there and asks, too. If a folder inside Songs cannot be opened, this can take until it can. To find out which of the lost songs are here, the app reads all songs and sounds in its own home folder, as when songs are brought over. This also fetches those that are only in the cloud. If one cannot be read, the app asks about the lost song anyway.

The app asks about one folder after the other. An answer is only about the songs that the question has shown.

| Answer | What happens |
|---|---|
| **Bring back** | They come into the home folder of this app, or into the one in Documents if the app cannot write beside itself. A song from another folder beside Songs, such as “Gigs”, comes into a folder with that name, and the question names it. This works in the same way as when songs are [brought over](#bringing-songs-over): nothing is replaced, and if a name is taken, the app says which new one the song or sound has and where it is. The copies stay until everything is here. Sounds are in the list at once. If the app stops before that, the next start goes on without asking, also when somebody has deleted the folder again. If some cannot come back, the app names them and why. |
| **Delete the copies** | It has the warning sign and needs two presses, because there may be no other copy. After the first one it says **Really delete?** in the same place, and Return is for Later. That also holds when it happens while another window is in front or this one is minimised. A press that comes too early does not count, as with [every question](#answers). After one that counts, the copies are deleted. If that does not work for all of them, or if one cannot be read, the app says so and asks again later. |
| **Later** | The next start asks again. Until then, these copies stay as they are, also if somebody saves another song with the same name. The app does not ask about any other folder at this start, because the newest one knows best which songs were deleted on purpose. |

**When the app does not ask.** If fewer than half are gone, somebody has probably deleted them in Explorer or Finder. Then their copies are put aside, and nobody has to do anything. The app does not say that they are there. The same is true of the last state of a song if another file has its name now and the app cannot tell where the old one went. While something in the home folder cannot be read or listed, a song that the app does not find does not count as gone, because it can be in there under another name. The app looks again when a song is saved or deleted in it, and at each start. To put one back by hand:

1. Start the app, wait a moment and close it, because it notices at its start what is gone. Then open the folder `Spare` in the app's private folder. On Windows this is `%LOCALAPPDATA%\PatternSequencer\Spare`, and on a Mac `~/Library/Application Support/PatternSequencer/Spare`.
2. Open `missing`, and there the folder with the day on which the app noticed it, such as `2026-12-25`. If there are more on that day, the next one is `2026-12-25 2`. Inside are `Songs` and `Sounds`, and the files have their old names.
3. Copy the file into the folder Songs or Sounds beside the app, and start the app again.

**What counts as deleted.** A song that was deleted in the app is in no later question about its home folder, also not when the drive has another letter by then. If somebody has copied the folder, each of the two counts for itself: the other one still has its song, and if that is gone one day without the app, the app may ask. A song that was deleted in the app or is missing without a question is not offered from an older home folder either. This ends when the song is there again or gets a new copy after a save, or when somebody saves something in a home folder that still has it. If two songs are equal, deleting one of them changes nothing for the other. When somebody deletes a song in the app that is only in the cloud, the app does not know what was in it. Then its copy is put aside, and an older home folder can offer the song once more. A song from another home folder that somebody has changed and saved in this app is not offered in its old state.

**It also does not ask**

- while only the drive is out, or for a folder that is gone from a USB stick, because another stick can have the same letter. If the folder itself is there and its songs are gone, it asks. It also asks if the app itself runs from the same stick, such as after somebody has unpacked a new release there and deleted the old one. The app knows the stick by the number that a drive gets when it is formatted, and notes it in its private folder next to the path. If Windows does not say the number, the app does not ask.
- if somebody has moved the home folder and starts the app there, or has given songs other names in it.
- for songs and sounds that are here.
- for a copy that nobody can read just now. It asks once it can read it, and does not say so before. The questions about other folders do not wait for that.

**Two open copies of the app** ask about the same songs. When one of them has the answer, the other one only says that this is answered.

**Another hard disk in the same place.** A disk with a cable is often no USB stick for the system. If another one has its letter, the app sees that by the number, but the first one can be broken as well as only out. So the app asks about the songs that are not here. The copies of those that are here stay with the first folder, and nothing that somebody does here changes them.

**A copy of a whole home folder** gets a mark of its own at the first start in it, and so it has spare copies of its own. A folder that somebody has moved keeps its mark, but only if the app can see that it is gone from its last place. If the drive has another letter by then, the app looks for the last place under the new one. While nobody can tell, such as when that drive is out, when another drive has its letter or when the drive has no number, the app takes the folder for a copy. If it was moved, nothing is lost: the copies of the first folder stay. As long as a copied folder cannot take its new mark, the app does nothing with the spare copies there, and tries again.

**Known limits**

- If somebody deletes a song in Explorer and then the whole folder, without a start of the app in between, the app cannot tell the two apart and offers that song, too.
- If somebody deletes a song in Explorer and gives its name to another file, the app only notices it at the next start in this folder. Until then the copy of the deleted song stays, but it is not in `missing` yet.
- If another song is saved after the rename on the drive and before the spare copies hear of it, the next start can offer the old state. Nothing is lost.
- While a copy cannot be read, such as one that another program has locked, the app does not ask about it and does not say so. It asks about the other folders. All copies stay.
- If somebody deletes a song in the app while another song of the same size cannot be read, the app cannot tell whether the two are equal. Then it does not note the song as deleted yet, and tries again until it closes. If the home folder goes before that has worked, the app offers the deleted song, too.
- If the app is stopped in the middle of Delete, it can offer the song once more.
- A stick that was copied bit by bit has the same number and the same marks as the first one. The app takes the two for one. So a save on one of them can take the place of the copy of the other one, if the song was the same on both. The same can happen with two sticks without numbers, if somebody exchanges them while the app is open. Delete only puts copies aside, also then.
- A song that is only in the cloud and has the size and the date of a lost one counts as that one with a new name. Then the copy follows that name and stays.
- If somebody deletes a song in the app, and a home folder that was used after this one has the same song, the app still offers it when that folder goes. It can be a newer release, or a copy of this folder. The app cannot tell whether somebody has only tidied up the older folder.
- If somebody deletes songs little by little and always fewer than half, the app never asks. Of nine songs, four can go, then two, then one. The copies of all of them are in `missing`.
- On Windows, a network drive counts as a USB stick here, because another one can have the same letter.
- A computer on which somebody has saved a song from a USB stick keeps its copy. If the folder is gone from that stick, only an app on the same stick asks, and only if the stick has the same letter as then. Otherwise the copy stays, and nobody is asked about it.
- The copies and the paths of the home folders stay on the computer when somebody deletes the app and its folders. Other people with the same account can see them. To remove them, close the app and delete the folder `Spare` in its private folder. To remove only the copies of missing songs, delete what is in `missing`.
- The first start with many songs takes a while to copy them, in the background: about 5 seconds for 500 songs. If somebody closes the app before that, the rest is copied at the next start.

---

# 2. The project file

## Ours: the project file

Everything in this section is **Proposal**, for the first version, apart from three **Decided** points. Chosen: [the endings](#the-file-itself). To avoid samples completely, a song holds only notes and settings and the format has no rules for recordings. And MUTE and SOLO are saved with the song. Also not included: opening iSequence HSQ files, or importing MIDI or audio.

It follows rules R1 to R8 of [later features](later-features.md#4-what-the-first-version-must-leave-room-for). [Room for later features](#room-for-later-features) shows how.

### The file itself

| Property | Value |
|---|---|
| File ending | `.rib` (**Decided**) |
| Content | One JSON object, as UTF-8 text. JSON is plain text that programs and people can both read. A byte order mark at the start is accepted, but never written. |
| Size limit | 128 MB, for reading and for writing. A normal song is far below 1 MB. See [Limits](#limits). |
| Never inside | Undo history, cursor, selection, app settings, file locations, computer or user names. The author's name is there only if typed in. |

**The endings.** Chosen: `.rib` for songs and `.bit` for [sounds](#a-sound-on-its-own). They may still change before the first release that saves songs. So keep both endings and both `format` texts in one place in the code. After that release, `format` stays for ever, and files with an old ending must still open. None of them holds the name of the app, so another name would never hide a song.

**The mark counts, not the ending.** Other programs use these endings as well: one for 3D films writes `.rib` files, and tools for programming chips write `.bit` files, which are binary and often large. Only `format` tells whose file it is.

- **Opening** looks at the beginning first. If it cannot be the start of our JSON object, the file is not ours, and the rest is not read. A file that holds only zeros counts as ours and damaged, because a power cut can leave that.
- **[The SONG window](#folders-and-songs)** shows every file with our ending and reads none of them. Opening one that is not ours gives the usual message.
- **Another program's file is never replaced without a question.** The [rules for saving](#rules) hold for it as for any other file.
- **On a Mac** the app has a file type of its own, with the rank for one app of several (`Alternate`). So it does not become the main app for every `.rib` file.

The reader and writer belong in the part of the code that does not use JUCE. The JSON library must hand over numbers as the text in the file, so that unknown settings are written back unchanged. [yyjson](https://github.com/ibireme/yyjson) 0.13.0 (MIT) can. Older versions have [known security problems](https://github.com/ibireme/yyjson/security/advisories).

### Reading rules for every field

These apply unless a table says otherwise:

- **Missing:** use the default.
- **Outside its range:** use the nearest allowed value.
- **Wrong kind** (text where a number belongs): use the default.
- **Whole-number field with a fraction:** round it first, then check its range. `120.0` counts as whole.
- **Text too long:** cut it to the limit.
- **Same name twice in one object:** the first one counts.
- **Unknown field:** ignore it, except in `settings`, which has [its own rules](#sound-controls).

A field missing from an older file, or an unknown one in a newer file, is normal. Anything else in this list is a **repair**, also in a file of the app's own version, and the app tells the user, as described under [Newer, older and damaged files](#newer-older-and-damaged-files).

### Top level

| Field | Kind | Range | Default | Notes |
|---|---|---|---|---|
| `format` | text | exactly `pattern-song` | none | Missing or different: not our file, so refuse it. |
| `formatVersion` | whole number | 1 or more | none | The version of these rules that the file needs, from 2 to 36. It is 3 only with a pulse of its own width, 4 only with [another wave of its own width](#the-width-of-a-wave-in-a-file), 5 only with Instrument Track Lock Mode on, 6 with automation notes, 7 with another oscillator or a changed Volume for all four, 8 with a drawn wave, 9 with shared effects or a send, 10 with the arpeggiator or an arp note, 11 with a reverb, 12 with a filter, 13 with one of the new arpeggiator speeds, 14 with a send in an automation note, 15 with a compressor, 16 with an EQ, 17 with a slider of an effect in an automation note, 18 with a switch or choice of an effect in a note, 19 with a band of an EQ in a note, 20 with a Pumper in the effects rack or in an automation note, 21 with a Tube drive in FX 1 to FX 8 or in an automation note that changes one there, 22 with an effect on Master, a Maximizer, a Gate, a note that changes one of these, or the `from` of an instrument that uses one of your own sounds or one of **This song**, 23 with a volume, MUTE or SOLO of four tracks together, a Tremolo, an automation note that changes one, or an automation note that changes Pass, Shelf or Bell of an EQ band, and 24 with an effect for four tracks together, an automation note that changes one, or the state of a kept sound in `from` of an instrument, and 25 with an **Amp**, a **Fuzz**, a **Filter** with `gain` other than 0, or a **Tube drive** with `volume` above +12 dB, and 26 with an EQ band whose type older builds do not know, a `slope` other than 12, a `shift` other than 0, or an effect in Master 5 to Master 8, and 27 with a **Shark Bite** (Compressor) whose `mix` is below 100 or whose `sidechain` is not 0, or with a **Lily Echo** (Delay) or **Deep Ocean** (Reverb) in FX 1 to FX 8 whose `goes_to` names another delay or reverb, and 28 with a **Lily Echo** (Delay) whose `duck`, `ping_pong` or `tape` is not at its default or whose `left` or `right` is not a whole number of steps, a **Deep Ocean** (Reverb) whose `duck` is not 0, a **Dolphin Jumper** (Pumper) whose `sidechain` is not 0, whose `bass_only` is present or whose `speed_steps` is not a whole number of steps, a **Milkshake** (Tremolo) whose `speed_steps` is not a whole number of steps, a **Grand Touring** (Amp) whose `sweet_spot` is not 525, an automation note that changes **Ping-pong**, **Duck** or **Tape** of a **Lily Echo** (Delay), **Sidechain** or **Bass only** of a **Dolphin Jumper** (Pumper), **Mix** or **Sidechain** of **Shark Bite** (Compressor), or changes **Left**, **Right** or **Speed** to a part of a step, or changes an **LFO** speed to `0.33_steps` or `0.25_steps`, or a song, instrument or saved sound with an **LFO** whose `lfo_steps` is `0.33_steps` or `0.25_steps`, and 29 with a **Crusher**, an FX 1 to 8 effect on a non-default **Insert** or **Send** or sent to four tracks, a **Hot Toad** (Filter) with `slope` 24, **Wobble**, **Follow** or **Sidechain**, a **Deep Ocean** (Reverb) with `shimmer` not 0 or a note for `shimmer`, `duck` or `freeze`, **The Black** (Gate) with `range` below Full or `sidechain`, a **Grand Touring** (Amp) with `model` one of `acoustic`, `metal`, `bass` or `tiny_radio`, or a note for `sweet_spot`, or an automation note for one of these controls, and 30 with an **EQ** band whose `part` is `middle` or `sides` or whose `threshold` is present, a **Grand Touring** (Amp) with `model` one of `american_clean`, `american_tweed` or `british_chime` or a note for `model`, a **Shark Bite** (Compressor) with `bass_cut` present or `auto_gain` true, or an automation note for any of these controls, and 31 with a **Distortion** or a note that changes one of its controls, an effect other than **Shark Bite** (Compressor) whose row `mix` is below 100 or a note that changes that `mix`, a **Milkshake** (Tremolo) with `steps` true or non-default `pattern_length` or `step_levels` (even when `steps` is off), a **Hot Rod** (Tube drive) with `clean_bass` present or `mode` other than `tube`, a **Grand Touring** (Amp) with `box` other than `standard` or `mic` other than `near_center`, a **16-Bit Master** (Fuzz) with `octave` or `starve` above 0, or an automation note that changes any of these controls or switches `tremolo.steps`. Version 32 requires a **Dolphin Jumper** (Pumper) with `custom_curve`. The [six new effects](#version-33-effects) and their automation require at least version 33. See [versions 34 to 36](#versions-of-the-files) for group effects, pads, and note offsets. [Version 1](#songs-of-version-1) had 8 tracks. Missing or invalid: damaged. |
| `oldestReader` | whole number | 1 to `formatVersion` | `formatVersion` | The oldest version that can still make sense of this file. The writer uses 2 through format 33. For formats 34 to 36, it uses the format number. |
| `savedBy` | text | up to 100 characters | empty | `PatternSequencer` and the version of the app, for information only. The name that people know is not in the file, because it could change. |
| `song` | object | – | none | Missing: damaged. |
| `shape` | object | – | none | How many patterns play together, and how large they are. [See below](#shape). Missing: damaged. |
| `tracks` | list | exactly 16 | all defaults | In order, track 1 first. Extra ones are dropped. |
| `trackGroups` | list | exactly 4 entries | all as in a new song | From the top row of patterns down. Each entry has `volume` from 0 to 100 percent, default 100, `mute` and `solo`, default false, and, from version 24 on, `effects`, a list of up to 8 places for those four tracks together, of the same shape as `effects` below with `place` from 1 to 8 (1 to 4 before version 34). Written only when one of them is not as in a new song. From version 23 on; `effects` from version 24 on. |
| `effects` | list | up to 8 entries | FX 1 holds the usual delay | Each entry has `place` from 1 to 8, `kind` (`delay`, `reverb`, `filter`, `eq`, `compressor`, `pumper`, `tube_drive`, `amp`, `fuzz`, `gate`, `tremolo`, from version 29, `crusher`, from version 31, `distortion`, and the [version 33 kinds](#version-33-effects)), `settings`, and `on` with false for one that is off. From version 29, every entry in FX 1 to FX 8 can have `goes_to`: `"insert"`, `"master"`, `"group.1"` to `"group.4"`, or `"effect.2"` for FX 2. It is written only when the effect stands differently from usual. A Delay or Reverb is on Send unless `goes_to` is `"insert"`; every other effect is on Insert unless it has `goes_to`. A `maximizer` in this list is left out as a repair, because it belongs only on Master and on four tracks. Without the list, FX 1 holds the usual delay. |
| `master` | object | – | all defaults | Its `effects` list holds the effects of Master 1 to Master 8, and its `volume` is the master volume. |
| `instruments` | list | 1 to 99 | one starting sound | |
| `savedSounds` | list | up to 200 | empty | The sounds saved in this song, shown under **SAVED** in **This song**. Written only when it holds something, so a file without it is not damaged. |
| `patterns` | list | up to 1,000 | none | Missing: damaged. There are only 1,000 [numbers](#patterns), so any others are dropped as a repair. |
| `order` | list of lists | 1 to 500 entries | none | One list for each column of the song: the 4 pattern numbers from the top row down, with `null` for an empty slot. Anything else in a slot leaves it empty, as a repair. A column without any pattern is dropped as a repair. Missing, or empty after that: damaged. More than 500: refused. |

Apart from the one for `savedSounds`, these limits are those of the [feature spec](feature-spec.md#2-ours-patterns-and-songs), and they are the same in the app and in the file. A later version that allows more must raise `oldestReader`, because this one would drop the added patterns or refuse the song.

### `shape`

| Field | Kind | In this version |
|---|---|---|
| `rows` | whole number | 4 |
| `tracksInPattern` | whole number | 4 |
| `steps` | whole number | 32 |

The numbers stand in the file so that a later version can have others. This version opens only songs with these. Another shape is refused, and nothing is repaired or cut off: "This song has 8 rows of 4 tracks with 32 steps. …" A shape that is missing or makes no sense means damaged.

In format 35, `song.padAssignments` lists instrument numbers in pad order. Repeats are valid. Missing or invalid entries keep the matching instrument number. Extra entries are ignored. Wrong lengths and invalid entries count as repairs.

### `song`, `tracks` and `master`

| Field | Kind | Range | Default |
|---|---|---|---|
| `song.title` | text | up to 100 characters | `New song` |
| `song.author` | text | up to 100 characters | empty |
| `song.comment` | text | up to 1,000 characters, line breaks allowed | empty |
| `song.tempo` | whole number | 40 to 280 BPM | 120 |
| `song.shuffle` | whole number | 0 to 100 percent | 0 |
| `song.instrumentTrackLock` | true or false | – | false |
| `song.padAssignments` | list | 16 whole numbers from 1 to 99 | 1 through 16 in order |
| `tracks[].volume` | whole number | 0 to 100 percent | 60 |
| `tracks[].mute` | true or false | – | false |
| `tracks[].solo` | true or false | – | false |
| `tracks[].sends` | list of 8 whole numbers | 0 to 100 percent | all 0 |
| `master.volume` | whole number | 0 to 100 percent | 100 |
| `master.effects` | list | up to 8 entries | empty | Each entry has `place` from 1 to 8, `kind`, `settings`, and `on` with false for one that is off. It can have `maximizer`, which the rack cannot; `crusher` is another kind from version 29, `distortion` from version 31, and the [six new kinds](#version-33-effects) from version 33. It has no `goes_to`. The whole song goes through Master 1 to Master 8 in that order, before the master volume and the limiter. Written only when one of the eight places holds something. From version 22 to 25 only places 1 to 4 exist; places 5 to 8 need version 26. |
| `trackGroups[]` | object | as above | all as in a new song | One object for each row of patterns, in the order Tracks 1-4, 5-8, 9-12 and 13-16. The four tracks go through their strip's `effects` together after the effects on Insert in FX 1 to FX 8 and before their common fader, then to Master. `crusher` is a kind in these effects from version 29, `distortion` from version 31, and the [six new kinds](#version-33-effects) from version 33. |

- **Shuffle** 100 makes even steps half a step late, as measured in [How shuffle moves notes](feature-spec.md#how-shuffle-moves-notes). **Instrument Track Lock Mode** is written only when true. `S` in that formula is `shuffle` ÷ 100.
- **Volume** is how much of the signal gets through: 100 is all of it and 50 is half. It is not a fader position, so a fader can be drawn differently later without changing any song.
- **Sends** are the eight amounts from a track to the eight shared effects, in the order FX 1 to FX 8. They stand after the volume, MUTE and SOLO of the track. They are written only when at least one is not 0.
- **Shared effects:** Version 9 adds the shared effects. `sends` of a track is a list of eight whole numbers from 0 to 100. `effects` names the places that hold something, each with `place` from 1 to 8, `kind`, `settings`, and `on` with false for one that is off. Without the list, FX 1 holds the usual delay. Version 22 adds `master.effects`, a list of the same shape with `place` from 1 to 4, and the `maximizer` kind only there and, from version 24, in the `effects` of `trackGroups`. Version 26 adds places 5 to 8. The effects of Master work from place 1 to place 8, after FX 1 to FX 8 and before the master volume and the limiter. From version 23, `tremolo` is another kind in both lists. Its settings are `sync`, true or false, default true; `speed_steps`, a step length from ¼ to 16 steps, default 2; `speed_hz` from 0.5 to 20 Hz in tenths, default 5.0; and `depth`, `shape` and `stereo` from 0 to 100 percent, default 60, 0 and 30. From version 31, `steps` is true or false, default false and written only when true; `pattern_length` is 4, 8, 12 or 16, default 16 and written only when not 16; and `step_levels` is a list of 16 whole numbers from 0 to 100, default `[100, 0, 100, 50, 100, 0, 75, 100, 100, 0, 100, 50, 75, 100, 0, 50]` and written only when it differs. When `steps` is on, the Tremolo plays the first `pattern_length` levels as a 16-step rhythm instead of its wave: 0 dips by full `depth`, 100 stays at full volume, `shape` sets each step change, and `speed_steps` or `speed_hz` sets the length of one step. `pattern_length` and `step_levels` are kept even when `steps` is off, and a preset keeps all three. Only `tremolo.steps` can go into an automation note; `pattern_length` and `step_levels` cannot. From version 25, `amp` and `fuzz` are other kinds in both lists and in `master.effects` and the `effects` of `trackGroups`. From version 24, each entry of `trackGroups` can hold `effects`, with `place` from 1 to 4 or, since version 34, 1 to 8 and the same kinds including `maximizer`. From version 29, `crusher` is another kind in FX 1 to FX 8, `master.effects` and the `effects` of `trackGroups`. From version 31, `distortion` is another kind in FX 1 to FX 8, `master.effects` and the `effects` of `trackGroups`, and each effect with a row `mix` has `mix` from 0 to 100 percent, default 100 and written only when not 100. The kinds with a row `mix` are **Hot Toad** (Filter), **Voodoo FX 3000** (EQ), **Hot Rod** (Tube drive), **Dolphin Jumper** (Pumper), **The Black** (Gate), **Milkshake** (Tremolo), **Grand Touring** (Amp), **16-Bit Master** (Fuzz), **8-Bit Hero** (Crusher) and **The Wizard** (Distortion); **Shark Bite** (Compressor) has its own `mix` from version 27. Row `mix` blends dry and wet with matched latency: the dry side waits for an effect that is a few samples late, so 0% is the dry sound, 100% is the full effect and 50% is half of each in time. On four-track strips and Master, the app shows it as the row **Mix** box. In FX 1 to FX 8 the routing box and the track amounts or Insert share remain. A preset of those kinds does not include `mix` and leaves the current row `mix` when chosen, except **Shark Bite** (Compressor), whose preset keeps its `mix`. Moving an effect between four-track strips and Master keeps its `mix`; moving it into FX 1 to FX 8 resets it to 100. Every effect in FX 1 to FX 8 stands on **Insert** or **Send**, and has `goes_to` only when it stands differently from usual. A **Lily Echo** (Delay) and **Deep Ocean** (Reverb) stand on Send unless `goes_to` is `"insert"`. Every other effect stands on Insert unless it has `goes_to`. On Send, `goes_to` names `"master"`, `"group.1"` to `"group.4"` for four tracks, or `"effect.2"` for another effect on Send. A Delay or Reverb on Send to Master has no `goes_to`; another effect on Send always has it, including `"master"`. Only FX 1 to FX 8 have `goes_to`, and a `goes_to` in another rack is left out as a repair. The destination of another effect must be on Send. A circle is refused. A goal name this app does not know is kept as a newer part and plays to Master; a circle, a goal to an effect that is not on Send, or a goal that names itself is left out as a repair, and the effect plays to Master. The goal moves with its effect within FX 1 to FX 8 and returns to Master when it leaves or is taken out; a preset has no `goes_to`. On Insert, the effects work one after another in place order for each track. A Delay or Reverb on Insert keeps its echoes or reverb for each track. On Send, the tracks stay whole and copies go through the effect. What comes out goes to Master, to four tracks through their effects, fader and MUTE, or into another effect on Send. All of what comes into another effect on Send goes through it. Copies into effects on Send are taken after the track fader, MUTE and SOLO, after the effects on Insert, and after the four-track fader, MUTE and SOLO, but before the four-track effects. A Send routed to four tracks is added to them before their effects, so it goes through their effects, fader and MUTE once. A track, four-track strip's `effects` work after the effects on Insert and before its common fader, then to Master. The metronome goes through none of these effects.
- **Step lengths:** `left`, `right` and `speed_steps` are written as a number of steps. They are one of ¼, ⅓, ½, ⅔, ¾, 1, 1⅓, 1½, 2, 2⅔, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 or 16 steps. The fractions are exact twelfths of a step and are written as decimals, such as 0.3333333333333333, 0.6666666666666666, 0.75, 1.3333333333333333, 1.5 or 2.6666666666666665. A whole number of steps has no decimal. A number that is not one of these values is changed to the nearest one, as a repair. From version 28 these may be parts of a step; with shuffle, the parts share the time of a step. From version 29, `speed_steps` of a Filter may also be 32, 64 or 128 steps.
- **Delay settings** (version 9; whole steps only before version 28): `left` and `right` are step lengths from ¼ to 16 steps, default 2 and 3; `repeats` is 0 to 90 percent, default 30; `high_cut` is 200 to 20000 Hz, default 4000; `volume` is 0 to 100 percent, default 70. From version 28, `duck` is 0 to 100 percent, default 0 and written only above 0; the echoes step back while sound plays into the delay and come back in the gaps. `ping_pong` is true or false, default false and written only when true; each echo jumps to the other side, the first on the left after `left`, the next on the right after `right`, and so on. `tape` is 0 to 100 percent, default 0 and written only above 0; the echoes wobble and get rounder with each echo.
- **Reverb settings** (version 11; `duck` from version 28, `shimmer` from version 29): `length_ms` is 200 to 5000, default 1800; `gap_sync` is true or false, default false; `gap_ms` is 0 to 250, default 10; `gap_steps` is 0.1 to 2.0 steps in tenths, default 0.5; `low_cut` is 20 to 1000 Hz, default 200; `high_cut` is 200 to 20000 Hz, default 6300; `volume` is 0 to 100 percent, default 70. From version 28, `duck` is 0 to 100 percent, default 0 and written only above 0; the reverb gets quieter while sound plays into it and comes up in the gaps. From version 29, `shimmer` is 0 to 100 percent, default 0 and written only above 0; a share of the reverb comes back an octave higher again and again. A note can change `shimmer` and `duck` too, both from version 29. The reverb has no `freeze` field in a song: Freeze is off whenever a song opens and a hand press is live only. An automation note can hold `"effect.N.reverb.freeze": "on"` or `"off"`, which is version 29 and switches it on the step. A preset includes `duck` and `shimmer` and has no Freeze.
- **Filter settings** (version 12; `gain` from version 25; `slope`, `wobble`, `shape`, `sync`, `speed_steps`, `speed_hz`, `follow` and `sidechain` from version 29): `type` is `low`, `band` or `high`, default `low`; `cutoff` is 20 to 18000 Hz, default 1000; `resonance` is 0 to 100 percent, default 20; `gain` is 0.0 to 24.0 dB in half decibels, default 0.0, though a new Filter in the app starts at +2.5 dB. From version 29, `slope` is 12 or 24 dB per octave, default 12 and written only when 24; `wobble` is -100 to 100 percent, default 0, and `shape` is `sine`, `ramp`, `square` or `random`, default `sine`; `sync` is true or false, default true; `speed_steps` is a step length from ¼ to 128 steps, default 4; `speed_hz` is 0.05 to 20 Hz in hundredths, default 5.0; `follow` is -100 to 100 percent, default 0; and `sidechain` is a whole number from 0 to 16, default 0 for Off, written only when not 0. Each new field is written only when it is not at its default. A preset leaves `sidechain` as it is and includes the other settings. From version 31, `mix` is 0 to 100 percent, default 100, written only when not 100, and blends dry and wet with matched latency. A track's `sends` amount at a filter is how much of the track goes through it.
- **EQ settings** (version 16; every type, `slope` and `shift` from version 26): `bands` is a list of five objects, each with `type` (`off`, `bell`, `low_pass`, `high_pass`, `band_pass`, `low_shelf` or `high_shelf`, default `bell`), `frequency` from 20 to 20000 Hz, `gain` from -18 to +18 dB in half decibels, default 0, `q` from 0.3 to 10.0, default 1.0, `slope` of 12, 24, 36 or 48, default 12, and `shift` from -100 to 100, default 0. Every band can have every type. In an older file and in an automation note, `shelf` on the first band means `low_shelf`, `pass` on the first band means `high_pass`, `shelf` on the last band means `high_shelf`, and `pass` on the last band means `low_pass`; the writer still uses those old words on the first and last bands for these four types, so older builds open a song with only them as before. The first band defaults to Low shelf at 80 Hz and Q 0.7, and the last to High shelf at 10000 Hz and Q 0.7. `slope` is written only when not 12 and `shift` only when not 0. From version 30, `part` is `stereo`, `middle` or `sides`, default `stereo` and written only when not `stereo`; each band can shape both sides, only the centre or only the stereo width. `threshold` is a whole number from -60 to 0 dB, default Off and written only when present; the band rests at 0 dB and moves toward its `gain` only while its tones are louder than `threshold`. `threshold` counts only for a **Bell**, **Low shelf** or **High shelf**. A Band pass uses `slope` on each side; a band that is `off` keeps its settings and changes nothing. From version 31, `mix` is 0 to 100 percent, default 100, written only when not 100, and blends dry and wet with matched latency.
- **Compressor settings** (version 15; `mix` and `sidechain` from version 27): `threshold` is -36 to 0 dB, default -9; `ratio` is 1.0 to 20.0, default 4.0; `attack_ms` is 1 to 100, default 10; `release_ms` is 20 to 2000, default 150; `gain` is 0.0 to 24.0 dB in half decibels, default 0.0; `mix` is 0 to 100 percent, default 100; `sidechain` is a whole number from 0 to 16, default 0 for Off, or the number of the track from **Track 1** to **Track 16**. `mix` is written only when it is not 100 and `sidechain` only when it is not 0; a preset has no `goes_to` either. From version 28, an automation note can change `mix` and `sidechain` too: `mix` slides with Glide, and `sidechain` changes on the step. From version 30, `bass_cut` is a whole number from 30 to 500 Hz, default Off and written only when present; it filters lows out of what the compressor listens to while leaving the audio untouched. `auto_gain` is true or false, default false and written only when true; it adds fixed makeup gain from `threshold` and `ratio` before `mix`, while manual `gain` stays active as trim on top. A preset of **Shark Bite** (Compressor) keeps `mix`, `bass_cut` and `auto_gain` and has no `sidechain`. From version 30, automation notes can change `bass_cut` and `auto_gain` too: `bass_cut` glides in octaves and `auto_gain` switches on the step.
- **Dolphin Jumper** (Pumper) stores an own curve in `settings.custom_curve` from version 32. The list holds two to eight objects in order of increasing `x`. Both coordinates are whole percentages from 0 to 100. `x` measures time through the cycle. At `y` 0 the full **Depth** applies. At 100 the sound passes unchanged. Slider mode omits the field. Songs and `.pedal` presets use the same list. Automation notes cannot contain it.
- **Pumper settings** (version 20; `speed_steps` parts of a step, `sidechain` and `bass_only` from version 28): `sync` is true or false, default true; `speed_steps` is a step length from ¼ to 16 steps, default 4; `speed_hz` is 0.5 to 10 Hz in tenths, default 2.0; `depth` is 0 to 100 percent, default 70; `attack` is 0 to 50 percent, default 2; `hold` is 0 to 50 percent, default 0; `release` is 0 to 100 percent, default 60; `shape` is 0 to 100 percent, default 50; `shift` is -50 to 50 percent, default 0. From version 28, `sidechain` is a whole number from 0 to 16, default 0 for Off, or the track whose notes start the dips, written only when not 0; `bass_only` is a whole number from 60 to 500 Hz, default Off, written only when on. A preset leaves `sidechain` as it is and includes `bass_only`. A Pumper works only while the song plays, and after Stop it lets go within 0.15 s. With a Sidechain, each note of that track starts one dip, also while the track is muted and while the song stands still. With Bass only, only the tones below the frequency go down in each dip. From version 31, `mix` is 0 to 100 percent, default 100, written only when not 100, and blends dry and wet with matched latency.
- **Tube drive settings** (version 21; `volume` above +12 dB from version 25; `clean_bass` and `mode` from version 31): `drive` is 0 to 100 percent, default 40; `tone` is 0 to 100 percent, default 50; `volume` is -12 to +24 dB in half decibels, default 0.0. From version 31, `clean_bass` is a whole number from 60 to 500 Hz, default Off and written only when present; the tones below it go past the dirt clean through a phase-aligned 24 dB per octave split, and the slider shows Off or 60 to 500 Hz. `mode` is `tube`, `tape` or `transistor`, default `tube` and written only when not `tube`; Tube is the cold-biased two-stage tube sound, Tape is smooth magnetic saturation with warm low-mid body and gentle high-frequency softening, and Transistor is a tighter symmetric clipper with low thinning and midrange bite. A preset keeps `clean_bass` and `mode`. `mix` from version 31 is 0 to 100 percent, default 100, written only when not 100, and blends dry and wet with matched latency.
- **Amp settings** (version 25; `sweet_spot` from version 28; `model` from version 29): `gain`, `bass`, `mid` and `treble` are 0 to 100 percent, default 50; `volume` is -12 to +24 dB in half decibels, default 0.0. `sweet_spot` is 150 to 4000 Hz, default 525, written only when not 525; it is the middle of the tones that **Mid** changes, and **Mid** at 50% changes nothing. The app has a **Sweet spot** slider, and an automation note for it needs version 29. From version 29, `model` is `acoustic`, `metal`, `bass` or `tiny_radio`; `british_crunch` is the default and is omitted. From version 30, `model` may also be `american_clean`, `american_tweed` or `british_chime`. The app shows the model on its screen and has a picker with all eight models. Its first eight presets, one for each model, are **Crunch**, **Acoustic**, **American clean**, **Tweed**, **Chime**, **Metal**, **Deep bass** and **Tiny radio**. In **Acoustic**, **Gain** stays clean and evens out loud and quiet notes. The first four non-default models need version 29; `american_clean`, `american_tweed` and `british_chime` need version 30. From version 30, an automation note can change `model`, and the choice changes on the step. From version 31, `box` is `standard`, `small`, `open`, `wall` or `direct`, default `standard` and written only when not `standard`; `standard` is the cabinet of the chosen model, `direct` bypasses cabinet shaping, and the other three swap in speaker cabinet voicings. `mic` is `near_center`, `near_rim`, `far_center` or `far_rim`, default `near_center` and written only when not `near_center`; Near center bypasses microphone shaping. Both are zero-latency, minimum-phase tone shapers: even Far positions add no delay, so Mix and parallel Send stay phase-aligned. A preset keeps `box` and `mic`. `mix` from version 31 is 0 to 100 percent, default 100, written only when not 100, and blends dry and wet with matched latency.
- **Fuzz settings** (version 25; `octave` and `starve` from version 31): `drive` is 0 to 100 percent, default 60; `fuzz` is 0 to 100 percent, default 0; `tone` is 0 to 100 percent, default 50; `volume` is -12 to +24 dB in half decibels, default 0.0. From version 31, `octave` and `starve` are 0 to 100 percent, default 0 and each written only above 0. `octave` blends an upper-octave fuzz shimmer into the first stage, and `starve` adds a fixed dying-battery bias gap that chokes and sputters decaying notes. A preset keeps both. `mix` from version 31 is 0 to 100 percent, default 100, written only when not 100, and blends dry and wet with matched latency.
- **Crusher settings** (version 29): `bits` is a whole number from 1 to 16, default 4; `rate_hz` is a whole number from 1000 to 48000, default 8000; the app's sliders go through a fixed list of rates and a value between two of them is heard and shown as the nearest; `jitter` is 0 to 100 percent, default 0; `tone` is 0 to 100 percent, default 70; `clean_bass` is a whole number from 60 to 500 Hz, default Off and written only when on; `volume` is -12 to +24 dB in half decibels, default 0.0. Its only preset is **Usual** for now. From version 31, `mix` is 0 to 100 percent, default 100, written only when not 100, and blends dry and wet with matched latency.
- **Gate settings** (version 22; `range` and `sidechain` from version 29): `threshold` is -60 to 0 dB, default -18; `attack_ms` is 1 to 100, default 1; `hold_ms` is 10 to 1000, default 20; `release_ms` is 10 to 2000, default 50. From version 29, `range` is a whole number from 1 to 60 dB, or 61 for Full, default 61 and written only when not Full; the UI shows `-1` to `-60 dB`, or Full. `sidechain` is a whole number from 0 to 16, default 0 for Off, written only when not 0. A preset keeps `range` and never changes `sidechain`. From version 31, `mix` is 0 to 100 percent, default 100, written only when not 100, and blends dry and wet with matched latency.
- **Distortion settings** (version 31): `gain` is 0 to 100 percent, default 60; `bass` is 0 to 100 percent, default 50; `treble` is 0 to 100 percent, default 50; `scoop` is -100 to 100 percent, default 0; `sweet_spot` is 150 to 4000 Hz, default 525; `volume` is -12 to +24 dB in half decibels, default 0.0; `magic` is 0 to 100 percent, default 0; `ball` is `roll` or `shoot`, default `roll`; `sync` is true or false, default true; `speed_steps` is a step length from ¼ to 16 steps, default 4; and `speed_hz` is 0.1 to 20.0 Hz in tenths, default 1.0. The writer writes the settings even at their defaults, except `on` only when false and `mix` only when not 100. `mix` is 0 to 100 percent, default 100, and blends dry and wet with matched latency. The effect kind is `distortion`, the pedal is **The Wizard** (672 units wide), and its first seven presets are **Crunch**, **Scooped wall**, **Mid bite**, **Clean phaser**, **Talking dirt**, **Pinball lead** and **Wild wizard**. At Gain 0% with Magic above 0% it is a clean phaser; `ball` chooses an even roll or a deterministic pinball bounce restarted on each grid note.
- **Maximizer settings** (version 22; in `master.effects` or, from version 24, in the `effects` of a four-track strip, never in FX 1 to FX 8): `loudness` is 0 to +24 dB in half decibels, default 6.0; `ceiling` is -12 to -1 dB in half decibels, default -1.0; `release_ms` is 10 to 1000, default 150. Each Maximizer in a place on Master or in a four-track strip makes the whole song's playback 3 ms late, including keys played by hand; an exported file is not late.

The [mixer](feature-spec.md#2-ours-tracks-instruments-and-mixing) has a limiter that is always on, so nothing is saved for it. It also says which tracks are heard: mute wins over solo.

#### Version 33 effects

Test 73 adds six values of `kind` in `effects`, `trackGroups[].effects`, and `master.effects`. A song needs at least version 33 if it contains any of these effects or an automation note for one. A preset for one of these effects also needs version 33. Other files keep the lowest version their contents need. Own sounds still go up to version 8.

| Kind | Fields in `settings` |
|---|---|
| `ring_mod` | `frequency_hz` (10 to 4,000), `transpose` (−24 to +24 semitones), `wave`, `direction` (`both`, `up`, or `down`), `wobble`, `follow_notes`, speed, and `mix` |
| `chorus` | Speed, `depth`, `voices` (1 to 8), `stereo`, optional `clean_bass` (60 to 500 Hz), `warm`, and `mix` |
| `tiny_speaker` | `speaker` (`phone`, `pocket_radio`, `toy`, `old_tv`, or `megaphone`), `size`, `dirt`, `battery`, `noise`, `volume` (−24 to +12 dB), and optional `mix` |
| `stutter` | `length`, `every`, `chance`, `pitch` (−12 to +12 semitones), `fade` (−100 to +100%), `slow_down`, `reverse`, `chop`, and optional `mix` |
| `flanger` | Speed, `depth`, `delay_ms` (0.2 to 10), `feedback` (−95 to +95%), `stereo`, `through_zero`, and `mix` |
| `vinyl` | `year` (1920 to 1990), `wear`, `crackle`, `warp`, `noise`, `mix`, and `stop` |

Speed uses `sync`, `speed_hz`, and `speed_steps`. All three pedals store both speeds. Free speed starts at 0.05 Hz and goes up to 20 Hz for Ring mod or 10 Hz for Chorus and Flanger. The step choices extend the usual ¼ to 16 steps with 32 for all three and 64 for Flanger.

Stutter stores zero-based indices. The `length` choices are 1/16, ⅛, ¼, ⅓, ½, ⅔, ¾, 1, 1½, 2, and 4 steps. The `every` choices are off, 2, 4, 8, 16, 32, and 64 steps. Live `hold` stays out of settings.

The separate row `mix` for Tiny speaker and Stutter defaults to 100% and is omitted at that value. The other four store their pedal `mix` directly. The strip or Master box uses that same value.

### `instruments[]`

| Field | Kind | Range | Default | Notes |
|---|---|---|---|---|
| `number` | whole number | 1 to 99 | none | The number that the notes refer to. It never changes, even if another instrument is removed. Missing, invalid or used twice: drop the later entry. |
| `colour` | text | as in [`patterns[]`](#patterns) | none | A colour that somebody chose for this number. It stays when another sound is loaded, and a sound on its own does not have it. The app shows it on the number and the borders of its notes. |
| `from` | object | `place` is `own` or `song`, `name` up to 40 characters, and `state` up to 64 characters | none | Which kept sound the instrument uses. `own` is one of your own sounds, named without its folder, and `song` is one in **This song**. An empty object means that nobody has said. Without the field, it uses none. From version 24 on, `state` notes the state of that kept sound: it is there only when the instrument has other settings than the kept sound had when somebody chose it or saved into it, or when several own sounds have that name and nobody knows which one is meant (`several`). It is the length and FNV-1a sum (64 bits) of one line for each setting that is not what a file without it means, such as `49-6743ab90e49a4be3`, or `several`. Programs can only compare it. Without it, the instrument itself has the settings of that state, or nobody knows it. Written only when an instrument uses one of them. From version 22 on; `state` from version 24 on. |
| `name` | text | up to 40 characters | `Instrument` and its number | |
| `drum` | true or false | – | false | Marks a drum sound. It changes nothing you hear. The [transpose toggle](feature-spec.md#toggles-and-edit-buttons) uses it. |
| `synthVersion` | whole number | 1 to 999,999 | 1 | Which version of the synth's rules the sound was made with. Now 1. See [below](#sound-controls). |
| `settings` | object | see below | all defaults | One entry for each synth control, including the instrument's own volume, pan and glide time. |

- **The full sound is always written,** even if it came unchanged from a preset, and drums are no exception. A preset can then be improved or removed without changing anyone's song.
- **A gap in the numbers** is filled with an instrument that has the starting sound. This is a repair, because the app never leaves a gap.
- **A song from test 60 or older has no `from`.** When it opens, RibBit looks for a sound of your own with the instrument's name and settings, or one in **This song**. Save asks before it writes over one of your own sounds, or puts the sound into **This song** under a free name. A song saved with this version keeps the instrument's sound in `from`, so Save writes to it without asking when RibBit is sure. From version 24, `state` tells whether the instrument has changed since it chose or saved that sound; Save asks about a sound only when it has really changed.

### Sound controls

The controls, their ranges and their defaults belong to the [synth proposal](synth-proposal.md). The file uses the ids it gives in `code`, such as `waveform` and `glide_time`, and its [ids of the choices](synth-proposal.md#ids-of-the-choices). New controls need no change to the format, as long as every control has these things in one table in the code:

| Property | Meaning |
|---|---|
| Id | A fixed name, such as `cutoff` or `filter_type`: small letters, digits, `_` and `.`, up to 64 characters. It is never renamed and never reused for something else. The name on screen can change freely. |
| Kind | A number, or one choice from a list. Later also a list of values. |
| Range | For a number: limits in real units such as Hz, milliseconds, percent or steps, **not** the position of a knob. |
| Choices | For a choice: a list, where each entry has a fixed id and a name for the screen. The file holds the **id**, as text: `"saw"`, never its place in the list. The rules for a control's id apply here too. |
| Starting value | Used when someone makes a new instrument. |
| Value when missing | Used when a file does not have this control. It must leave the sound as it was before the control existed. Often it equals the starting value. |

- **Choices that look like numbers** are still ids: `"4_steps"` for `lfo_steps`, `"3_per_step"` for `roll`, and `"all_at_once"` for `arpeggio_speed`. So is on and off: `"on"` for `lfo_sync` or `arpeggio`. The `lfo_steps` choices `0.33_steps` and `0.25_steps` need sound format version 8, or song version 28 in a song.
- **`sound_volume`** is the **Volume** of all four oscillators, from 0 to 2, default 1. **`wave_start`** is where in its cycle a wave begins, from 0 to 100%, default 0; it has no control on the panel. A file has them only when they are not at the default.
- **Arpeggiator:** `arpeggio` (`off`, `on`), `arpeggio_1` to `arpeggio_5` (a whole number from -24 to 24, or `off`), and `arpeggio_speed`. They stand with the first oscillator and count for all. `arpeggio_1` is the note itself now: it is always 0 in a new file and has no control in the panel. Only an older file can have something else there, and RibBit then makes it 0 and says that sounds may differ. `arpeggio_2` to `arpeggio_5` are **Pitch 1** to **Pitch 4** on the screen, and all four start at `off`. `arpeggio_speed` has 21 choices: the seven old ids `1_per_step` (1/16), `2_per_step` (1/32), `3_per_step` (1/48), `4_per_step` (1/64), `6_per_step` (1/96), `8_per_step` (1/128) and `all_at_once` (All at once), and the later choices `1_per_16_steps` (1/1), `1_per_8_steps` (1/2), `1_per_6_steps` (3/8), `1_per_4_steps` (1/4), `1_per_3_steps` (3/16), `3_per_8_steps` (1/6), `1_per_2_steps` (1/8), `2_per_3_steps` (3/32), `3_per_4_steps` (1/12), `5_per_4_steps` (1/20), `4_per_3_steps` (3/64), `3_per_2_steps` (1/24), `5_per_2_steps` (1/40) and `5_per_step` (1/80). A new instrument starts at 1/16 (`1_per_step`) and writes its speed into the file. A file that does not say the speed means 1/64 (`4_per_step`) wherever the arpeggiator can be heard, as before. If any setting of the arpeggiator differs from what a file without it means, all seven are in the file.
- **Oscillators 2 to 4:** `settings` can end with `oscillators`, a list of up to three entries for oscillators 2 to 4. Each entry is an object with the settings of a sound, without `glide_time`, `sound_volume`, `chord`, `roll`, `arpeggio`, `arpeggio_1` to `arpeggio_5` and `arpeggio_speed`, which belong to the whole sound, and with `oscillator`, which is `"on"` or `"off"`. When `oscillator` is missing, it is on. An oscillator that was never on is `null`, and nothing stands after the last one that was. A sound whose other oscillators were never on has no list. A fifth entry is left out, as a repair.
- **Drawn wave:** `drawn_wave` is an object with `name` (up to 40 characters) and `points` (2 to 1,024 whole numbers from -10,000 to 10,000). `waveform` is `"drawn"` to play it. A sound holds at most one drawn wave for each oscillator, and it stays in the sound when another wave is chosen. A file has `drawn_wave` only when there is one; if `waveform` is `"drawn"` without one, the reader puts the usual wave back as a repair. An older release plays the notes without the drawn wave, says that the sound was made with a newer version, and keeps the wave.
- **`tune`, `fine_tune` and `sub_octave`** are whole numbers, and saved as numbers. `fine_tune` counts hundredths of a semitone, from -100 to 100. It is 0 when missing.
- **The length of a note** is the [Length control](synth-proposal.md#features-decided). `length_ms` is a number from 10 to 10,000, or `"off"`. `length_steps` is a choice: `"0.1_steps"` to `"2_steps"` in tenths, 3, 4, 6, 8, 12, 16 or 32 steps, or `"off"`. `length_sync` is `"off"` or `"on"` and says which of the two counts. Both keep their value when it changes. All three are `"off"` when missing.
- **Units:** times in milliseconds, but `glide_time` in steps. Frequencies in Hz. Percentages as 0 to 100, or -100 to 100 where they can be negative. `pan` from -100 (left) to 100 (right). `volume` as a multiplier from 0 to 2.
- **`drum` is not in `settings`.** It changes no sound, so it has its own field next to `name`.
- **The width of a wave** is a number from 5 to 50. Its name depends on the wave, and `waveform` has four names for a pulse. [See below](#the-width-of-a-wave-in-a-file).

When file and app do not match:

| Case | What the app does | Told to the user? |
|---|---|---|
| The file lacks a control | Uses the "value when missing". | No. This is normal for an older song. |
| The file has a control this app does not know | Plays without it, keeps it whatever it holds, and writes it back unchanged. | Yes, as a newer file |
| A known control has a choice this app does not know | Plays with the "value when missing", but keeps the unknown id and writes it back until the user changes that control. | Yes, as a newer file |
| The value is outside the range | Uses the nearest allowed value. | Yes, as a repair |
| The value is of the wrong kind | Uses the "value when missing". | Yes, as a repair |

#### The width of a wave in a file

**At 50%,** a file says nothing about [Width](synth-proposal.md#the-width-of-a-wave). It is the same file as before there was one. That is also so for Hiss and Clap, whatever the app still remembers.

**Every wave but Pulse** has a name of its own for any other width, which is its id and `_width`:

| `waveform` | Setting |
|---|---|
| `sine` | `sine_width` |
| `triangle` | `triangle_width` |
| `stair_triangle` | `stair_triangle_width` |
| `saw` | `saw_width` |
| `stair_saw` | `stair_saw_width` |
| `bump` | `bump_width` |
| `organ` | `organ_width` |
| `chime` | `chime_width` |
| `voice` | `voice_width` |
| `tear` | `tear_width` |
| `metal` | `metal_width` |
| `crunch` | `crunch_width` |
| `drawn` | `drawn_width` |

- **Only then the file gets the new [version number](#versions-of-the-files):** 4 for a song, 3 for a sound. An older release plays the wave at 50%, says that the file is newer, keeps the setting, and asks for a new name at the first Save.
- **Why not `width`:** the releases that have a Width only for Pulse, from 2026-12-26 on, drop a `width` beside any other wave. They would lose it at the next Save, without a word.
- **When reading, only the setting of the chosen wave counts.** If somebody has chosen another wave in an older release, that wave has 50%, and the setting of the wave before is dropped.
- **A wave without a Width,** as Hiss and Clap now, ignores such a setting. The wave has 50%, the app says nothing, and the next Save leaves the setting out. So a wave can lose its Width in a later release, and songs that used it still open.
- **A drawn wave** has a width of its own named `drawn_width`, like the other waves; at 50% the file leaves it out.
- **A width that does not count is never damage,** not even with a wrong number or when it is there twice. So it brings no message, and Save asks for no new name.

**Pulse** is older than that. Releases before 2026-12-26 had four waves where there is now [Pulse with a Width](synth-proposal.md#the-width-of-a-wave). A file still names one of these four, so that the older releases can play it:

| `waveform` | Width |
|---|---|
| `square` | 50 |
| `pulse_25` | 25 |
| `pulse_12` | 12.5 |
| `pulse_6` | 6.25 |

- **One of these four widths:** the file has the name, and no `width`. So it is the same file as before.
- **Any other width:** the file has the name of the nearest of the four, of the wider one in the middle between two, and the exact number in `width`. Then its [version number](#versions-of-the-files) is 3 for a song and 2 for a sound. An older release plays the nearest wave, says that the file is newer, keeps `width`, and asks for a new name at the first Save.
- **When reading, the name wins.** `width` counts only if `waveform` is the nearest of the four to it. If it is not, somebody has chosen another wave in an older release, and Width is what the name says.
- **With another wave,** the file has no `width`.
- **`pulse`** is the id inside the app. The app never writes it, but reads it with the `width` beside it.
- **The four names stay known for good,** and never get another meaning.

**Improving the synth later** must not change existing songs:

- **Something new,** such as a second kind of filter, becomes a new control or choice. Its "value when missing" gives the old sound.
- **A change in how existing settings sound** gets a new `synthVersion`. New sounds get the new number. Existing ones keep theirs and play by the old rules, and the app never raises it by itself. The number belongs to the sound, not to the file, because loading a preset can mix versions in one song.
- **A number newer than the app knows:** it plays the sound by its newest rules, keeps the number when saving, and treats the file as newer.

**Hearing the same song also depends on the synth.** Noise, the LFO and anything random must start from the same fixed point each time a song is played from the start or exported. Otherwise the same file would sound slightly different each time.

### `automation[]`

A pattern has an `automation` list only when it holds automation notes. Each entry is an object with `track` (1 to 4), `step` (1 to 32), `glide` (true or false, default false) and `changes`, an object from a control name to its value. A pattern holds at most one automation note in each slot. The whole song holds at most 20,000 automation notes and 50,000 changes; one note holds at most 200 changes. Over a limit, the entries after the limit are left out, as a repair.

The names are fixed, count from 1 as on screen, and never name `oscillator.1`. The oscillator switch has no name, and neither do `chord`, `roll` or `wave_start`.

| Name | What it changes |
|---|---|
| `instrument.6.cutoff` | `cutoff` of instrument 6, for oscillator 1 or for the whole sound |
| `instrument.6.oscillator.2.cutoff` | the same for oscillator 2, 3 or 4 |
| `instrument.6.arpeggio_1` | pitch 1 of the arpeggiator of instrument 6, for the whole sound |
| `own_instrument.2.arpeggio_speed` | speed of the arpeggiator of the instrument of the second track of the pattern row, which goes along to another row |
| `own_instrument.2.oscillator.4.pan` | the same for the instrument of the second track of the pattern row, which goes along to another row |
| `track.3.volume`, `track.3.mute`, `track.3.solo` | the fader, MUTE or SOLO of track 3; MUTE and SOLO are `"on"` or `"off"` |
| `track.3.send_5` | what track 3 sends to FX 5, a whole number from 0 to 100, from version 14 on |
| `own_track.2.volume`, `own_track.2.mute`, `own_track.2.solo` | the same for one of the pattern's own four tracks, which goes along to another row |
| `own_track.2.send_5` | the same for a send of one of the pattern's own four tracks, from version 14 on |
| `group.1.volume`, `group.1.mute`, `group.1.solo` | the fader, MUTE or SOLO of tracks 1-4 together; `group.2`, `group.3` and `group.4` are tracks 5-8, 9-12 and 13-16; MUTE and SOLO are `"on"` or `"off"`, from version 23 on |
| `own_group.volume`, `own_group.mute`, `own_group.solo` | the same for the four tracks of the pattern's own row, which goes along to another row, from version 23 on |
| `group.1.effect.1.eq.on`, `group.1.effect.1.eq.band.2.gain`, `group.1.effect.4.delay.repeats` | a setting, switch or choice of an effect in places 1 to 8 of tracks 1-4 together; `group.2`, `group.3` and `group.4` are tracks 5-8, 9-12 and 13-16, from version 24 for places 1 to 4 and version 34 for places 5 to 8. The names follow the effect settings under FX 1 to FX 8 |
| `own_group.effect.1.eq.on` | the same for the four tracks of the pattern's own row, which goes along to another row, from version 24 for places 1 to 4 and version 34 for places 5 to 8 |
| `master.volume` | the master volume, from 0 to 100 |
| `effect.1.delay.repeats`, `effect.3.reverb.length_ms`, `effect.2.filter.cutoff`, `effect.4.compressor.threshold` | a slider of the effect in FX 1 to FX 8, by the names and limits under the effects section, from version 17 on |
| `effect.1.delay.on`, `effect.3.filter.on`, `effect.3.filter.type`, `effect.2.reverb.gap_sync` | a switch or choice of an effect, holding `"off"` or `"on"`, or `"low"`, `"band"` or `"high"`, from version 18 on |
| `effect.1.delay.ping_pong`, `effect.1.delay.duck`, `effect.1.delay.tape`, `effect.1.delay.left`, `effect.1.delay.right` | `ping_pong` holds `"off"` or `"on"`; `duck` and `tape` are 0 to 100 percent; `left` and `right` are step lengths from ¼ to 16 steps; all from version 28 on. `ping_pong`, `left` and `right` change on the step; `duck` and `tape` slide with Glide. The same names work with `master.effect.N.` or `group.N.effect.N.` in front |
| `effect.1.reverb.shimmer`, `effect.1.reverb.duck`, `effect.1.reverb.freeze` | `shimmer` and `duck` are 0 to 100 percent; `freeze` holds `"off"` or `"on"`; all from version 29 on. `shimmer` and `duck` slide with Glide; `freeze` changes on the step and has no field in the reverb object. The same names work with `master.effect.N.` or `group.N.effect.N.` in front |
| `effect.4.eq.band.1.frequency`, `effect.4.eq.band.1.gain`, `effect.4.eq.band.1.q` | a band of the EQ from band 1 to band 5, in hertz, decibels in halves and tenths, from version 19 on |
| `effect.4.eq.band.1.type` … `effect.4.eq.band.5.type` | the kind of any band of an EQ, holding `"off"`, `"bell"`, `"low_pass"`, `"high_pass"`, `"band_pass"`, `"low_shelf"` or `"high_shelf"`, from version 26 on, and `"bell"`, `"shelf"` or `"pass"` on band 1 or band 5 from version 23 on. On disk the old words keep their old meanings on bands 1 and 5, and new types use the new words. An effect on Master uses `master.effect.N.eq.band.1.type` and so on |
| `effect.4.eq.band.1.slope` … `effect.4.eq.band.5.slope` | the Slope of any band of an EQ, holding `"12"`, `"24"`, `"36"` or `"48"`, from version 26 on. An effect on Master uses `master.effect.N.eq.band.1.slope` and so on |
| `effect.4.eq.band.1.shift` … `effect.4.eq.band.5.shift` | the Shift of any band of an EQ, a whole number from -100 to 100, from version 26 on. An effect on Master uses `master.effect.N.eq.band.1.shift` and so on |
| `effect.4.eq.band.1.part` … `effect.4.eq.band.5.part` | the part of any band of an EQ, holding `"stereo"`, `"middle"` or `"sides"`, from version 30 on, and changes on the step. An effect on Master uses `master.effect.N.eq.band.1.part` and so on |
| `effect.4.eq.band.1.threshold` … `effect.4.eq.band.5.threshold` | the Threshold of any band of an EQ for a **Bell**, **Low shelf** or **High shelf**, a whole number from -60 to 0 dB or `"off"`, from version 30 on. It slides with Glide. An effect on Master uses `master.effect.N.eq.band.1.threshold` and so on |
| `effect.1.pumper.depth`, `effect.1.pumper.speed_steps`, `effect.1.pumper.speed_hz`, `effect.1.pumper.attack`, `effect.1.pumper.hold`, `effect.1.pumper.release`, `effect.1.pumper.shape`, `effect.1.pumper.shift` | a setting of a Pumper in FX 1 to FX 8, by the names and limits under the effects section, from version 20 on. `speed_steps` is a step length and `speed_hz` has one decimal |
| `effect.1.pumper.sidechain`, `effect.1.pumper.bass_only` | `sidechain` is a whole number from 0 to 16, 0 for Off or the track number; `bass_only` is a whole number from 0 to 500, 0 for Off or hertz; both from version 28 on. Both change on the step, without Glide. The same names work with `master.effect.N.` or `group.N.effect.N.` in front |
| `effect.1.pumper.on`, `effect.1.pumper.sync` | a switch of a Pumper, holding `"off"` or `"on"`, from version 20 on |
| `effect.1.tube_drive.drive`, `effect.1.tube_drive.tone`, `effect.1.tube_drive.volume` | a setting of a Tube drive in FX 1 to FX 8, by the names and limits under the effects section, from version 21 on. `volume` is in decibels in halves |
| `effect.1.tube_drive.on` | a switch of a Tube drive, holding `"off"` or `"on"`, from version 21 on |
| `effect.1.filter.gain` | Gain of a Filter in FX 1 to FX 8, in decibels in halves, from version 25 on. An effect on Master uses `master.effect.N.filter.gain` |
| `effect.1.filter.slope`, `effect.1.filter.wobble`, `effect.1.filter.shape`, `effect.1.filter.sync`, `effect.1.filter.speed_steps`, `effect.1.filter.speed_hz`, `effect.1.filter.follow`, `effect.1.filter.sidechain` | `slope` holds `"12"` or `"24"`; `wobble` and `follow` are -100 to 100 percent; `shape` holds `"sine"`, `"ramp"`, `"square"` or `"random"`; `sync` holds `"off"` or `"on"`; `speed_steps` is a step length from ¼ to 128 steps; `speed_hz` is 0.05 to 20 Hz in hundredths; `sidechain` is a whole number from 0 to 16, 0 for Off. All from version 29. `wobble`, `follow` and `speed_hz` slide with Glide; `slope`, `shape`, `sync`, `speed_steps` and `sidechain` change on the step. The same names work with `master.effect.N.` or `group.N.effect.N.` in front |
| `effect.1.amp.gain`, `effect.1.amp.bass`, `effect.1.amp.mid`, `effect.1.amp.treble`, `effect.1.amp.volume` | a setting of an Amp in FX 1 to FX 8, by the names and limits under the effects section, from version 25 on. `volume` is in decibels in halves. An effect on Master uses `master.effect.N.amp.` followed by the same names |
| `effect.1.amp.on` | a switch of an Amp, holding `"off"` or `"on"`, from version 25 on. An effect on Master uses `master.effect.N.amp.on` |
| `effect.1.amp.sweet_spot` | the middle of the tones that Mid changes, 150 to 4000 Hz, from version 29 on. It slides with Glide. The same name works with `master.effect.N.amp.sweet_spot` or `group.N.effect.N.amp.sweet_spot` |
| `effect.1.amp.model` | which amplifier the Amp uses, holding `"british_crunch"`, `"acoustic"`, `"metal"`, `"bass"`, `"tiny_radio"`, `"american_clean"`, `"american_tweed"` or `"british_chime"`, from version 30 on, and changes on the step. The same name works with `master.effect.N.amp.model` or `group.N.effect.N.amp.model` |
| `effect.1.fuzz.drive`, `effect.1.fuzz.fuzz`, `effect.1.fuzz.tone`, `effect.1.fuzz.volume` | a setting of a Fuzz in FX 1 to FX 8, by the names and limits under the effects section, from version 25 on. `volume` is in decibels in halves. An effect on Master uses `master.effect.N.fuzz.` followed by the same names |
| `effect.1.fuzz.on` | a switch of a Fuzz, holding `"off"` or `"on"`, from version 25 on. An effect on Master uses `master.effect.N.fuzz.on` |
| `effect.1.crusher.bits`, `effect.1.crusher.rate_hz`, `effect.1.crusher.jitter`, `effect.1.crusher.tone`, `effect.1.crusher.clean_bass`, `effect.1.crusher.volume` | a setting of a Crusher in FX 1 to FX 8, by the names and limits under the effects section, all from version 29 on. `rate_hz` is in hertz, `clean_bass` is hertz with 0 for Off, and `volume` is in decibels in halves. `bits`, `rate_hz`, `jitter`, `tone` and `volume` slide with Glide; `clean_bass` changes on the step. The same names work with `master.effect.N.` or `group.N.effect.N.` in front |
| `effect.1.crusher.on` | a switch of a Crusher, holding `"off"` or `"on"`, from version 29 on, and changes on the step. An effect on Master uses `master.effect.N.crusher.on` |
| `effect.1.ring_mod.frequency_hz`, `effect.1.chorus.voices`, `effect.1.tiny_speaker.speaker`, `effect.1.stutter.hold`, `effect.1.flanger.through_zero`, `effect.1.vinyl.stop` | Examples for the [version 33 effects](#version-33-effects). Each kind accepts its settings and `on`. Stutter also accepts `hold`. Switches use `"on"` or `"off"`. Switches, `direction`, `speaker`, `speed_steps`, `length`, and `every` change on the step. Other controls glide. The same keys work under `master.effect.N.` and `group.N.effect.N.` |
| `effect.1.distortion.gain`, `effect.1.distortion.bass`, `effect.1.distortion.treble`, `effect.1.distortion.scoop`, `effect.1.distortion.sweet_spot`, `effect.1.distortion.magic`, `effect.1.distortion.speed_hz`, `effect.1.distortion.volume`, `effect.1.distortion.mix`, `effect.1.distortion.ball`, `effect.1.distortion.sync`, `effect.1.distortion.speed_steps`, `effect.1.distortion.on` | a setting, switch or choice of **The Wizard** (Distortion) in FX 1 to FX 8, by the names and limits under the effects section, all from version 31 on. `gain`, `bass`, `treble`, `scoop`, `magic` and `mix` are percentages; `sweet_spot` is hertz; `speed_hz` has one decimal; `volume` is decibels in halves; `ball` holds `"roll"` or `"shoot"`; `sync` and `on` hold `"off"` or `"on"`; `speed_steps` is a step length. `gain`, `bass`, `treble`, `scoop`, `sweet_spot`, `magic`, `speed_hz`, `volume` and `mix` slide with Glide; `ball`, `sync`, `speed_steps` and `on` change on the step. The same names work with `master.effect.N.` or `group.N.effect.N.` in front |
| `effect.1.tube_drive.clean_bass`, `effect.1.tube_drive.mode` | `clean_bass` is a whole number from 60 to 500 Hz, 0 for Off, and `mode` holds `"tube"`, `"tape"` or `"transistor"`; both from version 31 on. `clean_bass` glides in octaves and `mode` changes on the step. The same names work with `master.effect.N.` or `group.N.effect.N.` in front |
| `effect.1.tremolo.steps` | the **Steps** switch of **Milkshake** (Tremolo), holding `"off"` or `"on"`, from version 31 on, and changes on the step. Step levels and pattern length are not automation controls. The same name works with `master.effect.N.` or `group.N.effect.N.` in front |
| `effect.1.amp.box`, `effect.1.amp.mic` | `box` holds `"standard"`, `"small"`, `"open"`, `"wall"` or `"direct"`; `mic` holds `"near_center"`, `"near_rim"`, `"far_center"` or `"far_rim"`; both from version 31 on, and change on the step. The same names work with `master.effect.N.` or `group.N.effect.N.` in front |
| `effect.1.fuzz.octave`, `effect.1.fuzz.starve` | settings of **16-Bit Master** (Fuzz) from 0 to 100 percent, both from version 31 on, and slide with Glide. The same names work with `master.effect.N.` or `group.N.effect.N.` in front |
| `effect.1.filter.mix`, `effect.1.eq.mix`, `effect.1.tube_drive.mix`, `effect.1.pumper.mix`, `effect.1.gate.mix`, `effect.1.tremolo.mix`, `effect.1.amp.mix`, `effect.1.fuzz.mix`, `effect.1.crusher.mix`, `effect.1.distortion.mix` | the row **Mix** of the effect in FX 1 to FX 8, from 0 to 100 percent, all from version 31 on, and slides with Glide. **Shark Bite** (Compressor) uses `effect.1.compressor.mix` from version 28 instead. The same names work with `master.effect.N.` or `group.N.effect.N.` in front |
| `effect.1.compressor.mix`, `effect.1.compressor.sidechain` | `mix` is 0 to 100 percent and `sidechain` is a whole number from 0 to 16, 0 for Off or the track number, from version 28 on. `mix` slides with Glide and `sidechain` changes on the step. The same names work with `master.effect.N.` or `group.N.effect.N.` in front |
| `effect.1.compressor.bass_cut`, `effect.1.compressor.auto_gain` | `bass_cut` is a whole number from 30 to 500 Hz, 0 for Off, and `auto_gain` holds `"off"` or `"on"`; both from version 30 on. `bass_cut` glides in octaves and `auto_gain` changes on the step. The same names work with `master.effect.N.` or `group.N.effect.N.` in front |
| `instrument.6.lfo_steps`, `own_instrument.2.lfo_steps` | the LFO speed choice; `0.33_steps` and `0.25_steps` need version 28 |
| `effect.1.gate.threshold`, `effect.1.gate.attack_ms`, `effect.1.gate.hold_ms`, `effect.1.gate.release_ms` | a setting of a Gate in FX 1 to FX 8, by the names and limits under the effects section, from version 22 on |
| `effect.1.gate.on` | a switch of a Gate, holding `"off"` or `"on"`, from version 22 on |
| `effect.1.gate.range`, `effect.1.gate.sidechain` | `range` is a whole number from 1 to 61, 61 for Full, from version 29 on and slides with Glide; `sidechain` is a whole number from 0 to 16, 0 for Off or the track number, from version 29 on and changes on the step. The same names work with `master.effect.N.` or `group.N.effect.N.` in front |
| `master.effect.1.filter.cutoff`, `master.effect.2.tube_drive.drive`, `master.effect.3.maximizer.loudness`, `master.effect.4.gate.threshold` | a setting of the effect in Master 1 to Master 4, by the names and limits under the effects section, from version 22 on; the same names work for Master 5 to Master 8 from version 26 on |
| `master.effect.1.filter.on`, `master.effect.3.maximizer.on`, `master.effect.1.filter.type` | a switch or choice of an effect on Master, holding `"off"`, `"on"`, `"low"`, `"band"` or `"high"`, from version 22 on |
| `effect.1.tremolo.speed_steps`, `effect.1.tremolo.speed_hz`, `effect.1.tremolo.depth`, `effect.1.tremolo.shape`, `effect.1.tremolo.stereo` | a setting of a Tremolo in FX 1 to FX 8, by the names and limits under the effects section, from version 23 on. `speed_steps` is a step length, with parts of a step from version 28 on, and `speed_hz` has one decimal. An effect on Master uses `master.effect.N.tremolo.` followed by the same names |
| `effect.1.tremolo.on`, `effect.1.tremolo.sync` | a switch of a Tremolo, holding `"off"` or `"on"`, from version 23 on. An effect on Master uses `master.effect.N.tremolo.on` or `.sync` |

Values follow [Sound controls](#sound-controls). The number after `effect.` is the place FX 1 to FX 8, the number after `master.effect.` is the place Master 1 to Master 8, and a change counts only while an effect of that kind stands there. The **Mix** and **Sidechain** of **Shark Bite** (Compressor), the new settings and switches of **Lily Echo** (Delay) and **Dolphin Jumper** (Pumper), and the faster **LFO** speeds need version 28 from a note too. Notes for **Hot Toad** (Filter) `slope`, `wobble`, `shape`, `sync`, `speed_steps`, `speed_hz`, `follow` and `sidechain`, **Deep Ocean** (Reverb) `shimmer`, `duck` and `freeze`, **The Black** (Gate) `range` and `sidechain`, **Grand Touring** (Amp) `sweet_spot`, and every `crusher` setting need version 29. Notes for an EQ `part` or `threshold`, **Grand Touring** (Amp) `model`, and **Shark Bite** (Compressor) `bass_cut` or `auto_gain` need version 30. A song with a slider of an effect in a note is version 17, a switch or choice is 18, an EQ band is 19, a Pumper in the effects rack or in an automation note is version 20, a Tube drive in the effects rack or in an automation note is version 21, and everything else new in test 61 is version 22: an effect on Master, a Maximizer, a Gate, an automation note that changes a Gate or an effect on Master, and the `from` of an instrument. A song with both a Tube drive and one of these gets 22. Version 23 is for a volume, MUTE or SOLO of four tracks together, a Tremolo in the rack or on Master, an automation note that changes one of these, or an automation note that changes **Pass**, **Shelf** or **Bell** of an EQ band. Version 24 is for an effect in one of the first four places of a four-track strip, an automation note that changes one of these, or the `state` in `from` of an instrument. Version 25 is for an Amp, a Fuzz, a Filter with `gain` other than 0, a Tube drive with `volume` above +12 dB, or an automation note that changes one of these. Version 26 is for an EQ band whose type older builds do not know, a `slope` other than 12, a `shift` other than 0, an effect in Master 5 to Master 8, or an automation note that changes one of these. Version 28 is for an automation note that changes **Ping-pong**, **Duck** or **Tape** of **Lily Echo** (Delay), **Sidechain** or **Bass only** of **Dolphin Jumper** (Pumper), **Mix** or **Sidechain** of **Shark Bite** (Compressor), a step time to a part of a step, or the **LFO** speed to `0.33_steps` or `0.25_steps`. Version 29 is for a note that changes `slope`, `wobble`, `shape`, `sync`, `speed_steps`, `speed_hz`, `follow` or `sidechain` of **Hot Toad** (Filter); `shimmer`, `duck` or `freeze` of **Deep Ocean** (Reverb); `range` or `sidechain` of **The Black** (Gate); `sweet_spot` of **Grand Touring** (Amp); or any setting or the switch of **8-Bit Hero** (Crusher). Version 30 is for an EQ band whose `part` is not `stereo` or whose `threshold` is present, a **Grand Touring** (Amp) with `model` one of `american_clean`, `american_tweed` or `british_chime`, a **Shark Bite** (Compressor) with `bass_cut` present or `auto_gain` true, or an automation note for any of these controls. Version 31 is for a **Distortion** or any of its automation controls; a not-100% `mix` on one of the ten row-Mix kinds or a note that changes it; a **Milkshake** (Tremolo) with non-default 16-step rhythm fields or a note that switches `steps`; a **Hot Rod** (Tube drive) with `clean_bass` or a mode other than Tube, or a note for either; a **Grand Touring** (Amp) with `box` or `mic` other than Standard or Near center, or a note for either; a **16-Bit Master** (Fuzz) with `octave` or `starve` above 0, or a note for either; or a preset of an effect that needs any of those fields. A song with both a Tremolo and a Tube drive gets 23, and a song with both a volume of four tracks and an effect of four tracks gets 24. In test 58 and older, a song with effect settings in a note opens with the newer-version message, plays without these changes, and Save asks for a new name; the names stay in the file because an older app keeps names it does not know. In test 59 and older, a song with a Pumper opens with the newer-version message, plays without the Pumper, and Save asks for a new name. Test 60 and older open a song with version 21 or 22 with that newer-version message too, play without the new parts, and Save asks for a new name. Test 61 and older open a song with version 23 with that newer-version message too, play without the four-track settings, the Tremolo and the changed kinds of EQ bands, and Save asks for a new name. Test 62 and older open a song with version 24 with that newer-version message too; they play without the effects of four tracks together, and Save asks for a new name. They say the same about a song whose instrument is no longer the same as its kept sound, but that one plays as it should. Test 64 and older open a song with version 25 with that newer-version message too; they play without the Amp, the Fuzz, the Filter's Gain or the Tube drive's Volume above +12 dB, and Save asks for a new name. A test 64 copy may also say that a song with a Tube drive above +12 dB was damaged and repaired; the file is whole, and test 65 opens it whole. Test 65 and older open a song with version 26 with that newer-version message too; they play without the new EQ types, Slope, Shift or effects in Master 5 to Master 8, and Save asks for a new name. Tests 64 and 65 may also say that a song with an effect in Master 5 to Master 8 was damaged and repaired; the file is whole, and test 66 opens it whole with all eight places. Test 70 and older open a song with version 31 with that newer-version message too; they play without the parts they do not know, such as **The Wizard** (Distortion), row **Mix**, the **Milkshake** (Tremolo) 16-step rhythm, **Hot Rod** (Tube drive) **Clean bass** and modes, **Grand Touring** (Amp) **Box** and **Mic**, and **16-Bit Master** (Fuzz) **Octave** and **Starve**, and Save asks for a new name. An automation note changes the mixer in time for notes on its own step: volumes, MUTE, SOLO, sends, and the settings and switches of effects have their new value when the step begins. A name this app does not know is kept as a newer file, and a change that makes no sense is left out as a repair. `own_instrument.2.cutoff`, `own_track.2.volume` and `own_group.volume` are the same controls as `instrument.<row × 4 + track>.cutoff`, `track.<row × 4 + track>.volume` and `group.<row + 1>.volume` in the row where the pattern plays.

### `savedSounds[]`

**Built in test 54.** On the synth page, the open song has a folder of its own, **This song**. **SAVED** shows the sounds that you have saved in this song, in the order of this list. Both go along with the song file. A sound that a folder of your own also has is kept separately here. The list is written only when it holds something, so an older app keeps it when it saves the song.

- **What it holds:** the versions that a person saves in **This song** with **Save as**, or with **Save** on a sound from **Defaults** or from **This song**. **Save** on a sound from one of the person's own folders writes that file, not this list. **Save as** begins with the folder of their own that is open in the list, or with **This song** when no such folder is open. It begins with a name that is free in that folder, such as "Bass 2", and says **Replace** only when the typed name is already there. The heading above the list shows the name of an own folder as it was typed. The sounds that the instruments use are in `instruments` already, with all their settings, and are not repeated here.
- **Each entry** is what `sound` is in [a sound on its own](#a-sound-on-its-own): `name`, `drum`, `synthVersion` and `settings`, with the same rules and limits as in `instruments[]`. The order of the list stays as it is.
- **The name tells them apart,** as the number does for instruments. An entry whose name is missing, not a text or used before is dropped as a repair. Capital letters count here, so `Bass` and `bass` are two names, and neither is lost.
- **200 at most,** and the first 200 stay. The names are repaired first: an entry that is dropped because of its name does not count. That is two versions of every instrument, and the largest song still takes less than two thirds of the 128 MB. A higher number later would have to raise `oldestReader`.

### `patterns[]`

| Field | Kind | Range | Default | Notes |
|---|---|---|---|---|
| `number` | whole number | 0 to 999 | none | The number that the person sees. Missing, invalid or used twice: drop the later entry. |
| `colour` | text | `#` and 6 hexadecimal digits, such as `#37c971` | none | A colour of its own, for red, green and blue. It belongs to the pattern, so every slot with this number has it. The app keeps it, but does not show it yet. Written only when there is one, so a file without it is not damaged. A wrong one is left out as a repair. |
| `cells` | list | up to 128 | empty | Only filled slots. A slot that is not listed is empty. |
| `automation` | list | up to 128 per pattern and 20,000 in the song | empty | [Automation notes](#automation). Written only when there is one, so a file without it is not damaged. |

- **What to write:** every pattern in `order`, and every pattern that holds anything. A pattern taken out of the song keeps its notes this way.
- **A number in `order` that is not in `patterns`** is an empty pattern of 32 steps. The reader adds it. That is not damage.

### `cells[]`

| Field | Kind | Range | Default | In which cells |
|---|---|---|---|---|
| `track` | whole number | 1 to 4 | none | All. Counted within the pattern: the row decides which tracks of the song these are. |
| `step` | whole number | 1 to 32 | none | All |
| `type` | text | `note`, `stop` or `break` | none | All |
| `pitch` | whole number | 36 to 120 (C-0 to C-7) | none | Notes |
| `instrument` | whole number | 1 to 99 | 1 | Notes |
| `velocity` | whole number | 1 to 127 | 127 | Notes |
| `offset24` | whole number | 0, 3, 6, 8, 9, 12, 15, 16, 18, or 21 | 0 | Note delay in units of 1/24 of the step after shuffle. An invalid value counts as a repair and gives no delay. |
| `glide` | true or false | – | false | Notes |
| `arpeggio` | list | always 5 values from -84 to 84, or `"off"` | none | Arp notes |

- **Pitch** is the MIDI note number. 60 is middle C, shown as `C-2`.
- **Arp notes:** an `arpeggio` list of five values from -84 to 84 or `"off"`, counted from `pitch`, such as `[0,4,7,"off","off"]`. An arp note is its whole chord, whatever its instrument's arpeggiator says, and takes only the speed from that instrument. A note without the list is a plain note.
- **Velocity** 127 is full level. The sound is multiplied by `velocity` ÷ 127.
- **Velocity 0 does not exist** in our songs, as the [feature spec](feature-spec.md#details-that-follow-from-those-decisions) says, and the app never writes it. If a file holds 0 or less, the reader makes it 1 and reports a repair, like any value outside its range. The note keeps its place and still ends the one before it. It is 42 dB quieter than a full note, so almost silent.
- **Cannot be placed:** a cell whose `track`, `step` or `type` is missing or not allowed, or a note without a `pitch`, is dropped as a repair. If two cells share a slot, the first one stays.
- **A number with no instrument behind it:** the note stays, and is silent until that instrument exists.
- **Break:** it ends the column for all 16 tracks. Cells after it are kept in the file but do not play.

### Example

A complete small song. To keep it short, only some synth settings are listed and the lines are packed more tightly than the app would write them.

```json
{
  "format": "pattern-song",
  "formatVersion": 2,
  "oldestReader": 2,
  "savedBy": "PatternSequencer 0.1.0",
  "song": {
    "title": "Example",
    "author": "",
    "comment": "",
    "tempo": 120,
    "shuffle": 50
  },
  "shape": { "rows": 4, "tracksInPattern": 4, "steps": 32 },
  "tracks": [
    { "volume": 80, "mute": false, "solo": false },
    { "volume": 80, "mute": false, "solo": false },
    { "volume": 50, "mute": false, "solo": false },
    { "volume": 80, "mute": false, "solo": false },
    { "volume": 80, "mute": false, "solo": false },
    { "volume": 80, "mute": false, "solo": false },
    { "volume": 80, "mute": false, "solo": false },
    { "volume": 80, "mute": false, "solo": false },
    { "volume": 60, "mute": false, "solo": false },
    { "volume": 60, "mute": false, "solo": false },
    { "volume": 60, "mute": false, "solo": false },
    { "volume": 60, "mute": false, "solo": false },
    { "volume": 60, "mute": false, "solo": false },
    { "volume": 60, "mute": false, "solo": false },
    { "volume": 60, "mute": false, "solo": false },
    { "volume": 60, "mute": false, "solo": false }
  ],
  "master": { "volume": 100 },
  "instruments": [
    {
      "number": 1, "name": "Bass", "drum": false, "synthVersion": 1,
      "settings": { "cutoff": 800.0, "glide_time": 1.0, "release": 120.0, "volume": 1.0, "waveform": "saw" }
    },
    {
      "number": 2, "name": "Lead", "drum": false, "synthVersion": 1,
      "settings": { "cutoff": 4000.0, "glide_time": 1.0, "release": 250.0, "volume": 0.7, "waveform": "square" }
    }
  ],
  "patterns": [
    {
      "number": 0,
      "cells": [
        { "track": 1, "step": 1, "type": "note", "pitch": 48, "instrument": 1, "velocity": 127, "glide": false },
        { "track": 1, "step": 5, "type": "note", "pitch": 55, "instrument": 1, "velocity": 100, "glide": true },
        { "track": 1, "step": 9, "type": "note", "pitch": 72, "instrument": 2, "velocity": 90, "glide": false },
        { "track": 1, "step": 11, "type": "stop" },
        { "track": 2, "step": 12, "type": "break" }
      ]
    },
    {
      "number": 1,
      "cells": [
        { "track": 1, "step": 1, "type": "note", "pitch": 48, "instrument": 1, "velocity": 127, "glide": false },
        { "track": 3, "step": 2, "type": "note", "pitch": 72, "instrument": 2, "velocity": 64, "glide": false },
        { "track": 3, "step": 4, "type": "stop" }
      ]
    }
  ],
  "order": [[0, null, null, null], [0, null, null, null], [1, null, null, null]]
}
```

It uses only the top row. It plays pattern 00 twice, cut to 11 steps by the break, and then all 32 steps of pattern 01. That takes about 6.8 seconds, plus the fade-out. The [MIDI section](#worked-example) shows its notes one by one.

### Writing rules

- Write every field, even at its default. Defaults are for reading older files, not for saving space. The exceptions are `savedSounds`, which is left out when it is empty, `colour`, when there is none, `trackGroups` when all four are as in a new song, the [width of a wave](#the-width-of-a-wave-in-a-file), when the name of the wave says it or it is 50%, `automation` inside a pattern when it is empty, `oscillators` when the other oscillators were never on, and `sound_volume`, `wave_start` and `drawn_wave` when they are at their defaults or absent as their rules say.
- Keep the order of fields used in this document. Sort instruments and patterns by number, cells by track and then step, and settings by id. The same song then always gives exactly the same file.
- Replace anything that is not valid UTF-8 with `U+FFFD`, in the copy of the song that is about to be saved.
- Always use a point as the decimal sign, whatever the computer's language. Write numbers so that reading them gives back exactly the same value.
- Spaces and line breaks do not matter when reading. Write two spaces of indent.

### A sound on its own

A preset is one instrument in a file, with the same rules. Which screens save and open it belongs to the synth proposal.

| Part | Value |
|---|---|
| File ending | `.bit` (**Decided**) |
| Where | On Windows, `RibBit\Sounds` beside the app, or in Documents for the exceptions under [Beside the app, on Windows](#beside-the-app-on-windows). On a Mac, `RibBit\Sounds` in the user's Documents folder. Own waves are `.bit` files in the `Waves` folder inside it |
| `format` | `pattern-sound` |
| `formatVersion`, `oldestReader`, `savedBy` | As in a song, with numbers of its own: `formatVersion` is 1, or 2 with a pulse of its own width, 3 with [another wave of its own width](#the-width-of-a-wave-in-a-file), 4 with another oscillator or a changed Volume for all four, 5 with a drawn wave, 6 with the arpeggiator, 7 with one of the new arpeggiator speeds, or 8 with an **LFO** at `0.33_steps` or `0.25_steps`, and `oldestReader` is 1. |
| `sound` | An object with `name`, `drum`, `synthVersion` and `settings`, exactly as in `instruments[]` but without `number` and `colour` |

Loading a preset copies it into the song, once the song with the preset in it has passed the [check](#limits). Changing or deleting the preset file later has no effect on the song.

**A new sound never replaces an older one.** While an older sound is being renamed or deleted, its name is not free yet, and the app asks for another try in a moment or another name. If a name turns out to be taken all the same while the sound is written, it gets the next free one, such as "Bass 2", and the app says so. Only **Replace** changes the file of an older sound, and only of the one that had the name when it was clicked. If another drive is in its place by then, Replace and Rename change nothing, and the app says so. Rename removes the old file only when the new one is complete. If that fails, the sound stays as it was. The warning of Replace is like a question, so a press on it has to wait like [every other answer](#answers), also after another window was in front. A click on Replace does not move the keyboard. Return never replaces, unless somebody goes to Replace with the keyboard after the warning. When Save has the keyboard and turns into Replace, because a sound with that name has arrived meanwhile, such as when the own sounds are read late, the keyboard goes to the field for the name. That also holds when it happens while another window is in front or RibBit is minimised. When it happens under Options, the keyboard is in the panel once Options closes.

**Deleting an own sound asks first,** because the file does not go to the Recycle Bin, and undo does not bring it back. On Windows, its [spare copy](#spare-copies) is in the folder `missing` afterwards. If the file has changed since the app has read it, or another drive is in its place, the app deletes nothing and says so.

| Part | Value |
|---|---|
| The question | Delete turns into **Really delete?** in the same place, with a warning sign. The text above it asks "Really delete “Bass”?" with the whole name of the sound that goes. A screen reader gets that question, with the whole name, as the title of the button. |
| Rename, beside it | It keeps its place and does nothing while the question is there. So a click there after a wrong one on Delete deletes nothing, and the question stays. |
| What counts as yes | A press on Really delete? that began after a rest of half a second, as with [every question](#answers). It is as long as the system's double-click time if that is longer, one second at most. Every press that comes too early starts the rest again. So fast clicks on Delete never delete, however many they are. The rest also starts again when the window of the app comes back from behind another one, so the click that brings it back never deletes. Return and Escape never delete, unless somebody goes to that button with the keyboard after the question has come. When Delete has the keyboard and turns into the question, the keyboard goes to Edit. That also holds when it happens while another window is in front or RibBit is minimised. When it happens under Options, the keyboard is in the panel once Options closes. A click that comes too early does not lead the keyboard to that button. |
| What takes the question back | Four seconds without an answer, or another sound. |

### Newer, older and damaged files

Read in this order, and stop at the first problem:

1. The beginning [cannot be ours](#the-file-itself): refuse.
2. Larger than 128 MB, unreadable, not valid JSON, or nested more than 32 levels deep: refuse.
3. `format` missing or different: refuse.
4. Check the version, using the table below.
5. Convert an older file one version at a time, up to the current one.
6. Check every field and collect the repairs.
7. Complete the song. Add the patterns that only `order` names, and fill gaps in the instrument numbers. Leave out patterns that are empty and not in `order`, as saving does.
8. Run the [check](#limits) on the finished song. Over a limit: refuse.
9. Only now replace the song that is open.

| File | What happens | Message |
|---|---|---|
| Same version | Opens. | None |
| Older | Opens. Saving writes [the version that the song needs](#versions-of-the-files). A song of version 1 gets [16 tracks](#songs-of-version-1), and the first Save [keeps its file](#rules). | None. Save says where the old file is. |
| Another [shape](#shape) | Refused. | It names both shapes, and says that the file stays as it is. |
| Newer, or with any setting, choice or `synthVersion` this app does not know | Opens, if `oldestReader` is no newer than this app's version. | "This song was made with a newer version. Some of it will be missing or sound different." It lists the sounds and patterns concerned. |
| Newer, and `oldestReader` is newer too | Refused. | "This song needs a newer version of RibBit." |
| Not one of our files | Refused. | "This is not a RibBit song." |
| Over one of the [limits](#limits) | Refused. | "This song is too big to open." |
| Cut off, unreadable, only zeros, not valid JSON, or missing a part marked "damaged" above | Refused. | "This song file is damaged and cannot be opened." |
| Readable, with some wrong values | Opens after repairs. | "Some of this song was damaged and has been repaired." A list shows what changed. |

**A newer sound on its own** gets the same message, with "sound" for "song", but without the list. One of the person's own sounds plays at once, and the message stands at the top left, over the logo and the song's name, for a few seconds. Nobody has to close it, so going through the list with the arrows stays quick. It comes once each time that such a sound is loaded, and goes when another sound is open. For a sound inside a song, the message of the song is enough. **Later:** a message about a sound on its own that was damaged and has been repaired. So far it opens without one.

**Protecting the original.** After opening a newer or repaired file, the first Save works as Save as and suggests a new name. The original stays exactly as it was. The same goes after the message that Roll and the arpeggiator have changed and some sounds may be a little different: the first Save asks for a new name and keeps the old file intact. That includes a recovered song with such sounds.

### Songs of version 1

Every release before the one with 16 tracks made them. A pattern had all 8 tracks, one pattern played at a time, and `order` was a list of plain numbers from 0 to 99.

- Tracks 1 to 4 and 5 to 8 of each pattern become patterns in rows 1 and 2. So every note stays on its track, and the song sounds the same. Rows 3 and 4 stay empty.
- A part without anything in it leaves its slot empty, but each old pattern gives at least one new one.
- The new patterns are numbered in this order: by their old number, then by row. Equal parts are not joined.
- Tracks 1 to 8 keep their volume, MUTE and SOLO. Tracks 9 to 16 start at 60%.
- The first Save [keeps a copy of the file](#rules), because older versions of RibBit cannot open the new one.
- One line in the code, `opensOldSongs`, can switch this off. Then such a song is refused: "This song comes from an older version of RibBit and cannot be opened. The file stays as it is."

### Versions of the files

Test 81 keeps the file formats from test 78. It writes the lowest version the song needs. For formats 34 to 36, the highest requirement sets both the format and the oldest reader. Group FX 5 to FX 8 or their automation require 34. Custom pad assignments require 35, even with Track Lock on. Any nonzero note offset requires 36. Saved sounds still use up to version 8. The writer omits `offset24` for notes with no delay.

Version 34 applies even to a bypassed group effect or an automation target with no pedal. Both absolute targets such as `group.4.effect.5.delay.repeats` and row-relative targets such as `own_group.effect.8.delay.repeats` count. Master and shared effects retain their existing version rules.

Version 35 takes precedence over 34. The writer omits `song.padAssignments` when every pad uses its own number. Selecting Pads alone adds no field. Test 76 and earlier refuse formats 34 and 35.

Test 77 and earlier cannot open format 36. Reset every note offset to zero to remove this requirement. Notes without `offset24` start on the grid.

Test 76 keeps the test 75 formats. The context bar and grid gestures add no fields. Songs use up to version 33 and own sounds up to version 8.

Test 75 adds no song or sound settings for the [pedal displays](../manual/pedal-displays.md). Song format 33 and sound format 8 stay compatible with test 74.

Test 74 stores [MIDI knob assignments](feature-spec.md#midi-knobs-in-test-74) in local settings only. The keyboard name, MIDI channel, and controller number identify the slider assignment. Songs and saved sounds keep the slider value. Their formats remain at versions 33 and 8 respectively.

| Kind | `formatVersion` | What is new in it | `oldestReader` |
|---|---|---|---|
| Song | 1 | – | 1 |
| | 2 | 16 tracks, in rows of 4 | 2 |
| | 3 | A [pulse of its own width](#the-width-of-a-wave-in-a-file) | 2 |
| | 4 | Any other wave of its own width | 2 |
| | 5 | Instrument Track Lock Mode | 2 |
| | 6 | Automation notes on the back of a pattern | 2 |
| | 7 | More than one oscillator in a sound, or a changed Volume for all four | 2 |
| | 8 | A drawn wave in a sound | 2 |
| | 9 | Shared effects and sends | 2 |
| | 10 | The arpeggiator, or an arp note | 2 |
| | 11 | A reverb in the effects rack | 2 |
| | 12 | A filter in the effects rack | 2 |
| | 13 | One of the new arpeggiator speeds | 2 |
| | 14 | A send in an automation note | 2 |
| | 15 | A compressor in the effects rack | 2 |
| | 16 | An EQ in the effects rack | 2 |
| | 17 | A slider of an effect in an automation note | 2 |
| | 18 | A switch or choice of an effect in an automation note | 2 |
| | 19 | A band of an EQ in an automation note | 2 |
| | 20 | A Pumper in the effects rack or in an automation note | 2 |
| | 21 | A Tube drive in FX 1 to FX 8 or in an automation note that changes one there | 2 |
| | 22 | An effect on Master, a Maximizer, a Gate, a note that changes one of these, or an instrument that uses a kept sound | 2 |
| | 23 | A volume, MUTE or SOLO of four tracks together, a Tremolo, or a note that changes one of these or changes Pass, Shelf or Bell of an EQ band | 2 |
| | 24 | An effect of four tracks together, a note that changes one, or the state of a kept sound in `from` | 2 |
| | 25 | An Amp, a Fuzz, a Filter with Gain other than 0, a Tube drive above +12 dB, or a note that changes one of these | 2 |
| | 26 | An EQ band whose type older builds do not know, a Slope other than 12, a Shift other than 0, an effect in Master 5 to Master 8, or a note that changes one of these | 2 |
| | 27 | A Shark Bite (Compressor) whose Mix is below 100% or whose Sidechain is on, or a Lily Echo (Delay) or Deep Ocean (Reverb) in FX 1 to FX 8 that goes into another of them | 2 |
| | 28 | A Lily Echo (Delay) with Ping-pong, Duck, Tape or a part of a step in Left or Right; a Deep Ocean (Reverb) with Duck above 0; a Dolphin Jumper (Pumper) with Sidechain, Bass only or a part of a step in Speed; a Milkshake (Tremolo) at a part of a step; a Grand Touring (Amp) with a Sweet spot other than 525 Hz; an automation note that changes one of these controls or Mix or Sidechain of Shark Bite (Compressor); or a song, instrument or saved sound with the LFO at ⅓ or ¼ step | 2 |
| | 29 | An 8-Bit Hero (Crusher); an FX 1 to 8 effect on a non-default Insert or Send or sent to four tracks; a Hot Toad (Filter) with 24 dB, Wobble, Follow or Sidechain; a Deep Ocean (Reverb) with Shimmer or an automation note for Shimmer, Duck or Freeze; The Black (Gate) with Range or Sidechain; a Grand Touring (Amp) with a hidden model or an automation note for Sweet spot; or an automation note for any of these controls | 2 |
| | 30 | An EQ band with Middle, Sides or Threshold; a Grand Touring (Amp) with American clean, American tweed or British chime, or an automation note for Model; a Shark Bite (Compressor) with Bass cut or Auto Gain; or an automation note for any of these controls | 2 |
| | 31 | A Distortion; an effect with row Mix other than 100%; a Milkshake (Tremolo) with its 16-step rhythm settings non-default; a Hot Rod (Tube drive) with Clean bass or another dirt mode; a Grand Touring (Amp) with Box or Mic other than Standard or Near center; a 16-Bit Master (Fuzz) with Octave or Starve above 0; an automation note that changes any of these controls or switches Milkshake Steps; or a preset with any of these fields | 2 |
| | 32 | A song with a **Dolphin Jumper** (Pumper) own curve | 2 |
| | 33 | A [test 73 effect](#version-33-effects) or an automation note for one | 2 |
| | 34 | Group effect place 5 to 8 or automation for one | 34 |
| | 35 | A non-default `song.padAssignments` list | 35 |
| | 36 | Any note with nonzero `offset24`, including in songs with custom pad assignments | 36 |
| Sound | 1 | – | 1 |
| | 2 | A pulse of its own width | 1 |
| | 3 | Any other wave of its own width | 1 |
| | 4 | More than one oscillator, or a changed Volume for all four | 1 |
| | 5 | A drawn wave | 1 |
| | 6 | The arpeggiator | 1 |
| | 7 | One of the new arpeggiator speeds | 1 |
| | 8 | An LFO at ⅓ or ¼ step (`0.33_steps` or `0.25_steps`) | 1 |
| Skin | 1 | – | 1 |
| | 2 | **Automation** or **Automation page** colour | 1 |

A song with any of versions 17 to 19 opens in test 58 or older with the newer-version message and plays without those changes; Save asks for a new name and keeps the names in the file. A song with version 20 opens in test 59 or older with the newer-version message and plays without the Pumper; Save asks for a new name and keeps the Pumper's names in the file. A song with version 21 or 22 opens in test 60 or older with the newer-version message and plays without the new parts; Save asks for a new name and keeps their names in the new file. A song with version 23 opens in test 61 or older with the newer-version message too and plays without the four-track settings, the Tremolo and the changed kinds of EQ bands; Save asks for a new name and keeps their names in the new file. A song with version 24 opens in test 62 or older with the newer-version message too and plays without the effects of four tracks together; Save asks for a new name and keeps their names in the new file. A song with only the state of a kept sound plays as it should there. A song with version 25 opens in test 64 or older with the newer-version message too and plays without the Amp, the Fuzz, the Filter's Gain or the Tube drive's Volume above +12 dB; Save asks for a new name and keeps their names in the new file. A song with version 26 opens in test 65 or older with the newer-version message too and plays without the new EQ types, Slope, Shift or effects in Master 5 to Master 8; Save asks for a new name and keeps their names in the new file. Tests 64 and 65 may also say that a song with an effect in Master 5 to Master 8 was damaged and repaired; the file is whole, and test 66 opens it whole. A song with version 27 opens in test 66 or older with the newer-version message too and plays without Mix, Sidechain or the route; Save asks for a new name and keeps their names in the new file. A song with version 28 opens in test 67 or older with the newer-version message too and plays without the new parts; Save asks for a new name and keeps their names in the new file. Those parts are Ping-pong, Duck, Tape and a part of a step in Left or Right of a Lily Echo (Delay); Duck of a Deep Ocean (Reverb); Sidechain, Bass only and a part of a step in Speed of a Dolphin Jumper (Pumper); a part of a step in Speed of a Milkshake (Tremolo); Sweet spot of a Grand Touring (Amp); an automation note for Ping-pong, Duck, Tape, Sidechain, Bass only, Mix or Sidechain, or a part of a step in Left, Right or Speed; an LFO speed of ⅓ or ¼ step; and a song, instrument or saved sound with the LFO at ⅓ or ¼ step. A sound of your own with version 8 opens in test 67 or older with the newer-version message. It keeps the new speed, plays the default LFO speed, and Save asks for a new name. A song with version 29 opens in test 68 or older with the newer-version message too and plays without the new parts; Save asks for a new name and keeps their names in the new file. Those parts are 8-Bit Hero (Crusher); an effect in FX 1 to FX 8 on a non-default Insert or Send or sent to four tracks; Hot Toad (Filter) with 24 dB, Wobble, Follow or Sidechain; Deep Ocean (Reverb) with Shimmer, or an automation note for Shimmer, Duck or Freeze; The Black (Gate) with Range or Sidechain; Grand Touring (Amp) with a model other than British crunch or an automation note for Sweet spot; and an automation note for any of these controls. A song with version 30 opens in test 69 or older with the newer-version message too and plays without the new parts; Save asks for a new name and keeps their names in the new file. Those parts are an EQ band with Middle or Sides or Threshold; Grand Touring (Amp) with American clean, American tweed or British chime, or an automation note for Model; Shark Bite (Compressor) with Bass cut or Auto Gain; and an automation note for Part, Threshold, Model, Bass cut or Auto Gain. A song with version 31 opens in test 70 or older with the newer-version message too and plays without the new parts; Save asks for a new name and keeps their names in the new file. Those parts are The Wizard (Distortion); a non-100% row Mix on a four-track strip or Master effect; a Milkshake (Tremolo) with its 16-step rhythm settings; a Hot Rod (Tube drive) with Clean bass or another mode; a Grand Touring (Amp) with Box or Mic; a 16-Bit Master (Fuzz) with Octave or Starve; and an automation note for any of these controls or for Milkshake Steps. A song without these parts gets the highest lower number that it needs, such as 16 with an EQ, and opens there without a message. Only a song with a Tube drive in FX 1 to FX 8, or a note that changes one there, gets 21. A song with one of the other new parts of test 61 gets 22, and a Tube drive in a place on Master makes the song 22 as well. A song with a volume, MUTE or SOLO of four tracks together, a Tremolo, or an EQ band kind in a note gets 23, and a Tremolo on Master makes the song 23 as well. A song with an effect in a four-track strip, a note that changes one, or a state in `from` of an instrument gets 24, and a Maximizer in a four-track strip makes the song 24 as well. A song with a new EQ type, a Slope other than 12, a Shift other than 0, or an effect in Master 5 to Master 8 gets 26, and an automation note that changes one of these makes the song 26 as well. A Shark Bite (Compressor) with Mix below 100% or Sidechain other than Off, or a Lily Echo (Delay) or Deep Ocean (Reverb) in FX 1 to FX 8 whose goal is not Master, gets 27.

A new song now has a flat **EQ** on **Master 1**, so its file is version 22, which test 61 and newer know. Without that effect the song has the number it had before; test 60 and older open such a new song with the newer-version message and play it without the EQ.

**When to raise the numbers.** Any release that adds or changes something in the file, even one synth control, takes the next `formatVersion`. It raises `oldestReader` only if an older app could no longer make sense of the file, for example because an existing field now means something else.

Test 72 and older warn about version 33 songs. They skip the unknown parts during playback. **Save** asks for a new name and keeps the original file intact.

Test 71 and older warn about version 32 songs and play without the drawn curve. **Save** asks for a new name. The original stays intact.

**A file gets the number of the newest thing in it,** not the newest number that the app knows. A song with automation notes but no newer thing is version 6; a song with another oscillator or a changed Volume for all four is version 7; a sound with a drawn wave makes the song version 8 and the sound version 5; a song with effects or a send is version 9; a song with the arpeggiator or an arp note is version 10, and a saved sound with the arpeggiator is version 6; a song with a reverb is version 11, a song with a filter is version 12, and a song or saved sound with one of the new arpeggiator speeds is version 13 or version 7; a send in an automation note makes the song version 14; a compressor makes it 15; an EQ makes it 16; a slider of an effect in a note makes it 17, a switch or choice of an effect 18, an EQ band in a note 19, a Pumper in the effects rack or in an automation note 20, a Tube drive in FX 1 to FX 8 or in an automation note that changes one there 21, an effect on Master, a Maximizer, a Gate, a note that changes one of these, or an instrument that uses a kept sound 22, and a volume, MUTE or SOLO of four tracks together, a Tremolo, a note that changes one of these, or a note that changes Pass, Shelf or Bell of an EQ band 23, an effect in a four-track strip, a note that changes one, or a state of a kept sound in `from` 24, an Amp, a Fuzz, a Filter with Gain other than 0, a Tube drive above +12 dB, or a note that changes one of these 25, and a new EQ type, a Slope other than 12, a Shift other than 0, an effect in Master 5 to Master 8, or a note that changes one of these 26, and a Shark Bite (Compressor) with Mix below 100% or Sidechain other than Off, or a Lily Echo (Delay) or Deep Ocean (Reverb) in FX 1 to FX 8 that goes into another of them 27, and a Lily Echo (Delay) with Ping-pong, Duck, Tape or a part of a step in Left or Right, a Deep Ocean (Reverb) with Duck above 0, a Dolphin Jumper (Pumper) with Sidechain, Bass only or a part of a step in Speed, a Milkshake (Tremolo) at a part of a step, a Grand Touring (Amp) with Sweet spot other than 525, an automation note for Ping-pong, Duck, Tape, Sidechain, Bass only, Mix or Sidechain, or a part of a step in Left, Right or Speed, an LFO speed of ⅓ or ¼ step, or a song, instrument or saved sound with the LFO at ⅓ or ¼ step 28, and an 8-Bit Hero (Crusher), an FX 1 to 8 effect on a non-default Insert or Send or sent to four tracks, Hot Toad (Filter) with slope 24, Wobble, Follow or Sidechain, Deep Ocean (Reverb) with Shimmer or an automation note for Shimmer, Duck or Freeze, The Black (Gate) with Range or Sidechain, Grand Touring (Amp) with a hidden model or an automation note for Sweet spot, or an automation note for those controls 29, and an EQ band with Middle, Sides or Threshold, a Grand Touring (Amp) with American clean, American tweed or British chime, a Shark Bite (Compressor) with Bass cut or Auto Gain, or an automation note for any of those controls 30. A Distortion, a non-100% row Mix on an effect with one, a Milkshake (Tremolo) with non-default 16-step rhythm settings, a Hot Rod (Tube drive) with Clean bass or another mode, a Grand Touring (Amp) with Box or Mic other than Standard or Near center, a 16-Bit Master (Fuzz) with Octave or Starve above 0, or an automation note for any of these controls or for Steps 31. A Maximizer in a place on Master makes the song 22 even if it is off. A Tremolo in a place on Master makes the song 23 even if it is off. A Maximizer in a four-track strip makes the song 24 even if it is off. An Amp or a Fuzz makes the song 25 even if it is off; a Filter with Gain other than 0 or a Tube drive above +12 dB makes it 25 too. A new EQ type or a Slope other than 12 or a Shift other than 0 makes the song 26 even if the band is off; an effect in Master 5 to Master 8 makes it 26 even if it is off. A Shark Bite (Compressor) with Mix below 100% or Sidechain other than Off makes the song 27, even when it is off; a Lily Echo (Delay) or Deep Ocean (Reverb) in FX 1 to FX 8 with a goal other than Master makes it 27, even when it is off. A Lily Echo (Delay) with Ping-pong, Duck, Tape or a part of a step in Left or Right makes the song 28 even when it is off; a Deep Ocean (Reverb) with Duck above 0, a Dolphin Jumper (Pumper) with Sidechain, Bass only or a part of a step in Speed, a Milkshake (Tremolo) at a part of a step, and a Grand Touring (Amp) with Sweet spot other than 525 make it 28 even when they are off. An 8-Bit Hero (Crusher) makes the song 29 even when it is off; Hot Toad (Filter) with slope 24, Wobble, Follow or Sidechain, Deep Ocean (Reverb) with Shimmer, The Black (Gate) with Range or Sidechain, Grand Touring (Amp) with a hidden model, and an FX 1 to 8 effect on a non-default Insert or Send or sent to four tracks make it 29 even when they are off. An EQ band with Middle, Sides or Threshold makes the song 30 even when it is off; a Grand Touring (Amp) with American clean, American tweed or British chime, and a Shark Bite (Compressor) with Bass cut or Auto Gain, make it 30 too. A Distortion makes the song 31 even when it is off; a non-100% row Mix, Milkshake (Tremolo) 16-step rhythm settings, Hot Rod (Tube drive) Clean bass or another mode, Grand Touring (Amp) Box or Mic, and 16-Bit Master (Fuzz) Octave or Starve make it 31 too, even when the effect is off. A song with Instrument Track Lock Mode on alone is version 5. Otherwise, a song without a width that needs a higher number is still version 2, so older releases open it without a message. That holds for its instruments and for `savedSounds`. A setting that the app does not know does not count. An old song with a `chord` turns its chord notes into oscillators when it opens, and gets version 7 at its next Save. An old sound with a `roll` becomes an arpeggiator when it opens, and gets version 10 at its next Save. A skin with one of the two new colours gets format 2, and all others stay at 1. A song gets the highest number that it needs, and no more, so a song without one of the new parts keeps its older number and opens in older builds without a newer-version message.

**What is missing** counts as damage only from the version on that brought it. Songs of version 2 and sounds of version 1 have all the fields of the tables above, so a gap in them is reported.

Real songs will be made with test builds. So from the first build that saves songs and goes to testers, every later build must open its files.

Files may come from strangers. The app must never crash on one, and never run or fetch anything a file names.

### Limits

**Every song that is open can be saved and opened again.** One check makes sure of it, when a song is opened, when a preset is loaded, and before each save. It looks at the **finished song**: the opened song once it is complete, or the open song with the preset already in it. The app writes that in memory, exactly as Save would, and measures it:

| What | At most |
|---|---|
| Patterns | 1,000. The numbers 0 to 999 allow no more. |
| Columns in `order` | 500 |
| Sounds in `savedSounds` | 200 |
| Lists and objects inside each other | 32 levels. The whole file is level 1, so the value of a setting starts at level 5. |
| Settings and choices this app does not know, for each instrument and each saved sound | 262,144 bytes (256 KB). Count how much shorter the song file would be without them. |
| The whole song | 134,217,728 bytes (128 MB) |
| Values in a file that is read, each name counted as one | 18 million. A song within the other limits has fewer than 17 million. |

Over a limit, the app refuses, and nothing changes: not the open song, its undo list or any file.

- **Do not measure the file that was read.** A sound sits one level deeper in a song than in a preset. 23,000 zeros that take 253,000 bytes in a preset take 299,000 in a song.
- **Editing cannot break a limit.** 1,000 full patterns take about 25 MB, 99 instruments at most 27 MB more, and 200 saved sounds at most 53 MB. That leaves about 29 of the 134 million bytes for new parts of a song, such as curves.
- **Later versions** must keep new settings within these limits, so that older ones can open their songs.

### Room for later features

Planned next is a small step sequencer inside a sound. Automation notes, drawn waveforms, up to four oscillators in a sound, the arpeggiator, the shared effects with delay, reverb, filter, EQ, compressor, Pumper, Tube drive, Amp, Fuzz, Crusher, Gate, Tremolo and Maximizer, the eight places for effects on Master, four tracks together, own presets for effects, and sounds saved in a song are built. All effect kinds are shown as pedals, including the Fuzz as 16-Bit Master and the Crusher as 8-Bit Hero. Those are only the appearance of existing effects. The settings, switches and EQ bands of the effects in automation notes came in test 59, along with the large view of the compressor. Test 60 adds the Pumper in the effects rack and gives the EQ its pedal. Test 61 adds the Tube drive, the Gate, the Maximizer, the four places on Master, a large view of the filter and the instrument's `from`. Test 63 adds four effects for each four tracks together, presets, The Black pedal, large views of the delay and reverb on Master and four tracks, and the state in `from` of an instrument. Test 64 adds no file version: it gives the EQ its five pedal sliders and a spectrum above the pedals, keeps large views open across racks, adds Reverse, and puts a flat EQ on Master 1 of a new song, which gives such a song version 22. Test 65 adds version 25 for an Amp, a Fuzz, a Filter with Gain other than 0 and a Tube drive above +12 dB; it also adds own presets for effects with folders, the Tremolo and Maximizer pedals, the moving pedal screens and flaps, and right-drag sideways for EQ Q. Test 66 adds version 26 for a new EQ type, a Slope other than 12, a Shift other than 0 and an effect in Master 5 to Master 8; it also adds every EQ type on every band with six sliders and the Off faint point, both names of an effect, dragging effects between places, the Pumper dial as a switch, and the delay lights and Hot Rod flaps after Stop. Test 67 adds version 27 for Mix and Sidechain of Shark Bite (Compressor) and for routing a Lily Echo (Delay) or Deep Ocean (Reverb) in FX 1 to FX 8 into another; it also adds the FX 1 to FX 8 buttons, the routing box, the EQ points on the small screen, and the pump view and View key of Dolphin Jumper (Pumper). Test 68 adds version 28 for Lily Echo (Delay) with Ping-pong, Duck, Tape or a part of a step, Deep Ocean (Reverb) with Duck, Dolphin Jumper (Pumper) with Sidechain, Bass only or a part of a step, Milkshake (Tremolo) at a part of a step, Grand Touring (Amp) with Sweet spot, automation of the new Delay, Pumper and Compressor settings, and the LFO at ⅓ or ¼ step; sound format version 8 covers those two LFO speeds. It also adds the pedal 16-Bit Master (Fuzz) and its new sound, the spectrum view of the Pumper, red-glass effect places and the pedal edge flash, and wider Delay and Pumper pedals. Test 69 adds version 29 for 8-Bit Hero (Crusher), Insert and Send ways and Send to four tracks for every effect in FX 1 to 8, Hot Toad (Filter) with 24 dB, Wobble, Follow and Sidechain, Deep Ocean (Reverb) with Shimmer, Duck and Freeze, The Black (Gate) with Range and Sidechain, Grand Touring (Amp) with a model or an automation note for Sweet spot; it also adds the mixer cutout faders and bone-white MUTE and SOLO. Test 70 adds version 30 for Voodoo FX 3000 (EQ) bands with Threshold or Middle/Sides, Grand Touring (Amp) with American clean, American tweed or British chime or a Model automation note, and Shark Bite (Compressor) with Bass cut or Auto Gain; it also adds the wider EQ and compressor pedals, live-only EQ Solo, the EQ moving curve and M/S badges, the amp picker and eight model presets, and Bass cut and Auto Gain in the compressor large view. Test 71 adds version 31 for The Wizard (Distortion), row Mix on four-track strips and Master, and fields for four pedals whose controls appear in test 72. These cover the Milkshake (Tremolo) 16-step rhythm, Hot Rod (Tube drive) Clean bass and three modes, Grand Touring (Amp) Box and Mic, and 16-Bit Master (Fuzz) Octave and Starve. Test 71 also adds the Export completion dialog's integrated LUFS and sample peak dBFS readings. Test 73 adds [six effects and their automation](#version-33-effects). This is how the rest would fit, and what an older app would make of it:

| Later feature | How a song would hold it | What an older app does |
|---|---|---|
| Step sequencer inside a sound | A new setting that is a list of steps | Plays the plain note. **Keeps** the steps when saving. |
| Any other new control inside a sound, such as a bitcrusher | A new setting | Plays the sound without it. **Keeps** it when saving. |
| Further kinds of effect | Another `kind` in one of the eight `effects` places, the eight places of a four-track strip, or the eight `master.effects` places (four in older versions), with its own settings. Pedals are not new kinds; they are the look of existing effect places. | Plays without it. A copy it saves keeps the known places only. |

The original file is safe in every case, because the first Save asks for a new name. When effects would be missing from the copy, the app says so before saving. A song that only uses newer sounds, saved in an older app, sounds right again in the newer one.

**There is room for four drawn waves and more.** An older app refuses a sound with more than [262,144 bytes](#limits) that it does not know. Four waves of 1,024 points, each 10 characters long, leave 156,526 bytes of that, even when each new oscillator has every setting that a sound has today. With 24 characters, the most that a number needs, they leave 99,182. All other new settings, such as the steps of the sequencer, must fit into the rest. The tests hold [a song and a sound](../../songfile/format/tests/later/README.md) of this kind. The made-up names in them are only `drawn_wave` and `detune`; the others are real.

**An old chord** becomes oscillators when its sound opens: when a sound has a `chord` without a `roll`, each chord note becomes an oscillator and `chord` is set to `off`. An old `roll` becomes an arpeggiator with the same notes and speed when its sound opens, and `roll` is set to `off`. **The names `chord` and `roll` stay known to the reader for good,** and never get another meaning; `roll` is only a legacy file setting. The file changes only when the person saves.

**Permanent names.** Automation notes point at a setting. Every setting therefore has one full name, made from its place in the file, and it never changes:

| Full name | Where it is |
|---|---|
| `song.tempo`, `song.shuffle`, `master.volume` | The same names in the file |
| `track.3.volume`, `track.3.mute` | `volume` and `mute` in the third entry of `tracks` |
| `group.1.volume`, `group.1.mute` | `volume` and `mute` in the first entry of `trackGroups` |
| `instrument.2.cutoff` | `cutoff` in the `settings` of the instrument with number 2, for oscillator 1 or the whole sound |
| `instrument.6.oscillator.2.cutoff` | `cutoff` in the second entry of `oscillators` for instrument 6 |
| `own_instrument.2.oscillator.4.pan` | the same for the instrument of the second track of the pattern row |
| `track.3.send_1` | what track 3 sends to FX 1 |
| `effect.1.on` | FX 1 on or off |
| `effect.1.delay.repeats` | Repeats of a delay in FX 1 |
| `effect.1.tremolo.depth` | Depth of a Tremolo in FX 1 |
| `group.2.effect.1.eq.band.2.gain` | Band 2 Gain of an EQ in the first place of Tracks 5-8 |

**How the rules are met:**

| Rule | In this format |
|---|---|
| R1, version in every file | `formatVersion` and `oldestReader`, in songs and presets. A newer file is announced and never overwritten by accident. |
| R2, missing means off | The "value when missing" of each control, the defaults of each field, and `synthVersion` |
| R3, whole sound in the song | `settings` always holds every control |
| R4, fixed ids | Ids for controls and choices, and instrument and pattern numbers that never shift |
| R5, groups and lists | A setting may hold a list, and an older app keeps one it does not know |
| R6, permanent names | The table above |
| R7, real units | Required of every control, and used for tempo, shuffle and volume |
| R8, a pattern is more than notes | A pattern is an object, and `cells` is only one part of it |

---

# 3. MP3 and WAV

## What iSequence does

| Feature | What it does | Evidence | Keep / change / skip |
|---|---|---|---|
| WAV | 44,100 samples a second, 16-bit, stereo. No choices. | Observed | |
| MP3 | Not offered. | Observed | |
| All or Selection | Exports the whole song, or the positions selected in the song strip. | Observed (the buttons); Read, [manual, p. 53][m53] (what they do) | |
| Length | Exactly to the end of the last step. A sound still ringing is cut off. | Observed; **Possible bug B6** | |
| Limiter | Turns the sound down when its peaks reach full scale. On in a new song. | Observed (on); Read, [manual, p. 41][m41] | |
| Getting the file out | The manual describes a web page on the local Wi-Fi. The app now opens the system's Share page. | Read, [manual, p. 53][m53]; Observed | |
| Copying audio to other apps | An AudioCopy button. We did not see it in the SONG window. | Read, [manual, p. 54][m54] and [App Store][as] | |

## Ours: MP3 and WAV

Everything in this section is **Proposal**, unless it says **Decided**, for the first version on Windows. WAV and MIDI work the same on every system. MP3 on other systems comes later, as set out in the [decision document](../decisions/stack-and-licence.md#exporting-songs-wav-and-mp3).

### Choices in the export window

**Export WAV, MP3 or MIDI** in the SONG window opens a small window with the choices, all of them in sight. Only the choices of the chosen kind of file show. After that, the system's window asks for the name and the place.

- **Export** goes on, and so does the Return key, unless the Tab key has led to Cancel or to the button for Microsoft's page. Both count only after [a short rest](#answers). **Cancel** and the Escape key close the window and change nothing.
- The Tab key goes from one choice to the next, and the arrow keys change it.
- The app remembers the choices from the moment Export is pressed, even if no name is chosen after that. They are there again after a restart. WAV and MP3 each keep their own quality. They are not part of a song.
- All copies of the app on a computer share these choices, also when each copy has a home folder of its own. A copy that is already running sees a change only after its next start. An export stores only the choices that are not as the window offered them.
- While [MP3 is greyed out](#mp3-on-windows), an export leaves the remembered kind of file alone. So the window begins with MP3 again once there is an encoder.
- If the settings file is damaged or says something that this version does not know, that choice is back at its default.
- A running copy writes only the settings that it has changed itself, a moment after the change. All others stay as they are in the file, so two open copies do not undo each other's changes. This holds for every setting of the app. But the list of own sounds that the app has told as not opened is a single setting. If two open copies find different ones, the list of the one that writes last stays, and the app tells the other sound once more at a later start. The sound device, its buffer and its mode fit only together, so a change of one of them writes all three. If the file is gone or damaged by then, it gets all settings that this copy knows. A release from before this change still writes all of its settings, so one that is open beside this one can undo a change, but the file stays whole.

| Choice | Options | Default |
|---|---|---|
| Kind of file | WAV, MP3 "a much smaller file", or MIDI, "only the notes" | WAV |
| MP3 quality | High (320 kbps), Medium (192 kbps), Small file (128 kbps) | High |
| WAV quality | 16-bit, or 24-bit "for editing in another program" | 16-bit, as in iSequence |
| When the song ends | **Let the last sounds fade out**, or **Stop exactly at the last step** (both **Decided**) | Let them fade out |

- Both formats are stereo at 44,100 samples a second. There is no choice for that.
- A minute takes about 2.4 MB as High MP3, 1.4 MB as Medium, 1.0 MB as Small, 10.6 MB as 16-bit WAV and 15.9 MB as 24-bit WAV.
- MP3 adds a very short silence at the start. For loops, the window recommends WAV with "Stop exactly at the last step".
- With MIDI chosen, the quality and ending rows are hidden, and one line says "MIDI carries the notes, not the sounds." There is nothing else to choose for MIDI.

### What is in the file

| Topic | What ours does |
|---|---|
| Which part | The whole song once, from position 1 to the last. LOOP and the playhead make no difference. |
| Only selected positions | Later. Build the export so that it takes a first and a last position. |
| Sound | The same path as playback, with everything the mixer does, including the master volume (**Decided**) and the limiter, and without **Playback Volume**. **What you hear is what you get.** |
| Muted tracks | **Decided:** left out, and so are tracks that are silent because another one is on solo. The rule: "so you can make various exports", for example one file for each part. The app says which, during the export and at the end: "Left out: tracks 3 and 5 (muted), track 6 (another track is on solo)." It names only tracks that have notes. A break on such a track still ends the pattern, as in playback, but its sounds add nothing to the end of the file. |
| Timing | The sequencer's own. Export has no timing rules of its own. |
| Start | The first step starts at the first sample. Nothing is sounding before it. The limiter's 2 ms delay is [taken out](feature-spec.md#2-ours-tracks-instruments-and-mixing), so the length is exact too. |
| Title, author and cover | The title and the author are written as tags into the MP3 and the WAV. The MP3 also has the picture of the song as its cover, a JPEG of 936 x 936. If it cannot be made, or if there is no space for it, the export goes on without it. The app writes the ID3 header of the MP3 itself, so there is only one. On Windows, Microsoft's encoder makes only the sound. Its file writer, which would [add a header of its own](https://learn.microsoft.com/en-us/windows/win32/api/mfidl/nf-mfidl-mfcreatemp3mediasink), is not used. |

### Length

**Song length** is the sum of all steps of all positions, with patterns shortened by their breaks.

| Setting | Length of the file |
|---|---|
| Let the last sounds fade out | At the end of the last step, every note still held is let go, as if by a stop. The file goes on until **nothing has anything left to play**, or up to the longest tail of 10 seconds. An export as sound waits until the last echo and reverb are over, for 10 seconds at most. If it gets that far, the last 2 of those fade to silence. |
| Stop exactly at the last step | Exactly the song length. The last 5 milliseconds fade to zero, so that there is no click. |

The synth says when no voice is left. Do not listen for silence: an LFO on the volume can make a note silent for a moment, and then it comes back. Each effect answers the same question when it has nothing left to play, counting echoes and reverb that are still to come. This is rule R15 of [later features](later-features.md#in-the-sound-engine).

### Loudness and clipping

| Topic | What ours does |
|---|---|
| Normal case | The level is not touched. The file is as loud as the app. |
| Loud song | Not an error. The mixer's limiter holds it at -1 dBFS, in playback and in the file alike, and no message appears. |
| Safety net | In case of a fault after the limiter, export still checks for samples above 0 dBFS. If there is one, the whole song is turned down so that its loudest sample is at -1 dBFS. The app says by how much: "The song was 2.4 dB too loud, so it was turned down to avoid distortion." |
| Making it louder | Never automatic. |
| Rounding to 16-bit | Add dither, a tiny noise that hides rounding errors, from a fixed starting point. The same song then always gives the same file. |
| Visible export readings | After a WAV or MP3 export finishes, the completion dialog shows the exported file's whole-song integrated loudness in **LUFS** and sample peak in **dBFS** right below the folder line, rounded to one decimal place. The meter is BS.1770-4 K-weighted with 400 ms blocks at 75% overlap (100 ms hops), an absolute -70 LUFS gate and a relative -10 LU gate, measured in one pass on the rendered samples and shifted by any safety attenuation. Sample peak is the loudest absolute sample in dBFS. If there is no integrated reading, such as for a file shorter than 400 ms or below -70 LUFS, it shows `-- LUFS`; sample peak is absent only for complete silence. MIDI exports do not show these readings. |
| Chick (Maximizer) live readings and Compare | The Maximizer effect also carries a live-only 3-second short-term K-weighted LUFS meter (30 x 100 ms hops, below -70 LUFS treated as silent) and a live-only Compare switch that crossfades to loudness-matched dry input with smoothed gain between -24 and +24 dB. Neither is saved in a song or preset, and neither affects exports. Test 72 shows both on the pedal. |

"dBFS" counts down from 0, the loudest level a file can hold. The safety net needs two passes. First make the song in full precision in a temporary file in the app's private folder, where the next start deletes it after a crash, and measure its loudest sample. Then write the final file.

### MP3 on Windows

- Use the [MP3 encoder built into Windows](https://learn.microsoft.com/en-us/windows/win32/medfound/mp3-audio-encoder). It takes 16-bit samples only, so round and dither first, as for WAV. All three quality choices are on its list of supported rates.
- **Windows N editions** lack it until the user adds the [Media Feature Pack](https://support.microsoft.com/en-us/windows/experience/platform-variants/media-feature-pack-for-windows-n). The app must still start there, so load the Windows media parts only when needed, for example with [delayed loading](https://learn.microsoft.com/en-us/cpp/build/reference/linker-support-for-delay-loaded-dlls).
- **How to check:** when the export window opens, [ask Windows](https://learn.microsoft.com/en-us/windows/win32/api/mfapi/nf-mfapi-mftenumex) for an encoder that makes MP3. Do not go by the name of the edition.
- **If there is none:** MP3 is greyed out and WAV is chosen. The text says: "This edition of Windows has no MP3 encoder. WAV works. To add MP3, install Microsoft's free Media Feature Pack and restart the computer." It includes a link to Microsoft's page.
- **If there is more than one,** for example from another program, the first that takes our settings is used. The window tries only the best quality. Microsoft's encoder has all three. Another one that lacks the best is greyed out, and one that lacks only a lower one fails after the song has been worked out.
- **If there is one, but it does not start,** or Windows does not start its media parts, as in safe mode or with a damaged file: MP3 is greyed out and WAV is chosen. The text says: "The MP3 encoder of this computer does not start. WAV works." There is no link, because the Media Feature Pack would not help.

### Progress and cancel

| Topic | What ours does |
|---|---|
| Start | A song with nothing to export is refused before anything is asked. Once the name is chosen, playback stops for WAV and MP3; a MIDI export leaves it playing. The export works from the song as it was when the button was pressed, and it changes neither the open song nor its dot. |
| Progress | A box in the middle of the page with the name of the file, a bar, a percentage and Cancel. The Escape key cancels too. The page behind it is out of reach, but Save, the other shortcuts for files and closing the app work, and the recovery copies go on. |
| Cancel | The export stops within half a second. Then its unfinished file is deleted, with anything that another program has [written into it](#six-rules-that-are-always-true). If another program has put its own file in that place, that file is kept, and the app says where it is. An older file with the same name stays as it was. |
| Finished | The box says "Exported" with the name of the file and its folder, with **OK** and **Show in folder**. It stays until it is answered, because a long export ends when nobody looks. |
| Closing the app during an export | Asks whether to cancel the export: **Keep exporting** or **Cancel export**. |

### File names

Used for the first save of a song and for every export:

1. Start with the title. For a sound file of a song without one, start with the name of the song's file, or with `New song` if there is none.
2. Replace `< > : " / \ | ? *` and control characters with `-`.
3. Remove spaces and points at the end. If nothing is left, use `Untitled`.
4. If the result is a name Windows reserves, such as `CON`, `NUL` or `COM1`, add `_`.
5. Cut to 100 characters, without splitting a character.

Rules 2 to 4 come from [Microsoft's naming rules](https://learn.microsoft.com/en-us/windows/win32/fileio/naming-a-file). Letters with accents, other alphabets and emoji stay. JUCE's own name cleaner does not cover rules 3 and 4.

**A name that somebody types** in a window of our own is not changed. The app says what is wrong with it, as **Rename** does. The same rules count on every system, because songs go from one to the other:

| Not allowed | Why |
|---|---|
| Nothing, or only spaces | |
| `< > : " / \ \| ? *` and control characters | On Windows, "Bus:2" would be hidden inside a file called "Bus". `/` and `\` lead to another folder. |
| A point or a space at the end | Windows leaves it out, so the file would have another name. |
| A name for a device, such as `NUL` or `com1.old` | Windows writes to the device, and the song would be lost. |
| `._` at the beginning | A Mac hides such files. |
| More than 100 characters | The same length as for names that the app makes. |

The path can be too long as well. That depends on the folder, so it counts only for the system on which the app runs: 259 letters on Windows, because [many programs stop there][ms-paths], and 1,023 bytes on a Mac.

### Versions in file names

**Decided:** songs whose names differ only in a version number are versions of one song, and a mode of the SONG window shows them as one entry. **Version mode** is off at first and RibBit remembers the choice. With it on:

- All versions of a song are one entry, with the name without the number, the date of the newest version and how many versions there are. When an older version is open, the entry says which, such as "v3 open, newest v7", and counts as the open song; **Open** goes to the newest one.
- **Open**, the picture and **Overwrite** mean the newest version. **Delete** first lists every version by name, and deleting removes all of them. Moving an entry moves all of its versions.
- **Save New Version** stands where **Save new** would be grey. It saves the open song as a new file with the next number and goes on with it. The version before stays as it was last saved. A double click makes one version.
- **Rename** changes the names of all versions when the words before the number change, and a line says how many files that is before it is pressed. A new number is only for the open file. If the folder already has versions of the new name, Rename is grey. With another number as well, only the open file gets the name.
- If a Rename for all versions stops in the middle, turn Version mode off and give the remaining files the new name one by one.
- With Version mode off, all files are shown separately, as before.

When two songs would show the same name because only the sign before the number differs, such as "Night bus v7" and "Night bus_3", each entry shows the whole name of its newest file.

A number at the end of a name is a version only if a sign stands directly before it, or a letter that stands alone. It can be in brackets.

| Names in a folder | They are | The next version |
|---|---|---|
| song v7, song v12 | One song | song v13 |
| song_01, song_02 | One song | song_03 |
| Song (2) | One song | Song (3) |
| Mix 1.9 | One song | Mix 1.10 |
| Night bus, Night bus v2 | One song. A name without a version is its first one. | Night bus v3 |
| Sonata 1, Sonata 2 | Two songs, because a space stands before the number | Sonata 1 v2, Sonata 2 v2 |
| Track 808, Track 909 | Two songs | Track 808 v2, Track 909 v2 |
| Beat1, Beat2 | Two songs, because the letter belongs to a word. Only a v counts there, too, as in songv2. | Beat1 v2, Beat2 v2 |
| Jam 2026-12-26, Jam 2026-12-27 | Two songs, because these are dates | Jam 2026-12-26 v2, Jam 2026-12-27 v2 |

**These numbers are part of the name, too:**

- One that is the whole name, such as 001, and one with more than nine digits.
- A date, such as 26.12.2026, 26.12.26, 2026-12 or 20261226. Two numbers joined by `-` are one if they can be a day and a month, as in Jam 12-26. After a v they are none, as in v1-2.
- A year from 1900 to 2099, as in Live (2025) or Summer_2026, and one such as '69.
- A number after No., Op., Pt., Vol., Nr. or №.

**The next version** has the number after the highest one in the folder, written in the same way: v12 goes on with v16 if v15 is there, and v07 with v08. Only versions with the same beginning and the same sign count. "song v2" and "song_2" are two songs. Capital letters do not matter. A name without a version gets " v2", or goes on from the versions that are there: "Mix" beside "Mix_02" goes on with "Mix_03". If there are versions with several signs, it belongs to those with a v. If the next number would be a year or a date, the whole name gets " v2".

**A new song is no version.** "New song" goes on with "New song 2".

**Known limit.** "Blink-182" and "Beat_120" count as versions, because nothing in the name tells them from "song-334" and "song_01".

### When something goes wrong

Every message says what happened and what to do. If an export fails, an older file with the same name is kept.

| Problem | What the app says or does |
|---|---|
| Nothing to export: no notes, or every position is skipped | "There are no notes to export." |
| Every track with notes is left out | "All tracks with notes are muted, or silent because of SOLO." |
| No note has an instrument | "The notes have no instrument, so nothing can be heard." |
| For WAV and MP3, **Master** is at 0 | "Master is at 0 in the Mixer, so nothing can be heard." This is said after the choice of the kind. A song whose master volume is 0 can be exported as MIDI. All other reasons still come before anything is asked. |
| For WAV and MP3, the tracks with notes all have volume at 0 or are silent because of MUTE or SOLO | "All tracks with notes have their volume at 0, or are silent because of MUTE or SOLO." This is said after the choice of the kind. Such a song can be exported as MIDI. All other reasons still come before anything is asked. |
| The finished sound is silent for any other reason, such as the volume of an instrument | "Nothing in this song can be heard." No file is made, and an older one is kept. |
| Not enough space | Checked before starting, and again if writing fails: "Not enough space on “Blue stick”. This export needs about 120 MB there." The message names the drive, because the app also needs room in its own folder during an export: about twice the size of a 16-bit WAV. |
| Not allowed to write there | "Windows does not allow saving in this folder. Choose another one." The save window opens again. |
| The old file is open in another program, so writing or renaming it is refused | "This file is in use by another program. Close it there, or choose another name." |
| The old file is there but cannot be read, for example because another program has locked it | "“Bus.wav” cannot be replaced, because the app cannot read it. Another program may be using it. Close it there and try again, or choose another name." After the system's window asked about the name, this comes for Save as, Export project file and Export WAV, MP3 or MIDI. With a typed name without the ending, it comes only for Export WAV, MP3 or MIDI. Try again asks again before replacing. |
| No MP3 encoder, or it does not start | See [MP3 on Windows](#mp3-on-windows). |
| The encoder fails partway | "Making the MP3 failed. Try WAV." |
| The synth produces an invalid number | The export stops: "Something went wrong while making the sound." Never write a broken file. This is a bug in our app, so log it. |

---

# 4. MIDI

A MIDI file holds notes and timing, but no sound. It is opened in Ableton Live or FL Studio and the sounds are built again there.

## What iSequence does

Measured in four MIDI files exported from our own test songs.

| Feature | What it does | Evidence | Keep / change / skip |
|---|---|---|---|
| Tracks in the file | One for each **instrument**, not for each row. Rows that share an instrument are mixed together. All use MIDI channel 1. | Observed; **Possible bug S1** | |
| Track name | The name of the preset. | Observed | |
| End of each track | The end marker that MIDI requires is missing. | Observed; **Possible bug S2** | |
| Tempo | Included. | Observed | |
| Shuffle | Included. Even steps are placed late, as they are played. | Observed | |
| Stops and note lengths | Right: a note ends at the next note or stop. | Observed | |
| Velocity | 0 to 127. | Observed | |
| Silent notes (velocity 0) | Written in a way that MIDI reads as "end of note". | Observed; **Possible bug S3** | |
| Pattern breaks and glides | Breaks are ignored, and glides become ordinary notes. | Observed; **Possible bug B7** | |

### Possible bugs found here

None of these should be copied. The numbers start with S so that they do not clash with the feature spec's.

| No. | What we saw | What we would expect | Could our setup be the cause? |
|---|---|---|---|
| **S1** | Two rows playing the same instrument end up in one MIDI track. | One MIDI track for each row, so that they can be worked on separately. | No. This is in the file itself. It may be the design, because iSequence does not tie instruments to rows. |
| **S2** | None of the four files has an end marker on any track. The MIDI file standard says it is ["not optional"](https://foldoc.org/pub/misc/midi_file_spec). The MIDI reader built into macOS rejects all four as invalid. After we added the marker to copies, it opened all of them. | A complete file. | No. **This may be why MIDI export seems broken in use.** We have not tried the files in Live or FL Studio. |
| **S3** | A note with velocity 0 is written as a start with velocity 0, which counts as an end. | Leave it out, since it is silent. | No. |

## What Ableton Live and FL Studio do with a MIDI file

From their official documentation. We have not tried either program.

| Topic | Ableton Live | FL Studio |
|---|---|---|
| Opening | Drag it into the Arrangement, or [Create > Import MIDI File][al-files]. | File > Import > MIDI file, or [drop it on the FL Studio desktop][fl-import]. |
| File ending | [`.mid` or `.smf`][al-midi] | [`.mid` only][fl-import], not `.midi`. |
| Keeping tracks apart | A "format 1" file [appears in different tracks][al-midi]. "Format 0" all lands in one. | "Create one channel per track" makes one instrument for [each **MIDI channel**, up to 16][fl-import]. |
| Tempo | [Asks whether to import it][al-tempo]. Choose Yes. | The import page does not mention tempo. |
| Time signature | [Offers to import it][al-arr]. | [An option][fl-import]. |
| Notes with velocity 0 | Not mentioned. | [Read as "end of note"][fl-import], unless an option is changed. |
| Two overlapping notes | Slide on instruments with a glide setting, such as [Drift and Wavetable][al-inst] in mono mode. | Slide in [Mono mode][fl-misc], but not for VST or AU instruments, which have their own settings. |
| Finest time step | Not mentioned for import. | [96 steps a beat][fl-ppq] in a new project, and adjustable. |

Two things follow. Live separates by track and FL Studio by channel, so our file must do **both**. And iSequence, which uses one channel for everything, probably lands in a single FL Studio instrument.

## Ours: MIDI

Everything in this section is **Proposal**, for the first version, apart from two **Decided** points: [only the typed note](#only-the-typed-note) is written, and muted tracks are left out.

### The same code as playback

Playback, audio export and MIDI export must all use the sequencer's own code for the order of steps and their exact times. Breaks, repeats, shuffle and stops are then worked out in one place, and the MIDI file matches the song by design.

Times are counted from the start of the song and rounded only once. iSequence rounds every step down to a whole audio sample. In the longest song at 120 BPM, that would put audio and MIDI almost 0.2 seconds apart.

### Rules

| Topic | What ours does |
|---|---|
| Tracks | One MIDI track for each **pair of row and instrument** that has a note in the file. A row that uses two instruments becomes two tracks, so each can get its own sound. Two rows with the same instrument stay two tracks. |
| Row with mixed instruments | Work out where each note ends **before** splitting the row. A bass note still ends where the lead note on the same row begins. |
| Names | Row, instrument number and instrument name: `T1 02 Lead`. The order is by row, then instrument number. |
| Channels | A different channel for each track, in this order: 1 to 9, 11 to 16, then 10. Channel 10 comes last because General MIDI uses it for drums. |
| More than 16 tracks | Channels are used again from the start. Live should not mind. The window says that FL Studio may join some tracks. |
| File name | Includes the tempo, such as `Example 120 BPM.mid`, in case the other program does not take it from the file. |
| Tempo | One tempo event at the start. |
| Time signature | One 4/4 at the start. Shortened patterns do not change it, so bar lines after them no longer match the patterns. |
| Repeated patterns | Written out in full each time, in song order. MIDI has no "play again". |
| Position markers | A text marker at the start of each column with the numbers of its patterns, such as `Patterns 03, 07`. When there is one pattern, it says `Pattern 03`. It does no harm if a program ignores it. |
| Pattern breaks | As played. Nothing after the break is written, and the next pattern follows at once. A pattern with a break on step 1 is skipped. |
| Note offset | MIDI preserves the delayed start within the shuffled step. |
| Shuffle | In the position of each note, as played. For starts on the grid, reset all note offsets and set shuffle to 0 before exporting. |
| Velocity | The stored number, 1 to 127. Instrument and track volume do not change it. |
| Notes held across patterns | One long note. |
| Muted tracks | **Decided:** left out [as for audio](#what-is-in-the-file), with the same message. The other tracks do not move. |
| Sound and mix | Not written. That includes volume and pan. |

### Which notes are written

Go through each row in playing order and remember what it is **holding**: nothing, or one sound with its instrument and its typed pitch. For each slot, **the first line that fits decides**, and no other line applies:

| Line | The slot has | What happens |
|---|---|---|
| 1 | Nothing | The held sound goes on. |
| 2 | A stop | The held sound ends. Now nothing is held. |
| 3 | A glide note, while a sound is held that has the **same pitch** | Nothing is written. The held sound goes on as one long note. A change in loudness is lost. |
| 4 | A glide note, while a sound is held that has **another pitch** | A new note in the **held** instrument's track, with the glide note's velocity. The note before ends 25 ticks after it starts, so that they overlap and a synth in mono mode can slide. |
| 5 | Any other note, and its instrument exists | The held sound ends. A new note starts in its own instrument's track, and is now held. |
| 6 | Any other note, and its instrument does **not** exist | The held sound ends. Nothing is written, and now nothing is held. |

At the end of the song, every held sound ends with the last step.

**Length** does not shorten a note in the file. When it is over before a glide note comes, that note starts anew, as in playback.

- **Glide note with a missing instrument.** While a sound is held, lines 3 and 4 come first. A glide [keeps the sound that is already playing](feature-spec.md#glide-and-instruments), so the glide note's own instrument is not looked at, whether it exists or not. With nothing held, line 6 applies.
- **An arp note in lines 3 and 4:** for an arp note, they count for each pitch by itself.
- **Glide note after a note with a missing instrument.** Nothing is held, so it is an ordinary note, by line 5 or 6.
- **Velocity 0** needs no line, because songs [cannot hold it](#cells). A glide to velocity 1 follows lines 3 and 4 like any other.
- **A sound that ends by itself,** as drums do with Sustain at 0%, is no longer held from then on. The synth decides when that is, so ask its code. Its note is still written up to the next note or stop, which keeps lengths on the grid.
- **Playback must follow the same lines,** so that song and file agree.

### Only the typed note

**Decided.** The synth can [turn one typed note into a chord](synth-proposal.md#chords-in-detail), but the MIDI file holds only the note in the grid. The rule: "in midi it should only export as the single note trigger in the grid. any chords are being done by the synth and has nothing to do with midi."

So Chord and Roll change nothing in the file, and there is no setting for it. An arp note is the exception. It has a chord of its own, and the file holds that whole chord for the length of the note. The four pitches of an instrument with Arp on stay out, like Chord and Roll. A pitch that is in the chord twice counts once. With all four pitches off, the note is its own key. In a glide, the pitches that both notes have go on as one long note; only the others end and start. MP3 and WAV hold the sound itself, so chords are heard there. Automation notes are not in the MIDI file either; a track that only an automation note opens is in it, as in playback, and WAV and MP3 files sound like playback.

### Exact file layout

| Item | Value |
|---|---|
| Format | Standard MIDI file, format 1 |
| Time unit | 800 ticks a beat, so 200 ticks a step. These are the sequencer's own ticks, so nothing needs rounding. |
| First track | No notes: song title (`FF 03`), tempo (`FF 51`), 4/4 (`FF 58 04 04 02 18 08`), markers (`FF 06`) |
| Tempo value | 60,000,000 ÷ BPM, rounded to the nearest whole microsecond. That makes the file drift from the audio by up to half a microsecond a beat: 1.3 ms after 3,000 beats at 140 BPM, and 2 ms at worst, at the end of the longest song. Nobody can hear it, so nothing corrects it. |
| Other tracks | Name (`FF 03`), then notes |
| End | Every track ends with `FF 2F 00`, at the end of the last step |
| Text | UTF-8 |
| Even steps | Late by as many ticks as the shuffle percentage. That is 100 at full shuffle. |
| Pattern length | 200 ticks for each step. If the number of steps is odd, add the same delay once, because the pattern ends on a long step. |
| Glide overlap | 25 ticks, an eighth of a step. That is shorter than the shortest step, and exactly 3 units at FL Studio's usual 96 a beat. |
| Events at the same tick | Note ends before note starts |
| Note ends | Real note-off events (`8n`, release velocity 64), not starts with velocity 0 |

### Worked example

The [example song](#example) must give a file with 4 tracks and these notes. Shuffle 50 makes even steps 50 ticks late. Pattern 00 has 11 steps, so it lasts 11 x 200 + 50 = 2,250 ticks.

| MIDI track | Channel | Pitch | Velocity | Starts | Ends | Why |
|---|---|---|---|---|---|---|
| `T1 01 Bass` | 1 | 48 | 127 | 0 | 825 | Overlaps the glide note by 25 |
| | | 55 | 100 | 800 | 1,600 | Ended by the lead note on the same row |
| | | 48 | 127 | 2,250 | 3,075 | Pattern 00 again |
| | | 55 | 100 | 3,050 | 3,850 | |
| | | 48 | 127 | 4,500 | 10,900 | Held to the end of the song |
| `T1 02 Lead` | 2 | 72 | 90 | 1,600 | 2,000 | Ended by the stop on step 11 |
| | | 72 | 90 | 3,850 | 4,250 | |
| `T3 02 Lead` | 3 | 72 | 64 | 4,750 | 5,150 | Steps 2 and 4 are both late by 50 |

Markers are at 0, 2,250 and 4,500. Every track ends at 10,900 ticks, which is 6.8125 seconds.

These figures come from a small trial program that followed the rules above. The MIDI reader built into macOS opened its file without errors.

### Small cases with exact results

One row, 120 BPM, no shuffle, and a break on step 5, so the song lasts 800 ticks. Every note has velocity 100 unless it says otherwise. `60(1)` is a note with pitch 60 and instrument 1, `~64(2)` is a glide note, `x` is a stop and `.` is empty.

The instruments: 1 and 2 are plain. 3 has Chord Major. 4 has Chord Major and Roll 3. 5 is plain with Sustain 0%, Attack 1 ms and Decay 60 ms, so it ends by itself after about 0.1 seconds. 9 does not exist.

| Steps 1 to 4 | Notes in the file, as instrument: pitch start-end | What it checks |
|---|---|---|
| `60(1) ~60(1) . .` | 1: 60 0-800 | Same pitch. Also when the glide note has velocity 1. |
| `60(1) ~60(9) . .` | 1: 60 0-800 | Same pitch, missing instrument |
| `60(1) ~64(9) . .` | 1: 60 0-225, 64 200-800 | Other pitch, missing instrument |
| `60(1) 64(9) ~67(2) .` | 1: 60 0-200; 2: 67 400-800 | A missing instrument leaves nothing held |
| `60(1) 64(9) ~67(9) .` | 1: 60 0-200 | Nothing held, missing instrument |
| `60(1) x ~60(2) .` | 1: 60 0-200; 2: 60 400-800 | Glide after a stop |
| `60(1) ~60(1) ~64(2) .` | 1: 60 0-425, 64 400-800 | A joined note, then a real glide |
| `60(5) ~64(2) . .` | 5: 60 0-200; 2: 64 200-800 | The first sound has ended by itself |
| `60(3) ~64(2) . .` | 3: 60 0-225, 64 200-800 | A chord sound: only the typed notes |
| `60(4) x . .` | 4: 60 0-200 | A chord sound with Roll: only the typed note |

The same trial program gives these results. In a file where the glide note of `60(1) ~64(1) . .` has velocity 0, the result is 60 from 0 to 225, then 64 from 200 to 800 with velocity 1, and one repair is reported.

### What MIDI cannot carry

The export window says this in one line: "MIDI carries the notes, not the sounds."

- **The synth sound.** Every track needs an instrument in Live or FL Studio. Until then it is silent, or plays some default sound.
- **The glide itself.** The file only shows which notes are joined. Glide has to be turned on, and its time set, in the new instrument.
- **The mix:** volumes and pan.
- **What a sound does to its note.** The synth can shift a sound (Tune and Fine), turn one note into a chord (Chord and Roll) and move its pitch (sweep and LFO). The file holds [only the typed note](#only-the-typed-note). The same goes for a step sequencer inside a sound, later.
- **The patterns.** The file is one long line of notes, not a set of patterns.
- **The same note names.** Programs number octaves differently. Middle C is `C-2` here and usually C3 in Live and C5 in FL Studio. It is the same note.

### How a test file is opened

Put these steps behind a Help link in the export window.

- **Ableton Live:** drag the file into the Arrangement, answer Yes to the tempo question, then put an instrument on each track.
- **FL Studio:** File > Import > MIDI file, turn on "Create one channel per track", set the tempo shown in the file name, then replace each instrument.

---

# 5. How to test this

No test here needs ears or a person, except the short list at the end. All run without a sound device.

## Saving and the project file

| Test | Passes when |
|---|---|
| Round trip | 1,000 random songs, from a fixed starting number, are saved and opened. Every value is the same. Only empty patterns that the song does not use are gone. |
| Same bytes, any language | Saving a song twice gives identical files, also with the computer set to a language that uses decimal commas. |
| Same sound | Audio made before saving and after opening is identical, sample for sample. |
| The example in this document | Opens without repairs and gives the MIDI notes in the table above. |
| Range of each field | For every field: lowest, highest, just outside, missing and wrong kind each give the result in the tables. Velocity 0 becomes 1 and is reported. A pattern with the number 1,000 is dropped and reported, and so is every slot that names it. |
| Largest song | 1,000 full patterns, 500 columns, 99 instruments and 200 saved sounds, each sound with unknown settings at the limit. It opens, saves and opens again. So does the one with the most values: every unknown setting is full of empty lists. |
| At the limit | Unknown settings of exactly 262,144 bytes and 32 levels, measured in the song. As a song and as a preset, they load, save and open again with every value the same. |
| Over a limit | Each is refused, and the song, its undo list, the dot and all files stay as they were. In a song and in a preset: one byte or one level more. In a preset: 32 levels of its own, and 23,000 zeros. In a song: 501 columns, and 100,000 levels. |
| Later features | A file with an unknown control holding a list, an unknown waveform and a newer `synthVersion` opens and plays. All three are reported, and all are still there after saving. The same goes for a song and a sound with four oscillators, each with a drawn wave of 1,024 points, also after another setting of the sound was changed. |
| Permanent ids | The ids of all controls and choices are compared with a list kept in the tests. Adding one is fine. The test fails if one is renamed or removed. |
| Mute and solo | For every track, both come back as they were saved. Changing one shows the dot. |
| Versions | One sample song and preset of every version ever released stay in the tests. They must open and give the same notes, timing and levels as before. |
| Newer files | A made-up newer file is opened or refused according to `oldestReader`, with the right message. The file is unchanged afterwards. |
| Preset changed later | Save a song, change the preset it came from, and open the song. It sounds as it did. |
| Damaged files | The example, cut off at every possible length, never crashes and never replaces the open song. |
| Random damage | Randomly changed files are opened for 10 minutes with memory checks turned on. No crash, and no memory growth. |
| Stopped anywhere | The app is killed before, during and after each step of a save, for a new file and for replacing one, and again while the next start settles it. Then the own name has the whole old file, the whole new one, or nothing if there was none before. Unless it is the new one, the recovery copy is offered. No backup or note is left. A temporary file is left only if the app was killed before step 3 was done, or could not delete it then. In both cases the app says where it is. |
| A step fails | All file calls go through a small layer that a test can replace. Each call fails in turn: full disk, file in use, no permission, drive gone. It goes on failing until the third start. As long as step 5 cannot finish, the note stays and nothing more is deleted. After that, the result is as above. |
| Others at work | After each stop, and before the next start, another program takes the name, or changes or deletes the new file, the temporary file or the backup. No file that it changed is deleted. The recovery copy is offered, unless the new file is in place or the copy had gone before that. No test puts a file there between the last look and the deletion, because that is a [known limit](#six-rules-that-are-always-true). |
| Temporary file without a checksum | A save is stopped after step 2, before the check. The temporary file is left as it is, changed, or replaced by another song. The next start does not delete it, says where it is, and offers the recovery copy. |
| Temporary file cut short | The first save of a song is stopped right after step 3. Then the temporary file is cut in half, or replaced by another song. The next start leaves it alone, says where it is, and offers the recovery copy. |
| Name taken at the last moment | Another program puts its own file under the song's name after the look in step 4: in place of the old file right before the first rename, or under the free name right before the second. In another run it takes the backup name. Its file is still there afterwards, unchanged and under the name it took. The song is not saved, and the app asks again. If the old file already had the backup name, it is still there too, and the app says so. |
| A drive that cannot rename safely | On a Mac, with small disk images in ExFAT and FAT32 format: Save and every export work there, nothing is left behind, and Rename is refused. The same holds for an own sound that cannot move to another folder and a folder of sounds that cannot get another name. |
| An export changes nothing else | Save A, edit to B, wait for the recovery copy of B, and export a project copy. Save still goes to the file with A, the dot shows, closing the song asks whether to save, and after a crash the next start offers B. The same holds for WAV, MP3 and MIDI, for an export that fails, and for one that a crash cuts short. |
| Late save | A save of state A is held back. The song is edited to B, and a recovery copy of B is written. Then the save ends. The file holds A, the dot shows, and a restart offers B. The next Save writes B, and the dot goes. |
| Undo during a save | The file holds A. B is being saved, and undo brings back A. The dot stays. When the save ends, the file holds B, the dot still shows, and a new recovery copy holds A. |
| Late recovery copy | The copy of B is held back until the copy of C is complete. Then B finishes, and the app is killed. The next start offers C. |
| Don't save, and deleting fails | One recovery copy is on the disk, and the copy of B is held back just before it gets its name. The user chooses Don't save, and deleting fails. The app says so, and the song stays open. Deleting works again, and Try again closes the song. Now B is let go, and the app is killed. The next start offers nothing. |
| Undo or Save, and deleting fails | The same, with undo to the saved song and with a save instead of Don't save. The dot stays until the copies are gone. |
| Saved, but not finished | The file holds A. B is saved, but the backup cannot be deleted. Undo brings back A. The dot stays, also when the backup is gone later, because the file holds B. |
| Saved, and then removed | The same up to the backup that cannot be deleted. Then somebody deletes the file with B. When the app can tidy up, the backup with A and the recovery copy of B stay, and so does the dot. The same if the file is deleted, changed or out of reach before undo brings back the saved song. |
| Only whole file of a stopped save | A save has replaced a file, and its drive goes away so the own name and the backup are gone. The temporary file is the only whole one. The next start gives it the own name if its checksum fits, and never deletes it; if it does not fit, it stays, the app says where it is, and the recovery copies stay. |
| Recover, then the drive is back | A save has worked, but at the next start its drive is gone. The user recovers an older copy and edits it, and a new copy is written. The drive comes back, the save is settled, and the app is killed. The next start offers the new copy. |
| Recover, then the songs come over | A song in the old folder has unsaved work when the app is killed. The new release recovers it and brings the songs over. Save changes the file here and none in the old folder. The same if the name is taken here, if the file came at an earlier start and was changed here since then, if it came twice, if equal songs came with it, if the app is killed before Save, if two songs are recovered, and if Replace is pressed just when the songs come. If the file here is deleted or renamed, or a link leads from there or from a folder around it to another song, Save asks for a name: before the start, after Recover, while the app asks, and after a kill. Each call of the disk fails once while the app looks for the file. Then it finds the right one or says that it does not know. |
| A slow drive with other songs | The songs are still coming when somebody presses Save for a recovered song. Save says that nothing was saved. Other name saves, and so does Save before Close. When the songs have come, neither the old file nor the one here has changed. |
| Recovered songs at random | Songs with equal and different content are brought over from two folders, and changed, replaced or deleted in all of them. Then one is recovered and saved. That changes one file at most: the one that the note names, the old one if nothing is noted, or a new one. |
| Read in part, then the songs come over | A damaged song is recovered and its file is brought over. Save, Save as and Export project file refuse the old file and the one here, before and after the app is killed, and also when the note here is deleted or cannot be read. Both stay as they are, and so do existing projects in Songs and Exports. A free name works. |
| A song gets another name | Stopped before, during and after each step, with a full drive, and with each call failing. The song is complete under one of the two names, the other files in the folder have the same bytes, and the next start offers newer work for the file that is there. The same with capitals only, a name that is taken or a link, a read-only file or folder, a file in use, and one that was deleted or changed. Another song may get the old name right after that. |
| A song gets another name, and its spare copy | The copy follows, in whatever order the app hears of it, and nobody is asked about a lost song. The same after a stop or a failure at each call, and when another copy has the new name. |
| Stick gone, then Save as | A save to a USB stick has worked, but the stick is pulled out before that is known. The dot stays. Save as to the desktop works, and the dot goes. Edit, and put the stick back: the first save is settled, the dot still shows, and undo to the song on the desktop removes it. |
| Two open notes | A save has put B in place of A, but its result is not known yet. The next save, of C, is killed between its two renames. The next start puts B back, not A, also when the first try to rename fails. |
| Killed at random | 10,000 random runs of edits, undo, redo, saves to two places, exports, renames and Don't save, with late copies and failing calls, each killed at a random moment. **Without a dot,** nothing is offered, and the file holds the song on the screen. **With a dot,** the newest finished copy is offered, or the file holds that song or a later one. |
| Crash | A test program changes a song and is killed after 11 seconds. The next start offers a copy with that change. |
| Other programs' files | A small text file for 3D films and binary files, small and over 128 MB, get our endings. Each is refused with the message for a file that is not ours. The list of sounds does not read the large ones to their end. Save as, a new sound with the same name, renaming, a backup and the start after a crash leave them as they are. |
| Another version, with another name | A private folder is written by hand, as an app with another name and other endings leaves it: a recovery copy, and a save that was cut short. The copy is offered with its title and place, and the save is put right. |
| Bringing songs over: stopped, or a full drive | The app is stopped before, during and after each step, and at each pair of steps. From each step on, the drive is full, is gone or refuses. After each of these, all originals are unchanged, and nothing that has the name of a song is incomplete. The next start brings the rest. Then every song and sound is there byte for byte, with its date. |
| Bringing songs over: what is there already | Equal names with equal and with other content, names that differ only in capitals, and a real "Bus 2". Nothing is replaced, and nothing comes twice. |
| Bringing songs over: several folders | Three releases in a row, with changes in the old and in the new ones. A folder inside the other one, both the same one under two names, a program among other people's files, and links that lead out or back. Two copies of the app at once. |
| Bringing songs over: at random | Four folders in which songs are saved, deleted and brought over in random order, with stops and failing calls. No state of a song that somebody saved gets lost, and no deleted one comes back. |
| Unsaved dot | It appears after a change, goes after a save, and goes when undo reaches the saved state. |
| File names | `CON`, `a/b`, `...`, an empty title, an emoji and 300 letters all give names that Windows accepts. |
| Versions in file names | Each name under [Versions in file names](#versions-in-file-names) is what it says there, alone and beside the others. Whichever name of a folder one asks about, the same names are one song, and the next name is free. |

## MP3 and WAV

| Test | Passes when |
|---|---|
| WAV matches playback | The sequencer plays into memory. The WAV has the same samples, apart from rounding and the fade at the very end. |
| Length, stop exactly | The file has the length worked out separately from tempo, shuffle and steps, within 1 sample, also for the longest song. |
| Master volume | In a song that stays below the limiter, every sample at 50% is half of what it is at 100%, apart from rounding. |
| Muted tracks | With track 3 muted, and then with track 5 on solo, the WAV has the same samples as playback. The app names the tracks left out. A break on a muted track still shortens its pattern, and a long sound on it does not make the file longer. |
| Length, fade out | A song ends on a held note. With a Release of 2 seconds, the file goes on for 3.33 seconds, within 0.1, until the voice has ended. With 10 seconds, it stops at the longest tail. |
| Silent, then back | The song is one held note of 625 ms, with a square LFO on Volume at 1 Hz and 100%, and a Release of 2 seconds. It is silent when the song ends, and heard again from 1 second on. The file goes on for the same 3.33 seconds. |
| Note positions | A short click on every step appears where expected, to the sample. The first one is at the very first sample. |
| Loud song | 8 loud tracks at 100% through the mixer stay at or below -1 dBFS, and no message appears. |
| Safety net | A signal above 0 dBFS is put in after the limiter. The loudest sample in the file is at -1 dBFS, and the message gives the right amount. |
| Choices | The first time, Export alone gives a 16-bit WAV that fades out. Whatever is chosen is in the file: the bits in its header, and exactly the length of the song with the last 5 ms fading to zero. The last choices are back after a restart. With a damaged or an old settings file, they are the defaults. Cancel and Escape leave no file and no setting. All of it works with the mouse and with the keyboard, at the usual size and at 768 x 480. When a screen reader picks an option, the other ones of that row go off. |
| Same bytes | Exporting twice gives identical WAV files. |
| Cancel | Cancelling at 1%, 50% and 99% leaves no new file, and an older file is unchanged. On a Mac, before the user cancels, another program **replaces** the unfinished file: its file is kept, and the app says where it is. In another run it **writes into** the unfinished file without replacing it: the file is deleted, with what was written into it. On Windows, both attempts fail. |
| MP3 | Read back with a separate decoder: right length within 0.1 seconds, clicks in the right places after allowing for the start gap, level within 1 dB. |
| No MP3 encoder | A switch in the tests makes Windows' answer "none". The app still starts, WAV works and the message appears. |
| An MP3 encoder that refuses | One that knows no MP3 is put first in Windows' list. The next one is used. |

The MP3 tests need Windows with the encoder. The hosted Windows build machines have it, so the tests fail there without it. If it is missing on another computer, the tests in `export/mp3` must report **skipped**, never passed. If there is one that does not start, they fail everywhere.

## MIDI

| Test | Passes when |
|---|---|
| Example song | The file has exactly the notes, ticks, names and channels in the [worked example](#worked-example). |
| Small cases | Each line of the [table of small cases](#small-cases-with-exact-results) gives exactly those notes and no others. |
| Matches playback | For 1,000 random songs, the test takes the sequencer's own events and applies the [lines above](#which-notes-are-written) with a second program, written separately. It compares the finished notes: track, pitch, velocity, start and end. So notes that are left out or joined are checked too, not only counted as differences. The songs must include same-pitch glides, missing instruments, stops, breaks, and sounds with Chord and Roll. |
| Chords | Turning Chord or Roll on or off in a song leaves its MIDI file exactly the same, byte for byte. In the WAV file, the chord is there. |
| Tempo value | For each of the 241 tempos, the stored number is the one in the [layout](#exact-file-layout). |
| Muted tracks | The same two cases as for audio. The tracks left out have no notes in the file, and every other note is at the same tick as without mute and solo. |
| Matches audio | For **every** click in a WAV of the same song, its tick gives the exact time: tick × 60 ÷ (800 × BPM) seconds. The click is within 1 sample of that. A test that uses the tempo stored in the file instead must allow, at each click, for the rounding up to there: beats so far × the difference between the stored and the exact tempo value. One fixed allowance is not enough. Try 140 BPM beyond 3,000 beats, and 277 BPM, the worst case, for the longest song. |
| Valid file | A reader that we did not write, such as JUCE's, opens it. Every track has one end marker. Every note start has one end, and no track starts a pitch that it is already sounding. |
| Rules | One small song for each row of the rules table, such as a break on step 1, a row with mixed instruments, a note held across patterns, and 17 tracks. |

## Needs a person, once

- Open one test file in Live and in FL Studio and say whether the tracks are separate, the names and tempo are right, and a mono synth glides.
- Someone runs the app on a Windows N edition.
- Listen to one MP3 at each quality.

---

# Could not confirm

- **Live and FL Studio were not tried.** Everything about them is from their documentation. In particular we do not know whether FL Studio takes the tempo from the file, whether either shows our track names, markers or accented letters, and whether the empty first track shows up as a track.
- Whether Live or FL Studio reject iSequence's MIDI files because of the missing end marker. The macOS reader does.
- Whether FL Studio really separates by channel rather than by track. Its manual uses both words. Our file works either way, up to 16 tracks.
- Rounding in FL Studio. At its usual 96 steps a beat, shuffled notes could move by up to about 3 milliseconds at 120 BPM. That is our own estimate.
- The MIDI standard itself needs a login at midi.org, so we used a public copy of its text.
- What iSequence does with unsaved changes, with two songs of the same title, and with a selection when exporting.
- What an HSQ file contains.
- How renaming, deleting through the open file and forcing files onto the disk work on Windows with network drives, USB sticks and folders that OneDrive keeps in sync, and on a Mac with network drives.
- Whether a tester's computer has another program for `.rib` or `.bit` files. Then a double click on a song may start that one.
- A song whose time cannot be read is left out of the song list. Nothing is lost on the disk.

# Open questions

Building goes on with the suggested answer until you say otherwise. Questions 6 to 8 in the [feature spec](feature-spec.md#open-questions) are also about export and are not repeated here.

**Saving**

1. If you close iSequence without saving, is your song still there next time? Should ours do the same? *Suggested: ours asks whether to save, and brings your work back after a crash.*
2. *Answered:* our song files end in `.rib` and our sound files in `.bit`. See [the endings](#the-file-itself).

**MP3 and WAV**

3. Do you often export only part of a song? *Suggested: whole songs first, parts later.*
4. Which Windows do you have? In Settings > System > About, does the edition end in "N"? *Suggested: nothing to do unless it does. Then MP3 needs a free extra from Microsoft.*

**MIDI**

5. If one row uses two instruments, should it become two tracks in Live or FL Studio? *Suggested: yes, so each can have its own sound.*
6. Should shuffle be built into the notes, or should they sit straight on the grid so that you can add swing yourself? *Suggested: built in, so it matches what you hear.*
7. For glides, we make the two notes overlap a little, so that a mono synth slides between them. Does that suit the synths you use? *Suggested: yes. Tell us if you see something odd.*
8. Do iSequence's own MIDI files open in Live and FL Studio for you? What goes wrong? *We found that they are missing a required part, and would like to know if that is the problem you see.*

[m13]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf#page=13
[m41]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf#page=41
[m53]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf#page=53
[m54]: https://www.beepstreet.com/iseqhd/iSequence%20for%20iPad%20user%20manual%20printable.pdf#page=54
[as]: https://apps.apple.com/us/app/isequence-hd/id369873168
[al-files]: https://www.ableton.com/en/live-manual/12/managing-files-and-sets/
[al-arr]: https://www.ableton.com/en/live-manual/12/arrangement-view/
[al-inst]: https://www.ableton.com/en/live-manual/12/live-instrument-reference/
[al-midi]: https://help.ableton.com/hc/en-us/articles/209068169-Understanding-MIDI-files
[al-tempo]: https://help.ableton.com/hc/en-us/articles/360003387979-Importing-a-tempo-map
[fl-import]: https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/automation_midiimport.htm
[fl-misc]: https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/chansettings_misc.htm
[fl-ppq]: https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/songsettings_settings.htm
[ms-temp]: https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-gettemppath2w
[ms-rights]: https://learn.microsoft.com/en-us/windows/security/application-security/application-control/user-account-control/how-it-works
[ms-raised]: https://learn.microsoft.com/en-us/windows/win32/api/winnt/ne-winnt-token_elevation_type
[ms-protection]: https://learn.microsoft.com/en-us/windows/security/application-security/application-control/administrator-protection/
[ms-paths]: https://learn.microsoft.com/en-us/windows/win32/fileio/maximum-file-path-limitation
[ms-move]: https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-movefileexw
[ms-delete]: https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-setfileinformationbyhandle
[ms-create]: https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-createfilew
[stl-rename]: https://github.com/microsoft/STL/blob/main/stl/src/filesystem.cpp
