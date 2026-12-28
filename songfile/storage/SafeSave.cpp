#include "songfile/storage/SafeSave.h"

#include "songfile/format/CleanText.h"
#include "songfile/storage/FileNames.h"
#include "songfile/storage/FolderNote.h"
#include "songfile/storage/NumberedName.h"
#include "songfile/storage/Places.h"

#include <algorithm>
#include <iterator>
#include <memory>
#include <set>
#include <utility>

namespace iconsequence {

namespace {

namespace fs = std::filesystem;

constexpr NumberedName noteName{"save-", ".note"};
constexpr std::size_t longestNote = 1'000'000;

/// More saves than there can be while the app does not close.
constexpr std::uint64_t farAboveAnyNote = 1'000'000;

/// A home folder is around Songs, and most songs are not deeper in there than three folders. The save waits for each
/// look, which can take a while in the network.
constexpr int mostFoldersUp = 5;

/// So much is sent to the drive at once. More of it would make a cancel wait too long on a slow drive.
constexpr std::uint64_t bytesPerFlush = 4'000'000;

const std::string endOfWholeFile = " new"; // Before the ending of the file itself.

SaveNote noteFor(const fs::path& target)
{
    // A name can have 255 letters, and these are longer than the file's own.
    const std::string start = std::string(firstCharacters(textOf(target.stem()), 50)) + " " + randomLetters();
    SaveNote note;
    note.folder = target.parent_path();
    note.name = textOf(target.filename());
    note.temporary = start + ".saving";
    note.backup = start + " backup" + textOf(target.extension());
    return note;
}

SaveProblem problemOf(DiskResult reason, std::uint64_t expectedBytes = 0)
{
    if (reason != DiskResult::full)
        return {SaveTrouble::other, cannotSave(reason)};
    if (expectedBytes == 0)
        return {SaveTrouble::driveIsFull, cannotSave(reason)};
    const std::uint64_t megabytes = std::max<std::uint64_t>(1, (expectedBytes + 500'000) / 1'000'000);
    return {SaveTrouble::driveIsFull,
            {ErrorKind::cannotWrite, "Not enough space on this drive. This export needs about " +
                                         std::to_string(megabytes) + " MB."}};
}

SaveProblem nameTaken(const MayReplace& mayReplace)
{
    return {SaveTrouble::nameIsTaken,
            {ErrorKind::cannotWrite, mayReplace.known ? "This file has been changed since you opened or saved it."
                                                     : "There is already a file with this name."},
            DiskResult::taken};
}

SaveProblem wasCancelled()
{
    return {SaveTrouble::cancelled, {ErrorKind::cancelled, "Saving was cancelled."}};
}

SaveProblem cannotRename(DiskResult reason)
{
    Error error = cannotSave(reason);
    if (reason == DiskResult::notAllowed)
        error.message = "Renaming files is not allowed in this folder.";
    else if (reason == DiskResult::locked)
        error.message = "This file is locked.";
    else if (reason == DiskResult::inUse)
        error.message = "This file is in use by another program. Close it there, and try again.";
    else if (reason != DiskResult::missing && reason != DiskResult::unreachable)
        error.message = "The file could not be renamed.";
    return {SaveTrouble::other, std::move(error), reason};
}

SaveProblem fileIsGone()
{
    return {SaveTrouble::other,
            {ErrorKind::cannotWrite, "The file is not there any more."},
            DiskResult::missing};
}

/// Some drives take two ways to write a name for the same one, such as with an accent that stands apart. They say that
/// the new name is taken, but by this file itself. A second name of the same file is in the list of the folder.
bool isOneName(Disk& disk, const fs::path& one, const fs::path& other)
{
    std::vector<FileInFolder> files;
    return disk.isSameFile(one, other) == true && disk.list(other.parent_path(), files) == DiskResult::done &&
           std::ranges::find(files, textOf(other.filename()), &FileInFolder::name) == files.end();
}

HomeThen homeThenOf(Disk& disk, const fs::path& file)
{
    const auto home = homeAround(disk, file.parent_path(), mostFoldersUp);
    return {home ? markOf(disk, *home) : std::string(), disk.numberOfDrive(file.parent_path())};
}

const std::string twoNames =
    "The drive was taken out in the middle of a save, and now two names on it lead to the same data. ";

const std::string saveItFirst = "Save or copy it to your computer first, and then let Disk Utility check the drive.";

const std::string mustStay =
    twoNames + "The file is still whole, but deleting, moving or renaming one of them would damage it. " + saveItFirst;

/// When a stick is pulled out within a rename, both names of the file can stay on it. They lead to the same data, and
/// that goes with the first of them that is deleted or replaced.
bool canKeepBothNames(Disk& disk, const fs::path& folder)
{
    return !disk.canRenameSafely(folder) && disk.canSaveSafely(folder); // RibBit writes nothing on the other drives.
}

/// Nothing when nobody can say.
std::optional<std::vector<fs::path>> namesOfSameData(Disk& disk, const fs::path& path)
{
    const fs::path folder = path.parent_path();
    std::vector<fs::path> names;
    if (!canKeepBothNames(disk, folder))
        return names;
    std::vector<FileInFolder> files;
    if (disk.list(folder, files) != DiskResult::done)
        return std::nullopt;
    for (const FileInFolder& file : files)
        if (const fs::path name = folder / pathOf(file.name);
            !isSameFileName(file.name, textOf(path.filename())) && disk.isSameFile(path, name) == true)
            names.push_back(name);
    // A system may give all empty files on a stick the same number, and nothing in them can be lost.
    if (!names.empty() && disk.sizeOf(path) == std::uint64_t{0})
        names.clear();
    return names;
}

Error stickIsOut()
{
    return {ErrorKind::cannotWrite,
            "The drive was taken out during the save, so put it back and save again, or save somewhere else."};
}

std::optional<SaveProblem> problemWithPlace(Disk& disk, const fs::path& target)
{
    const auto because = [](SaveTrouble trouble, const char* message) {
        return SaveProblem{trouble, {ErrorKind::cannotWrite, message}};
    };
    if (pathOf(textOf(target)) != target || target.filename().empty())
        return because(SaveTrouble::other, "A file cannot have this name. Choose another one.");
    const Found there = disk.look(target);
    if (there == Found::unreachable)
        return SaveProblem{SaveTrouble::other, cannotSave(DiskResult::unreachable), DiskResult::unreachable};
    if (there == Found::folder)
        return SaveProblem{SaveTrouble::other,
                           {ErrorKind::cannotWrite, "A folder has this name. Choose another one."},
                           DiskResult::taken};
    if (!disk.canSaveSafely(target.parent_path())) {
        if (disk.look(target.parent_path()) != Found::folder) // A Mac says the same about a drive and a missing folder.
            return SaveProblem{SaveTrouble::other, cannotSave(DiskResult::unreachable), DiskResult::unreachable};
        return because(SaveTrouble::driveIsNotSafe, "Files cannot be saved safely on this drive. Save somewhere else, "
                                                    "then copy the finished file here in Finder.");
    }
    if (there == Found::file && !disk.canChange(target))
        return because(SaveTrouble::mayNotBeChanged, "This file may not be changed. Choose another name.");
    const auto isShared = there == Found::file ? sharesItsData(disk, target) : std::optional(false);
    if (!isShared)
        return SaveProblem{SaveTrouble::other, cannotSave(DiskResult::unreachable), DiskResult::unreachable};
    if (*isShared)
        return SaveProblem{SaveTrouble::driveIsNotSafe,
                           {ErrorKind::cannotWrite, twoNames + "Save on your computer instead, and then let Disk "
                                                               "Utility check the drive."}};
    return std::nullopt;
}

/// Where a save keeps the backup of another one, when nobody can know which of the two is the later one.
fs::path keptFile(const SaveNote& note, int number)
{
    const fs::path backup = note.backupFile();
    return backup.parent_path() /
           pathOf(textOf(backup.stem()) + " " + std::to_string(number) + textOf(backup.extension()));
}

/// Nothing when the folder may be there, but cannot be read. Another copy of the app that closes takes its folder away.
std::optional<std::vector<std::uint64_t>> notesIn(Disk& disk, const fs::path& folder)
{
    std::vector<FileInFolder> files;
    std::vector<std::uint64_t> numbers;
    if (disk.list(folder, files) != DiskResult::done && disk.look(folder) != Found::nothing &&
        disk.look(folder.parent_path()) != Found::nothing)
        return std::nullopt;
    for (const FileInFolder& file : files)
        if (const auto number = noteName.numberIn(file.name))
            numbers.push_back(*number);
    return numbers;
}

/// What is in the place of the home folder that the save was in.
enum class HomeThere { same, withoutMark, other };

HomeThere homeThere(Disk& disk, const SaveNote& note)
{
    FolderNote there;
    if (!note.mark.empty())
        static_cast<void>(readFolderNote(disk, note.home, there));
    if (there.mark == note.mark || there.marksBefore.contains(note.mark))
        return HomeThere::same;
    return there.mark.empty() ? HomeThere::withoutMark : HomeThere::other;
}

/// Another stick can have the same letter, and the same song under this name. So something must show that this is the
/// stick of that save: the backup of the file that it replaced, or the number of the drive. Before the save was
/// complete, a file that was replaced needs the backup. The mark of the home folder is not enough, because somebody can
/// have copied the whole stick.
bool isOnThisStick(Disk& disk, const SaveNote& note)
{
    if (note.replaced && disk.look(note.backupFile()) == Found::file)
        return true;
    const bool needsBackup = note.replaced && !note.wasRead;
    return !needsBackup && !note.drive.empty() && numberOfDriveAround(disk, note.folder) == note.drive &&
           homeThere(disk, note) != HomeThere::other;
}

/// The notes of saves that have written this content into the file on this stick.
std::vector<std::pair<fs::path, SaveNote>> notesAbout(Disk& disk, const std::vector<fs::path>& foldersForNotes,
                                                      const fs::path& target, const Checksum& content)
{
    std::vector<std::pair<fs::path, SaveNote>> found;
    for (const fs::path& folder : foldersForNotes)
        for (const std::uint64_t number : notesIn(disk, folder).value_or(std::vector<std::uint64_t>{})) {
            fs::path place = folder / pathOf(noteName.with(number));
            std::string text;
            if (disk.read(place, longestNote, text) != DiskResult::done)
                continue;
            auto note = noteFromText(text);
            if (note && note->file() == target && note->checksum == content && isOnThisStick(disk, *note))
                found.emplace_back(std::move(place), std::move(*note));
        }
    return found;
}

} // namespace

std::optional<bool> sharesItsData(Disk& disk, const fs::path& file)
{
    const auto names = namesOfSameData(disk, disk.resolved(file));
    return names ? std::optional(!names->empty()) : std::nullopt;
}

std::optional<SaveProblem> whyItMustStay(Disk& disk, const fs::path& file)
{
    if (disk.isLink(file))
        return std::nullopt;
    const auto isShared = sharesItsData(disk, file);
    if (!isShared)
        return SaveProblem{SaveTrouble::other, cannotSave(DiskResult::unreachable), DiskResult::unreachable};
    if (*isShared)
        return SaveProblem{SaveTrouble::dataHasTwoNames, {ErrorKind::cannotWrite, mustStay}};
    return std::nullopt;
}

std::optional<std::uint64_t> newestCopyInNotes(Disk& disk, const fs::path& folderForNotes)
{
    const auto numbers = notesIn(disk, folderForNotes);
    if (!numbers)
        return std::nullopt;
    std::uint64_t newest = 0;
    for (const std::uint64_t number : *numbers) {
        std::string text;
        const DiskResult read = disk.read(folderForNotes / pathOf(noteName.with(number)), longestNote, text);
        if (read == DiskResult::missing)
            continue;
        if (read != DiskResult::done)
            return std::nullopt;
        if (const auto note = noteFromText(text))
            newest = std::max(newest, note->newestCopy.value_or(0));
    }
    return newest;
}

Error cannotSave(DiskResult reason)
{
    const auto because = [](const char* message) { return Error{ErrorKind::cannotWrite, message}; };
    switch (reason) {
    case DiskResult::notAllowed: return because("Saving here is not allowed. Choose another folder or name.");
    case DiskResult::locked: return because("This file is locked. Choose another folder or name.");
    case DiskResult::inUse: return because("This file is in use by another program. Close it there, or choose another name.");
    case DiskResult::full: return because("There is not enough space on this drive.");
    case DiskResult::missing:
    case DiskResult::unreachable: return because("The folder cannot be found. Its drive may have been taken out.");
    case DiskResult::tooBig: return because("The file is too big for this drive.");
    default: return because("The file could not be written.");
    }
}

Error cannotStart(DiskResult reason)
{
    if (reason == DiskResult::full)
        return {ErrorKind::cannotWrite, "There is no space left on the drive with your user folder, which every save needs."};
    return {ErrorKind::cannotWrite, "The app cannot write in its own folder, which every save needs."};
}

std::optional<Checksum> contentNow(Disk& disk, const fs::path& file)
{
    Checksum content;
    return disk.checksum(disk.resolved(file), content) == DiskResult::done ? std::optional(content) : std::nullopt;
}

std::optional<SaveProblem> whyNotSave(Disk& disk, const fs::path& target, std::uint64_t bytes)
{
    const fs::path real = disk.resolved(target);
    if (auto problem = problemWithPlace(disk, real))
        return problem;
    const auto space = disk.freeSpace(real.parent_path());
    return space && *space < bytes ? std::optional(problemOf(DiskResult::full, bytes)) : std::nullopt;
}

void noteThatItIsSaved(Disk& disk, const std::vector<fs::path>& foldersForNotes, const fs::path& file,
                       const Checksum& content)
{
    const fs::path target = disk.resolved(file);
    for (const auto& [place, note] : notesAbout(disk, foldersForNotes, target, content))
        if (!note.wasRead && contentNow(disk, target) == content && disk.flush(target) == DiskResult::done)
            static_cast<void>(disk.append(place, savedLine()));
}

void noteThatItMayGo(Disk& disk, const std::vector<fs::path>& foldersForNotes, const fs::path& file,
                     const Checksum& content)
{
    for (const auto& [place, note] : notesAbout(disk, foldersForNotes, disk.resolved(file), content))
        if (note.wasRead && !note.mayGo)
            static_cast<void>(disk.append(place, mayGoLine()));
}

bool isNewFileOfSave(Disk& disk, const std::vector<fs::path>& foldersForNotes, const fs::path& file)
{
    if (!textOf(file.stem()).ends_with(endOfWholeFile)) // Hardly any song does, so the notes are seldom read for this.
        return false;
    const fs::path real = disk.resolved(file);
    for (const fs::path& folder : foldersForNotes)
        for (const std::uint64_t number : notesIn(disk, folder).value_or(std::vector<std::uint64_t>{})) {
            std::string text;
            if (disk.read(folder / pathOf(noteName.with(number)), longestNote, text) != DiskResult::done)
                continue;
            const auto note = noteFromText(text);
            if (note && !note->whole.empty() && note->wholeFile() == real)
                return true;
        }
    return false;
}

Status forgetSave(Disk& disk, const SaveEnd& save)
{
    const DiskResult gone = save.note.empty() ? DiskResult::done : disk.remove(save.note);
    return isGone(gone) ? Status(Done{}) : Status(cannotStart(gone));
}

SafeSave::SafeSave(Disk& usedDisk, fs::path folderForNotes, fs::path homeOfSongs)
    : disk(usedDisk), notes(std::move(folderForNotes)), ownHome(std::move(homeOfSongs))
{
}

SaveEnd SafeSave::save(const FileToSave& file)
{
    const fs::path target = disk.resolved(file.target);
    const std::string drive = numberOfDriveAround(disk, target.parent_path());
    const auto refused = [&](SaveProblem problem) {
        return SaveEnd{.file = target, .trouble = problem.trouble, .error = std::move(problem.error)};
    };
    if (auto problem = problemWithPlace(disk, target))
        return refused(std::move(*problem));
    const Content there = contentOf(target);
    if (there.kind == Content::Kind::notReadable)
        return refused(problemOf(there.trouble));
    const bool mayUseName =
        there.kind == Content::Kind::nothing ||
        (file.mayReplace.looked ? there.is(file.mayReplace.lookedContent)
                                : there.is(file.mayReplace.known) || there.is(file.mayReplace.agreed));
    if (!mayUseName)
        return refused(nameTaken(file.mayReplace));

    finishEarlier(target, there);
    if (there.kind == Content::Kind::file && otherNotes)
        noteThatItIsSaved(disk, otherNotes().value_or(std::vector<fs::path>{}), target, there.checksum);
    const bool canRenameSafely = disk.canRenameSafely(target.parent_path());
    OpenNote open{.number = 0, .note = noteFor(target), .drive = drive, .isRunning = true};
    open.note.newestCopy = file.newestCopy;
    if (there.kind == Content::Kind::file)
        open.note.replaced = there.checksum;
    if (open.note.replaced && !canRenameSafely)
        open.note.whole = textOf(open.note.temporaryFile().stem()) + endOfWholeFile + textOf(target.extension());
    noteHome(open.note);
    open.note.drive = drive;
    if (const DiskResult started = start(open); started != DiskResult::done)
        return refused({SaveTrouble::other, cannotStart(started)});

    auto problem = write(file, open);
    if (!problem)
        problem = swap(open.note, file.mayReplace);
    // Whatever happened, the files now say how it ended, just as they would after a restart.
    SaveEnd end = settle(open);
    if (!end.saved && problem && end.trouble != SaveTrouble::dataHasTwoNames) {
        const bool isDriveOut = !isOnSameDrive(open);
        if (isDriveOut) // Or else a file that is only out with it could count as changed by another program.
            problem = problemOf(DiskResult::unreachable);
        end.trouble = problem->trouble;
        const bool isStickOut = !canRenameSafely && (isDriveOut || disk.look(open.note.folder) != Found::folder);
        end.error = isStickOut ? stickIsOut() : std::move(problem->error);
    }
    return end;
}

RenameEnd SafeSave::rename(const fs::path& file, const fs::path& newFile, const std::optional<Checksum>& content,
                           const std::function<bool(const fs::path&, const fs::path&)>& rightBefore)
{
    const fs::path from = disk.resolved(file);
    const fs::path to = disk.resolved(newFile.parent_path()) / newFile.filename();
    RenameEnd end{.before = from, .file = from, .content = content, .homeBefore = homeThenOf(disk, from), .home = {}};
    end.home = end.homeBefore;
    const auto refused = [&end](SaveProblem problem) {
        end.trouble = problem.trouble;
        end.error = std::move(problem.error);
        end.reason = problem.reason;
        return end;
    };
    auto problem = whyNotRename(from, to, content);
    if (!problem && rightBefore && !rightBefore(from, to))
        problem = {SaveTrouble::other, cannotStart(DiskResult::failed)};
    if (!problem)
        problem = whyNotThisFile(from, content);
    if (problem)
        return refused(std::move(*problem));
    const DiskResult moved = from == to ? DiskResult::done : disk.rename(from, to);
    end.renamed = moved == DiskResult::done || (moved == DiskResult::taken && isOneName(disk, from, to));
    if (moved != DiskResult::done && moved != DiskResult::taken) // A network can lose only the answer.
        end.renamed = disk.look(from) == Found::nothing && !whyNotThisFile(to, content);
    if (!end.renamed)
        return refused(moved == DiskResult::taken ? nameTaken({}) : cannotRename(moved));
    if (moved != DiskResult::taken) {
        end.file = to;
        end.home = homeThenOf(disk, to);
    }
    if (!content && disk.isOnlyInCloud(end.file)) // To read it, the system would have to fetch it first.
        return end;
    const Content there = contentOf(end.file);
    if (!content || there.kind == Content::Kind::notReadable) {
        end.content = there.kind == Content::Kind::file ? std::optional(there.checksum) : std::nullopt;
        return end;
    }
    if (there.is(content))
        return end;
    const fs::path foundAt = end.file;
    end.renamed = false;
    end.file = from;
    end.home = end.homeBefore;
    if (there.kind == Content::Kind::nothing)
        return refused(fileIsGone());
    end.trouble = SaveTrouble::other;
    const bool putBack = foundAt != from && disk.rename(foundAt, from) == DiskResult::done;
    end.error = {ErrorKind::cannotWrite,
                 putBack ? "The file has been changed by something else."
                         : "The file has been changed by something else. That file stays under the new name, " +
                               textOf(to) + "."};
    return end;
}

/// Without a content, any file is the right one, and it is not read.
std::optional<SaveProblem> SafeSave::whyNotThisFile(const fs::path& file, const std::optional<Checksum>& content)
{
    if (!content) {
        const Found found = disk.look(file);
        if (found == Found::file)
            return std::nullopt;
        return found == Found::unreachable ? cannotRename(DiskResult::unreachable) : fileIsGone();
    }
    const Content there = contentOf(file);
    if (there.kind == Content::Kind::notReadable)
        return cannotRename(there.trouble);
    if (there.kind != Content::Kind::file)
        return fileIsGone();
    if (!there.is(content))
        return SaveProblem{SaveTrouble::other,
                           {ErrorKind::cannotWrite, "The file has been changed by something else."}};
    return std::nullopt;
}

std::optional<SaveProblem> SafeSave::whyNotRename(const fs::path& from, const fs::path& to,
                                                  const std::optional<Checksum>& content)
{
    if (auto problem = whyNotThisFile(from, content))
        return problem;
    if (content && !disk.canChange(from))
        return SaveProblem{SaveTrouble::mayNotBeChanged, {ErrorKind::cannotWrite, "This file may not be changed."}};
    if (auto problem = whyItMustStay(disk, from))
        return problem;
    // Another way to write the same name leads to this file itself.
    if (disk.look(to) == Found::file && (disk.isLink(to) || disk.isSameFile(from, to) == false))
        return nameTaken({});
    if (auto problem = problemWithPlace(disk, to))
        return problem;
    if (!disk.canRenameSafely(to.parent_path())) // There is no second whole file, as a save has.
        return SaveProblem{SaveTrouble::driveIsNotSafe,
                           {ErrorKind::cannotWrite,
                            "Files cannot be renamed or moved safely on this drive. Save a new one instead."}};
    for (const fs::path& name : {from, to})
        if (hasNoteAbout(name).value_or(true))
            return SaveProblem{
                SaveTrouble::other,
                {ErrorKind::cannotWrite, "A save of this file is not finished yet. Try again in a moment."}};
    return std::nullopt;
}

/// Whether a save of this file, in any copy of the app, is not finished. Nothing when nobody can say.
std::optional<bool> SafeSave::hasNoteAbout(const fs::path& file)
{
    auto folders = otherNotes ? otherNotes() : std::vector<fs::path>{};
    if (!folders)
        return std::nullopt;
    folders->push_back(notes);
    for (const fs::path& folder : *folders) {
        const auto numbers = notesIn(disk, folder);
        if (!numbers)
            return std::nullopt;
        for (const std::uint64_t number : *numbers) {
            std::string text;
            const DiskResult read = disk.read(folder / pathOf(noteName.with(number)), longestNote, text);
            if (read != DiskResult::done && read != DiskResult::missing)
                return std::nullopt;
            const auto note = noteFromText(text);
            if (note && note->file() == file)
                return true;
        }
    }
    return false;
}

std::optional<SaveEnd> SafeSave::giveUp(const SaveEnd& save)
{
    std::string text;
    if (disk.read(save.note, longestNote, text) != DiskResult::done)
        return std::nullopt;
    auto note = noteFromText(text);
    if (!note)
        return std::nullopt;
    const Since since = note->saved ? sinceSaved(*note) : Since::neverSaved;
    note->saved = since == Since::stillThere || since == Since::mayGo || since == Since::gone;
    // The song is in its file, and only the app's own folder does not work.
    if (note->saved && since != Since::gone && note->newestCopy && dropCopies &&
        !dropCopies(*note->newestCopy, note->file()))
        return std::nullopt;
    givenUp.insert(save.number);
    SaveEnd end = notFinished({.number = save.number, .note = std::move(*note)}, DiskResult::failed);
    end.finished = true; // Nothing is tried any more.
    end.error = save.error;
    return end;
}

std::uint64_t SafeSave::newestNote()
{
    const auto others = otherNotes ? otherNotes() : std::vector<fs::path>{};
    bool sawAll = others.has_value();
    auto folders = others.value_or(std::vector<fs::path>{});
    folders.push_back(notes);
    for (const fs::path& folder : folders) {
        const auto numbers = notesIn(disk, folder);
        sawAll = sawAll && numbers;
        for (const std::uint64_t number : numbers.value_or(std::vector<std::uint64_t>{}))
            newestNumber = std::max(newestNumber, number);
    }
    // With a number that is too low, an older save could later undo a newer one. But a folder that nobody can read must
    // not stop every save either.
    if (!sawAll)
        newestNumber += farAboveAnyNote;
    return newestNumber;
}

void SafeSave::noteHome(SaveNote& note)
{
    if (!ownHome.empty() && nameInHome(disk, ownHome, note.folder))
        static_cast<void>(giveMark(disk, ownHome)); // If that fails, the save goes on without one.
    const fs::path home = homeAround(disk, note.folder, mostFoldersUp).value_or(fs::path{});
    if (home.empty())
        return;
    note.mark = markOf(disk, home);
    note.home = home;
}

/// An earlier save of this file can be complete, and only its note does not say so yet, or could not be removed. After
/// the next save, nobody could tell from the file any more that it was this one. A save on another drive stays open,
/// also when there is an equal file in the same place here, for example in a copy of the whole folder.
void SafeSave::finishEarlier(const fs::path& target, const Content& there)
{
    for (const std::uint64_t number : notesIn(disk, notes).value_or(std::vector<std::uint64_t>{})) {
        std::string text;
        if (givenUp.contains(number) || disk.read(pathOfNote(number), longestNote, text) != DiskResult::done)
            continue;
        auto note = noteFromText(text);
        if (!note || note->file() != target || !there.is(note->checksum) || !isOnThisStick(disk, *note))
            continue;
        newestNumber = std::max(newestNumber, number); // The next save must not get the same one.
        if (haveSameData(*note) != false) // Its files stay as they are.
            continue;
        OpenNote open = openNote(number, std::move(*note));
        SaveEnd end = finishSaved(open, Since::stillThere);
        if (end.finished && end.leftThere.empty()) // Or else its note still tells it.
            finishedMeanwhile.push_back(std::move(end));
    }
}

SafeSave::OpenNote SafeSave::openNote(std::uint64_t number, SaveNote note)
{
    std::string drive = numberOfDriveAround(disk, note.folder);
    return {.number = number, .note = std::move(note), .drive = std::move(drive)};
}

/// When a drive goes out, the empty folder in its place can still be there, in /Volumes only for a moment. Then no file
/// of a save seems to be left. So a save is not forgotten unless this is still true after everybody has looked.
bool SafeSave::isOnSameDrive(const OpenNote& open)
{
    return numberOfDriveAround(disk, open.note.folder) == open.drive;
}

/// Writes the note. Until it is on the disk, the folder of the file is not touched.
DiskResult SafeSave::start(OpenNote& open)
{
    if (const DiskResult made = disk.makeFolder(notes); made != DiskResult::done)
        return made;
    open.number = newestNumber = newestNote() + 1;
    return writeNewFile(disk, pathOfNote(open.number), firstLine(open.note));
}

/// Writes the temporary file. Unless it is complete and in the note, it goes again while it is still open: later
/// nothing would show that it is ours.
std::optional<SaveProblem> SafeSave::write(const FileToSave& file, OpenNote& open)
{
    std::unique_ptr<NewFile> temporary;
    if (const DiskResult made = disk.makeFile(open.note.temporaryFile(), temporary); made != DiskResult::done)
        return problemOf(made, file.expectedBytes);
    auto problem = writeAndCheck(file, open, *temporary);
    // When it cannot be removed, it is found again when the save is settled.
    if (problem)
        static_cast<void>(temporary->discard());
    return problem;
}

std::optional<SaveProblem> SafeSave::writeAndCheck(const FileToSave& file, OpenNote& open, NewFile& temporary)
{
    const auto cancelled = [&] { return file.shouldCancel && file.shouldCancel(); };
    Checksum wanted;
    std::uint64_t flushed = 0;
    std::optional<SaveProblem> problem;
    const Status written = file.write([&](std::span<const std::byte> bytes) -> Status {
        const std::string_view part(reinterpret_cast<const char*>(bytes.data()), bytes.size());
        DiskResult result = temporary.write(part);
        wanted.add(part);
        if (result == DiskResult::done && wanted.size - flushed >= bytesPerFlush) {
            result = temporary.flush();
            flushed = wanted.size;
        }
        if (!problem && result != DiskResult::done)
            problem = problemOf(result, file.expectedBytes);
        if (!problem && cancelled())
            problem = wasCancelled();
        return problem ? Status(problem->error) : Status(Done{});
    });
    if (problem)
        return problem;
    if (!written)
        return SaveProblem{written.error().kind == ErrorKind::cancelled ? SaveTrouble::cancelled : SaveTrouble::other,
                           written.error()};

    Checksum onDisk;
    DiskResult result = temporary.flush();
    if (result == DiskResult::done)
        result = temporary.readBack(onDisk, [&] { return !cancelled(); });
    if (result != DiskResult::done)
        return problemOf(result, file.expectedBytes);
    if (cancelled())
        return wasCancelled();
    if (onDisk != wanted)
        return SaveProblem{SaveTrouble::other,
                           {ErrorKind::cannotWrite, "The drive did not keep the file as it was written."}};
    if (const DiskResult noted = disk.append(pathOfNote(open.number), checkedLine(wanted)); noted != DiskResult::done)
        return SaveProblem{SaveTrouble::other, cannotStart(noted)};
    open.note.checksum = wanted;
    return std::nullopt;
}

std::optional<SaveProblem> SafeSave::swap(const SaveNote& note, const MayReplace& mayReplace)
{
    const auto rename = [&](const fs::path& from, const fs::path& to) -> MaybeProblem {
        const DiskResult moved = disk.rename(from, to);
        if (moved == DiskResult::done)
            return std::nullopt;
        return moved == DiskResult::taken ? nameTaken(mayReplace) : problemOf(moved);
    };
    const Content there = contentOf(note.file());
    if (there.kind == Content::Kind::notReadable)
        return problemOf(there.trouble);
    // When the old file is gone by now, the name is free, and nothing is lost by using it.
    if (there.kind != Content::Kind::nothing) {
        if (!there.is(note.replaced))
            return nameTaken(mayReplace);
        if (!note.whole.empty())
            if (auto problem = rename(note.temporaryFile(), note.wholeFile()))
                return problem;
        if (auto problem = rename(note.file(), note.backupFile()))
            return problem;
        // Somebody may have been faster than the rename.
        const Content backup = contentOf(note.backupFile());
        if (backup.kind == Content::Kind::notReadable)
            return problemOf(backup.trouble);
        if (!backup.is(note.replaced))
            return nameTaken(mayReplace);
    }
    return rename(newFileOf(note), note.file());
}

/// It has one of two names on some drives.
fs::path SafeSave::newFileOf(const SaveNote& note)
{
    const bool isWhole = !note.whole.empty() && disk.look(note.wholeFile()) != Found::nothing;
    return isWhole ? note.wholeFile() : note.temporaryFile();
}

/// Looks for both, because nobody knows what a stop within a rename leaves on such a drive.
DiskResult SafeSave::removeNewFile(const OpenNote& open, SaveEnd& end)
{
    const SaveNote& note = open.note;
    const DiskResult gone = removeOurs(open, note.temporaryFile(), note.checksum, end);
    return note.whole.empty() || !isGone(gone) ? gone : removeOurs(open, note.wholeFile(), note.checksum, end);
}

std::optional<std::vector<SaveEnd>> SafeSave::settle()
{
    auto numbers = notesIn(disk, notes);
    if (!numbers)
        return std::nullopt;
    std::vector<SaveEnd> ends = std::exchange(finishedMeanwhile, {});
    std::ranges::sort(*numbers, std::ranges::greater{});
    // The newest comes first. While one cannot finish, an older one must not give the file an older content back.
    std::set<fs::path> unfinished;
    bool allMustWait = false; // Nobody knows for which file a note is that cannot be read.
    for (const std::uint64_t number : *numbers) {
        newestNumber = std::max(newestNumber, number);
        if (givenUp.contains(number))
            continue;
        std::string text;
        const DiskResult read = disk.read(pathOfNote(number), longestNote, text);
        if (read == DiskResult::missing)
            continue;
        if (read != DiskResult::done) {
            ends.push_back({.finished = false, .trouble = SaveTrouble::other, .error = cannotStart(read),
                            .note = pathOfNote(number), .number = number});
            allMustWait = true;
            continue;
        }
        auto note = noteFromText(text);
        if (!note) {
            static_cast<void>(disk.remove(pathOfNote(number)));
            continue;
        }
        OpenNote open = openNote(number, std::move(*note));
        if (isOnOtherStick(open.note)) {
            ends.push_back(notFinished(open, DiskResult::unreachable));
            ends.back().leftThere = {newFileOf(open.note), open.note.backupFile()};
            continue;
        }
        const bool mustWait = allMustWait || unfinished.contains(open.note.file());
        SaveEnd end = mustWait ? notFinished(open, DiskResult::failed) : settle(open);
        if (!end.finished)
            unfinished.insert(open.note.file());
        ends.push_back(std::move(end));
    }
    return ends;
}

/// Another stick has the letter now, with a home folder in the same place. If other files of this save are there, it is
/// the right one all the same, and only its mark is gone, or somebody has copied everything to a new drive. The song
/// itself does not tell that if there is another mark or drive, because the same song can be on both sticks.
bool SafeSave::isOnOtherStick(const SaveNote& note)
{
    const HomeThere home = homeThere(disk, note);
    const std::string drive = note.drive.empty() ? std::string() : numberOfDriveAround(disk, note.folder);
    const bool isOtherDrive = !drive.empty() && drive != note.drive;
    if (!isOtherDrive && home == HomeThere::same)
        return false;
    return disk.look(newFileOf(note)) == Found::nothing && disk.look(note.backupFile()) == Found::nothing &&
           (isOtherDrive || home == HomeThere::other || !contentOf(note.file()).is(note.checksum));
}

/// An earlier release also noted it for a file on another stick with the same letter. On the right one, the temporary
/// file still shows that the save has stopped. That it is not there proves nothing, because this can be the wrong one.
SafeSave::Since SafeSave::sinceSaved(const SaveNote& note)
{
    if (note.mayGo)
        return Since::mayGo;
    const Found temporary = disk.look(newFileOf(note));
    const Content own = contentOf(note.file());
    if (temporary == Found::unreachable || own.kind == Content::Kind::notReadable)
        return Since::nobodyKnows;
    if (note.checksum && own.is(note.checksum)) {
        const auto isShared = sharesItsData(disk, note.file());
        return !isShared ? Since::nobodyKnows : *isShared ? Since::neverSaved : Since::stillThere;
    }
    return note.wasRead && temporary == Found::nothing ? Since::gone : Since::neverSaved;
}

SaveEnd SafeSave::settle(OpenNote& open)
{
    const auto isDamaged = haveSameData(open.note);
    if (!isDamaged)
        return notFinished(open, DiskResult::unreachable);
    if (*isDamaged)
        return leaveAll(open);
    if (!open.isRunning)
        if (const DiskResult gone = removeEmptyNames(open.note); !isGone(gone))
            return notFinished(open, gone);
    if (open.note.saved) {
        const Since since = sinceSaved(open.note);
        if (since == Since::stillThere || since == Since::mayGo || since == Since::gone)
            return finishSaved(open, since);
        open.note.saved = since == Since::nobodyKnows && open.note.wasRead;
        const DiskResult noted = since == Since::neverSaved ? disk.append(pathOfNote(open.number), notSavedLine())
                                                            : DiskResult::unreachable;
        if (noted != DiskResult::done)
            return notFinished(open, noted);
    }
    const Content own = contentOf(open.note.file());
    if (own.kind == Content::Kind::notReadable)
        return notFinished(open, own.trouble);
    if (open.note.checksum && own.is(open.note.checksum))
        return finishSaved(open, Since::stillThere);
    const bool nameIsFree = own.kind == Content::Kind::nothing;
    const bool hasOldFile = open.note.replaced && (own.is(open.note.replaced) ||
                                                   disk.look(open.note.backupFile()) != Found::nothing);
    // While the save still runs, the person hears at once that nothing was saved, and can do it again.
    const bool isNewFileNeeded = !open.isRunning || (open.note.replaced && nameIsFree);
    return !hasOldFile && isNewFileNeeded ? useNewFile(open, nameIsFree) : takeBack(open, own);
}

/// The new file has its name. What is left of the old one and of the save goes, as far as canSpareFiles() lets it. When
/// the song is not in its file any more, nobody knows whether somebody has deleted it on purpose. So the recovery
/// copies stay then.
///
/// They also stay while another name leads to the data of the song, such as one from a save of another copy of the app.
/// It is lost when that name goes, or when a repair of the stick gives the data to that one. So its save does not count
/// as over yet.
SaveEnd SafeSave::finishSaved(OpenNote& open, Since since)
{
    std::vector<fs::path> sameData;
    if (since == Since::stillThere) {
        auto names = namesOfSameData(disk, open.note.file());
        if (!names)
            return notFinished(open, DiskResult::unreachable);
        sameData = std::move(*names);
    }
    const bool isOver = sameData.empty();
    if (isOver && !open.note.saved) {
        DiskResult result = disk.flush(open.note.file());
        if (result == DiskResult::done)
            result = disk.append(pathOfNote(open.number), savedLine());
        if (result != DiskResult::done)
            return notFinished(open, result);
    }
    open.note.saved = isOver;
    if (isOver && since == Since::stillThere && open.note.replaced && otherNotes)
        noteThatItMayGo(disk, otherNotes().value_or(std::vector<fs::path>{}), open.note.file(), *open.note.replaced);
    SaveEnd end = endOf(open);
    if (open.note.replaced)
        if (const DiskResult gone = removeOurs(open, open.note.backupFile(), open.note.replaced, end); !isGone(gone))
            return notFinished(open, gone);
    if (const DiskResult gone = removeNewFile(open, end); !isGone(gone))
        return notFinished(open, gone);
    for (const fs::path& name : sameData)
        if (std::ranges::find(end.leftThere, name) == end.leftThere.end())
            leave(name, end);
    if (!isOnSameDrive(open)) // The recovery copy stays as well until the drive is back.
        return notFinished(open, DiskResult::unreachable);
    if (isOver && since != Since::gone && open.note.newestCopy && dropCopies &&
        !dropCopies(*open.note.newestCopy, open.note.file())) {
        end = notFinished(open, DiskResult::failed);
        end.error.message = "The song is saved, but its recovery copy could not be deleted yet.";
        return end;
    }
    return withoutNote(open, std::move(end));
}

/// Whether the next save of this file, in another copy of the app, was stopped when it had put this content aside. Then
/// it is still there, and that save gives it back or takes its place.
bool SafeSave::isPutAside(const SaveNote& note)
{
    for (const fs::path& folder : otherNotes ? otherNotes().value_or(std::vector<fs::path>{}) : std::vector<fs::path>{})
        for (const std::uint64_t number : notesIn(disk, folder).value_or(std::vector<std::uint64_t>{})) {
            std::string text;
            if (disk.read(folder / pathOf(noteName.with(number)), longestNote, text) != DiskResult::done)
                continue;
            const auto next = noteFromText(text);
            if (next && next->file() == note.file() && next->replaced && next->replaced == note.checksum &&
                contentNow(disk, next->backupFile()) == note.checksum)
                return true;
        }
    return false;
}

/// There was no old file, or it is gone under both of its names. So the new one can be the only whole one, and it never
/// goes. Some drives take the old name of a file away before they write the new one, and a stick can be pulled out just
/// then. Somebody can also have deleted the backup by hand. When something else has the name by now, it stays beside
/// that.
SaveEnd SafeSave::useNewFile(OpenNote& open, bool nameIsFree)
{
    const fs::path newFile = newFileOf(open.note);
    const Content there = contentOf(newFile);
    if (there.kind == Content::Kind::notReadable)
        return notFinished(open, there.trouble);
    if (nameIsFree && open.note.checksum && there.is(open.note.checksum)) {
        const DiskResult moved = giveName(open, newFile);
        if (moved == DiskResult::done)
            return finishSaved(open, Since::stillThere);
        if (moved != DiskResult::taken)
            return notFinished(open, moved);
    }
    SaveEnd end = endOf(open);
    for (const fs::path& name : {open.note.temporaryFile(), open.note.wholeFile()})
        if (name.has_filename() && disk.look(name) != Found::nothing)
            leave(name, end);
    return withoutNote(open, std::move(end));
}

/// The files of this save that are there, with the song's own first. Nothing when nobody can say.
std::optional<std::vector<fs::path>> SafeSave::filesThere(const SaveNote& note)
{
    std::vector<fs::path> files;
    for (const fs::path& name : {note.file(), note.wholeFile(), note.temporaryFile(), note.backupFile()}) {
        const Found there = name.has_filename() ? disk.look(name) : Found::nothing;
        if (there == Found::unreachable)
            return std::nullopt;
        if (there == Found::file)
            files.push_back(name);
    }
    return files;
}

/// Whether two files of this save lead to the same data. Nothing when nobody can say.
std::optional<bool> SafeSave::haveSameData(const SaveNote& note)
{
    if (!canKeepBothNames(disk, note.folder))
        return false;
    const auto files = filesThere(note);
    if (!files)
        return std::nullopt;
    for (auto one = files->begin(); one != files->end(); ++one) {
        const auto isOther = [&](const fs::path& other) { return disk.isSameFile(*one, other) == true; };
        if (std::any_of(std::next(one), files->end(), isOther) && disk.sizeOf(*one) != std::uint64_t{0})
            return true;
    }
    return false;
}

/// The file with the newest change. What this save did not write came after it, if it is in the song's own file.
fs::path SafeSave::newestOf(const SaveNote& note, const std::vector<fs::path>& files)
{
    const Content own = contentOf(note.file());
    const bool isFromSave = own.is(note.replaced) || own.is(note.checksum) || own.is(Checksum{});
    const bool isLater = note.mayGo || (own.kind == Content::Kind::file && !isFromSave);
    for (const fs::path& file : files)
        if (!isLater && note.checksum && contentOf(file).is(note.checksum))
            return file;
    return files.front();
}

/// Two files of this save lead to the same data. Until somebody has repaired the drive, none of them goes or gets
/// another name, not even one that stands alone. The person hears which one is the newest, and can save it elsewhere.
SaveEnd SafeSave::leaveAll(const OpenNote& open)
{
    const auto files = filesThere(open.note);
    const auto kept = keptBy(open.note);
    if (!files || files->empty() || !kept || !isOnSameDrive(open))
        return notFinished(open, DiskResult::unreachable);
    if (!open.note.hadTwoNames && !open.note.mayGo)
        static_cast<void>(disk.append(pathOfNote(open.number), twoNamesLine()));
    const fs::path newest = newestOf(open.note, *files);
    SaveEnd end = endOf(open);
    end.saved = false;
    end.trouble = SaveTrouble::dataHasTwoNames;
    end.error.message = twoNames + "The newest version is " + textOf(newest.filename()) + ". " + saveItFirst;
    end.leftThere = *files;
    std::erase(end.leftThere, open.note.file());
    std::ranges::stable_sort(end.leftThere, {}, [&](const fs::path& file) { return file != newest; });
    end.leftThere.insert(end.leftThere.end(), kept->begin(), kept->end());
    return end;
}

/// Gives a file of this save the name of the song, if that is free.
DiskResult SafeSave::giveName(const OpenNote& open, const fs::path& file)
{
    const auto toKeep = backupsToKeep(open);
    if (!toKeep)
        return DiskResult::failed;
    // Before the name is taken. After that the other save finds what it wrote, and deletes its backup.
    for (const fs::path& other : *toKeep)
        if (const DiskResult kept = keep(other, open.note); kept != DiskResult::done)
            return kept == DiskResult::taken ? DiskResult::failed : kept; // It is not the song's name that is taken.
    return disk.rename(file, open.note.file());
}

/// The new file does not have its name. The old one gets it back, unless something else has it now.
SaveEnd SafeSave::takeBack(const OpenNote& open, const Content& own)
{
    const SaveNote& note = open.note;
    SaveEnd end = endOf(open);
    const Content backup = contentOf(note.backupFile());
    if (note.replaced && backup.kind == Content::Kind::notReadable)
        return notFinished(open, backup.trouble);
    if (note.replaced && backup.kind == Content::Kind::file) {
        const bool nameIsFree = own.kind == Content::Kind::nothing;
        const DiskResult moved = nameIsFree ? giveName(open, note.backupFile()) : DiskResult::taken;
        if (moved != DiskResult::done && moved != DiskResult::taken)
            return notFinished(open, moved);
        // While the old file is in its place, something else with the backup's name is none of our business.
        if (moved == DiskResult::taken && (backup.is(note.replaced) || !own.is(note.replaced)))
            leave(note.backupFile(), end);
    }
    if (const DiskResult gone = removeNewFile(open, end); !isGone(gone))
        return notFinished(open, gone);
    return withoutNote(open, std::move(end));
}

SafeSave::Later SafeSave::laterOf(const SaveNote& other, const SaveNote& ours)
{
    // A save that had to put the old file aside and never put the new one in its place keeps its temporary file.
    const Found otherTemporary = disk.look(newFileOf(other));
    const Found ourTemporary = disk.look(newFileOf(ours));
    // It has put its new file in place, and somebody has put that aside since.
    if (other.wasRead && otherTemporary == Found::nothing)
        return Later::ours;
    if (otherTemporary == Found::unreachable || ourTemporary == Found::unreachable)
        return Later::cannotLook;
    const bool otherLeftNameFree = otherTemporary == Found::file;
    const bool weLeftNameFree = ourTemporary == Found::file;
    if (otherLeftNameFree != weLeftNameFree)
        return otherLeftNameFree ? Later::other : Later::ours;
    // A save's replaced content is what the save after it wrote before.
    const bool otherFollowsUs = other.replaced && ours.checksum && *other.replaced == *ours.checksum;
    const bool weFollowOther = ours.replaced && other.checksum && *ours.replaced == *other.checksum;
    if (otherFollowsUs != weFollowOther)
        return otherFollowsUs ? Later::other : Later::ours;
    return Later::nobodyKnows;
}

/// Another copy of the app may have a later save that has put the same file aside. Then the backup of that one holds
/// the newer content, only that one may give the file its name back, and nothing comes back here. When nobody can know
/// which one is later, one of them goes on, and these are the backups that the others would delete then.
std::optional<std::vector<fs::path>> SafeSave::backupsToKeep(const OpenNote& open)
{
    const auto folders = otherNotes ? otherNotes() : std::vector<fs::path>{};
    if (!folders)
        return std::nullopt;
    std::vector<fs::path> toKeep;
    for (const fs::path& folder : *folders) {
        const auto numbers = notesIn(disk, folder);
        if (!numbers)
            return std::nullopt;
        for (const std::uint64_t number : *numbers) {
            std::string text;
            const DiskResult read = disk.read(folder / pathOf(noteName.with(number)), longestNote, text);
            if (read == DiskResult::missing)
                continue;
            if (read != DiskResult::done)
                return std::nullopt;
            const auto note = noteFromText(text);
            if (!note || note->file() != open.note.file())
                continue;
            const Found backup = disk.look(note->backupFile());
            if (backup == Found::nothing)
                continue;
            const Later later = backup == Found::unreachable ? Later::cannotLook : laterOf(*note, open.note);
            // The numbers only say which of the two goes on. Two that start at the same moment can get the same one.
            const bool otherGoesOn = number > open.number || (number == open.number && folder > notes);
            if (later == Later::cannotLook || later == Later::other || (later == Later::nobodyKnows && otherGoesOn))
                return std::nullopt;
            // It counts as saved as soon as the file holds what it wrote.
            if (later == Later::nobodyKnows && note->checksum && note->checksum == open.note.replaced)
                toKeep.push_back(note->backupFile());
        }
    }
    return toKeep;
}

/// Gives the backup of another save a name that belongs to this one. So the other save cannot delete it any more, and
/// this one finds it again after a crash.
DiskResult SafeSave::keep(const fs::path& backup, const SaveNote& note)
{
    const auto kept = keptBy(note);
    return kept ? disk.rename(backup, keptFile(note, static_cast<int>(kept->size()) + 2)) : DiskResult::unreachable;
}

/// Nothing when the disk cannot say.
std::optional<std::vector<fs::path>> SafeSave::keptBy(const SaveNote& note)
{
    std::vector<fs::path> files;
    for (int number = 2; note.replaced; ++number) {
        const fs::path file = keptFile(note, number);
        const Found there = disk.look(file);
        if (there == Found::unreachable)
            return std::nullopt;
        if (there != Found::file)
            break;
        files.push_back(file);
    }
    return files;
}

/// The last step. When files stay, the note does too, until the person has been told.
SaveEnd SafeSave::withoutNote(const OpenNote& open, SaveEnd end)
{
    const auto kept = keptBy(open.note);
    if (!kept || !isOnSameDrive(open))
        return notFinished(open, DiskResult::unreachable);
    end.leftThere.insert(end.leftThere.end(), kept->begin(), kept->end());
    if (!kept->empty())
        end.error.message = "The app was stopped while it saved this file, and another version of it is still there "
                            "under another name. The app cannot tell which one is newer. Compare both before you "
                            "delete one.";
    const DiskResult gone = end.leftThere.empty() ? disk.remove(pathOfNote(open.number)) : DiskResult::done;
    return isGone(gone) ? end : notFinished(open, gone);
}

SaveEnd SafeSave::endOf(const OpenNote& open) const
{
    SaveEnd end;
    end.saved = open.note.saved;
    end.file = open.note.file();
    end.trouble = end.saved ? SaveTrouble::none : SaveTrouble::other;
    if (!end.saved)
        end.error.message = "The app was stopped before the file was saved.";
    end.content = open.note.checksum;
    end.replaced = open.note.replaced;
    end.home = {open.note.mark, open.note.drive};
    end.note = pathOfNote(open.number);
    end.number = open.number;
    end.newestCopy = open.note.newestCopy;
    return end;
}

SaveEnd SafeSave::notFinished(const OpenNote& open, DiskResult reason)
{
    SaveEnd end = endOf(open);
    end.finished = false;
    end.error = cannotSave(reason);
    end.error.message = end.saved
                            ? "The file is saved, but what is left of the old one could not be deleted yet."
                            : "It is not known yet whether the file was saved. " + end.error.message;
    for (const fs::path& path : {newFileOf(open.note), open.note.backupFile()})
        if (disk.look(path) != Found::nothing)
            end.leftThere.push_back(path);
    const auto kept = keptBy(open.note).value_or(std::vector<fs::path>{});
    end.leftThere.insert(end.leftThere.end(), kept.begin(), kept.end());
    return end;
}

fs::path SafeSave::pathOfNote(std::uint64_t number) const
{
    return notes / pathOf(noteName.with(number));
}

SafeSave::Content SafeSave::contentOf(const fs::path& path)
{
    using Kind = Content::Kind;
    switch (disk.look(path)) {
    case Found::nothing: return {.kind = Kind::nothing};
    case Found::folder: return {.kind = Kind::somethingElse};
    case Found::unreachable: return {.kind = Kind::notReadable, .trouble = DiskResult::unreachable};
    case Found::file: break;
    }
    Content content{.kind = Kind::file};
    content.trouble = disk.checksum(path, content.checksum);
    if (content.trouble == DiskResult::missing)
        content.kind = Kind::nothing;
    else if (content.trouble != DiskResult::done)
        content.kind = Kind::notReadable;
    return content;
}

/// The one rule for every file of a save: it goes only while a whole song that the note knows has the song's own name.
/// The caller sees to it that this is another file. Nothing when nobody can say.
///
/// The old song counts too, because a save that was stopped halfway has not happened. But once the person was told that
/// the new one is the newest, only that one counts.
///
/// The song is just as safe elsewhere. While the save still runs, it is in memory, and the person hears at once how
/// that ended. The next save can have put it aside, and gives it back. And once somebody has replaced or deleted it in
/// the app, nobody needs the files of this save any more.
std::optional<bool> SafeSave::canSpareFiles(const OpenNote& open)
{
    const SaveNote& note = open.note;
    if (open.isRunning || note.mayGo)
        return true;
    const Content own = contentOf(note.file());
    if (own.kind == Content::Kind::notReadable)
        return std::nullopt;
    const bool isEmpty = own.checksum == Checksum{}; // A repair can have done that.
    const bool isOldOne = !note.hadTwoNames && own.is(note.replaced) && !isEmpty;
    return own.is(note.checksum) || isOldOne || isPutAside(note);
}

/// Removes a file that this save wrote or was allowed to replace. If its content does not show that, or if it can be
/// the last whole one, it stays.
DiskResult SafeSave::removeOurs(const OpenNote& open, const fs::path& path, const std::optional<Checksum>& content,
                                SaveEnd& end)
{
    const Found there = disk.look(path);
    if (there == Found::nothing)
        return DiskResult::done;
    if (there == Found::unreachable)
        return DiskResult::unreachable;
    const auto isShared = sharesItsData(disk, path);
    const auto isSpare = canSpareFiles(open);
    if (!isShared || !isSpare)
        return DiskResult::unreachable;
    const bool canGo = content && there == Found::file && !*isShared && *isSpare;
    const DiskResult removed = canGo ? disk.removeOurs(path, *content) : DiskResult::notOurs;
    if (removed != DiskResult::notOurs)
        return removed;
    leave(path, end);
    return DiskResult::done;
}

/// The person hears that this file is still there.
void SafeSave::leave(const fs::path& path, SaveEnd& end)
{
    end.leftThere.push_back(path);
    if (sharesItsData(disk, path).value_or(false))
        end.error.message = mustStay;
}

/// macOS often finds the two names for the same data when the stick is back. Then it leaves the data to one of them and
/// makes the other one empty. That one must not keep the name from the song.
DiskResult SafeSave::removeEmptyNames(const SaveNote& note)
{
    const Checksum nothing;
    if (disk.canRenameSafely(note.folder) || note.replaced == nothing || note.checksum == nothing)
        return DiskResult::done;
    std::vector<fs::path> names{note.temporaryFile(), note.wholeFile(), note.backupFile()};
    // Before and after that, no rename of this save touches the name of the song.
    const bool isAfterThat = note.saved && (note.mayGo || !contentOf(newFileOf(note)).is(note.checksum));
    if (note.checksum && !isAfterThat)
        names.push_back(note.file());
    for (const fs::path& name : names)
        if (disk.look(name) == Found::file)
            if (const DiskResult gone = disk.removeOurs(name, nothing); !isGone(gone) && gone != DiskResult::notOurs)
                return gone;
    return DiskResult::done;
}

} // namespace iconsequence
