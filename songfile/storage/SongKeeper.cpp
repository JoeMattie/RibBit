#include "songfile/storage/SongKeeper.h"

#include "songfile/format/FileLimits.h"
#include "songfile/format/SongText.h"
#include "songfile/storage/FileNames.h"
#include "songfile/storage/KeeperParts.h"
#include "songfile/storage/LeftCopies.h"
#include "songfile/storage/OldSongCopy.h"
#include "songfile/storage/Places.h"
#include "songfile/storage/SongFile.h"
#include "songfile/storage/SongPlace.h"
#include "songfile/storage/WorkQueue.h"

#include <algorithm>
#include <optional>
#include <span>
#include <utility>

namespace iconsequence {

namespace {

namespace fs = std::filesystem;
using std::chrono::milliseconds;
using Folder = std::shared_ptr<SongFolder>;

// Together with the time that a copy takes, this keeps the newest one less than 10 seconds behind.
constexpr milliseconds copyAfter{5'000};
constexpr milliseconds retryAfter{10'000};

/// Two states with the same content count as one, so that a knob that is back where it was needs no saving.
bool isSameSong(const SongState& one, const SongState& other)
{
    return one == other || (one && other && *one == *other);
}

/// What the thread that saves knows about the song's own file. Saves that wait in line need to know what the ones
/// before them have put there.
struct OwnFile {
    fs::path file;
    std::optional<Checksum> content;
    const SongFolder* folder = nullptr;
    std::uint64_t savedBy = 0; ///< The number of the note in that folder. Older ones do not matter any more.
    bool isFromHere = false;   ///< This run of the app has written the content.
    std::vector<fs::path> namesBefore = {}; ///< Until this song's file was renamed.
    std::uint64_t renames = 0;              ///< Of all songs so far.

    void open(const SongOrigin& origin, const Folder& itsFolder)
    {
        file = origin.file;
        // Without the content, Save cannot replace the file before the person has agreed.
        content = origin.keepOriginal || origin.originalUnknown ? std::nullopt : origin.content;
        folder = itsFolder.get();
        savedBy = itsFolder ? itsFolder->saves.newestNote() : 0;
        isFromHere = false;
        namesBefore.clear();
    }

    void rename(const fs::path& newFile, const std::optional<Checksum>& newContent)
    {
        namesBefore.push_back(std::exchange(file, newFile));
        ++renames;
        content = newContent;
    }

    /// The person chose Save or Rename for this file before the screen had heard of all renames. By now, the file can
    /// have another name.
    fs::path nameNow(const fs::path& chosen, std::uint64_t renamesKnown) const
    {
        const std::uint64_t before = renames - static_cast<std::uint64_t>(namesBefore.size());
        if (renamesKnown < before || renamesKnown >= renames)
            return chosen;
        const std::size_t index = static_cast<std::size_t>(renamesKnown - before);
        return index < namesBefore.size() && namesBefore[index] == chosen ? file : chosen;
    }

    /// The song can be older than the app's folder. Then its first save is the first one in there.
    void use(const Folder& made)
    {
        if (!folder)
            folder = made.get();
    }

    void learn(const Folder& from, const SaveEnd& end)
    {
        const bool isOfSong = end.saved && end.newestCopy && from.get() == folder && end.number > savedBy;
        if (!isOfSong)
            return;
        file = end.file;
        content = end.content;
        savedBy = end.number;
        isFromHere = true;
    }
};

/// The parts of a save that do not change while it waits.
struct SaveRequest {
    Folder folder;
    SongState song;
    fs::path file;
    Agreed agreed = {};
    fs::path original = {}; ///< The file that must stay, when it is known.
    bool originalUnknown = false; ///< Nobody knows which file the song came from, so no file may be replaced.
    bool ownFileMustStay = false; ///< SongOrigin::keepOriginal, unless a save has made the song's own file since.
    bool trackLockWasSwitched = false; ///< Instrument Track Lock Mode, since the song's own file was written.
    bool isRecovered = false; ///< And has not been saved since then.
    std::optional<std::uint64_t> newestCopy = {}; ///< Without it, this is a copy to pass on.
    std::uint64_t renamesKnown = 0; ///< As in OwnFile::nameNow().
};

struct RenameRequest {
    Folder folder;
    fs::path file;
    fs::path newFile;
    std::uint64_t number = 0; ///< This one and the next are for the recovery folder.
    std::uint64_t renamesKnown = 0;
    FileOfSong which; ///< For the record of the rename.
};

SaveEnd notSaved(const fs::path& file, Error error)
{
    return {.file = file, .trouble = SaveTrouble::other, .error = std::move(error)};
}

Error cannotTellOriginal()
{
    return {ErrorKind::refused, "The app could not read which file this song came from. So it must not replace a file. "
                                 "Choose a name that is not taken."};
}

Error cannotCompare(Found there)
{
    if (there == Found::unreachable)
        return cannotSave(DiskResult::unreachable);
    return {ErrorKind::refused, "The app cannot tell whether this is a file of this song that must stay as it is. "
                                "Choose a name that is not taken."};
}

/// Whether a save under this name would write to the other file. Nothing when both may be there and nobody can say.
std::optional<bool> leadsTo(Disk& disk, const fs::path& name, const fs::path& other)
{
    if (other.empty())
        return false;
    if (disk.resolved(name) == disk.resolved(other))
        return true;
    const auto same = disk.isSameFile(name, other);
    if (same || (disk.look(name) != Found::nothing && disk.look(other) != Found::nothing))
        return same;
    return false;
}

/// Whether this is one of the files that were brought over from the one that must stay. They have the same parts that the
/// app could not read. Nothing while nobody can say.
std::optional<bool> cameFromOriginal(const KeeperParts& parts, const SaveRequest& request)
{
    if (parts.disk.look(request.file) == Found::nothing)
        return false;
    const auto files = filesFrom(parts.disk, parts.home, parts.user, request.original);
    std::optional<bool> isOne = files ? std::optional(false) : std::nullopt;
    for (const fs::path& each : files.value_or(std::vector<fs::path>{})) {
        const auto leadsThere = leadsTo(parts.disk, request.file, each);
        if (leadsThere.value_or(false))
            return true;
        if (!leadsThere)
            isOne = std::nullopt;
    }
    return isOne;
}

/// Whether a file must stay as it is, because of SongOrigin::keepOriginal. Nothing while nobody can say.
std::optional<bool> mustStay(const KeeperParts& parts, const SaveRequest& request, bool isMadeBySave)
{
    if (request.original.empty())
        return false;
    const auto isOriginal = leadsTo(parts.disk, request.file, request.original);
    if (isMadeBySave || isOriginal.value_or(false))
        return isOriginal;
    if (cameFromOriginal(parts, request).value_or(false))
        return true;
    return isOriginal;
}

/// Without a reliable import note, any existing file in the app's folder could have come from the original.
bool canComeFromOriginal(const KeeperParts& parts, const SaveRequest& request)
{
    const fs::path target = parts.disk.resolved(request.file);
    return parts.disk.look(target) != Found::nothing && !nameInHome(parts.disk, parts.home, request.original) &&
           isFileInFolder(parts.disk, parts.home, request.file).value_or(true);
}

/// Whether the file holds this content now. Nothing while nobody can say.
std::optional<bool> holdsNow(Disk& disk, const fs::path& file, const std::optional<Checksum>& content)
{
    Checksum there;
    if (content && disk.checksum(file, there) == DiskResult::done)
        return there == *content;
    return isFileDeleted(disk, file) ? std::optional(false) : std::nullopt;
}

struct OldSongLook {
    fs::path file; ///< The file that the look found, resolved.
    OldSongCopy copy = {};
};

/// The file that is about to be replaced can hold something that is in no other file afterwards. Then it gets a copy
/// first. Narrows `mayReplace` to what this look found, so that the save replaces only that.
Result<OldSongLook> keepOldSongIn(Disk& disk, const SaveRequest& request, MayReplace& mayReplace,
                                  const SoundRules& rules, bool trackLockChanges)
{
    const fs::path file = disk.resolved(request.file);
    std::string contents;
    const DiskResult read = disk.read(file, largestFile, contents);
    mayReplace.looked = true;
    mayReplace.lookedContent = std::nullopt;
    // No song is as big as that.
    if (read == DiskResult::missing || read == DiskResult::tooBig)
        return OldSongLook{.file = file};
    if (read != DiskResult::done)
        return cannotSave(read);
    const Checksum content = checksumOf(contents);
    if (content != mayReplace.known && content != mayReplace.agreed)
        return OldSongLook{.file = file}; // The save is going to refuse this file.
    mayReplace.lookedContent = content;
    auto kept = keepOldSong(disk, request.folder->saves, file, contents, trackLockChanges, rules);
    if (!kept)
        return kept.error();
    return OldSongLook{.file = file, .copy = std::move(kept).value()};
}

SaveEnd saveSong(const KeeperParts& parts, const SaveRequest& request, const SoundRules& rules, const OwnFile& own)
{
    Disk& disk = parts.disk;
    const auto isOwn = leadsTo(disk, request.file, own.file);
    const bool isOwnFile = isOwn.value_or(false);
    const bool ownMustStay = isOwnFile && request.ownFileMustStay && !own.isFromHere;
    const bool isMadeBySave = isOwnFile && request.newestCopy && !ownMustStay;
    const auto stays = ownMustStay ? std::optional(true) : mustStay(parts, request, isMadeBySave);
    if (stays.value_or(false))
        return notSaved(request.file, {ErrorKind::refused, "The song was opened from this file, and not everything is "
                                                           "as it was. So the file must stay as it is. Choose another "
                                                           "name."});
    if (!isMadeBySave && !request.original.empty() && canComeFromOriginal(parts, request))
        return notSaved(request.file, {ErrorKind::refused, "The song came from outside the app's folder, and not "
                                                           "everything is as it was. Choose a name that is not taken."});
    if (!request.newestCopy && isOwnFile)
        return notSaved(request.file,
                        {ErrorKind::refused, "This is the song's own file. Choose another name, or use Save."});
    // A save has made the song's own file, unless it is the one that the song was opened from.
    const bool mayBeOriginal = !stays && !(isOwnFile && own.file != request.original);
    if (mayBeOriginal || (!request.newestCopy && !isOwn))
        return notSaved(request.file, cannotCompare(disk.look(request.file)));
    if (request.isRecovered && isOwnFile && !isStillThere(disk, parts.home, own.file))
        return notSaved(request.file, {ErrorKind::refused, "What is in the place of this file has just changed."});
    if (!request.folder)
        return notSaved(request.file, cannotStart(DiskResult::failed));
    const auto text = songToText(*request.song, rules);
    if (!text)
        return notSaved(request.file, text.error());

    const bool mustNotReplace = request.originalUnknown && !isOwnFile;
    MayReplace mayReplace{.known = isOwnFile ? own.content : std::nullopt,
                          .agreed = mustNotReplace ? Agreed{} : request.agreed};
    const bool trackLockChanges =
        request.song->trackLock ||
        (isOwnFile ? request.trackLockWasSwitched : request.song->trackLockSwitch.value.has_value());
    OldSongCopy oldSong;
    fs::path target = request.file;
    // A file that this run of the app has made has 16 tracks, but can be from before Track Lock was switched.
    if (mayReplace.agreed || (isOwnFile && (!own.isFromHere || trackLockChanges))) {
        if (auto problem = whyNotSave(disk, request.file, 0))
            return {.file = request.file, .trouble = problem->trouble, .error = std::move(problem->error)};
        auto kept = keepOldSongIn(disk, request, mayReplace, rules, trackLockChanges);
        if (!kept)
            return notSaved(request.file, kept.error());
        OldSongLook looked = std::move(kept).value();
        target = std::move(looked.file);
        oldSong = std::move(looked.copy);
    }
    const auto write = [&](const WriteBytes& bytes) { return bytes(std::as_bytes(std::span(text.value()))); };
    SaveEnd end = request.folder->saves.save({.target = target,
                                              .mayReplace = mayReplace,
                                              .write = write,
                                              .expectedBytes = 0,
                                              .shouldCancel = {},
                                              .newestCopy = request.newestCopy});
    if (mustNotReplace && end.trouble == SaveTrouble::nameIsTaken) {
        end.trouble = SaveTrouble::other;
        end.error = cannotTellOriginal();
    }
    if (end.saved) {
        end.oldSong = std::move(oldSong.file);
        end.oldSongReason = oldSong.reason;
    }
    return end;
}

RenameEnd notRenamed(const fs::path& file, Error error)
{
    return {.before = file, .file = file, .trouble = SaveTrouble::other, .error = std::move(error)};
}

/// For a file of the open song. Its recovery copies find it, whenever the app stops.
RenameEnd renameWithCopies(Disk& disk, const RenameRequest& request, const std::optional<Checksum>& content)
{
    RecoveryFolder& copies = request.folder->copies;
    const RenameEnd end = request.folder->saves.rename(
        request.file, request.newFile, content, [&](const fs::path& from, const fs::path& to) {
            return copies.willBeRenamed(request.number, from, to, request.which);
        });
    const auto canSay = [&](const fs::path& name) { return disk.look(name) != Found::unreachable; };
    if (end.renamed)
        copies.renamed(request.number, end.file, request.which);
    else if (canSay(request.file) && canSay(request.newFile))
        copies.notRenamed(request.number);
    return end;
}

/// The content of a file that must stay as it is, or that nobody has agreed to replace yet, is not known here.
RenameEnd renameSong(Disk& disk, const RenameRequest& request, const OwnFile& own)
{
    const auto refused = [&](Error error) { return notRenamed(request.file, std::move(error)); };
    if (request.file.empty())
        return refused({ErrorKind::refused, "This song has no file yet."});
    if (own.file != request.file)
        return refused({ErrorKind::refused, "This file is not the one of the song any more."});
    if (!own.content)
        return refused({ErrorKind::refused, "The song's file must stay as it is."});
    if (!request.folder)
        return refused(cannotStart(DiskResult::failed));
    return renameWithCopies(disk, request, own.content);
}

RenameEnd moveSong(Disk& disk, const RenameRequest& request)
{
    if (disk.isLink(request.file))
        return notRenamed(request.file, {ErrorKind::refused, "It is only a link to a song in another folder."});
    if (!request.folder)
        return notRenamed(request.file, cannotStart(DiskResult::failed));
    if (request.which.isOriginal || request.which.isProtected)
        return renameWithCopies(disk, request, std::nullopt);
    return request.folder->saves.rename(request.file, request.newFile, std::nullopt);
}

/// Whether both are the same name of a file, however it is written. Another name of the same file is not, because it
/// stays when this one goes. The drive of the other file may not answer any more, so it is asked only about a name that
/// is like this one.
bool isOneFile(Disk& disk, const fs::path& one, const fs::path& other)
{
    if (one == other)
        return true;
    return isSameFileName(textOf(one.filename()), textOf(other.filename())) &&
           disk.isSameFile(one.parent_path(), other.parent_path()) == true && disk.isSameFile(one, other) == true;
}

class FileSongKeeper final : public SongKeeper {
public:
    explicit FileSongKeeper(KeeperParts usedParts);
    ~FileSongKeeper() override;

    void tick() override;

    bool hasUnsavedChanges() const override { return dot; }
    bool isSaving() const override { return savesRunning > 0; }
    bool isStillTrying(const SaveEnd& save) const override;
    fs::path file() const override { return ownFile; }
    NextSave nextSave() const override { return next; }

    void songChanged(SongState song) override;
    void songOpened(SongState song, SongOrigin origin) override;
    void read(const fs::path& file, std::function<void(Result<ReadSong>)> then) override;
    void save(const fs::path& file, Agreed agreed, std::function<void(const SaveEnd&)> then) override;
    SongToExport songToExport() const override { return {songToWrite(), original, originalUnknown}; }
    void saveCopy(const SongToExport& song, const fs::path& file, Agreed agreed,
                  std::function<void(const SaveEnd&)> then) override;
    void renameFile(const fs::path& newFile, std::function<void(const RenameEnd&)> then) override;
    void moveFile(const fs::path& file, const fs::path& newFile, std::function<void(const RenameEnd&)> then) override;
    void findFile(std::function<void(bool isKnown)> then) override;
    void whenNoSaveRuns(std::function<void()> then) override;
    void dropCopies(std::function<void(bool)> then) override;
    void giveUp(std::uint64_t save) override;
    void filesWereShown(const SaveEnd& save) override;
    void fileWasDeleted(const fs::path& file, std::function<void()> then) override;

    void findLeftCopies(std::function<void(std::vector<LeftCopy>)> then) override;
    void recover(const LeftCopy& copy, std::function<void(Result<ReadSong>)> then) override;
    void deleteCopy(const LeftCopy& copy, std::function<void(bool)> then) override;

private:
    /// Save and Save as get a number, counted from 1. For everything else it is 0.
    struct Save {
        std::uint64_t number = 0;
        SongState song;
    };
    struct Unfinished {
        Folder folder;
        SaveEnd end;
        std::uint64_t forGiveUp = 0;
        Save save;
    };

    /// Files of a save that stay next to it. Its note goes once the person has seen where they are.
    struct FilesLeft {
        Folder folder;
        SaveEnd end;
    };

    void post(std::function<void()> work);
    bool haveFolder();
    void useFolder(Folder other);
    void removeIfEmpty(const Folder& left);

    void readThen(const fs::path& file, std::optional<SongOrigin> origin, std::function<void(Result<ReadSong>)> then);
    void startSave(Save save, SaveRequest request, std::function<void(const SaveEnd&)> then);
    std::optional<std::vector<SaveEnd>> settle(const Folder& from);
    void saveEnded(const Folder& from, const Save& save, const SaveEnd& end);
    void settled(const Folder& from, const std::vector<SaveEnd>& ends);
    void learn(const Folder& from, const Save& save, const SaveEnd& end);
    void neverLearned(const Save& save);
    RenameRequest requestToRename(const fs::path& file, const fs::path& newFile);
    void renameEnded(const fs::path& before, const RenameEnd& end, bool isOwn);
    void addUnfinished(const Folder& from, Save save, const SaveEnd& end);
    void settleAgain();
    void givenUp(std::uint64_t save, const std::optional<SaveEnd>& end);
    void tellThoseWaiting();

    void belongsTo(const fs::path& broughtOver);
    bool ownSaveIsOpen() const;
    bool trackLockWasSwitched() const;
    bool songNeedsDot() const;
    void updateDot();
    void showDot(bool shows);
    void dropBeforeDotGoes();
    void lookedForSaved(const SongState& song, const fs::path& file, std::optional<bool> isThere);
    void dropNow();
    void dropEnded(const Folder& from, std::uint64_t newest, bool gone);
    void dropClosedSong();

    void updateBehind();
    void startCopy();
    void copyEnded(const Folder& from, std::uint64_t number, const Status& written);
    void forgetCopy();
    SongState songToWrite() const { return asWritten && current ? asWritten(current) : current; }

    void tell(const KeeperTrouble& trouble);
    void tellFilesLeft(const Folder& from, const SaveEnd& end);
    void forget(const Folder& from, const SaveEnd& end);
    void changedSomething();

    KeeperParts parts;
    std::shared_ptr<const SoundRules> rules;
    std::shared_ptr<bool> alive = std::make_shared<bool>(true);

    Folder folder; ///< Empty while it cannot be made.
    OwnFile own;   ///< Only for the thread that saves.

    SongState current;
    SongState saved; ///< What the song's own file held when it was opened or saved. Empty when that is not known.
    std::optional<Checksum> savedContent; ///< Of that file.
    bool savedNotSeen = false; ///< Nobody could say just now whether the file still holds it.
    fs::path ownFile;
    fs::path original; ///< The file that must not be replaced. Stays the same after Save as.
    NextSave next = NextSave::asksForName;
    bool keepOriginal = false;
    bool originalUnknown = false; ///< Nobody knows which file the song came from, so no file may be replaced.
    bool isRecovered = false;     ///< And has not been saved since then.
    bool dot = false;
    bool closing = false; ///< The person does not want the song any more, and its copies are going.

    std::uint64_t renames = 0; ///< So many has the screen heard of.
    std::uint64_t newestSave = 0;
    std::uint64_t savedBy = 1; ///< The save that made the saved state. Older ones do not matter any more.
    int savesRunning = 0;
    int ownSavesRunning = 0; ///< Without copies to pass on, which do not matter for the dot.
    int looksRunning = 0;    ///< After a file was deleted.
    std::vector<std::function<void()>> waitingForSaves;
    std::vector<Unfinished> unfinished;
    std::vector<FilesLeft> notShown;
    std::uint64_t newestForGiveUp = 0;
    bool settleRunning = false;

    std::uint64_t newestCopy = 0; ///< The highest number of a copy or a save so far, in this folder.
    std::uint64_t songBegan = 0;  ///< That number when the open song was opened.
    SongState copied;             ///< The song in the newest copy, or in the one that is being written.
    std::uint64_t copiedNumber = 0;
    bool copyRunning = false;
    bool copiesFail = false;
    std::optional<milliseconds> behindSince; ///< When the newest copy stopped being the song on the screen.
    bool dropRunning = false;
    std::uint64_t newestOfClosedSong = 0; ///< Of the copies that are still to go after another song was opened.
    milliseconds lastRetry{0};
};

FileSongKeeper::FileSongKeeper(KeeperParts usedParts)
    : parts(std::move(usedParts)), rules(std::make_shared<const SoundRules>(std::move(parts.rules)))
{
    lastRetry = parts.clock();
    haveFolder();
}

FileSongKeeper::~FileSongKeeper()
{
    // The real lanes finish their work when they go, and until then it still needs this object.
    parts.saves = nullptr;
    parts.copies = nullptr;
    alive.reset();
    if (folder)
        folder->copies.removeIfEmpty();
}

/// Does something on the screen's thread, unless this keeper is gone by then.
void FileSongKeeper::post(std::function<void()> work)
{
    parts.screen([stillThere = std::weak_ptr<bool>(alive), work = std::move(work)] {
        if (stillThere.lock())
            work();
    });
}

bool FileSongKeeper::isStillTrying(const SaveEnd& save) const
{
    return std::ranges::any_of(unfinished, [&](const Unfinished& each) { return each.end.note == save.note; });
}

bool FileSongKeeper::haveFolder()
{
    if (!folder)
        if (auto made = RunFolder::make(parts.disk, parts.folder))
            useFolder(std::make_shared<SongFolder>(parts.disk, std::move(made), parts.home));
    return folder != nullptr;
}

void FileSongKeeper::useFolder(Folder other)
{
    folder = std::move(other);
    songBegan = newestCopy = folder->copies.newestNumber();
    newestOfClosedSong = 0;
}

void FileSongKeeper::removeIfEmpty(const Folder& left)
{
    if (left && left != folder)
        parts.copies([left] { left->copies.removeIfEmpty(); });
}

void FileSongKeeper::tick()
{
    const milliseconds now = parts.clock();
    updateBehind();
    if (behindSince && now - *behindSince >= copyAfter && !copyRunning)
        startCopy();
    if (now - lastRetry < retryAfter)
        return;
    lastRetry = now;
    settleAgain();
    dropClosedSong();
    updateDot();
}

// The open song

void FileSongKeeper::songChanged(SongState song)
{
    current = std::move(song);
    closing = false;
    updateBehind();
    updateDot();
}

void FileSongKeeper::songOpened(SongState song, SongOrigin origin)
{
    const Folder before = folder;
    const std::uint64_t newestBefore = newestCopy;
    forgetCopy();
    current = std::move(song);
    closing = false;
    savedBy = newestSave + 1;
    ownFile = origin.file;
    keepOriginal = origin.keepOriginal;
    originalUnknown = origin.originalUnknown;
    original = origin.protectedFile;
    if (original.empty() && origin.keepOriginal && !origin.originalUnknown)
        original = origin.file;
    isRecovered = origin.recoveredIn != nullptr;
    next = ownFile.empty() || keepOriginal ? NextSave::asksForName
           : isRecovered                     ? NextSave::asksToReplace
                                           : NextSave::goesAhead;
    saved = isRecovered ? nullptr : current;
    savedContent = origin.content;
    savedNotSeen = false;
    if (isRecovered && origin.recoveredIn != before) {
        useFolder(origin.recoveredIn);
        copied = current;
        copiedNumber = newestCopy;
        if (before)
            parts.copies([before, newestBefore] {
                static_cast<void>(before->copies.dropClosedSong(newestBefore));
                before->copies.removeIfEmpty();
            });
    } else {
        newestOfClosedSong = newestCopy;
        dropClosedSong();
    }
    songBegan = newestCopy;
    parts.saves([this, origin, itsFolder = folder] { own.open(origin, itsFolder); });
    dot = isRecovered;
    updateBehind();
    changedSomething();
}

void FileSongKeeper::read(const fs::path& file, std::function<void(Result<ReadSong>)> then)
{
    readThen(file, std::nullopt, std::move(then));
}

/// Without an origin, the song comes from this file itself.
void FileSongKeeper::readThen(const fs::path& file, std::optional<SongOrigin> origin,
                              std::function<void(Result<ReadSong>)> then)
{
    parts.saves([this, file, origin = std::move(origin), then = std::move(then)] {
        const auto opened = openSongFile(parts.disk, file, *rules);
        const bool canBeSavedThere =
            !opened || origin || parts.disk.canSaveSafely(opened.value().file.parent_path());
        post([origin, then, opened, canBeSavedThere] {
            if (!opened) {
                then(opened.error());
                return;
            }
            const SongFromFile& song = opened.value();
            const bool keepsOriginal = song.report.keepOriginalSong();
            const SongOrigin itself{.file = song.file,
                                    .content = song.content,
                                    .keepOriginal = keepsOriginal,
                                    .protectedFile = keepsOriginal ? song.file : fs::path{},
                                    .originalUnknown = false,
                                    .trackLockWasSwitched = false,
                                    .recoveredIn = nullptr};
            SongOrigin chosen = origin.value_or(itself);
            if (keepsOriginal && !chosen.originalUnknown && chosen.protectedFile.empty() && !chosen.file.empty())
                chosen.protectedFile = chosen.file;
            chosen.keepOriginal = chosen.keepOriginal || keepsOriginal;
            Song readSong = song.song;
            if (chosen.trackLockWasSwitched) // Undo cannot go back to before the switch any more.
                readSong.trackLockSwitch = Identity();
            then(ReadSong{std::move(readSong), song.report, std::move(chosen), canBeSavedThere});
        });
    });
}

// Saving

void FileSongKeeper::save(const fs::path& file, Agreed agreed, std::function<void(const SaveEnd&)> then)
{
    haveFolder();
    // This save drops the copies so far. Whoever goes back to an older one meanwhile needs a new copy of it.
    if (!isSameSong(current, copied))
        forgetCopy();
    ++ownSavesRunning;
    dot = true;
    startSave({++newestSave, current},
              {.folder = folder,
               .song = songToWrite(),
               .file = file,
               .agreed = agreed,
               .original = original,
               .originalUnknown = originalUnknown,
               .ownFileMustStay = keepOriginal,
               .trackLockWasSwitched = trackLockWasSwitched(),
               .isRecovered = isRecovered,
               .newestCopy = ++newestCopy,
               .renamesKnown = renames},
              std::move(then));
}

void FileSongKeeper::saveCopy(const SongToExport& song, const fs::path& file, Agreed agreed,
                              std::function<void(const SaveEnd&)> then)
{
    haveFolder();
    startSave({},
              {.folder = folder,
               .song = song.song,
               .file = file,
               .agreed = agreed,
               .original = song.original,
               .originalUnknown = song.originalUnknown},
              std::move(then));
}

void FileSongKeeper::startSave(Save save, SaveRequest request, std::function<void(const SaveEnd&)> then)
{
    ++savesRunning;
    parts.saves([this, save = std::move(save), request = std::move(request), then = std::move(then)] {
        own.use(request.folder);
        const auto earlier = settle(request.folder);
        SaveRequest now = request;
        if (request.newestCopy) {
            now.file = own.nameNow(request.file, request.renamesKnown);
            now.original = own.nameNow(request.original, request.renamesKnown);
        }
        const SaveEnd end = saveSong(parts, now, *rules, own);
        own.learn(request.folder, end);
        post([this, save, from = request.folder, earlier, end, then] {
            if (earlier)
                settled(from, *earlier);
            saveEnded(from, save, end);
            then(end);
            tellThoseWaiting();
        });
    });
    changedSomething();
}

/// For the thread that saves. Nothing comes back when the app cannot look just now.
std::optional<std::vector<SaveEnd>> FileSongKeeper::settle(const Folder& from)
{
    auto ends = from ? from->saves.settle() : std::nullopt;
    if (ends)
        for (const SaveEnd& end : *ends)
            own.learn(from, end);
    return ends;
}

void FileSongKeeper::saveEnded(const Folder& from, const Save& save, const SaveEnd& end)
{
    --savesRunning;
    if (save.number > 0)
        --ownSavesRunning;
    learn(from, save, end);
    if (!end.finished)
        addUnfinished(from, save, end);
    else if (!end.leftThere.empty())
        notShown.push_back({from, end}); // The answer to the save says where they are.
    updateBehind();
    updateDot();
    changedSomething();
}

/// What a save that has its file means for the open song.
void FileSongKeeper::learn(const Folder& from, const Save& save, const SaveEnd& end)
{
    if (!end.saved)
        return;
    if (from == folder && end.newestCopy && copiedNumber <= *end.newestCopy)
        forgetCopy();
    if (save.number < savedBy)
        return;
    savedBy = save.number;
    saved = save.song;
    savedContent = end.content;
    savedNotSeen = false;
    ownFile = end.file;
    keepOriginal = false;
    isRecovered = false;
    next = NextSave::goesAhead;
}

/// Nobody will ever say how this save ended. So it is not known what the song's own file holds, until a later one is in
/// its place.
void FileSongKeeper::neverLearned(const Save& save)
{
    if (save.number >= savedBy)
        saved = nullptr;
}

void FileSongKeeper::addUnfinished(const Folder& from, Save save, const SaveEnd& end)
{
    unfinished.push_back({from, end, ++newestForGiveUp, std::move(save)});
    tell({KeeperTrouble::Kind::saveNotFinished, end.error, end, newestForGiveUp});
}

/// Takes in how the saves of one folder stand. The note of one that is not among them is gone, and not through us.
void FileSongKeeper::settled(const Folder& from, const std::vector<SaveEnd>& ends)
{
    for (Unfinished& save : std::exchange(unfinished, {})) {
        const auto end = std::ranges::find(ends, save.end.note, &SaveEnd::note);
        if (save.folder != from) {
            unfinished.push_back(std::move(save));
            continue;
        }
        if (end == ends.end()) {
            neverLearned(save.save);
            continue;
        }
        learn(from, save.save, *end);
        if (!end->finished)
            unfinished.push_back({from, *end, save.forGiveUp, save.save});
        else if (!end->leftThere.empty())
            tellFilesLeft(from, *end);
    }
    if (std::ranges::find(unfinished, from, &Unfinished::folder) == unfinished.end())
        removeIfEmpty(from);
}

void FileSongKeeper::settleAgain()
{
    if (settleRunning || unfinished.empty())
        return;
    settleRunning = true;
    std::vector<Folder> folders;
    for (const Unfinished& save : unfinished)
        if (std::ranges::find(folders, save.folder) == folders.end())
            folders.push_back(save.folder);
    parts.saves([this, folders = std::move(folders)] {
        std::vector<std::pair<Folder, std::vector<SaveEnd>>> all;
        for (const Folder& from : folders)
            if (auto ends = settle(from))
                all.emplace_back(from, std::move(*ends));
        post([this, all = std::move(all)] {
            settleRunning = false;
            for (const auto& [from, ends] : all)
                settled(from, ends);
            updateBehind();
            updateDot();
            changedSomething();
        });
    });
}

void FileSongKeeper::giveUp(std::uint64_t save)
{
    const auto found = std::ranges::find(unfinished, save, &Unfinished::forGiveUp);
    if (found == unfinished.end())
        return;
    parts.saves([this, save, from = found->folder, end = found->end] {
        post([this, save, left = from->saves.giveUp(end)] { givenUp(save, left); });
    });
}

void FileSongKeeper::givenUp(std::uint64_t save, const std::optional<SaveEnd>& end)
{
    const auto found = std::ranges::find(unfinished, save, &Unfinished::forGiveUp);
    if (found == unfinished.end())
        return; // It has ended after all.
    const Folder from = found->folder;
    if (!end)
        return; // It goes on trying quietly, and is not told again while the app runs.
    if (!end->saved)
        neverLearned(found->save);
    unfinished.erase(found);
    if (end->leftThere.empty())
        forget(from, *end);
    else
        tellFilesLeft(from, *end);
    updateBehind();
    updateDot();
}

void FileSongKeeper::filesWereShown(const SaveEnd& save)
{
    const auto found = std::ranges::find_if(notShown, [&](const FilesLeft& left) { return left.end.note == save.note; });
    if (found == notShown.end())
        return;
    forget(found->folder, found->end);
    notShown.erase(found);
}

void FileSongKeeper::renameFile(const fs::path& newFile, std::function<void(const RenameEnd&)> then)
{
    parts.saves([this, request = requestToRename(ownFile, newFile), then = std::move(then)] {
        const fs::path before = own.file;
        RenameRequest now = request;
        now.file = own.nameNow(request.file, request.renamesKnown);
        const RenameEnd end = renameSong(parts.disk, now, own);
        if (end.renamed)
            own.rename(end.file, end.content);
        post([this, before, end, then] {
            renameEnded(before, end, true);
            then(end);
            tellThoseWaiting();
        });
    });
    changedSomething();
}

void FileSongKeeper::moveFile(const fs::path& file, const fs::path& newFile, std::function<void(const RenameEnd&)> then)
{
    parts.saves([this, request = requestToRename(file, newFile), mustStay = original, then = std::move(then)] {
        const fs::path before = own.file;
        RenameRequest now = request;
        now.file = own.nameNow(request.file, request.renamesKnown);
        const fs::path real = parts.disk.resolved(now.file);
        now.which.isOriginal = isOneFile(parts.disk, real, own.file);
        now.which.isProtected = isOneFile(parts.disk, real, mustStay);
        const RenameEnd end = moveSong(parts.disk, now);
        // Save still asks before it replaces what it would not have replaced in the old place.
        if (end.renamed && now.which.isOriginal)
            own.rename(end.file, own.content);
        post([this, before, end, mustStay, which = now.which, then] {
            if (end.renamed && which.isProtected && original == mustStay)
                original = end.file;
            renameEnded(before, end, which.isOriginal);
            then(end);
            tellThoseWaiting();
        });
    });
    changedSomething();
}

RenameRequest FileSongKeeper::requestToRename(const fs::path& file, const fs::path& newFile)
{
    haveFolder();
    ++savesRunning;
    newestCopy += 2;
    return {.folder = folder,
            .file = file,
            .newFile = newFile,
            .number = newestCopy - 1,
            .renamesKnown = renames,
            .which = {.songBegan = songBegan, .isRecovered = isRecovered}};
}

void FileSongKeeper::renameEnded(const fs::path& before, const RenameEnd& end, bool isOwn)
{
    --savesRunning;
    if (end.renamed && isOwn) {
        ++renames;
        if (ownFile == before)
            ownFile = end.file;
    }
    changedSomething();
}

void FileSongKeeper::findFile(std::function<void(bool)> then)
{
    if (!isRecovered || ownFile.empty())
        return post([then = std::move(then)] { then(true); });
    parts.saves([this, from = ownFile, then = std::move(then)] {
        post([this, from, then, now = placeOfSong(parts.disk, parts.home, parts.user, from)] {
            const bool hasCome = now.is == SongPlace::Is::here || now.is == SongPlace::Is::gone;
            const bool changesPlace = hasCome && now.file != from && isRecovered && ownFile == from;
            const bool mustWait = changesPlace && ownSaveIsOpen(); // If that ends well, it decides.
            if (changesPlace && !mustWait)
                belongsTo(now.file);
            then(now.is != SongPlace::Is::nobodyKnows && !mustWait);
        });
    });
}

/// The file that must stay is still the old one. mustStay() finds the one here itself.
void FileSongKeeper::belongsTo(const fs::path& broughtOver)
{
    parts.saves([this, from = std::exchange(ownFile, broughtOver), broughtOver] {
        if (own.file == from)
            own.file = broughtOver;
    });
    if (ownFile.empty())
        next = NextSave::asksForName;
    forgetCopy(); // The one on the disk names the old file, so there has to be a new one.
    updateBehind();
    changedSomething();
}

void FileSongKeeper::whenNoSaveRuns(std::function<void()> then)
{
    waitingForSaves.push_back(std::move(then));
    post([this] { tellThoseWaiting(); });
}

void FileSongKeeper::tellThoseWaiting()
{
    // Copies that are just being dropped still hold the dot, although everything is saved. While the app looks which file
    // was deleted, there may be no dot yet, although the song's file is gone.
    if (savesRunning > 0 || dropRunning || looksRunning > 0)
        return;
    for (const auto& then : std::exchange(waitingForSaves, {}))
        then();
}

void FileSongKeeper::fileWasDeleted(const fs::path& file, std::function<void()> then)
{
    ++looksRunning;
    parts.saves([this, file, then = std::move(then)] {
        post([this, then, real = parts.disk.resolved(file)] {
            --looksRunning;
            if (!ownFile.empty() && real == ownFile) {
                saved = nullptr;
                updateBehind();
                updateDot();
            }
            then();
            tellThoseWaiting();
        });
    });
}

// The dot

/// Once a later save is in its place, it does not matter how an earlier one ended.
bool FileSongKeeper::ownSaveIsOpen() const
{
    return ownSavesRunning > 0 ||
           std::ranges::any_of(unfinished, [this](const Unfinished& save) { return save.save.number >= savedBy; });
}

/// Since the song's own file was written. After Undo, the song has the switch again that it had then.
bool FileSongKeeper::trackLockWasSwitched() const
{
    const auto& switched = current->trackLockSwitch.value;
    return switched && (!saved || saved->trackLockSwitch.value != switched);
}

bool FileSongKeeper::songNeedsDot() const
{
    return ownSaveIsOpen() || !isSameSong(current, saved);
}

void FileSongKeeper::updateDot()
{
    if (songNeedsDot())
        showDot(true);
    else if (dot)
        dropBeforeDotGoes();
}

void FileSongKeeper::showDot(bool shows)
{
    if (std::exchange(dot, shows) != shows)
        changedSomething();
}

/// That the song was saved once does not say that it is still in its file. Somebody may have removed that since then.
/// So the recovery copies and the dot go only when the app has just read this song there. A new song has no file yet.
void FileSongKeeper::dropBeforeDotGoes()
{
    if (dropRunning)
        return;
    if (ownFile.empty()) {
        dropNow();
        return;
    }
    dropRunning = true;
    parts.saves([this, song = saved, file = ownFile, content = savedContent] {
        post([this, song, file, isThere = holdsNow(parts.disk, file, content)] { lookedForSaved(song, file, isThere); });
    });
}

void FileSongKeeper::lookedForSaved(const SongState& song, const fs::path& file, std::optional<bool> isThere)
{
    dropRunning = false;
    if (song == saved && file == ownFile && !songNeedsDot()) { // Or else the person has gone on.
        savedNotSeen = !isThere;
        if (isThere == false)
            saved = nullptr;
        if (isThere == true)
            dropNow();
    }
    if (!savedNotSeen) // Or else the next try is a little later.
        updateDot();
    updateBehind();
    tellThoseWaiting();
}

void FileSongKeeper::dropNow()
{
    forgetCopy();
    if (!folder) {
        showDot(false);
        return;
    }
    dropRunning = true;
    parts.copies([this, from = folder, newest = newestCopy] {
        const bool gone = from->copies.drop(newest);
        post([this, from, newest, gone] { dropEnded(from, newest, gone); });
    });
}

void FileSongKeeper::dropEnded(const Folder& from, std::uint64_t newest, bool gone)
{
    dropRunning = false;
    // While it ran, the person may have gone on, and there may be a newer copy.
    const bool thatWasAll = from == folder && newest == newestCopy && !songNeedsDot();
    if (gone && thatWasAll)
        showDot(false);
    else if (gone)
        updateDot();
    updateBehind();
    tellThoseWaiting();
}

// Recovery copies

void FileSongKeeper::updateBehind()
{
    const bool needsCopy = !closing && current && (songNeedsDot() || savedNotSeen) && !isSameSong(current, copied);
    if (!needsCopy)
        behindSince.reset();
    else if (!behindSince)
        behindSince = parts.clock();
}

void FileSongKeeper::startCopy()
{
    copyRunning = true;
    behindSince.reset();
    const bool canWrite = haveFolder();
    copied = current;
    copiedNumber = ++newestCopy;
    const CopyFacts facts{.title = current->name,
                          .original = ownFile,
                          .keepOriginal = keepOriginal,
                          .protectedFile = original,
                          .originalUnknown = originalUnknown,
                          .trackLockWasSwitched = trackLockWasSwitched(),
                          .openAs = parts.openAs,
                          .songBegan = songBegan,
                          .secondsSince1970 = parts.secondsSince1970()};
    parts.copies([this, to = folder, song = songToWrite(), number = copiedNumber, facts, canWrite] {
        Status written = cannotStart(DiskResult::failed);
        if (canWrite) {
            const auto text = songToText(*song, *rules);
            written = text ? to->copies.write(number, text.value(), facts) : Status(text.error());
        }
        post([this, to, number, written] { copyEnded(to, number, written); });
    });
}

void FileSongKeeper::copyEnded(const Folder& from, std::uint64_t number, const Status& written)
{
    copyRunning = false;
    const bool isWanted = from == folder && number == copiedNumber;
    if (written) {
        copiesFail = false;
    } else if (isWanted) {
        forgetCopy();
        if (!std::exchange(copiesFail, true))
            tell({KeeperTrouble::Kind::noCopies,
                  {ErrorKind::cannotWrite, "No recovery copy can be written, so a crash would now lose your unsaved work. " +
                                               written.error().message},
                  {},
                  0});
    }
    updateBehind();
}

void FileSongKeeper::forgetCopy()
{
    copied = nullptr;
    copiedNumber = 0;
}

void FileSongKeeper::dropCopies(std::function<void(bool)> then)
{
    closing = true;
    forgetCopy();
    updateBehind();
    parts.copies([this, from = folder, newest = newestCopy, then = std::move(then)] {
        const bool gone = !from || from->copies.drop(newest);
        post([this, gone, then] {
            closing = gone;
            updateBehind();
            then(gone);
        });
    });
}

/// Goes on dropping the copies of a song after another one has been opened.
void FileSongKeeper::dropClosedSong()
{
    if (newestOfClosedSong == 0 || !folder)
        return;
    parts.copies([this, from = folder, newest = newestOfClosedSong] {
        if (from->copies.dropClosedSong(newest))
            post([this, from, newest] {
                if (from == folder && newest == newestOfClosedSong)
                    newestOfClosedSong = 0;
            });
    });
}

// After a crash

void FileSongKeeper::findLeftCopies(std::function<void(std::vector<LeftCopy>)> then)
{
    parts.saves([this, then = std::move(then)] {
        post([this, then, left = findLeftBehind(parts.disk, parts.folder, parts.home)] {
            for (const EarlierSave& save : left.saves) {
                if (save.end.finished)
                    tellFilesLeft(save.folder, save.end);
                else
                    addUnfinished(save.folder, {}, save.end);
            }
            if (!left.notReadable.empty())
                tell({KeeperTrouble::Kind::workNotReadable,
                      {ErrorKind::cannotRead,
                       "There may be unsaved work from before, but the app cannot read it just now. "
                       "Nothing was deleted, and the app looks again at its next start."},
                      SaveEnd{.leftThere = left.notReadable},
                      0});
            then(left.copies);
        });
    });
}

void FileSongKeeper::recover(const LeftCopy& copy, std::function<void(Result<ReadSong>)> then)
{
    if (!copy.otherWorkStays) {
        readThen(copy.copy,
                 SongOrigin{.file = copy.original,
                            .content = std::nullopt,
                            .keepOriginal = copy.keepOriginal,
                            .protectedFile = copy.protectedFile,
                            .originalUnknown = copy.originalUnknown,
                            .trackLockWasSwitched = copy.trackLockWasSwitched,
                            .recoveredIn = copy.folder},
                 std::move(then));
        return;
    }
    parts.saves([this, copy, then = std::move(then)] {
        post([this, then, moved = moveToOwnFolder(parts.disk, parts.folder, copy, parts.home)] {
            if (moved)
                recover(moved.value(), then);
            else
                then(moved.error());
        });
    });
}

void FileSongKeeper::deleteCopy(const LeftCopy& copy, std::function<void(bool)> then)
{
    parts.copies([this, copy, then = std::move(then)] {
        const bool gone = copy.folder->copies.drop(copy.number);
        if (gone)
            copy.folder->copies.removeIfEmpty();
        post([gone, then] { then(gone); });
    });
}

/// Tells it a little later, so that what the app does then never meets a half finished change here.
void FileSongKeeper::tell(const KeeperTrouble& trouble)
{
    post([this, trouble] {
        if (onTrouble)
            onTrouble(trouble);
    });
}

void FileSongKeeper::tellFilesLeft(const Folder& from, const SaveEnd& end)
{
    notShown.push_back({from, end});
    tell({KeeperTrouble::Kind::filesLeft, end.error, end, 0});
}

void FileSongKeeper::forget(const Folder& from, const SaveEnd& end)
{
    parts.saves([this, from, end] {
        if (forgetSave(parts.disk, end))
            post([this, from] { removeIfEmpty(from); });
    });
}

void FileSongKeeper::changedSomething()
{
    if (onChange)
        onChange();
}

} // namespace

void SongKeeper::rename(const fs::path& newFile, Agreed agreed,
                        std::function<void(const SaveEnd&, const RenameEnd&)> then)
{
    save(file(), agreed, [this, newFile, then = std::move(then)](const SaveEnd& end) {
        if (!end.saved)
            return then(end, {.before = file(), .file = file()});
        renameFile(newFile, [end, then](const RenameEnd& renamed) { then(end, renamed); });
    });
}

std::unique_ptr<SongKeeper> makeSongKeeper(KeeperParts parts)
{
    return std::make_unique<FileSongKeeper>(std::move(parts));
}

std::unique_ptr<SongKeeper> makeSongKeeper(const fs::path& folder, SoundRules rules,
                                           std::function<void(std::function<void()>)> runOnScreen, const fs::path& home,
                                           const UserFolders& user, Disk& disk, WhichSong openAs)
{
    const auto newLane = [] {
        return [thread = std::make_shared<WorkQueue>()](std::function<void()> work) { thread->add(std::move(work)); };
    };
    return makeSongKeeper({.disk = disk,
                           .folder = folder,
                           .rules = std::move(rules),
                           .saves = newLane(),
                           .copies = newLane(),
                           .screen = std::move(runOnScreen),
                           .clock = [] {
                               const auto now = std::chrono::steady_clock::now().time_since_epoch();
                               return std::chrono::duration_cast<milliseconds>(now);
                           },
                           .secondsSince1970 = [] {
                               const auto now = std::chrono::system_clock::now().time_since_epoch();
                               return std::int64_t{std::chrono::duration_cast<std::chrono::seconds>(now).count()};
                           },
                           .home = home,
                           .user = user,
                           .openAs = openAs});
}

bool belongsToSave(Disk& disk, const fs::path& folder, const fs::path& file)
{
    return isNewFileOfSave(disk, RunFolder::notesOfAll(disk, folder).value_or(std::vector<fs::path>{}), file);
}

} // namespace iconsequence
