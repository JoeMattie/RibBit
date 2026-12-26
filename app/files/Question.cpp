#include "Question.h"
#include "ExportChoices.h"
#include "Paths.h"
#include "songfile/storage/SafeSave.h"

namespace iconsequence::questions {

namespace {
const auto recycleBin =
#if JUCE_WINDOWS
    "Recycle Bin";
#else
    "Trash";
#endif

// The title of a recovered song is empty when the app cannot read what was written down with the copy.
juce::String quotedOrTheSong(const juce::String& title)
{
    return title.trim().isEmpty() ? juce::String{"The song"} : quoted(title);
}

juce::String nameOf(const std::filesystem::path& path)
{
    return fileOf(path).getFileName();
}

juce::StringArray namesOf(const std::vector<std::filesystem::path>& paths)
{
    juce::StringArray names;
    for (const auto& path : paths)
        names.add(fileOf(path).getFullPathName());
    return names;
}

// For a song, the storage offers another folder. Nobody can choose one for an own sound, so this says what helps there.
juce::String reasonForSound(const Error& error)
{
    const auto reason = toText(error.message);
    if (reason.startsWith("Files cannot be saved safely on this drive."))
        return "Files cannot be saved safely on the drive with your Sounds folder. A sound that a song uses is saved "
               "with the song.";
    return reason.replace(toText(cannotSave(DiskResult::notAllowed).message), // It can come after other words.
                          "The app may not write in your Sounds folder. Make the folder writable again first.");
}

juce::String reasonFor(const std::filesystem::path& file, const Error& error)
{
    const auto isSound = fileOf(file).hasFileExtension(toText(soundFile.ending));
    return isSound ? reasonForSound(error) : toText(error.message);
}

juce::String dayAndTime(juce::Time time)
{
    return time.toString(true, true, false);
}

bool isOwnSound(const std::string& name)
{
    return toText(name).endsWithIgnoreCase(toText(soundFile.ending));
}

// "Band/Tour" for "Songs/Band/Tour.rib".
juce::String shortNameOf(const std::string& nameInHome)
{
    const auto name = toText(nameInHome).upToLastOccurrenceOf(".", false, false);
    const auto isInside = name.startsWithIgnoreCase("Songs/") || name.startsWithIgnoreCase("Sounds/");
    return isInside ? name.fromFirstOccurrenceOf("/", false, false) : name;
}

juce::String lineFor(const std::string& nameInHome)
{
    return shortNameOf(nameInHome) + (isOwnSound(nameInHome) ? " (sound)" : "");
}

// What a text calls songs, own sounds, or both.
class Kinds {
public:
    explicit Kinds(const std::vector<std::string>& names)
        : sounds(static_cast<size_t>(std::ranges::count_if(names, isOwnSound))), songs(names.size() - sounds)
    {
    }

    juce::String one() const { return pick("song", "sound", "song or sound"); }
    juce::String all() const { return pick("songs", "sounds", "songs and sounds"); }
    juce::String folder() const { return pick("folder Songs", "folder Sounds", "folders Songs and Sounds"); }
    juce::String folderBeside() const { return pick("Songs folder", "Sounds folder", "Songs and Sounds folders"); }
    juce::String count() const
    {
        const auto countOf = [](size_t number, const char* what) {
            return juce::String{number} + " " + what + (number == 1 ? "" : "s");
        };
        const auto both = countOf(songs, "song") + " and " + countOf(sounds, "sound");
        return pick(countOf(songs, "song"), countOf(sounds, "sound"), both);
    }
    juce::String pathIn(const AppFolders& folders) const
    {
        return pick(folders.songs.getFullPathName(), folders.sounds.getFullPathName(), folders.home.getFullPathName());
    }
    // The folder that all of them were in.
    juce::File placeIn(const HomeOfSongs& home, const std::vector<std::string>& names) const
    {
        const auto folder = std::string{sounds == 0 ? songsInHome : songs == 0 ? soundsInHome : std::string_view{}};
        const auto isInside = [&](const std::string& name) { return name.starts_with(folder + "/"); };
        return fileOf(!folder.empty() && std::ranges::all_of(names, isInside) ? home.at(folder) : home.folder);
    }

private:
    juce::String pick(const juce::String& forSongs, const juce::String& forSounds, const juce::String& forBoth) const
    {
        return sounds == 0 ? forSongs : songs == 0 ? forSounds : forBoth;
    }

