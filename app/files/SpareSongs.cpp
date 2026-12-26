#include "SpareSongs.h"
#include "LastFolders.h"
#include "Paths.h"
#include "SynthRules.h"
#include "songfile/format/SongText.h"
#include "songfile/format/SoundText.h"
#include "songfile/storage/FileNames.h"
#include "songfile/storage/Places.h"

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

SpareSongs::SpareSongs(const AppFolders& appFolders, Disk& usedDisk)
    : disk(usedDisk),
      folders(thoseForNewFiles(appFolders)),
      homeBesideTheApp(folders.home == appFolders.home ? juce::File{} : appFolders.home)
{
    if (keepsCopies()) // The drive can take a while to say whether two folders are the same.
        background.run(
            [this, appFolders] {
                forNewSongs = openHome(disk, folders);
                if (homeBesideTheApp != juce::File{})
                    besideTheApp = openHome(disk, appFolders);
                return true;
            },
            [](bool) {});
}

SpareSongs::Home SpareSongs::openHome(Disk& itsDisk, const AppFolders& itsFolders) const
{
    const auto home = homeOf(itsDisk, itsFolders);
    const auto user = userFolders(itsFolders);
    auto copies = std::make_unique<SpareCopies>(itsDisk, pathTo(itsFolders.spareSongs), home, user);
    copies->isOnRemovableDrive = [](const std::filesystem::path& folder) {
        return fileOf(folder).isOnRemovableDrive();
    };
    copies->isWhole = [rules = soundRulesOf(controlTable())](const std::string& name, const std::string& contents) {
        return isWhole(name, contents, rules);
    };
    copies->today = today;
    const HomeOfSongs inDocuments{pathTo(itsFolders.homeInDocuments), true};
    auto atStart =
        std::make_unique<SongsAtStart>(itsDisk, *copies, home, inDocuments, user, pathTo(itsFolders.usedHomes));
    atStart->mustAsk = home.isOnlyOurs; // Other copies of the app use this folder as well.
    atStart->isOnRemovableDrive = copies->isOnRemovableDrive;
    return {std::move(copies), std::move(atStart)};
}

SpareSongs::Home& SpareSongs::homeOfFile(const std::filesystem::path& file)
{
    const auto isBeside = besideTheApp.copies && !nameInHome(disk, pathTo(folders.home), file) &&
                          nameInHome(disk, pathTo(homeBesideTheApp), file);
    return isBeside ? besideTheApp : forNewSongs;
}

std::vector<std::filesystem::path> SpareSongs::homes() const
{
    if (folders.home == juce::File{})
        return {};
    std::vector<std::filesystem::path> all{pathTo(folders.home)};
    if (homeBesideTheApp != juce::File{})
        all.push_back(pathTo(homeBesideTheApp));
    return all;
}

std::function<std::optional<bool>()> SpareSongs::isElsewhere(const std::filesystem::path& song) const
{
    return [&usedDisk = disk, all = homes(), inDocuments = pathTo(folders.homeInDocuments), song] {
        return isInOtherHome(usedDisk, all, inDocuments, song);
    };
}

SpareSongs::~SpareSongs()
{
    isClosing = true;                                        // Songs that are on their way come at the next start.
    for (const auto& file : std::exchange(notForgotten, {})) // But somebody deleted these on purpose.
        deleted(file);
    noteAnswers();
}

GoOn SpareSongs::untilClosing() const
{
    return [this] { return !isClosing; };
}

void SpareSongs::start()
{
    if (!keepsCopies())
        return;
    constexpr int millisecondsBetweenTries = 30'000;
    startTimer(millisecondsBetweenTries);
    background.run([this] { return forNewSongs.copies->start(); }, [](bool) {});
}

// When the app cannot write beside itself, its songs stay there, and those of others would only get in the way in
// Documents. But songs whose folder is gone have no other place.
void SpareSongs::lookForSongsElsewhere()
{
    if (!keepsCopies())
        return;
    mustLookAgain = false;
    isLooking = true;
    if (!folders.homeTakesFiles)
        return background.run(
            [this] {
                NextSongs next{.lost = forNewSongs.copies->nextToBringBack(untilClosing())};
                next.isAnotherAtWork = forNewSongs.copies->wasAnotherAtWork();
                next.unreadableList = forNewSongs.copies->unreadableList();
                return next;
            },
            [this](const NextSongs& next) { decide(next); });
    if (!folders.found.isLasting())
        return tidy();
    background.run([this] { return forNewSongs.atStart->next(untilClosing()); },
                   [this](const NextSongs& next) { decide(next); });
}

