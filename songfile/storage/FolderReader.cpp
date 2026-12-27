#include "songfile/storage/FolderReader.h"

#include "songfile/storage/FileNames.h"
#include "songfile/storage/FolderWork.h"

#include <algorithm>
#include <mutex>
#include <system_error>
#include <thread>
#include <utility>

namespace iconsequence {

namespace {

namespace fs = std::filesystem;
using State = FolderContents::State;

/// "C:\Songs\" is the same folder as "C:\Songs".
fs::path withoutSeparatorAtEnd(const fs::path& folder)
{
    return folder.has_relative_path() && !folder.has_filename() ? folder.parent_path() : folder;
}

bool isTopOfDrive(const fs::path& folder)
{
    const fs::path here = withoutSeparatorAtEnd(folder.lexically_normal());
    return here == withoutSeparatorAtEnd(topOfDrive(here).lexically_normal());
}

/// The disk could not list this folder.
State whyNotRead(Disk& disk, const fs::path& folder, DiskResult result)
{
    if (result == DiskResult::notAllowed)
        return State::notAllowed;
    const Found there = disk.look(folder);
    const bool isUnknownAtTop = there == Found::nothing && isTopOfDrive(folder);
    // On Windows, a path that cannot be opened counts as a link, too.
    if (there != Found::unreachable && disk.isLink(folder) && leadsToNothing(folder, result)) {
        std::vector<std::string> missing;
        const bool isOut = disk.listLinksToMissingDrives(folder.parent_path(), missing) == DiskResult::done &&
                           std::ranges::find(missing, textOf(folder.filename())) != missing.end();
        return isOut ? State::outOfReach : State::notThere;
    }
    if (there == Found::file)
        return State::isFile;
    if (there == Found::folder || isUnknownAtTop) // On Windows, an empty drive has nothing to list, not even itself.
        return result == DiskResult::missing    ? State::read
               : result == DiskResult::unreachable && isUnknownAtTop ? State::outOfReach
                                                                     : State::failed;
    return isDeleted(disk, folder) ? State::notThere : State::outOfReach;
}

} // namespace

FolderContents readFolder(Disk& disk, const fs::path& folder, const GoOn& goOn)
{
    FolderContents contents;
    std::vector<NameToShow> found;
    const auto isSong = [](std::string_view name) { return isNamedLike(songFile, name); };
    const DiskResult result = disk.browse(folder, isSong, goOn, found);
    if (goOn && !goOn())
        return {.state = State::stopped, .folders = {}, .songs = {}};
    if (result != DiskResult::done)
        return {.state = whyNotRead(disk, folder, result), .folders = {}, .songs = {}};

    std::vector<std::pair<NamePlace, NameToShow>> inOrder;
    inOrder.reserve(found.size());
    for (NameToShow& each : found)
        inOrder.emplace_back(NamePlace(each.name), std::move(each));
    std::ranges::sort(inOrder, &NamePlace::isBefore, &std::pair<NamePlace, NameToShow>::first);
    for (const auto& [place, each] : inOrder) {
        const fs::path path = folder / pathOf(each.name);
        if (each.isFolder) {
            contents.folders.push_back(path);
        } else {
            fs::path leadsTo;
            if (each.isLink) {
                if (goOn && !goOn())
                    return {.state = State::stopped, .folders = {}, .songs = {}};
                leadsTo = disk.resolved(path);
            }
            contents.songs.push_back({path, each.changed, std::move(leadsTo)});
        }
    }
    if (goOn && !goOn()) // A slow drive would hold up the next try of this folder.
        return {.state = State::stopped, .folders = {}, .songs = {}};
    // GetFileAttributesW does not answer for the root of a network share (ERROR_BAD_NETPATH), so a disk may say
    // nothing there although the list worked. At the top of a drive that still counts; a drive that went away does not.
    const Found there = disk.look(folder);
    if (there != Found::folder && !(there == Found::nothing && isTopOfDrive(folder)))
        return {.state = whyNotRead(disk, folder, DiskResult::missing), .folders = {}, .songs = {}};
    std::ranges::stable_sort(contents.songs, std::ranges::greater{}, &FolderContents::SongHere::changed);
    return contents;
}

std::optional<fs::path> folderAbove(const fs::path& folder, const std::vector<fs::path>& drives)
{
    const fs::path here = withoutSeparatorAtEnd(folder.lexically_normal());
    if (!here.is_absolute())
        return std::nullopt;
    const auto isDrive = [&](const fs::path& drive) {
        return here == withoutSeparatorAtEnd(drive.lexically_normal());
    };
    const fs::path top = topOfDrive(here);
    if (std::ranges::any_of(drives, isDrive) || here == withoutSeparatorAtEnd(top))
        return std::nullopt;
    const fs::path above = here.parent_path();
    if (above == here)
        return std::nullopt;
    return withoutSeparatorAtEnd(above) == withoutSeparatorAtEnd(top) ? top : above;
}

// Its threads share it, and it stays for as long as they run.
struct FolderReader::Life {
    std::mutex mutex;
    bool isOver = false; ///< Changes only on the screen's thread.
};

FolderReader::FolderReader(Parts itsParts) : parts(std::move(itsParts)), life(std::make_shared<Life>()) {}

FolderReader::~FolderReader()
{
    stop();
    const std::lock_guard guard(life->mutex); // The screen can be gone soon after this.
    life->isOver = true;
}

template <typename Work, typename Then>
void FolderReader::inBackground(Work work, std::invoke_result_t<Work> ifFailed, Then then)
{
    using Answer = std::invoke_result_t<Work>;
    try {
        std::thread([life = life, screen = parts.screen, work = std::move(work), ifFailed, then]() mutable {
            auto answer = std::make_shared<Answer>(ifFailed);
            try {
                *answer = work();
            } catch (...) {
                *answer = ifFailed;
            }
            const std::lock_guard guard(life->mutex);
            if (life->isOver)
                return;
            screen([life, answer, then] {
                if (!life->isOver)
                    then(*answer);
            });
        }).detach();
    } catch (const std::system_error&) {
        const auto answer = std::make_shared<const Answer>(ifFailed);
        const std::lock_guard guard(life->mutex);
        if (life->isOver)
            return;
        parts.screen([life = life, answer, then] {
            if (!life->isOver)
                then(*answer);
        });
    }
}

void FolderReader::stop()
{
    for (const auto& [folder, goesOn] : readings)
        *goesOn = false;
    showFolder = {};
    showDrives = {};
}

void FolderReader::read(const Path& folder, ShowFolder show)
{
    stop();
    wanted = folder;
    showFolder = std::move(show);
    if (!readings.contains(folder))
        start(folder);
}

void FolderReader::start(const Path& folder)
{
    const auto goesOn = std::make_shared<std::atomic<bool>>(true);
    readings[folder] = goesOn;
    inBackground(
        [&disk = parts.disk, folder, goesOn] { return readFolder(disk, folder, [&] { return goesOn->load(); }); },
        FolderContents{.state = State::failed},
        [this, folder](const FolderContents& found) { finish(folder, found); });
}

void FolderReader::finish(const Path& folder, const FolderContents& found)
{
    const bool isStillGood = *readings.extract(folder).mapped();
    if (!showFolder || folder != wanted)
        return;
    if (!isStillGood) // It was asked for again meanwhile, and something can have changed in between.
        return start(folder);
    const ShowFolder show = std::exchange(showFolder, {});
    show(found);
}

void FolderReader::readDrives(ShowDrives show)
{
    stop();
    drives.clear();
    for (const Path& folder : parts.disk.drives())
        drives.push_back({folder, names[folder]});
    showDrives = std::move(show);
    for (const Drive& drive : drives)
        askForName(drive.folder);
    const ShowDrives showNow = showDrives; // Whoever is called can ask for something else.
    showNow(drives);
}

void FolderReader::askForName(const Path& drive)
{
    if (!namesUnderWay.insert(drive).second)
        return;
    inBackground([nameOfDrive = parts.nameOfDrive, drive] { return nameOfDrive(drive); }, std::string{},
                 [this, drive](const std::string& name) {
                     namesUnderWay.erase(drive);
                     names[drive] = name;
                     const auto shown = std::ranges::find(drives, drive, &Drive::folder);
                     if (!showDrives || shown == drives.end())
                         return;
                     shown->name = name;
                     const ShowDrives showNow = showDrives;
                     showNow(drives);
                 });
}

} // namespace iconsequence
