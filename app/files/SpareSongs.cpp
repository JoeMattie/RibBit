#include "SpareSongs.h"
#include "LastFolders.h"
#include "Paths.h"
#include "SynthRules.h"
#include "songfile/format/EffectText.h"
#include "songfile/format/SongText.h"
#include "songfile/format/SoundText.h"
#include "songfile/storage/FileNames.h"
#include "songfile/storage/Places.h"

#include <algorithm>
#include <limits>
#include <utility>

namespace iconsequence {

namespace {
// What comes back must get where new songs go.
AppFolders thoseForNewFiles(AppFolders folders)
{
    if (folders.homeTakesFiles)
        return folders;
    for (auto* folder : {&folders.songs, &folders.sounds, &folders.effects})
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
    if (isNamedLike(soundFile, name))
        return !isDamaged(soundFromText(contents, rules));
    if (isNamedLike(effectFile, name))
        return !isDamaged(effectFromText(contents));
    return !isDamaged(songFromText(contents, rules));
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

std::unique_ptr<SpareCopies> SpareSongs::openCopies(Disk& itsDisk, const HomeOfSongs& home) const
{
    auto copies = std::make_unique<SpareCopies>(itsDisk, pathTo(folders.spareSongs), home, userFolders(folders));
    copies->isOnRemovableDrive = [](const std::filesystem::path& folder) {
        return fileOf(folder).isOnRemovableDrive();
    };
    copies->isWhole = [rules = soundRulesOf(controlTable())](const std::string& name, const std::string& contents) {
        return isWhole(name, contents, rules);
    };
    copies->today = today;
    return copies;
}

SpareSongs::Home SpareSongs::openHome(Disk& itsDisk, const AppFolders& itsFolders) const
{
    const auto home = homeOf(itsDisk, itsFolders);
    auto copies = openCopies(itsDisk, home);
    const HomeOfSongs inDocuments{pathTo(itsFolders.homeInDocuments), true};
    auto atStart = std::make_unique<SongsAtStart>(itsDisk, *copies, home, inDocuments, userFolders(itsFolders),
                                                  pathTo(itsFolders.usedHomes));
    atStart->mustAsk = home.isOnlyOurs; // Other copies of the app use this folder as well.
    atStart->isOnRemovableDrive = copies->isOnRemovableDrive;
    return {std::move(copies), std::move(atStart)};
}

std::optional<SpareSongs::Home*> SpareSongs::homeOfFile(const std::filesystem::path& file, const HomeThen& then)
{
    const auto isIn = [&](const juce::File& home) { return nameInHome(disk, pathTo(home), file).has_value(); };
    if (isIn(folders.home))
        return &forNewSongs;
    if (besideTheApp.copies && isIn(homeBesideTheApp))
        return &besideTheApp;
    const auto runsIn = pathTo(homeBesideTheApp == juce::File{} ? folders.home : homeBesideTheApp);
    const auto row = UsedFolders{disk, pathTo(folders.usedHomes)}.newestFirst(runsIn);
    return row ? otherHomeOfFile(file, then, *row) : std::nullopt;
}

// A folder gets a new mark when it can be a copy of the one that is noted.
bool SpareSongs::hasMarkOf(const UsedFolder& used, const HomeThen& then) const
{
    if (then.mark.empty() || then.mark == used.mark) // Nobody could read it then, or it is this one.
        return true;
    FolderNote note;
    if (readFolderNote(disk, used.home.folder, note) != DiskResult::done)
        return true; // Its copies cannot follow now either, so the app tries again.
    return note.mark == then.mark && note.marksBefore.contains(used.mark);
}

// The list of songs also shows those in the folder of another copy of the app, once somebody has used it from here. So
// it is easy to save and to delete there, and the copies of that folder have to follow, too. Only one that is in the
// row already counts: to save or delete there does not give it a place.
//
// It stays open as long as the app runs. On a drive without a number, only that says which copies are from here.
std::optional<SpareSongs::Home*> SpareSongs::otherHomeOfFile(const std::filesystem::path& file, const HomeThen& then,
                                                             const std::vector<UsedFolder>& row)
{
    const UsedFolder* found = nullptr;
    auto lengthOfName = std::numeric_limits<std::size_t>::max();
    for (const auto& used : row) {
        const auto name = nameInHome(disk, used.home.folder, file);
        // One can be inside another one.
        if (!name || name->size() >= lengthOfName || !hasMarkOf(used, then))
            continue;
        found = &used;
        lengthOfName = name->size();
    }
    if (found == nullptr)
        return nullptr;
    // If it is a copy, it gets a mark of its own, and the next copy of the app must know that one, too. But another
    // stick that has the same letter by now stays as it is.
    if (isStillIn(disk, found->home.folder, file, then) == IsSame::no ||
        !UsedFolders{disk, pathTo(folders.usedHomes)}.isHere(found->home, true))
        return std::nullopt;
    auto& home = otherHomes[found->home.folder];
    if (!home.copies) {
        home.copies = openCopies(disk, found->home);
        home.copies->isOfAnotherCopy = true;
    }
    return &home;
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

std::function<std::vector<std::filesystem::path>()> SpareSongs::homesFor(const juce::File& song) const
{
    return [own = homes(), folder = song.getParentDirectory(), documents = folders.homeInDocuments] {
        auto all = own;
        if (const auto around = own.empty() ? juce::File{} : homeAround(folder, documents); around != juce::File{})
            all.push_back(pathTo(around));
        return all;
    };
}

std::function<std::optional<bool>()> SpareSongs::isElsewhere(const std::filesystem::path& song) const
{
    return [&usedDisk = disk, all = homes(), inDocuments = pathTo(folders.homeInDocuments), song] {
        return isInOtherHome(usedDisk, all, inDocuments, song);
    };
}

SpareSongs::~SpareSongs()
{
    isClosing = true; // Songs that are on their way come at the next start.
    // But somebody deleted some on purpose. And the next start makes up for what was saved in its own home folder, but
    // not for what was saved in that of another copy of the app.
    followAll();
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
    otherFilesHaveCome();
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
        for (const auto& each : otherHomes)
            each.second.copies->toldOfNoRoom();
        return true;
    };
    ask(questions::noRoomForCopies(), {[this, noteThat] { background.run(noteThat, [](bool) {}); }});
}

void SpareSongs::saved(const SaveEnd& end)
{
    if (!keepsCopies())
        return;
    if (!end.oldSong.empty())
        followNext({.file = end.oldSong, .home = end.home, .content = end.replaced, .replaced = {}});
    followNext({.file = end.file, .home = end.home, .content = end.content, .replaced = end.replaced});
}

void SpareSongs::renamed(const RenameEnd& end, const SaveEnd& before)
{
    if (!keepsCopies())
        return;
    if (!before.oldSong.empty())
        followNext({.file = before.oldSong, .home = before.home, .content = before.replaced, .replaced = {}});
    followNext({.file = end.file,
                .home = end.home,
                .content = end.content,
                .replaced = before.replaced,
                .fileBefore = end.before,
                .homeBefore = end.homeBefore});
}

void SpareSongs::deleted(const DeletedFile& file)
{
    if (keepsCopies())
        followNext({.file = file.file, .home = file.home, .content = file.content, .replaced = {}, .isDeleted = true});
}

void SpareSongs::followNext(const Change& change)
{
    const auto isOfSameFile = [&](const Change& each) { return each.file == change.file && each.home == change.home; };
    const auto last = std::find_if(notDone.rbegin(), notDone.rend(), isOfSameFile);
    if (last == notDone.rend() || last->isDeleted || change.isDeleted || !change.fileBefore.empty())
        tryLater(change);
    else // Of several saves, the first one has replaced what was kept last.
        last->content = change.content;
    followAll();
}

void SpareSongs::followAll()
{
    const std::vector<Change> changes = std::exchange(notDone, {});
    if (changes.empty())
        return;
    background.run(
        [this, changes] {
            for (const Change& change : changes)
                if (!change.fileBefore.empty()) {
                    const auto home = homeOfFile(change.fileBefore, change.homeBefore);
                    if (home && *home)
                        (*home)->copies->willRename(change.fileBefore);
                }
            return true;
        },
        [](bool) {});
    for (const Change& change : changes)
        follow(change);
}

void SpareSongs::follow(const Change& change)
{
    struct Followed {
        bool isDone;
        bool mustTell;
    };
    background.run(
        [this, change] {
            const auto home = homeThatKeeps(change);
            if (!home)
                return Followed{false, false};
            bool forgot = true;
            if (!change.fileBefore.empty()) {
                const auto last = homeOfFile(change.fileBefore, change.homeBefore);
                if (!last)
                    forgot = false;
                else if (*last != nullptr && (*home == nullptr || *last != *home)) {
                    const Change left{.file = change.fileBefore,
                                      .home = change.homeBefore,
                                      .content = change.content,
                                      .replaced = {},
                                      .isDeleted = true};
                    forgot = forget(**last, left);
                }
            }
            if (*home == nullptr)
                return Followed{forgot, false};
            if (change.isDeleted)
                return Followed{forget(**home, change), false};
            auto& copies = *(*home)->copies;
            const auto isKept =
                change.fileBefore.empty()
                    ? copies.keep(change.file, change.replaced, change.content, change.home)
                    : copies.renamed(change.fileBefore, change.file, change.replaced, change.content, change.home);
            return Followed{forgot && isKept, copies.mustTellOfNoRoom()};
        },
        [this, change](const Followed& end) {
            if (!end.isDone)
                tryLater(change);
            if (end.mustTell)
                tellOfNoRoom();
        });
}

// A renamed song can have left another home folder, or all of them. There it counts as deleted.
std::optional<SpareSongs::Home*> SpareSongs::homeThatKeeps(const Change& change)
{
    return homeOfFile(change.file, change.home);
}

bool SpareSongs::forget(const Home& home, const Change& change)
{
    if (home.atStart)
        return home.atStart->forget(change.file, change.content, change.home);
    // It does not say what was in the song. Or else the app would not want the same song from any folder that was used
    // before that one, and this can be the one in which somebody works now. It does not count as going back to that
    // folder either, or the next copy of the app would bring songs from there first.
    return home.copies->forget(change.file, {}, change.home);
}

// Renames come first. As long as the copies have not heard of one, every other change can make the song look like a lost
// one.
void SpareSongs::tryLater(const Change& change)
{
    const auto isRename = [](const Change& each) { return !each.fileBefore.empty(); };
    const auto place = isRename(change) ? std::find_if_not(notDone.begin(), notDone.end(), isRename) : notDone.end();
    notDone.insert(place, change);
}

void SpareSongs::tryAgain()
{
    if (background.isRunning())
        return;
    followAll();
    noteAnswers();
    if (mustLookAgain)
        lookForSongsElsewhere();
}

} // namespace iconsequence