void SpareSongs::decide(const NextSongs& next)
{
    for (const auto& gone : next.goneUnread)
        askPerson(questions::songsWereNeverRead(gone), {});
    if (next.isAnotherAtWork)
        return waitForOther();
    if (next.unreadableList)
        return askPerson(questions::listNotRead(*next.unreadableList),
                         {[this] { lookForSongsElsewhere(); }, [this] { tidy(); }});
    if (next.lost)
        return decideAboutLost(*next.lost);
    if (next.elsewhere)
        return decideAboutOthers(*next.elsewhere);
    tidy();
}

void SpareSongs::askPerson(Question question, std::vector<std::function<void()>> then)
{
    isLooking = false;
    ask(std::move(question), std::move(then));
}

void SpareSongs::waitForOther()
{
    isLooking = false;
    mustLookAgain = true;
}

// Songs that are gone from their folder

void SpareSongs::decideAboutLost(const SongsToBringBack& songs)
{
    if (songs.isAgreed)
        return bringBack(songs);
    askPerson(questions::bringBackSongs(songs, folders),
              {[this, songs] { bringBack(songs); }, [this, songs] { drop(songs); }, [this] { tidy(); }});
}

void SpareSongs::bringBack(const SongsToBringBack& songs)
{
    isLooking = true;
    background.run([this, songs] { return forNewSongs.atStart->bringBack(songs, untilClosing()); },
                   [this, songs](const BroughtBack& end) {
                       if (end.files > 0 || end.anotherWasFirst)
                           haveCome();
                       tellAbout(songs, end);
                   });
}

void SpareSongs::tellAbout(const SongsToBringBack& songs, const BroughtBack& end)
{
    if (end.anotherIsAtIt)
        return waitForOther();
    if (end.anotherWasFirst) {
        say("Another open RibBit has already answered this.");
        return lookForSongsElsewhere();
    }
    if (!end.missing.empty())
        return askPerson(questions::songsNotBack(end), {[this, songs] { bringBack(songs); }, [this] { tidy(); }});
    const auto goOn = [this, isComplete = end.isComplete] { isComplete ? lookForSongsElsewhere() : tidy(); };
    if (!end.newNames.empty())
        return askPerson(questions::songsAreBack(songs, end, folders), {goOn});
    if (end.files > 0)
        say(questions::areBack(songs));
    goOn(); // If that could not be noted, the next start does it.
}

void SpareSongs::drop(const SongsToBringBack& songs)
{
    background.run([this, songs] { return forNewSongs.atStart->drop(songs); },
                   [this, songs](DiskResult result) {
                       if (result == DiskResult::done)
                           return lookForSongsElsewhere();
                       askPerson(questions::copiesNotDeleted(songs, result),
                                 {[this, songs] { drop(songs); }, [this] { tidy(); }});
                   });
}

// Songs in the folders of other copies of the app

void SpareSongs::decideAboutOthers(const SongsElsewhere& songs)
{
    if (songs.next == SongsElsewhere::Next::bring)
        return bringOver(songs);
    if (songs.next == SongsElsewhere::Next::ask) {
        auto shown = songs; // The question does not tell what nobody can read. If the answer is No, the next one does.
        shown.notReadable.clear();
        return askPerson(
            questions::bringOverSongs(songs, folders),
            {[this, songs] { bringOver(songs); }, [this, shown] { leaveThere(shown); }, [this] { tidy(); }});
    }
    songs.notReadable.empty() ? tidy() : askAboutMissing(songs, songs.notReadable, {});
}

void SpareSongs::bringOver(const SongsElsewhere& songs)
{
    isLooking = true;
    background.run([this, songs] { return forNewSongs.atStart->bring(songs, untilClosing()); },
                   [this, songs](const BroughtOver& end) {
                       if (end.files > 0)
                           haveCome();
                       tellAbout(songs, end);
                   });
}

void SpareSongs::tellAbout(const SongsElsewhere& songs, const BroughtOver& end)
{
    if (end.anotherIsAtIt)
        return waitForOther();
    const auto wasAsked = songs.next == SongsElsewhere::Next::ask;
    const auto isNews = !wasAsked && end.files > 0;                 // Somebody may look for them in the old folder.
    const auto mustAskAgain = end.othersAreThere && !end.stoppedBy; // Nobody was asked about those yet.
    if (!end.missing.empty() && !mustAskAgain) {
        if (isNews)
            askPerson(questions::songsAreOver(songs, end, folders), {});
        return askAboutMissing(songs, end.missing, end.stoppedBy);
    }
    const auto goOn = [this, isDone = end.isComplete || mustAskAgain] { isDone ? lookForSongsElsewhere() : tidy(); };
    if (isNews || !end.newNames.empty())
        return askPerson(questions::songsAreOver(songs, end, folders), {goOn});
    if (end.files > 0)
        say(questions::areOver(end.files, songs));
    goOn();
}

