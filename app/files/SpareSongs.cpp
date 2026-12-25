#include "SpareSongs.h"
#include "LastFolders.h"
#include "Paths.h"

#include <utility>

namespace iconsequence {

namespace {
// What comes back must get where new songs go.
AppFolders thoseForNewFiles(AppFolders folders)
{
    if (folders.homeTakesFiles)
        return folders;
    folders.songs = folders.homeInDocuments.getChildFile(folders.songs.getRelativePathFrom(folders.home));
    folders.home = folders.homeInDocuments;
    return folders;
}
} // namespace

SpareSongs::SpareSongs(const AppFolders& appFolders, Disk& disk) : folders(thoseForNewFiles(appFolders))
{
    if (folders.home == juce::File{} || folders.spareSongs == juce::File{})
        return;
    copies =
        std::make_unique<SpareCopies>(disk, pathTo(folders.spareSongs), homeOf(disk, folders), userFolders(folders));
    copies->isOnRemovableDrive = [](const std::filesystem::path& folder) {
        return fileOf(folder).isOnRemovableDrive();
    };
}

SpareSongs::~SpareSongs()
{
    isClosing = true; // Songs that are on their way back come at the next start.
    for (const auto& [song, content] : std::exchange(notForgotten, {})) // But somebody deleted these on purpose.
        deleted(song, content);
}

void SpareSongs::start()
{
    if (copies == nullptr)
        return;
    constexpr int millisecondsBetweenTries = 30'000;
    startTimer(millisecondsBetweenTries);
    background.run(
        [this] {
            copies->start();
            return true;
        },
        [](bool) {});
}

void SpareSongs::askAboutLostSongs()
{
    if (copies == nullptr)
        return;
    background.run([this] { return copies->nextToBringBack([this] { return !isClosing; }); },
                   [this](const std::optional<SongsToBringBack>& found) {
                       if (!found)
                           return tidy();
                       const auto& lost = found->lost;
                       if (found->isAgreed)
                           return bringBack(lost);
                       ask(questions::bringBackSongs(*found, folders),
                           {[this, lost] { bringBack(lost); }, [this, lost] { drop(lost); }, [this] { tidy(); }});
                   });
}

void SpareSongs::bringBack(const LostSongs& lost)
{
    background.run([this, lost] { return copies->bringBack(lost, [this] { return !isClosing; }); },
                   [this, lost](const BroughtOver& end) {
                       if (end.files > 0)
                           songsCameBack();
                       tellAbout(lost, end);
                   });
}

void SpareSongs::tellAbout(const LostSongs& lost, const BroughtOver& end)
{
    if (end.anotherIsAtIt) // That one tells it.
        return tidy();
    if (!end.missing.empty())
        return ask(questions::songsNotBack(end), {[this, lost] { bringBack(lost); }, [this] { tidy(); }});
    if (end.newNames.empty() && end.files > 0)
        say("Brought back " + (end.files == 1 ? juce::String{"1 song."} : juce::String{end.files} + " songs."));
    if (!end.newNames.empty())
        return ask(questions::songsAreBack(end, folders), {[this] { askAboutLostSongs(); }});
    end.isComplete ? askAboutLostSongs() : tidy();
}

void SpareSongs::drop(const LostSongs& lost)
{
    background.run([this, lost] { return copies->drop(lost); },
                   [this](bool isGone) { isGone ? askAboutLostSongs() : tidy(); });
}

void SpareSongs::tidy()
{
    background.run(
        [this] {
            copies->tidy();
            return true;
        },
        [](bool) {});
}

void SpareSongs::saved(const juce::File& song)
{
    if (copies == nullptr)
        return;
    background.run([this, path = pathTo(song)] { return copies->keep(path); },
                   [this, song](bool isKept) {
                       if (!isKept)
                           notKept.insert(song);
                   });
}

void SpareSongs::deleted(const juce::File& song, const std::optional<Checksum>& content)
{
    if (copies == nullptr)
        return;
    background.run([this, path = pathTo(song), content] { return copies->forget(path, content); },
                   [this, song, content](bool isForgotten) {
                       if (!isForgotten)
                           notForgotten.insert_or_assign(song, content);
                   });
}

void SpareSongs::timerCallback()
{
    if (background.isRunning())
        return;
    for (const auto& [song, content] : std::exchange(notForgotten, {}))
        deleted(song, content);
    for (const auto& song : std::exchange(notKept, {}))
        saved(song);
}

} // namespace iconsequence
