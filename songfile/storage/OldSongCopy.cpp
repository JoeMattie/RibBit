#include "songfile/storage/OldSongCopy.h"

#include "songfile/format/OldSongs.h"
#include "songfile/format/SongText.h"

#include <optional>
#include <span>

namespace iconsequence {

namespace {

namespace fs = std::filesystem;

constexpr int mostCopies = 99;

std::optional<OldSongReason> reasonToKeep(const std::string& contents, bool trackLockChanges,
                                          const SoundRules& rules)
{
    const auto opened = songFromText(contents, rules);
    if (!opened)
        return std::nullopt;
    if (opened.value().report.convertedShape)
        return OldSongReason::eightTracks;
    if (trackLockChanges && notesThatTrackLockChanges(opened.value().song) > 0)
        return OldSongReason::beforeTrackLock;
    return std::nullopt;
}

fs::path nameOfCopy(const fs::path& file, OldSongReason reason, int number)
{
    std::string name = textOf(file.stem());
    name += reason == OldSongReason::eightTracks ? " (" + std::to_string(oldTrackCount) + " tracks)" : " (before lock mode)";
    if (number > 1)
        name += " " + std::to_string(number);
    return file.parent_path() / pathOf(name + textOf(file.extension()));
}

Error notKept(OldSongReason reason, const std::string& why)
{
    const std::string because = reason == OldSongReason::eightTracks
        ? "This file has 8 tracks, and older versions of the app cannot open what is saved now. "
        : "This file still has the instruments that the notes had before Instrument Track Lock Mode. ";
    return {ErrorKind::cannotWrite,
            because + "So the app keeps a copy of it first. That did not work, so the file stays as it was. " + why};
}

} // namespace

Result<OldSongCopy> keepOldSong(Disk& disk, SafeSave& saves, const fs::path& file, const std::string& contents,
                                bool trackLockChanges, const SoundRules& rules)
{
    const auto reason = reasonToKeep(contents, trackLockChanges, rules);
    if (!reason)
        return OldSongCopy{};
    const auto write = [&](const WriteBytes& bytes) { return bytes(std::as_bytes(std::span(contents))); };
    for (int number = 1; number <= mostCopies; ++number) {
        const fs::path copy = nameOfCopy(file, *reason, number);
        if (disk.isLink(copy)) // It could lead back to the song.
            continue;
        if (disk.look(copy) != Found::nothing) {
            if (contentNow(disk, copy) == checksumOf(contents)) // From a save that did not get any further.
                return OldSongCopy{copy, *reason};
            continue;
        }
        const SaveEnd end = saves.save({.target = copy, .mayReplace = {}, .write = write, .shouldCancel = {}});
        if (end.saved && end.finished)
            return OldSongCopy{copy, *reason};
        if (end.trouble != SaveTrouble::nameIsTaken)
            return notKept(*reason, end.error.message);
    }
    return notKept(*reason, "There are too many copies of it. Choose another name.");
}

} // namespace iconsequence
