#include "SongFinder.h"

#include <mutex>
#include <thread>
#include <unordered_set>

namespace iconsequence {

namespace {
std::vector<std::filesystem::path> withoutEmpty(std::vector<std::filesystem::path> folders)
{
    std::erase(folders, std::filesystem::path{});
    return folders;
}
} // namespace

// Of the finder. Its threads share it, and it stays for as long as they run.
struct SongFinder::Life {
    std::mutex mutex;
    bool isOver = false; // Changes on the screen's thread only.
};

SongFinder::SongFinder(Disk& diskToRead, std::vector<Path> itsSongsFolders)
    : disk(diskToRead), songsFolders(withoutEmpty(std::move(itsSongsFolders))), life(std::make_shared<Life>())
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
    ++looks;
    auto now = songsFolders;
    if (otherFolders)
        for (auto& folder : withoutEmpty(otherFolders()))
            if (std::ranges::find(now, folder) == now.end())
                now.push_back(std::move(folder));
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

bool SongFinder::haveSongsFoldersAnswered() const
{
    return std::ranges::all_of(songsFolders, [this](const Path& folder) {
        const auto reading = readings.find(folder);
        return reading != readings.end() && reading->second.last;
    });
}

std::filesystem::path SongFinder::unreadableSongsFolder() const
{
    const auto isUnreadable = [this](const Path& folder) {
        const auto reading = readings.find(folder);
        return reading != readings.end() && reading->second.last && !reading->second.last->canBeRead;
    };
    const auto found = std::ranges::find_if(songsFolders, isUnreadable);
    return found == songsFolders.end() ? Path{} : *found;
}

const std::vector<FoundSong>& SongFinder::songs()
{
    if (!std::exchange(isMerged, true))
        merge();
    return merged;
}

// The real paths tell almost always. For the rest, such as a server that has two names, only the disk knows. It is
// asked only when the newest songs in both are of the same time, or when they were the same folder before. Each look
// asks again, because a path can lead to another drive by then.
bool SongFinder::isSameFolder(const FolderRead& one, const FolderRead& other)
{
    if (one.folder == other.folder)
        return true;
    const std::pair both{one.folder, other.folder};
    const auto known = comparisons.find(both);
    const auto wasSame = known != comparisons.end() && known->second.isSame;
    const auto looksAlike =
        !one.songs.empty() && !other.songs.empty() && one.songs.front().changed == other.songs.front().changed;
    if (wasSame || looksAlike)
        compare(both);
    return wasSame;
}

void SongFinder::compare(const std::pair<Path, Path>& both)
{
    auto& comparison = comparisons[both];
    if (comparison.isRunning || comparison.atLook == looks)
        return;
    comparison.isRunning = true;
    comparison.atLook = looks;
    inBackground([&disk = disk, both] { return disk.isSameFile(both.first, both.second) == true; },
                 [this, both](bool isSame) {
                     auto& answered = comparisons[both];
                     answered.isRunning = false;
                     if (std::exchange(answered.isSame, isSame) == isSame)
                         return;
                     isMerged = false;
                     changes.sendChangeMessage();
                 });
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
    const auto* first = songsFolders.empty() ? nullptr : &readings[songsFolders.front()].last;
    const auto add = [&](const FolderRead& read, const SongInFolder& song, const Path& file) {
        if (files.insert(file.native()).second)
            merged.push_back({song.file, song.changed, first != nullptr && *first && read.folder == (*first)->folder});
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
