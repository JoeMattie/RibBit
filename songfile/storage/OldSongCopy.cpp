#include "songfile/storage/OldSongCopy.h"

#include "songfile/format/OldSongs.h"
#include "songfile/format/SongText.h"

#include <span>

namespace iconsequence {

namespace {

namespace fs = std::filesystem;

constexpr int mostCopies = 99;

bool isOldSong(const std::string& contents, const SoundRules& rules)
{
    const auto opened = songFromText(contents, rules);
    return opened && opened.value().report.convertedShape;
}

fs::path nameOfCopy(const fs::path& file, int number)
{
    std::string name = textOf(file.stem()) + " (" + std::to_string(oldTrackCount) + " tracks)";
    if (number > 1)
        name += " " + std::to_string(number);
    return file.parent_path() / pathOf(name + textOf(file.extension()));
}

Error notKept(const std::string& why)
{
    return {ErrorKind::cannotWrite, "This file has 8 tracks, and older versions of the app cannot open what is saved now. "
                                    "So the app keeps a copy of it first. That did not work, so the file stays as it was. "
                                        + why};
}

} // namespace

Result<fs::path> keepOldSong(Disk& disk, SafeSave& saves, const fs::path& file, const std::string& contents,
                             const SoundRules& rules)
{
    if (!isOldSong(contents, rules))
        return fs::path{};
    const auto write = [&](const WriteBytes& bytes) { return bytes(std::as_bytes(std::span(contents))); };
    for (int number = 1; number <= mostCopies; ++number) {
        const fs::path copy = nameOfCopy(file, number);
        if (disk.isLink(copy)) // It could lead back to the song.
            continue;
        if (disk.look(copy) != Found::nothing) {
            if (contentNow(disk, copy) == checksumOf(contents)) // From a save that did not get any further.
                return copy;
            continue;
        }
        const SaveEnd end = saves.save({.target = copy, .mayReplace = {}, .write = write, .shouldCancel = {}});
        if (end.saved && end.finished)
            return copy;
        if (end.trouble != SaveTrouble::nameIsTaken)
            return notKept(end.error.message);
    }
    return notKept("There are too many copies of it. Choose another name.");
}

} // namespace iconsequence