    size_t sounds;
    size_t songs;
};

void addLines(juce::StringArray& all, const ReportLines& some)
{
    for (const auto& line : some.kept())
        all.add(toText(line));
    if (some.count() > some.kept().size())
        all.add("And " + juce::String(some.count() - some.kept().size()) + " more.");
}

Question message(const juce::String& title, const juce::String& text, const juce::StringArray& lines = {})
{
    return {.title = title, .text = text, .lines = lines, .answers = {{"OK"}}, .escape = 0};
}

// "track 3" or "tracks 1, 3 and 4", counted from 1 as on screen.
juce::String nameTracks(const std::vector<int>& tracks)
{
    juce::StringArray numbers;
    for (const auto track : tracks)
        numbers.add(juce::String{track + 1});
    const auto last = numbers.size() - 1;
    return last == 0 ? "track " + numbers[0]
                     : "tracks " + numbers.joinIntoString(", ", 0, last) + " and " + numbers[last];
}
} // namespace

juce::String quoted(const juce::String& text)
{
    constexpr juce::juce_wchar opening = 0x201c, closing = 0x201d;
    return juce::String::charToString(opening) + text + juce::String::charToString(closing);
}

Question saveChanges(const juce::String& title)
{
    return {.title = "Save changes to " + quoted(title) + "?",
            .text = "If you don't save, what you changed since the last save is lost.",
            .lines = {},
            .answers = {{"Save"}, {"Don't save", true}, {"Cancel"}},
            .escape = 2};
}

Question copyStaysBehind()
{
    return {.title = "The recovery copy could not be deleted.",
            .text = "If you close the song anyway, the app may offer it again the next time it starts.",
            .lines = {},
            .answers = {{"Try again"}, {"Cancel"}, {"Close anyway", true}},
            .escape = 1};
}

Question fileChangedOnDisk(const juce::String& fileName)
{
    return {.title = quoted(fileName) + " was changed somewhere else.",
            .text = "The file is not the one that you opened or saved here last. Save as keeps both. Replace throws "
                    "away what is in the file now.",
            .lines = {},
            .answers = {{"Save as"}, {"Replace", true}, {"Cancel"}},
            .escape = 2};
}

Question nameIsTaken(const juce::String& fileName)
{
    return {.title = "There already is a file called " + quoted(fileName) + ".",
            .text = "Replace throws away what is in that file now.",
            .lines = {},
            .answers = {{"Replace", true}, {"Other name"}, {"Cancel"}},
            .escape = 2};
}

Question fileIsReadOnly(const juce::String& fileName)
{
    return {.title = quoted(fileName) + " is read-only.",
            .text = "The song cannot be saved over it. Save it under another name or in another place.",
            .lines = {},
            .answers = {{"Save as"}, {"Cancel"}},
            .escape = 1};
}

Question cannotSaveThere(const Error& error)
{
    return {.title = "Nothing was saved.",
            .text = toText(error.message),
            .lines = {},
            .answers = {{"Other place"}, {"Cancel"}},
            .escape = 1};
}

Question couldNotSave(const juce::String& fileName, const Error& error)
{
    return {.title = quoted(fileName) + " was not saved.",
            .text = toText(error.message),
            .lines = {},
            .answers = {{"Try again"}, {"Other place"}, {"Cancel"}},
            .escape = 2};
}

Question couldNotReplace(const juce::String& fileName)
{
    return {.title = "Nothing was saved.",
            .text = quoted(fileName) +
                    " cannot be replaced, because RibBit cannot read it. Another program may be using it. Close it there "
                    "and try again, or choose another name.",
            .lines = {},
            .answers = {{"Try again"}, {"Other name"}, {"Cancel"}},
            .escape = 2};
}

Question replaceWithRecovered(const juce::String& fileName)
{
    return {.title = "Replace " + quoted(fileName) + " with the recovered song?",
            .text = "The file can hold newer work than the recovered song, for example from another computer. Save as "
                    "keeps both. Replace throws away what is in the file now.",
            .lines = {},
            .answers = {{"Save as"}, {"Replace", true}, {"Cancel"}},
            .escape = 2};
}

Question savingLosesParts()
{
    return {.title = "Part of this song cannot be saved.",
            .text = "The song comes from a newer version and has parts that this version does not know. They will be "
                    "missing from the file you save. The original stays as it is.",
            .lines = {},
            .answers = {{"Save as"}, {"Cancel"}},
            .escape = 1};
}

Question nothingToExport(const Error& why)
{
    return message("There is nothing to export yet.", toText(why.message));
}

Question exportSound(const ExportOffer& offer)
{
    return {.title = "Export WAV or MP3",
            .text = {},
            .lines = {},
            .answers = {{"Export"}, {"Cancel"}},
            .escape = 1,
            .exportOffer = std::make_shared<ExportOffer>(offer)};
}

juce::String exporting(const juce::String& fileName)
{
    return "Exporting " + quoted(fileName);
}

juce::String leftOut(const LeftOutTracks& tracks)
{
    juce::StringArray parts;
    if (!tracks.muted.empty())
        parts.add(nameTracks(tracks.muted) + " (muted)");
    if (!tracks.throughSolo.empty())
        parts.add(nameTracks(tracks.throughSolo) + " (another track is on solo)");
    return parts.isEmpty() ? juce::String{} : "Left out: " + parts.joinIntoString(", ") + ".";
}

Question exported(const juce::File& file, const juce::String& leftOut)
{
    const auto folder = file.getParentDirectory();
    return {.title = "Exported " + quoted(file.getFileName()) + ".",
            .text = "It is in the folder " + quoted(folder.isRoot() ? folder.getFullPathName() : folder.getFileName()) +
                    "." + (leftOut.isEmpty() ? leftOut : "\n" + leftOut),
            .lines = {},
            .answers = {{"OK"}, {"Show in folder"}},
            .escape = 0};
}

Question exportStillRuns(const juce::String& fileName)
{
    return {.title = quoted(fileName) + " is still being exported.",
            .text = "If you close the app now, the export is cancelled and there is no new file.",
            .lines = {},
            .answers = {{"Keep exporting"}, {"Cancel export", true}},
            .escape = 0};
}

Question couldNotOpen(const juce::String& fileName, const Error& error)
{
    return message(quoted(fileName) + " was not opened.",
                   toText(error.message) + "\nThe song that was open is still open.");
}

bool hasSomethingToSay(const ReadReport& report)
{
    return report.keepOriginal();
}

Question openedWithReport(const juce::String& fileName, const ReadReport& report)
{
    juce::StringArray lines;
    addLines(lines, report.newerParts);
    addLines(lines, report.repairs);
    return message(
        quotedOrTheSong(fileName) + " is open, but not everything is as it was.",
        toText(openingMessage(report, songFile)) + "\nThe file stays as it is. Save will ask for a new name.", lines);
}

Question deleteSong(const juce::String& fileName, bool isOpen)
{
    return {.title = "Move " + quoted(fileName) + " to the " + recycleBin + "?",
            .text = isOpen ? "This is the song that is open. It stays open, but it has no file until you save it again."
                           : "You can get it back from there.",
            .lines = {},
            .answers = {{"Delete", true}, {"Cancel"}},
            .escape = 1};
}

Question couldNotDelete(const juce::String& fileName)
{
    return message(quoted(fileName) + " was not deleted.",
                   juce::String("The system did not move it to the ") + recycleBin + ". The file is still there.");
}

Question recoverSong(const LeftCopy& copy)
{
    const auto title = toText(copy.title).trim();
    const auto made = copy.secondsSince1970 == 0
                          ? juce::String{"There is a copy, but it is not known from when."}
                          : "There is a copy from " + dayAndTime(juce::Time{copy.secondsSince1970 * 1000}) + ".";
    juce::String file;
    if (copy.original.empty() && copy.originalUnknown)
        file = "It is not known where it was saved. Save will ask for a new name.";
    else if (copy.original.empty()) // It never had a file, or the app does not know which one is its own by now.
        file = "The app does not know of a file with this song. Save will ask for a name.";
    else if (copy.originalSaved)
        file = "Its file " + quoted(nameOf(copy.original)) + " was saved on " +
               dayAndTime(timeOf(*copy.originalSaved)) + ".";
    else
        file = "It is not known when its file " + quoted(nameOf(copy.original)) + " was last saved. It may be gone.";
    return {.title = title.isEmpty() ? juce::String{"Recover an unsaved song?"} : "Recover " + quoted(title) + "?",
            .text = "The app stopped before this song was saved. " + made + "\n" + file,
            .lines = {},
            .answers = {{"Recover"}, {"Delete", true}, {"Later"}},
            .escape = 2};
}

Question couldNotRecover(const juce::String& title, const Error& error)
{
    return message(quotedOrTheSong(title) + " could not be recovered.",
                   toText(error.message) + "\nThe copy is kept, and the app offers it again next time.");
}

Question copyNotDeleted()
{
    return {.title = "The recovery copy could not be deleted.",
            .text = "If it stays, the app asks about it again next time.",
            .lines = {},
            .answers = {{"Try again"}, {"Later"}},
            .escape = 1};
}

Question bringBackSongs(const SongsToBringBack& found, const AppFolders& folders)
{
    juce::StringArray lines;
    for (const auto& song : found.songs)
        lines.add(lineFor(song.name) + (song.changed ? ", " + dayAndTime(timeOf(*song.changed)) : juce::String{}));
    const auto names = found.names();
    const Kinds kinds{names};
    const auto isOne = names.size() == 1;

    const auto gone = (isOne ? "This " + kinds.one() + " is" : "These " + kinds.all() + " are") + " no longer in " +
                      kinds.placeIn(found.lost.home, names).getFullPathName() + ".";
    const auto date = found.songs.front().changed;
    const auto made = !isOne ? juce::String{"RibBit has a copy of each one from when it was last saved."}
                      : date ? "RibBit has a copy from " + dayAndTime(timeOf(*date)) + ", when it was last saved."
                             : juce::String{"RibBit has a copy, but it is not known from when."};
    const auto isInDocuments = folders.home == folders.homeInDocuments;
    const auto target = isInDocuments ? kinds.pathIn(folders) : "the " + kinds.folderBeside() + " beside the app";
    const auto one = juce::String{isOwnSound(names.front()) ? "the sound " : ""} + quoted(shortNameOf(names.front()));
    return {.title = "Bring back " + (isOne ? one : kinds.count()) + "?",
            .text = gone + "\n" + made + "\nBring back puts the " + (isOne ? "copy" : "copies") + " into " + target +
                    " and replaces no other " + kinds.one() + ".",
            .lines = isOne ? juce::StringArray{} : lines,
            .answers = {{"Bring back"},
                        {isOne ? "Delete the copy" : "Delete the copies", true, "Really delete?"},
                        {"Later"}},
            .escape = 2};
}

juce::String areBack(const SongsToBringBack& found)
{
    return "Brought back " + Kinds{found.names()}.count() + ".";
}

Question noRoomForCopies()
{
    static_assert(SpareCopies::usualLimit == 100'000'000);
    return {.title = "No room for more spare copies",
            .text = "The spare copies of your songs take up 100 MB. RibBit makes no new ones until there is room. "
                    "Your songs are saved as usual.",
            .answers = {{"OK"}}};
}

Question copiesNotDeleted(const SongsToBringBack& found, DiskResult why)
{
    const auto isOne = found.songs.size() == 1;
    auto reason = juce::String{"A file could not be changed or deleted."};
    if (why == DiskResult::full)
        reason = toText(cannotSave(why).message);
    else if (why == DiskResult::inUse)
        reason = juce::String{"Another program is using "} + (isOne ? "it" : "them") + " right now.";
    return {.title = isOne ? "The copy could not be deleted." : "The copies could not be deleted.",
            .text = reason + "\nThe app asks again at the next start.",
            .answers = {{"Try again"}, {"Later"}},
            .escape = 1};
}

Question songsAreBack(const SongsToBringBack& found, const BroughtOver& end, const AppFolders& folders)
{
    std::vector<std::string> names;
    juce::StringArray lines;
    for (const auto& name : end.newNames) {
        names.push_back(name.wanted);
        lines.add(lineFor(name.wanted) + " is now " + shortNameOf(name.got));
    }
    const auto reason = "Another " + Kinds{names}.one() + " has the old name. ";
    const Kinds kinds{found.names()};
    const auto place = " in the folder " + kinds.pathIn(folders) + ".";
    if (end.files == 1 && names.size() == 1)
        return message(quoted(shortNameOf(names.front())) + " is back as " +
                           quoted(shortNameOf(end.newNames.front().got)) + ".",
                       reason + "Both are" + place);
    return message("The " + kinds.all() + " are back, and some have new names.", reason + "All of them are" + place,
                   lines);
}

Question songsNotBack(const BroughtOver& end)
{
    std::vector<std::string> names;
    juce::StringArray lines;
    for (const auto& missing : end.missing) {
        names.push_back(textOf(missing.file.filename()));
        lines.add(lineFor(names.back()));
    }
    const auto isOne = names.size() == 1;
    auto reason = juce::String{"A file could not be read or written."};
    if (const auto why = end.stoppedBy.value_or(end.missing.front().why); why == DiskResult::full)
        reason = toText(cannotSave(why).message);
    else if (why == DiskResult::notAllowed)
        reason = "The app may not write in the " + Kinds{names}.folder() + ".";
    return {.title =
                (isOne ? quoted(shortNameOf(names.front())) : Kinds{names}.count()) + " could not be brought back.",
            .text = reason + (isOne ? "\nThe copy is kept" : "\nThe copies are kept") +
                    ", and the app tries again next time.",
            .lines = isOne ? juce::StringArray{} : lines,
            .answers = {{"Try again"}, {"Later"}},
            .escape = 1};
}

Question trouble(const KeeperTrouble& trouble)
{
    const auto fileName = quoted(nameOf(trouble.save.file));
    const auto reason = reasonFor(trouble.save.file, trouble.error);
    const auto files = namesOf(trouble.save.leftThere);
    switch (trouble.kind) {
    case KeeperTrouble::Kind::noCopies:
        return message("Recovery copies cannot be written.",
                       reason + "\nIf the app stops now, unsaved work is lost. Save your song often.");
    case KeeperTrouble::Kind::saveNotFinished:
        return {.title = "Saving " + fileName + " is not finished.",
                .text =
                    reason + "\nNothing was deleted, and the app keeps trying. Give up leaves every file where it is.",
                .lines = files,
                .answers = {{"Keep trying"}, {"Give up", true}},
                .escape = 0};
    case KeeperTrouble::Kind::filesLeft:
        return filesLeft(trouble.save);
    case KeeperTrouble::Kind::workNotReadable:
        return message("Something from last time could not be read.", reason, files);
    }
    return message("Something went wrong with a file.", reason);
}

Question keptOldSong(const SaveEnd& end)
{
    return message(quoted(nameOf(end.file)) + " has " + juce::String{trackCount} + " tracks now.",
                   "Older versions of RibBit cannot open it any more. The song as it was, with 8 tracks, is beside it "
                   "as " +
                       quoted(nameOf(end.oldSong)) + ".");
}

Question filesLeft(const SaveEnd& end)
{
    juce::StringArray text{reasonFor(end.file, end.error), // Empty when the save itself worked.
                           "The app did not delete them, because it cannot tell that nobody needs them."};
    text.removeEmptyStrings();
    return message("Files from saving " + quoted(nameOf(end.file)) + " are still there.", text.joinIntoString("\n"),
                   namesOf(end.leftThere));
}

Question saveEndedLater(const SaveEnd& end)
{
    const auto fileName = quoted(nameOf(end.file));
    return end.saved ? message(fileName + " is saved now.", "Saving it was not finished before. It worked in the end.")
                     : message(fileName + " was not saved in the end.", reasonFor(end.file, end.error));
}

Question soundsNotRead(const Error& error)
{
    return message("Your own sounds are not in the list.", toText(error.message));
}

Question soundsNotOpened(const juce::StringArray& filesAndReasons)
{
    return message("Some of your own sounds could not be opened.",
                   "The files stay as they are. The app mentions them again only if they work in between.",
                   filesAndReasons);
}

Question soundNotSaved(const juce::String& name, const Error& error)
{
    return message("The sound " + quoted(name) + " was not saved as a file.",
                   reasonForSound(error) +
                       "\nThe sound stays in the list until the app closes. Save it once more to try again.");
}

Question soundGotOtherName(const juce::String& name, const juce::String& newName)
{
    return message("The new sound is called " + quoted(newName) + ".",
                   "You already have a sound called " + quoted(name) + ", and it was not replaced.");
}

Question soundNotRenamed(const juce::String& name, const Error& error)
{
    return message("The sound " + quoted(name) + " was not renamed.", reasonForSound(error));
}

Question soundNotDeleted(const juce::String& name, const Error& error)
{
    return message("The sound " + quoted(name) + " was not deleted.", toText(error.message));
}

Question oldSoundStays(const juce::String& oldName, const juce::String& newName)
{
    return message(
        "The file of " + quoted(oldName) + " stays.",
        "The sound is saved as " + quoted(newName) +
            ". The old file comes from a newer version, was damaged, or was changed by something else, so the "
            "app did not delete it.");
}

Question soundsWouldBeLost(const juce::StringArray& names, const Error& why)
{
    const auto isOne = names.size() == 1;
    return {.title = isOne ? "The sound " + quoted(names[0]) + " is not saved as a file."
                           : juce::String{"Some of your own sounds are not saved as files."},
            .text = reasonForSound(why) + "\nIf you close the app now, " + (isOne ? "it is" : "they are") +
                    " lost. Songs keep the sounds they use.",
            .lines = isOne ? juce::StringArray{} : names,
            .answers = {{"Try again"}, {"Cancel"}, {"Close anyway", true}},
            .escape = 1};
}

} // namespace iconsequence::questions
