#include "SongFinder.h"

#include <mutex>
#include <thread>
#include <unordered_set>

namespace iconsequence {

// Of the finder. Its threads share it, and it stays for as long as they run.
struct SongFinder::Life {
    std::mutex mutex;
    bool isOver = false; // Changes on the screen's thread only.
};

SongFinder::SongFinder(Disk& diskToRead, Path folder)
    : disk(diskToRead), songsFolder(std::move(folder)), life(std::make_shared<Life>())
{
}

SongFinder::~SongFinder()
{
    const std::lock_guard guard(life->mutex);
    life->isOver = true;
}

// The work can take for ever, so nobody waits for its thread. What comes after it runs on the screen's thread, unless
// this is gone by then.
template <typename Work, typename Then>
void SongFinder::inBackground(Work work, Then then)
{
    std::thread([life = life, work = std::move(work), then = std::move(then)] {
        auto answer = std::make_shared<decltype(work())>(work());
        const std::lock_guard guard(life->mutex); // The messages can be gone soon after the finder.
        if (life->isOver)
            return;
        juce::MessageManager::callAsync([life, answer, then] {
            if (!life->isOver)
                then(std::move(*answer));
        });
    }).detach();
}

void SongFinder::look()
{
    std::vector<Path> now{songsFolder};
    if (otherFolders)
        for (auto& folder : otherFolders())
            if (std::ranges::find(now, folder) == now.end())
                now.push_back(std::move(folder));
    std::erase(now, Path{});
    if (std::exchange(folders, now) != now)
        isMerged = false;
    for (const auto& folder : folders)
        read(folder);
    changes.sendChangeMessage();
}

void SongFinder::read(const Path& folder)
{
    auto& reading = readings[folder];
    reading.isWantedAgain = reading.isRunning;
    if (std::exchange(reading.isRunning, true))
        return;
    inBackground(
        [&disk = disk, folder] {
            FolderRead found;
            found.folder = disk.resolved(folder);
            if (auto songs = listSongs(disk, found.folder)) {
                found.canBeRead = true;
                found.songs = std::move(songs).value();
            }
            return found;
        },
        [this, folder](FolderRead found) {
            auto& answered = readings[folder];
            answered.last = std::move(found);
            answered.isRunning = false;
            isMerged = false;
            if (answered.isWantedAgain)
                read(folder);
            changes.sendChangeMessage();
        });
}

bool SongFinder::isLooking() const
{
    return std::ranges::any_of(folders, [this](const Path& folder) { return readings.at(folder).isRunning; });
}

std::optional<bool> SongFinder::canReadSongsFolder() const
{
    if (songsFolder.empty())
        return true;
    const auto reading = readings.find(songsFolder);
    if (reading == readings.end() || !reading->second.last)
        return std::nullopt;
    return reading->second.last->canBeRead;
}

const std::vector<FoundSong>& SongFinder::songs()
{
    if (!std::exchange(isMerged, true))
        merge();
    return merged;
}

// The real paths tell almost always. For the rest, such as a server that has two names, only the disk knows. It is
// asked once, and only when the newest songs in both are of the same time.
bool SongFinder::isSameFolder(const FolderRead& one, const FolderRead& other)
{
    if (one.folder == other.folder)
        return true;
    const std::pair both{one.folder, other.folder};
    if (const auto known = sameFolders.find(both); known != sameFolders.end())
        return known->second;
    if (one.songs.empty() || other.songs.empty() || one.songs.front().changed != other.songs.front().changed)
        return false;
    sameFolders[both] = false;
    inBackground([&disk = disk, both] { return disk.isSameFile(both.first, both.second) == true; },
                 [this, both](bool isSame) {
                     if (!isSame)
                         return;
                     sameFolders[both] = true;
                     isMerged = false;
                     changes.sendChangeMessage();
                 });
    return false;
}

void SongFinder::merge()
{
    std::vector<const FolderRead*> different;
    for (const auto& folder : folders) {
        const auto& read = readings[folder].last;
        if (read && std::ranges::none_of(different, [&](const auto* other) { return isSameFolder(*other, *read); }))
            different.push_back(&*read);
    }

    merged.clear();
    std::unordered_set<Path::string_type> files; // As text, because comparing many paths takes long.
    const auto& inSongs = readings[songsFolder].last;
    const auto add = [&](const FolderRead& read, const SongInFolder& song, const Path& file) {
        if (files.insert(file.native()).second)
            merged.push_back({song.file, song.changed, inSongs && read.folder == inSongs->folder});
    };
    for (const auto* read : different)
        for (const auto& song : read->songs)
            if (song.leadsTo.empty())
                add(*read, song, song.file);
    // Then the links, because one that leads to a song in the list shows nothing new.
    for (const auto* read : different)
        for (const auto& song : read->songs)
            if (!song.leadsTo.empty())
                add(*read, song, song.leadsTo);
    std::ranges::stable_sort(merged, std::ranges::greater{}, &FoundSong::changed);
}

} // namespace iconsequence