void SpareSongs::askAboutMissing(const SongsElsewhere& songs, const std::vector<NotBrought>& missing,
                                 std::optional<DiskResult> stoppedBy)
{
    auto shown = songs;
    shown.files.clear();
    shown.notReadable = missing;
    askPerson(questions::songsNotOver(songs.from, missing, stoppedBy),
              {[this] { lookForSongsElsewhere(); }, [this, shown] { leaveThere(shown); }, [this] { tidy(); }});
}

void SpareSongs::leaveThere(const SongsElsewhere& shown)
{
    background.run([this, shown] { return forNewSongs.atStart->leaveThere(shown); },
                   [this, shown](const LeftThere& left) {
                       if (left.notNoted) {
                           answersNotNoted.insert_or_assign(shown.from.folder, shown);
                           return askPerson(questions::answerNotNoted(*left.notNoted), {[this] { tidy(); }});
                       }
                       if (left.files.empty())
                           return lookForSongsElsewhere();
                       askPerson(questions::songsStayThere(shown.from), {[this] { lookForSongsElsewhere(); }});
                   });
}

void SpareSongs::noteAnswers()
{
    for (const auto& [folder, songs] : std::exchange(answersNotNoted, {}))
        background.run([this, shown = songs] { return forNewSongs.atStart->leaveThere(shown).notNoted.has_value(); },
                       [this, shown = songs](bool mustTryAgain) {
                           if (mustTryAgain)
                               answersNotNoted.insert_or_assign(shown.from.folder, shown);
                       });
}

void SpareSongs::haveCome()
{
    songsHaveCome();
    soundsHaveCome();
}

void SpareSongs::whenNoSongsCome(std::function<void()> then)
{
    if (!isLooking)
        return then();
    // Behind what runs now. That can begin something else, such as with the next folder.
    background.run([] { return true; }, [this, then = std::move(then)](bool) { whenNoSongsCome(then); });
}

void SpareSongs::tidy()
{
    isLooking = false;
    background.run(
        [this] {
            forNewSongs.copies->tidy(untilClosing());
            return forNewSongs.copies->mustTellOfNoRoom();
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
    const auto noteThat = [this] {
        for (const auto* home : {&forNewSongs, &besideTheApp})
            if (home->copies)
                home->copies->toldOfNoRoom();
        return true;
    };
    ask(questions::noRoomForCopies(), {[this, noteThat] { background.run(noteThat, [](bool) {}); }});
}

void SpareSongs::saved(const SaveEnd& end)
{
    if (!keepsCopies())
        return;
    if (!end.oldSong.empty())
        keep({fileOf(end.oldSong), end.home}, {.replaced = {}, .content = end.replaced});
    keep({fileOf(end.file), end.home}, {.replaced = end.replaced, .content = end.content});
}

void SpareSongs::keep(const Where& song, const SavedNow& now)
{
    struct Kept {
        bool isKept;
        bool mustTell;
    };
    background.run(
        [this, path = pathTo(song.first), home = song.second, now] {
            auto& copies = *homeOfFile(path).copies;
            const auto isKept = copies.keep(path, now.replaced, now.content, home);
            return Kept{isKept, copies.mustTellOfNoRoom()};
        },
        [this, song, now](const Kept& end) {
            if (!end.isKept) // Of several saves, the first one has replaced what was kept last.
                notKept.try_emplace(song, now).first->second.content = now.content;
            if (end.mustTell)
                tellOfNoRoom();
        });
}

void SpareSongs::deleted(const DeletedFile& file)
{
    if (!keepsCopies())
        return;
    background.run([this, file] { return homeOfFile(file.file).atStart->forget(file.file, file.content, file.home); },
                   [this, file](bool isForgotten) {
                       if (!isForgotten)
                           notForgotten.push_back(file);
                   });
}

void SpareSongs::tryAgain()
{
    if (background.isRunning())
        return;
    for (const auto& file : std::exchange(notForgotten, {}))
        deleted(file);
    for (const auto& [song, now] : std::exchange(notKept, {}))
        keep(song, now);
    noteAnswers();
    if (mustLookAgain)
        lookForSongsElsewhere();
}

} // namespace iconsequence
