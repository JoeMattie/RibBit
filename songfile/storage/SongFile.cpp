#include "songfile/storage/SongFile.h"

#include "songfile/format/FileLimits.h"
#include "songfile/format/SongText.h"
#include "songfile/format/SoundReader.h"
#include "songfile/storage/FileNames.h"

#include <algorithm>
#include <functional>
#include <utility>

namespace iconsequence {

namespace {
constexpr std::size_t enoughToTell = 1'000;
}

Error whyNotRead(DiskResult why, const FileKind& kind)
{
    const auto because = [&](ErrorKind error, const char* end) {
        return Error{error, "This " + std::string(kind.noun) + end};
    };
    switch (why) {
    case DiskResult::tooBig: return tooBigToOpen(kind);
    case DiskResult::missing: return because(ErrorKind::fileMissing, " is not there any more.");
    case DiskResult::unreachable:
        return because(ErrorKind::fileMissing, " cannot be found. Its drive may have been taken out.");
    case DiskResult::notAllowed: return because(ErrorKind::cannotRead, " may not be opened by you.");
    case DiskResult::inUse: return because(ErrorKind::cannotRead, " is in use by another program.");
    default: return because(ErrorKind::cannotRead, " could not be read.");
    }
}

Result<std::string> readWholeFile(Disk& disk, const std::filesystem::path& file, const FileKind& kind)
{
    std::string text;
    DiskResult result = disk.read(file, enoughToTell, text);
    if (result == DiskResult::tooBig) {
        if (auto problem = problemWithBeginning(text, kind))
            return *std::move(problem);
        result = disk.read(file, largestFile, text);
    }
    if (result != DiskResult::done)
        return whyNotRead(result, kind);
    return text;
}

Result<std::vector<SongInFolder>> listSongs(Disk& disk, const std::filesystem::path& folder)
{
    std::vector<FileInFolder> files;
    std::vector<SongInFolder> songs;
    const DiskResult listed = disk.list(folder, files);
    if (listed != DiskResult::done && isDeleted(disk, folder))
        return songs;
    if (listed != DiskResult::done)
        return Error{ErrorKind::cannotRead, "The folder with your songs could not be read."};
    for (const FileInFolder& file : files) {
        if (!isNamedLike(songFile, file.name) || !file.changed)
            continue;
        const std::filesystem::path song = folder / pathOf(file.name);
        songs.push_back({song, *file.changed, file.isLink ? disk.resolved(song) : std::filesystem::path()});
    }
    std::ranges::stable_sort(songs, std::ranges::greater{}, &SongInFolder::changed);
    return songs;
}

Result<SongFromFile> openSongFile(Disk& disk, const std::filesystem::path& file, const SoundRules& rules)
{
    const std::filesystem::path real = disk.resolved(file);
    const auto text = readWholeFile(disk, real, songFile);
    if (!text)
        return text.error();
    auto opened = songFromText(text.value(), rules);
    if (!opened)
        return opened.error();
    OpenedSong song = std::move(opened).value();
    return SongFromFile{std::move(song.song), std::move(song.report), real, checksumOf(text.value()),
                        disk.numberOfDrive(real.parent_path())};
}

} // namespace iconsequence
