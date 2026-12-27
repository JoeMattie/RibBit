#include "SongDesk.h"
#include "HomeNews.h"
#include "Paths.h"
#include "export/render/HeardSong.h"
#include "songfile/storage/FileNames.h"
#include "songfile/storage/RunFolder.h"

#include <utility>

namespace iconsequence {

namespace {
const juce::String songFolderSetting = "files.songFolder";
const juce::String exportFolderSetting = "files.exportFolder";

bool isFolder(Disk& disk, const juce::File& folder)
{
    return folder != juce::File{} && disk.look(pathTo(folder)) == Found::folder;
}

// Checks the folders and makes the usual one, which can take a moment on a slow drive.
juce::File folderToStartIn(Disk& disk, const juce::File& last, const juce::File& usual)
{
    if (isFolder(disk, last))
        return last;
    if (usual != juce::File{})
        juce::ignoreUnused(usual.createDirectory()); // Without it, the system's window starts somewhere else.
    return usual;
}
// The file itself, or the next one in the row "Bus", "Bus 2", "Bus 3" that is not there yet.
juce::File freeNameLike(const juce::File& wanted)
{
    const auto name = wanted.getFileNameWithoutExtension();
    const auto lastWord = name.fromLastOccurrenceOf(" ", false, false);
    const auto isNumbered =
        name.containsChar(' ') && lastWord.isNotEmpty() && lastWord.length() < 5 && lastWord.containsOnly("0123456789");
    const auto start = isNumbered ? name.upToLastOccurrenceOf(" ", false, false) : name;
    auto file = wanted;
    for (auto number = isNumbered ? lastWord.getIntValue() + 1 : 2; file.exists(); ++number)
        file = wanted.getSiblingFile(start + " " + juce::String(number) + wanted.getFileExtension());
    return file;
}
} // namespace

SongDesk::SongDesk(Editor& songEditor, Workspace& songWorkspace, juce::PropertySet& appSettings, SongFiles files)
    : editor(songEditor),
      workspace(songWorkspace),
      settings(appSettings),
      folders(std::move(files.folders)),
      lastFolders(appSettings, folders),
      moveToRecycleBin(std::move(files.moveToRecycleBin)),
      showInFolder(std::move(files.showInFolder)),
      tidyUp(std::move(files.tidyUp)),
      browsed(std::move(files.browsed)),
      chosenDisk(files.chosen),
      savedPlaces(realDisk(), folders),
      spare(folders, files.disk),
      windows(std::move(files.windows)),
      sound(std::move(files.sound)),
      keeper(std::move(files.keeper))
{
    keeper->onChange = [this] { changed(); };
    keeper->onTrouble = [this](const KeeperTrouble& trouble) {
        if (trouble.kind == KeeperTrouble::Kind::filesLeft)
            showFilesLeft(trouble.save);
        else
            ask(questions::trouble(trouble), {{}, [this, save = trouble.number] { keeper->giveUp(save); }});
    };
    sound->ask = [this](Question question, std::vector<Then> then) { ask(std::move(question), std::move(then)); };
    waiting.becameLong = [this] {
        // By now, nobody expects any more that it happens later.
        if (const auto song = std::exchange(waitingToOpen, std::nullopt))
            ask(questions::notOpenedNow(*song), {});
        changed();
    };
    spare.ask = sound->ask;
    spare.say = [this](const juce::String& news) { workspace.say(news); };
    spare.songsHaveCome = [this] {
        filesMayHaveChanged();
        findFile();
    };
    keeper->songOpened(editor.snapshot(), {}); // The new song that the app starts with.
}

SongDesk::~SongDesk() = default;

void SongDesk::finishBeforeClosing(OtherFiles& files)
{
    otherFiles = &files;
    files.fileWasSaved = [this](const SaveEnd& end) { spare.saved(end); };
    files.fileIsGone = [this](const DeletedFile& file) { spare.deleted(file); };
    spare.soundsHaveCome = [&files] { files.lookForNew(); };
}

void SongDesk::start()
{
    constexpr int millisecondsBetweenTicks = 1000;
    startTimer(millisecondsBetweenTicks);
    for (const auto& news : newsAboutHome(folders, settings))
        ask(news.message, {[this, news] { rememberTold(settings, news); }});
    spare.start();
    noting.run(
        [work = tidyUp] {
            work();
            return true;
        },
        [](bool) {});
    isBusy = true;
    isStarting = true;
    lookingForLeftCopies = true;
    keeper->findLeftCopies([this](std::vector<LeftCopy> copies) {
        lookingForLeftCopies = false;
        leftCopies = std::move(copies);
        finish();
    });
}

void SongDesk::songChanged()
{
    if (!isPuttingSong)
        keeper->songChanged(editor.snapshot());
}

juce::String SongDesk::title() const
{
    const auto name = toText(editor.song().name).trim();
    return name.isEmpty() ? juce::String{"Untitled song"} : name;
}

juce::File SongDesk::file() const
{
    return fileOf(keeper->file());
}

bool SongDesk::isSongsFolderBesideTheApp() const
{
    return folders.home != juce::File{} && folders.home != folders.homeInDocuments;
}

void SongDesk::filesMayHaveChanged()
{
    ++changedFiles;
    changed();
}

// One thing at a time

bool SongDesk::NameToSuggest::isForExport() const
{
    return folderSetting == exportFolderSetting;
}

// Nothing on the screen or on its way there wants an answer first.
bool SongDesk::hasNothingToAsk() const
{
    return (!isBusy || isReading) && !isChoosingFile && questions.empty();
}

// Save, the exports and closing do not wait for the drive of another song, nor for the one of an export.
bool SongDesk::canSave() const
{
    return hasNothingToAsk() && looksForSong == 0;
}

bool SongDesk::isFree() const
{
    return canSave() && !isBusy && !deleting.isWaiting() && !goesNow;
}

// While the app looks at the place that somebody has chosen for the open song, what they press comes right after that.
// The last one counts. If there is a question by then, nothing comes.
bool SongDesk::comesAfterLook(const Then& again)
{
    if (looksForSong == 0 || !hasNothingToAsk())
        return false;
    afterLookForSong = again;
    afterAnyLook = nullptr;
    return true;
}

void SongDesk::finish()
{
    opening = juce::File{};
    isBusy = !leftCopies.empty();
    if (isBusy)
        askAboutNextCopy();
    else if (std::exchange(isStarting, false))
        spare.lookForSongsElsewhere();
    changed();
    openWaiting();
}

void SongDesk::openWaiting()
{
    if (afterAsking && canSave())
        std::exchange(afterAsking, nullptr)();
    if (waitingToOpen && isFree())
        open(*std::exchange(waitingToOpen, std::nullopt));
}

void SongDesk::ask(Question question, std::vector<Then> then)
{
    then.resize(question.answers.size());
    questions.push_back({std::move(question), std::move(then), ++questionsAsked});
    changed();
}

void SongDesk::answer(int index)
{
    if (questions.empty())
        return;
    const auto asked = std::move(questions.front());
    questions.pop_front();
    changed();
    if (const auto& then = asked.then.at(static_cast<size_t>(index)))
        then();
    if (questions.empty() && afterAllAnswers)
        std::exchange(afterAllAnswers, nullptr)();
    openWaiting();
}

// Another song

void SongDesk::newSong()
{
    if (comesAfterLook([this] { newSong(); }))
        return;
    if (!isFree())
        return;
    isBusy = true;
    replaceSong({.name = "New song",
                 .read = [](const GiveSong& give) { give(ReadSong{makeNewSong(), {}, {}}); },
                 .couldNotRead = [](const Error& error) { return questions::couldNotOpen("New song", error); }});
}

void SongDesk::open(const juce::File& song)
{
    const auto isOnItsWay = song == opening; // A double click on Open asks twice.
    if (waitsForDrive() != nullptr) {
        if (!isOnItsWay)
            ask(questions::notOpenedNow(song), {});
        return;
    }
    if (comesAfterLook([this, song] { open(song); }))
        return;
    if (!isFree()) { // The last one counts.
        waitingToOpen = isOnItsWay ? std::nullopt : std::optional{song};
        return;
    }
    isBusy = true;
    opening = song;
    const auto name = song.getFileName();
    replaceSong({.name = name,
                 .read = [this, song](const GiveSong& give) { readSong(song, give); },
                 .couldNotRead = [name](const Error& error) { return questions::couldNotOpen(name, error); }});
}

void SongDesk::readSong(const juce::File& song, const GiveSong& give)
{
    isReading = true;
    waiting.begin(questions::waitsToOpen(song), millisecondsUntilSaying);
    keeper->read(pathTo(song), [this, give, letGoBefore = timesLetGo, before = savesBegun](Result<ReadSong> read) {
        const auto goOn = [this, give, letGoBefore, read = std::move(read)] {
            if (letGoBefore != timesLetGo)
                return;
            isReading = false;
            waiting.end();
            give(read);
        };
        before == savesBegun ? goOn() : whenSavesHaveEnded(goOn);
    });
}

// A save that somebody has begun while a song was read is about the open song. So that one has to stay until the save has
// ended, with every question about it.
void SongDesk::whenSavesHaveEnded(const Then& then)
{
    keeper->whenNoSaveRuns([this, then] {
        if (canSave())
            return then();
        afterAsking = [this, then] { whenSavesHaveEnded(then); };
    });
}

void SongDesk::stopWaiting()
{
    if (letGo())
        finish();
}

// Of whatever has changed nothing yet. False when there is nothing of that kind.
bool SongDesk::letGo()
{
    const auto isOpening = isReading || (opening != juce::File{} && !isDroppingCopies && questions.empty());
    const auto isAboutToAsk = deleting.isWaiting() && !goesNow;
    if (!isOpening && !isAboutToAsk)
        return false;
    ++timesLetGo;
    isReading = false;
    if (isAboutToAsk)
        deleting.forget();
    waiting.end();
    return true;
}

// The new song is read before the old one is given up, so a file that does not open costs nobody anything.
void SongDesk::replaceSong(const Source& source)
{
    leaveSong([this, source](const Leaving& leaving) {
        source.read([this, source, leaving](Result<ReadSong> read) { // Not called when somebody has let go of it.
            if (!read)
                return showNotOpened(source, read.error());
            if (!isStillAgreed(leaving))
                return replaceSong(source);
            const auto song = std::make_shared<const ReadSong>(std::move(read).value());
            dropCopies(leaving, [this, source, leaving, song] {
                isStillAgreed(leaving) ? putOnDesk(source, *song) : replaceSong(source);
            });
        });
    });
}

void SongDesk::putOnDesk(const Source& source, const ReadSong& read)
{
    isPuttingSong = true;
    const auto opened = workspace.openSong(read.song);
    isPuttingSong = false;
    if (!opened) {
        keeper->songChanged(editor.snapshot()); // It stays, and may need its recovery copies again.
        return showNotOpened(source, opened.error());
    }
    keeper->songOpened(editor.snapshot(), read.origin);
    savingLosesParts = read.report.losesParts;
    findFile(); // It can have come here at an earlier start.
    leftCopies.clear(); // One song is enough to go on with. The others are offered again next time.
    if (!read.origin.file.empty() && read.origin.recoveredIn == nullptr) {
        lastFolders.remember(songFolderSetting, fileOf(read.origin.file));
        ++openedFiles;
    }
    if (questions::hasSomethingToSay(read.report))
        ask(questions::openedWithReport(source.name, read.report), {});
    finish();
}

void SongDesk::showNotOpened(const Source& source, const Error& error)
{
    opening = juce::File{}; // The file can be repaired and arrive again before anybody answers.
    ask(source.couldNotRead(error), {[this] { finish(); }});
}

// Whether they still agree. If they went on editing after the answer, it was about another song, and this one stays. If
// they have saved it, they may not want to lose it any more, and that save can have failed.
bool SongDesk::isStillAgreed(const Leaving& leaving)
{
    if (editor.snapshot() == leaving.song && savesBegun == leaving.savesBegun)
        return true;
    keeper->songChanged(editor.snapshot()); // It needs its recovery copies again.
    return false;
}

void SongDesk::close(std::function<void()> then)
{
    if (filesToLookInto > 0 && hasNothingToAsk()) { // Also for an export: it has not begun, so nobody could cancel it.
        afterLookForSong = nullptr;
        afterAnyLook = [this, then] {
            if (questions.empty())
                close(then);
            else
                afterAllAnswers = [this, then] { close(then); };
        };
        return;
    }
    if (!canSave())
        return;
    letGo();
    isBusy = true;
    stopPlaying();
    leaveExport(then);
}

void SongDesk::stopPlaying()
{
    if (workspace.isPlaying())
        workspace.togglePlay();
}

void SongDesk::leaveExport(const Then& close)
{
    if (!sound->isRunning())
        return finishOtherFiles(close);
    const auto cancelIt = [this, close] {
        sound->cancel();
        finishOtherFiles(close);
    };
    ask(questions::exportStillRuns(sound->fileName()), {[this] { finish(); }, cancelIt});
}

void SongDesk::finishOtherFiles(const Then& close)
{
    if (otherFiles == nullptr)
        return closeSong(close);
    otherFiles->finish([this, close](bool mayClose) { mayClose ? closeSong(close) : finish(); });
}

void SongDesk::closeSong(const Then& close)
{
    leaveSong([this, close](const Leaving& leaving) {
        dropCopies(leaving, [this, leaving, close] { closeAtLast(leaving, close); });
    });
}

void SongDesk::finishFiles(std::function<void()> then)
{
    if (goesNow) {
        afterDeleting = [this, then = std::move(then)] { finishFiles(then); };
        return;
    }
    if (arePlacesNoted && !noting.isRunning())
        return then();
    // One more try for the places that are not noted. The app closes all the same if that fails.
    noting.run([this] { return savedPlaces.tryNow(); }, [then = std::move(then)](bool) { then(); });
}

// Every step before this one could take a while, and the page could be used meanwhile.
void SongDesk::closeAtLast(const Leaving& leaving, const Then& close)
{
    if (!questions.empty()) {
        afterAllAnswers = [this, leaving, close] { closeAtLast(leaving, close); };
        return;
    }
    if (filesToLookInto > 0) {
        afterAnyLook = [this, leaving, close] { closeAtLast(leaving, close); };
        return;
    }
    if (exportsRunning > 0) {
        afterExports = [this, leaving, close] { closeAtLast(leaving, close); };
        return;
    }
    if (!isStillAgreed(leaving))
        return closeSong(close);
    if (otherFiles != nullptr && !otherFiles->areFinished()) {
        keeper->songChanged(editor.snapshot()); // The person can still cancel, so it needs its recovery copies again.
        return finishOtherFiles(close);
    }
    close();
}

void SongDesk::leaveSong(std::function<void(const Leaving&)> then)
{
    const auto isWanted = [this, letGoBefore = timesLetGo] { return letGoBefore == timesLetGo; };
    keeper->whenNoSaveRuns([this, isWanted, then = std::move(then)] {
        if (!isWanted())
            return;
        if (failedSavesBeingAnswered > 0) {
            afterFailedSaves = [this, isWanted, then] {
                if (isWanted())
                    leaveSong(then);
            };
            return;
        }
        if (!keeper->hasUnsavedChanges())
            return then({.song = editor.snapshot(), .isSaved = true, .savesBegun = savesBegun});

        const auto saveFirst = [this, isWanted, then] {
            saveThen([this, isWanted, then](const SongState& saved) {
                if (!isWanted())
                    return;
                if (saved == nullptr)
                    finish();
                // The dot can still show, when the disk does not let the app tidy up. The song is safe all the same.
                else if (saved == editor.snapshot())
                    then({.song = saved, .isSaved = true, .savesBegun = savesBegun});
                else
                    leaveSong(then);
            });
        };
        const auto dropIt = [this, then] {
            then({.song = editor.snapshot(), .isSaved = false, .savesBegun = savesBegun});
        };
        ask(questions::saveChanges(title()), {saveFirst, dropIt, [this] { finish(); }});
    });
}

void SongDesk::dropCopies(const Leaving& leaving, const Then& then)
{
    if (leaving.isSaved)
        return then();
    isDroppingCopies = true;
    keeper->dropCopies([this, leaving, then](bool areGone) {
        isDroppingCopies = false;
        if (areGone)
            return then();
        ask(questions::copyStaysBehind(),
            {[this, leaving, then] { dropCopies(leaving, then); }, [this] { finish(); }, then});
    });
}

// Saving

void SongDesk::save()
{
    if (comesAfterLook([this] { save(); }))
        return;
    if (!canSave())
        return;
    if (savesAsRunning > 0) // It belongs into the new file. The old one is what somebody wanted to keep.
        return keeper->whenNoSaveRuns([this] { save(); });
    ++savesBegun;
    saveThen([](const SongState&) {});
}

void SongDesk::saveAs()
{
    if (comesAfterLook([this] { saveAs(); }))
        return;
    if (!canSave())
        return;
    ++savesBegun;
    saveAsThen([](const SongState&) {});
}

void SongDesk::saveThen(const ThenIfSaved& then)
{
    switch (keeper->nextSave()) {
    case NextSave::goesAhead:
        return saveTo({.file = file(), .agreed = {}}, then);
    case NextSave::asksToReplace:
        return askAboutRecoveredReplace(then, false);
    case NextSave::asksForName:
        return saveAsThen(then);
    }
}

void SongDesk::askAboutRecoveredReplace(const ThenIfSaved& then, bool afterUnreadable)
{
    const auto askNow = [this, then, afterUnreadable](const Place& place) {
        if (!place.agreed && place.isThere)
            return tellCouldNotReplace(then);
        if (afterUnreadable && !place.agreed) // The file is gone, so the save goes on.
            return saveTo(place, then);
        ask(questions::replaceWithRecovered(place.file.getFileName()),
            {[this, then] { saveAsThen(then); }, [this, place, then] { saveTo(place, then); },
             [then] { then(nullptr); }});
    };
    settleFile([this, then, askNow](bool isKnown) {
        if (!isKnown)
            tellCouldNotReplace(then);
        else if (keeper->nextSave() != NextSave::asksToReplace) // Its file here is gone, so it needs a name.
            saveThen(then);
        else
            lookInto(file(), askNow, {[this, then] { saveAsThen(then); }, [then] { then(nullptr); }});
    });
}

void SongDesk::tellCouldNotReplace(const ThenIfSaved& then)
{
    ask(questions::couldNotReplace(file().getFileName()),
        {[this, then] { askAboutRecoveredReplace(then, true); }, [this, then] { saveAsThen(then); },
         [then] { then(nullptr); }});
}

void SongDesk::settleFile(const std::function<void(bool)>& then)
{
    beginLook(false);
    const auto once = [this, then, mustAnswer = std::make_shared<bool>(true)](bool isKnown) {
        if (!std::exchange(*mustAnswer, false))
            return;
        endLook(false, [then, isKnown] { then(isKnown); });
    };
    spare.whenNoSongsCome([this, once] { findFile(once); });
    juce::Timer::callAfterDelay(millisecondsForSongs, [once, stillThere = std::weak_ptr<bool>{alive}] {
        if (stillThere.lock())
            once(false);
    });
}

void SongDesk::findFile(const std::function<void(bool)>& then)
{
    ++looksForFile;
    keeper->findFile([this, then](bool isKnown) {
        --looksForFile;
        if (then)
            then(isKnown);
    });
}

void SongDesk::tellWhereItIs(bool wasRecovered)
{
    background.run(spare.isElsewhere(keeper->file()), [this, song = file(), wasRecovered](std::optional<bool> isIt) {
        if (isIt.value_or(wasRecovered))
            workspace.say(questions::savedElsewhere(song, isSongsFolderBesideTheApp()));
    });
}

void SongDesk::saveAsThen(const ThenIfSaved& then)
{
    const auto cancel = [then] { then(nullptr); };
    warnAboutLostParts(
        [this, then, cancel] {
            const NameToSuggest name{.heading = "Save the song as",
                                     .folderSetting = songFolderSetting,
                                     .usualFolder = folders.songs,
                                     .title = title(),
                                     .ending = toText(songFile.ending),
                                     .besides = file()};
            chooseName(name, [this, then, cancel](const std::optional<Place>& chosen) {
                chosen ? saveTo(*chosen, then, true) : cancel();
            });
        },
        cancel);
}

void SongDesk::noteSaved(const juce::File& song)
{
    noting.run([this, path = pathTo(song)] { return savedPlaces.saved(path); },
               [this](bool areNoted) { arePlacesNoted = areNoted; });
}

void SongDesk::timerCallback()
{
    keeper->tick();
    if (!arePlacesNoted && !noting.isRunning()) // A slow drive must not collect a queue of these.
        noting.run([this] { return savedPlaces.tryWhenDue(); }, [this](bool areNoted) { arePlacesNoted = areNoted; });
    ticksOfLook = spare.isLookingForSongs() ? ticksOfLook + 1 : 0;
    const auto takesLong = ticksOfLook > 1;
    if (std::exchange(looksForLong, takesLong) != takesLong)
        changed();
}

void SongDesk::saveTo(const Place& place, const ThenIfSaved& then, bool isSaveAs)
{
    if (!isSaveAs && keeper->nextSave() == NextSave::goesAhead) // The app never deletes the file of the open song.
        return writeTo(place, then, false);
    const auto write = [this, place, then, isSaveAs] {
        unlessItIsDeleted(
            place, [this, place, then, isSaveAs] { writeTo(place, then, isSaveAs); },
            {[this, then] { saveAsThen(then); }, [then] { then(nullptr); }});
    };
    if (isSaveAs)
        return write();
    // The question was about the file that it had then.
    settleFile([this, place, then, write](bool isKnown) {
        if (!isKnown)
            tellCouldNotReplace(then);
        else
            place.file == file() ? write() : askAboutRecoveredReplace(then, false);
    });
}

void SongDesk::writeTo(const Place& place, const ThenIfSaved& then, bool isSaveAs)
{
    // When an ordinary Save fails after the person has moved on to New or Open, that asks about unsaved changes anyway.
    const auto isPartOfMore = isBusy && !isReading;
    const auto wasRecovered = keeper->nextSave() == NextSave::asksToReplace;
    savesAsRunning += isSaveAs ? 1 : 0;
    keeper->save(pathTo(place.file), place.agreed,
                 [this, place, then, isPartOfMore, isSaveAs, wasRecovered,
                  song = editor.snapshot()](const SaveEnd& end) {
                     savesAsRunning -= isSaveAs ? 1 : 0;
                     if (end.saved) {
                         savingLosesParts = false;
                         lastFolders.remember(songFolderSetting, place.file);
                         noteSaved(place.file);
                         spare.saved(end);
                         workspace.say("Saved " + place.file.getFileName() + ".");
                         tellWhereItIs(wasRecovered);
                         filesMayHaveChanged();
                         return showFilesLeft(end, [this, end, then, song] {
                             tellAboutOldSong(end, [then, song] { then(song); });
                         });
                     }
                     showFilesLeft(end);
                     const auto isLeaving = isBusy && !isReading && !isPartOfMore;
                     if (isLeaving && !isSaveAs && keeper->hasUnsavedChanges())
                         return then(nullptr);
                     auto whenAnswered = then;
                     if (isLeaving) {
                         ++failedSavesBeingAnswered;
                         whenAnswered = [this, then](const SongState& saved) {
                             then(saved); // Before leaving goes on, which can close the app.
                             if (--failedSavesBeingAnswered == 0 && afterFailedSaves)
                                 std::exchange(afterFailedSaves, nullptr)();
                         };
                     }
                     askAfterFailedSave({.end = end,
                                         .place = place,
                                         .again = [this, whenAnswered,
                                                   isSaveAs](const Place& now) { saveTo(now, whenAnswered, isSaveAs); },
                                         .elsewhere = [this, whenAnswered] { saveAsThen(whenAnswered); },
                                         .cancel = [whenAnswered] { whenAnswered(nullptr); }});
                 });
}

void SongDesk::exportProjectFile()
{
    if (comesAfterLook([this] { exportProjectFile(); }))
        return;
    if (!canSave())
        return;
    const auto write = [this, song = keeper->songToExport()](const Place& place, const ThenEnd& then) {
        keeper->saveCopy(song, pathTo(place.file), place.agreed, [this, then](const SaveEnd& end) {
            showFilesLeft(end);
            tellAboutOldSong(end, [then, end] { then(end); });
        });
    };
    const auto tell = [this](const juce::File& file) {
        workspace.say("Exported " + file.getFileName() + ".");
        filesMayHaveChanged(); // A person can export into a folder with songs too.
    };
    const NameToSuggest name{.heading = "Export a project file",
                             .folderSetting = exportFolderSetting,
                             .usualFolder = folders.exports,
                             .title = title(),
                             .ending = toText(songFile.ending)};
    warnAboutLostParts([this, copy = Export{name, write, tell}] { startExport(copy); }, {});
}

void SongDesk::exportSound()
{
    if (comesAfterLook([this] { exportSound(); }))
        return;
    if (!canSave() || sound->isRunning())
        return;
    const auto song = editor.snapshot();
    if (const auto why = whyNothingToExport(*song))
        return ask(questions::nothingToExport(*why), {});
    const auto question = questions::exportSound({rememberedExportChoices(settings), sound->whyNoMp3()});
    ask(question, {[this, song, offer = question.exportOffer, offered = question.exportOffer->choices] {
            rememberExportChoices(offered, offer->choices, settings);
            exportSoundAs(offer->choices, song);
        }});
}

void SongDesk::exportSoundAs(const ExportChoices& choices, const SongState& song)
{
    const auto write = [this, choices, song](const Place& place, const ThenEnd& then) {
        stopPlaying();
        sound->start(song, choices, place.file, place.agreed, [this, then](const SaveEnd& end) {
            changed();
            then(end);
        });
        changed();
    };
    const auto tell = [this](const juce::File& file) {
        ask(questions::exported(file, sound->leftOut()), {{}, [this, file] { showInFolder(file); }});
    };
    const auto isMp3 = choices.format == SoundFormat::mp3;
    startExport({{.heading = isMp3 ? "Export MP3" : "Export WAV",
                  .folderSetting = exportFolderSetting,
                  .usualFolder = folders.exports,
                  .title = nameForSound(),
                  .ending = isMp3 ? ".mp3" : ".wav"},
                 write,
                 tell});
}

juce::String SongDesk::nameForSound() const
{
    const auto name = toText(editor.song().name).trim();
    if (name.isNotEmpty())
        return name;
    return file() != juce::File{} ? file().getFileNameWithoutExtension() : juce::String{"New song"};
}

void SongDesk::startExport(const Export& copy)
{
    ++exportsRunning;
    choosePlaceFor(copy);
}

void SongDesk::choosePlaceFor(const Export& copy)
{
    chooseName(copy.name,
               [this, copy](const std::optional<Place>& chosen) { chosen ? exportTo(*chosen, copy) : exportEnded(); });
}

void SongDesk::exportTo(const Place& place, const Export& copy)
{
    const Instead instead{[this, copy] { choosePlaceFor(copy); }, [this] { exportEnded(); }, true};
    const auto ended = [this, place, copy, instead](const SaveEnd& end) {
        if (end.saved) {
            lastFolders.remember(exportFolderSetting, place.file);
            copy.tellThatItIsThere(place.file);
            return exportEnded();
        }
        askAfterFailedSave({.end = end,
                            .place = place,
                            .again = [this, copy](const Place& now) { exportTo(now, copy); },
                            .elsewhere = instead.elsewhere,
                            .cancel = instead.cancel,
                            .isForExport = true});
    };
    unlessItIsDeleted(place, [place, copy, ended] { copy.write(place, ended); }, instead);
}

void SongDesk::exportEnded()
{
    if (exportsRunning > 0)
        --exportsRunning;
    if (exportsRunning == 0 && afterExports)
        std::exchange(afterExports, nullptr)();
}

void SongDesk::askAboutReplacing(const Place& place, Then replaceIt, Then elsewhere, Then cancel)
{
    const auto name = place.file.getFileName();
    if (place.file == file())
        ask(questions::fileChangedOnDisk(name), {elsewhere, replaceIt, cancel});
    else
        ask(questions::nameIsTaken(name), {replaceIt, elsewhere, cancel});
}

void SongDesk::askAboutNameIsTaken(const FailedSave& failed, bool afterUnreadable)
{
    const auto name = failed.place.file.getFileName();
    const auto askNow = [this, failed, name, afterUnreadable](const Place& now) {
        if (!now.agreed && now.isThere)
            return ask(questions::couldNotReplace(name),
                       {[this, failed] { askAboutNameIsTaken(failed, true); }, failed.elsewhere, failed.cancel});
        if (afterUnreadable && !now.agreed) // The file is gone, so the save or export goes on.
            return failed.again(now);
        askAboutReplacing(now, [again = failed.again, now] { again(now); }, failed.elsewhere, failed.cancel);
    };
    lookInto(failed.place.file, askNow, {failed.elsewhere, failed.cancel, failed.isForExport});
}

void SongDesk::askAfterFailedSave(const FailedSave& failed)
{
    const auto name = failed.place.file.getFileName();
    switch (failed.end.trouble) {
    case SaveTrouble::nameIsTaken:
        return askAboutNameIsTaken(failed);
    case SaveTrouble::mayNotBeChanged:
        return ask(questions::fileIsReadOnly(name), {failed.elsewhere, failed.cancel});
    case SaveTrouble::driveIsNotSafe:
        return ask(questions::cannotSaveThere(failed.end.error), {failed.elsewhere, failed.cancel});
    case SaveTrouble::none:
    case SaveTrouble::cancelled:
        return failed.cancel();
    case SaveTrouble::driveIsFull:
    case SaveTrouble::other:
        if (!failed.end.finished) // Whoever saves it tells about it, and goes on trying.
            return failed.cancel();
        if (failed.end.error.kind == ErrorKind::refused) // Such as an export over the song's own file.
            return ask(questions::cannotSaveThere(failed.end.error), {failed.elsewhere, failed.cancel});
        return ask(questions::couldNotSave(name, failed.end.error),
                   {[failed] { failed.again(failed.place); }, failed.elsewhere, failed.cancel});
    }
}

void SongDesk::showFilesLeft(const SaveEnd& end, const Then& then)
{
    if (end.finished && !end.leftThere.empty())
        ask(questions::filesLeft(end), {[this, end, then] {
                keeper->filesWereShown(end);
                if (then)
                    then();
            }});
    else if (then)
        then();
}

void SongDesk::tellAboutOldSong(const SaveEnd& end, const Then& then)
{
    if (end.oldSong.empty())
        return then();
    ask(questions::keptOldSong(end), {then});
}

void SongDesk::warnAboutLostParts(const Then& goOn, const Then& cancel)
{
    if (savingLosesParts)
        ask(questions::savingLosesParts(), {goOn, cancel});
    else
        goOn();
}

void SongDesk::chooseName(const NameToSuggest& name, std::function<void(const std::optional<Place>&)> then)
{
    isChoosingFile = isFindingName = true;
    const auto fromTitle = toText(fileNameFor(name.title.toStdString())) + name.ending;
    const auto whenChosen = [this, name, then = std::move(then)](const std::optional<FileToWrite>& chosen) {
        isChoosingFile = false;
        if (!chosen)
            then(std::nullopt);
        else
            lookInto(
                chosen->file,
                [this, name, then, mayReplace = chosen->mayReplace](const Place& place) {
                    mayReplace ? chooseWithPlace(name, then, place) : then(Place{place.file, {}});
                },
                {[this, name, then] { chooseName(name, then); }, [then] { then(std::nullopt); }, name.isForExport()});
        openWaiting();
    };
    places.ask(
        {millisecondsForPlace},
        [&disk = chosenDisk, name, fromTitle, ofLastTime = lastFolders,
         last = lastFolders.find(name.folderSetting)](const DriveQuestions::HasAnswered&) {
            const auto besides = name.besides == juce::File{} ? juce::File{} : ofLastTime.besides(name.besides);
            if (besides != juce::File{} && isFolder(disk, besides.getParentDirectory()))
                return freeNameLike(besides);
            const auto usual = ofLastTime.forNewFiles(name.usualFolder);
            return freeNameLike(folderToStartIn(disk, ofLastTime.forNewFiles(last()), usual).getChildFile(fromTitle));
        },
        [this, name, fromTitle, whenChosen](const std::optional<juce::File>& found) {
            isFindingName = false;
            // When the drive of the last time does not answer, the window begins in the usual folder.
            const auto suggestion = found.value_or(name.usualFolder.getChildFile(fromTitle));
            windows->chooseWhereToSave(name.heading, suggestion, whenChosen);
        });
}

void SongDesk::chooseWithPlace(const NameToSuggest& name, std::function<void(const std::optional<Place>&)> then,
                               const Place& place, bool afterUnreadable)
{
    const Instead instead{[this, name, then] { chooseName(name, then); }, [then] { then(std::nullopt); },
                          name.isForExport()};
    const auto tryAgain = [this, name, then, instead, file = place.file] {
        lookInto(file, [this, name, then](const Place& now) { chooseWithPlace(name, then, now, true); }, instead);
    };
    if (!place.agreed && place.isThere)
        return ask(questions::couldNotReplace(place.file.getFileName()), {tryAgain, instead.elsewhere, instead.cancel});
    if (afterUnreadable && place.agreed)
        return askAboutReplacing(place, [then, place] { then(place); }, instead.elsewhere, instead.cancel);
    then(place);
}

void SongDesk::lookInto(const juce::File& file, std::function<void(const Place&)> then, const Instead& instead)
{
    struct Looked {
        Agreed agreed;
        bool isThere = false;
    };
    beginLook(instead.isForExport);
    places.ask(
        {millisecondsForPlace, millisecondsForContents},
        [&disk = chosenDisk, path = pathTo(file)](const DriveQuestions::HasAnswered& hasAnswered) {
            const auto found = disk.look(path);
            hasAnswered();
            return Looked{contentNow(disk, path), found == Found::file};
        },
        [this, file, then = std::move(then), instead](const std::optional<Looked>& found) {
            endLook(instead.isForExport, [&] {
                if (found)
                    then({file, found->agreed, found->isThere});
                else
                    ask(questions::driveDoesNotAnswer(), {instead.elsewhere, instead.cancel});
            });
        });
}

void SongDesk::unlessItIsDeleted(const Place& place, const Then& then, const Instead& instead)
{
    if (!goesNow)
        return then();
    beginLook(instead.isForExport);
    places.ask(
        {millisecondsForPlace},
        [&disk = chosenDisk, path = pathTo(place.file), song = *goesNow](const DriveQuestions::HasAnswered&) {
            return takesPlaceOf(disk, path, song);
        },
        [this, then, instead](const std::optional<std::optional<bool>>& answer) {
            endLook(instead.isForExport, [&] {
                const auto isIt = answer.value_or(std::nullopt);
                if (!isIt)
                    ask(questions::driveDoesNotAnswer(), {instead.elsewhere, instead.cancel});
                else if (*isIt && goesNow)
                    ask(questions::isBeingDeleted(fileOf(goesNow->place)), {instead.elsewhere, instead.cancel});
                else
                    then();
            });
        });
}

void SongDesk::beginLook(bool isForExport)
{
    ++filesToLookInto;
    looksForSong += isForExport ? 0 : 1;
}

void SongDesk::endLook(bool isForExport, const Then& goOn)
{
    --filesToLookInto;
    looksForSong -= isForExport ? 0 : 1;
    goOn();
    if (looksForSong == 0 && afterLookForSong)
        std::exchange(afterLookForSong, nullptr)();
    if (filesToLookInto == 0 && afterAnyLook)
        std::exchange(afterAnyLook, nullptr)();
    openWaiting();
}

// Deleting

void SongDesk::deleteSong(const juce::File& song)
{
    if (comesAfterLook([this, song] { deleteSong(song); }))
        return;
    if (!isFree())
        return;
    struct Looked {
        FileThen song;
        bool hasCopy = false;
    };
    waiting.begin(questions::waitsToDelete(song), millisecondsUntilSaying);
    deleting.ask(
        [&disk = chosenDisk, path = pathTo(song), homes = spare.homesFor(song), keepsCopies = spare.keepsCopies(),
         copies = pathTo(folders.spareSongs)] {
            const auto now = fileNow(disk, homes(), path);
            return Looked{now, keepsCopies && now.content && !now.homeFolder.empty() &&
                                  SpareCopies::hasCopyOf(disk, copies, now.homeFolder, path, *now.content)};
        },
        [this, song](const Looked& found) {
            waiting.end();
            const auto begin = [this, song, then = found.song] {
                goesNow = then;
                waiting.begin(questions::waitsToDelete(song), millisecondsUntilSaying);
                keeper->whenNoSaveRuns([this, song] { deleteAsAsked(song); });
            };
            ask(questions::deleteSong(song.getFileName(), found.hasCopy), {begin, {}});
            openWaiting();
        });
}

void SongDesk::deleteAsAsked(const juce::File& song)
{
    struct Deleted {
        IsItStillThere found = IsItStillThere::nobodyKnows;
        LeadsToOpenSong isOpen = LeadsToOpenSong::no;
        bool isGone = false;
        bool isThere = true;
        bool hasDriveGone = false; // Or its folder.
    };
    deleting.ask(
        [&disk = chosenDisk, path = pathTo(song), song, open = keeper->fileAsSeen(), then = *goesNow,
         recovery = pathTo(folders.recovery), move = moveToRecycleBin] {
            const auto found = isItStillThere(disk, path, then);
            if (found != IsItStillThere::gone && disk.look(path.parent_path()) != Found::folder)
                return Deleted{.hasDriveGone = true};
            const auto isOpen = leadsToOpenSong(disk, path, open);
            if (isOpen != LeadsToOpenSong::no) // Then nothing is noted about it either.
                return Deleted{found, isOpen};
            const auto isIt = found == IsItStillThere::yes || found == IsItStillThere::gone;
            const auto notes = isIt && then.content ? RunFolder::notesOfAll(disk, recovery) : std::nullopt;
            if (notes)
                noteThatItIsSaved(disk, *notes, path, *then.content);
            const auto isGone = found == IsItStillThere::gone || (found == IsItStillThere::yes && move(song));
            if (notes && isGone && isFileDeleted(disk, path))
                noteThatItMayGo(disk, *notes, path, *then.content);
            return Deleted{found, isOpen, isGone, disk.look(path) == Found::file};
        },
        [this, song](const Deleted& end) {
            filesMayHaveChanged();
            if (end.isGone) {
                spare.deleted({pathTo(song), goesNow->content, goesNow->home});
                return keeper->fileWasDeleted(goesNow->place, [this] { finishDeleting(); });
            }
            const auto hasNotChanged = end.found == IsItStillThere::yes || end.found == IsItStillThere::nobodyKnows;
            if (end.hasDriveGone)
                ask(questions::notDeletedDriveIsGone(song), {});
            else if (end.isOpen == LeadsToOpenSong::nobodyKnows)
                ask(questions::mayBeOpenSong(song), {});
            else if (hasNotChanged && end.isOpen == LeadsToOpenSong::no)
                ask(questions::couldNotDelete(song.getFileName()), {});
            else // Also when it is the open song by now.
                ask(questions::changedSinceAsked(song.getFileName(), end.isThere), {});
            finishDeleting();
        });
}

void SongDesk::finishDeleting()
{
    goesNow.reset();
    waiting.end();
    changed();
    openWaiting();
    if (afterDeleting)
        std::exchange(afterDeleting, nullptr)();
}

// After a crash

void SongDesk::askAboutNextCopy()
{
    const auto copy = leftCopies.front();
    leftCopies.erase(leftCopies.begin());
    const auto title = toText(copy.title);
    const auto recover = [this, copy, title] {
        replaceSong({.name = title,
                     .read = [this, copy](const GiveSong& give) { keeper->recover(copy, give); },
                     .couldNotRead = [title](const Error& error) { return questions::couldNotRecover(title, error); }});
    };
    ask(questions::recoverSong(copy), {recover, [this, copy] { deleteCopy(copy); }, [this] { finish(); }});
}

void SongDesk::deleteCopy(const LeftCopy& copy)
{
    keeper->deleteCopy(copy, [this, copy](bool isGone) {
        if (isGone)
            return finish();
        ask(questions::copyNotDeleted(), {[this, copy] { deleteCopy(copy); }, [this] { finish(); }});
    });
}

} // namespace iconsequence
