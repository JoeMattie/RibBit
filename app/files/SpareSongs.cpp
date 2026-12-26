#include "SpareSongs.h"
#include "LastFolders.h"
#include "Paths.h"
#include "SynthRules.h"
#include "songfile/format/SongText.h"
#include "songfile/format/SoundText.h"
#include "songfile/storage/FileNames.h"

#include <utility>

namespace iconsequence {

namespace {
// What comes back must get where new songs go.
AppFolders thoseForNewFiles(AppFolders folders)
{
    if (folders.homeTakesFiles)
        return folders;
    for (auto* folder : {&folders.songs, &folders.sounds})
        *folder = folders.homeInDocuments.getChildFile(folder->getRelativePathFrom(folders.home));
    folders.home = folders.homeInDocuments;
    return folders;
}

// One from a newer version is not damaged.
bool isWhole(const std::string& name, const std::string& contents, const SoundRules& rules)
{
    const auto isDamaged = [](const auto& opened) {
        return !opened &&
               (opened.error().kind == ErrorKind::damagedFile || opened.error().kind == ErrorKind::notASongFile);
    };
    return isNamedLike(soundFile, name) ? !isDamaged(soundFromText(contents, rules))
                                        : !isDamaged(songFromText(contents, rules));
}

// The date here, and not in Greenwich.
std::chrono::sys_days today()
{
    const auto now = juce::Time::getCurrentTime();
    return std::chrono::sys_days{std::chrono::year{now.getYear()} / (now.getMonth() + 1) / now.getDayOfMonth()};
}
} // namespace

SpareSongs::SpareSongs(const AppFolders& appFolders, Disk& disk) : folders(thoseForNewFiles(appFolders))
{
    if (keepsCopies()) // The drive can take a while to say whether two folders are the same.
        background.run([this, &disk] { return makeCopies(disk), true; }, [](bool) {});
}

void SpareSongs::makeCopies(Disk& disk)
{
    copies =
        std::make_unique<SpareCopies>(disk, pathTo(folders.spareSongs), homeOf(disk, folders), userFolders(folders));
    copies->isOnRemovableDrive = [](const std::filesystem::path& folder) {
        return fileOf(folder).isOnRemovableDrive();
    };
    copies->isWhole = [rules = soundRulesOf(controlTable())](const std::string& name, const std::string& contents) {
        return isWhole(name, contents, rules);
    };
    copies->today = today;
}

SpareSongs::~SpareSongs()
{
    isClosing = true; // Songs that are on their way back come at the next start.
    for (const auto& [song, content] : std::exchange(notForgotten, {})) // But somebody deleted these on purpose.
        deleted(song, content);
}

void SpareSongs::start()
{
    if (!keepsCopies())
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
    if (!keepsCopies())
        return;
    background.run([this] { return copies->nextToBringBack([this] { return !isClosing; }); },
                   [this](const std::optional<SongsToBringBack>& found) {
                       if (!found)
                           return tidy();
                       if (found->isAgreed)
                           return bringBack(*found);
                       ask(questions::bringBackSongs(*found, folders),
                           {[this, songs = *found] { bringBack(songs); }, [this, songs = *found] { drop(songs); },
                            [this] { tidy(); }});
                   });
}

void SpareSongs::bringBack(const SongsToBringBack& songs)
{
    background.run([this, songs] { return copies->bringBack(songs, [this] { return !isClosing; }); },
                   [this, songs](const BroughtBack& end) {
                       if (end.files > 0 || end.anotherWasFirst) {
                           songsCameBack();
                           soundsCameBack();
                       }
                       tellAbout(songs, end);
                   });
}

void SpareSongs::tellAbout(const SongsToBringBack& songs, const BroughtBack& end)
{
    if (end.anotherIsAtIt) // That one tells it.
        return tidy();
    if (end.anotherWasFirst) {
        say("Another open RibBit has already answered this.");
        return askAboutLostSongs();
    }
    if (!end.missing.empty())
        return ask(questions::songsNotBack(end), {[this, songs] { bringBack(songs); }, [this] { tidy(); }});
    if (!end.newNames.empty())
        return ask(questions::songsAreBack(songs, end, folders), {[this] { askAboutLostSongs(); }});
    if (end.files > 0)
        say(questions::areBack(songs));
    end.isComplete ? askAboutLostSongs() : tidy(); // If that could not be noted, the next start goes on.
}

void SpareSongs::drop(const SongsToBringBack& songs)
{
    background.run([this, songs] { return copies->drop(songs); },
                   [this, songs](DiskResult result) {
                       if (result == DiskResult::done)
                           return askAboutLostSongs();
                       ask(questions::copiesNotDeleted(songs, result),
                           {[this, songs] { drop(songs); }, [this] { tidy(); }});
                   });
}

void SpareSongs::tidy()
{
    background.run(
        [this] {
            copies->tidy([this] { return !isClosing; });
            return copies->mustTellOfNoRoom();
        },
        [this](bool mustTell) {
            if (mustTell)
                tellOfNoRoom();
        });
}

void SpareSongs::tellOfNoRoom()
{
    if (std::exchange(hasToldOfNoRoom, true))
        return;
    ask(questions::noRoomForCopies(),
        {[this] { background.run([this] { return copies->toldOfNoRoom(), true; }, [](bool) {}); }});
}

void SpareSongs::saved(const SaveEnd& end)
{
    if (!keepsCopies())
        return;
    if (!end.oldSong.empty())
        keep(fileOf(end.oldSong), {.replaced = {}, .content = end.replaced});
    keep(fileOf(end.file), {.replaced = end.replaced, .content = end.content});
}

void SpareSongs::keep(const juce::File& song, const SavedNow& now)
{
    struct Kept {
        bool isKept;
        bool mustTell;
    };
    background.run(
        [this, path = pathTo(song), now] {
            const auto isKept = copies->keep(path, now.replaced, now.content);
            return Kept{isKept, copies->mustTellOfNoRoom()};
        },
        [this, song, now](const Kept& end) {
            if (!end.isKept) // Of several saves, the first one has replaced what was kept last.
                notKept.try_emplace(song, now).first->second.content = now.content;
            if (end.mustTell)
                tellOfNoRoom();
        });
}

void SpareSongs::deleted(const juce::File& song, const std::optional<Checksum>& content)
{
    if (!keepsCopies())
        return;
    background.run([this, path = pathTo(song), content] { return copies->forget(path, content); },
                   [this, song, content](bool isForgotten) {
                       if (!isForgotten)
                           notForgotten.insert_or_assign(song, content);
                   });
}

void SpareSongs::tryAgain()
{
    if (background.isRunning())
        return;
    for (const auto& [song, content] : std::exchange(notForgotten, {}))
        deleted(song, content);
    for (const auto& [song, now] : std::exchange(notKept, {}))
        keep(song, now);
}

} // namespace iconsequence
