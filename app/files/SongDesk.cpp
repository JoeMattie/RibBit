#include "SongDesk.h"
#include "HomeNews.h"
#include "Paths.h"
#include "export/midi/MidiFile.h"
#include "export/render/HeardSong.h"
#include "songfile/storage/FileNames.h"
#include "songfile/storage/RunFolder.h"
#include "songfile/storage/VersionName.h"

#include <map>
#include <utility>

namespace iconsequence {

namespace {
// The last ones that were used.
const juce::String songFolderSetting = "files.songFolder";
const juce::String exportFolderSetting = "files.exportFolder";

bool takesNewFiles(Disk& disk, const juce::File& folder)
{
    return folder != juce::File{} && folder.isDirectory() && disk.canRenameSafely(pathTo(folder));
}

// The first of these folders that is there, or else the usual one. Only that one is made, and it can take a moment on a
// slow drive.
juce::File folderToStartIn(std::initializer_list<juce::File> wanted, const juce::File& usual)
{
    for (const auto& folder : wanted)
        if (folder != juce::File{} && folder.isDirectory())
            return folder;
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

// The title of a song is the name of its file.
juce::String titleIn(const juce::File& song)
{
    return song.getFileNameWithoutExtension();
}

std::filesystem::path besides(const juce::File& song, const std::string& title)
{
    return pathTo(song).parent_path() / pathOf(title + std::string{songFile.ending});
}

// Something was in the way of the files that were left. The others wait for it, and the person hears that of each.
SeveralFilesEnd allStay(const std::vector<FileStep>& steps, const FileThatStays& inTheWay)
{
    SeveralFilesEnd end;
    const auto waits = "It waits for " + textOf(inTheWay.step.file.filename()) + ".";
    for (const auto& step : steps)
        end.stayed.push_back(step == inTheWay.step
                                 ? inTheWay
                                 : FileThatStays{step, {SaveTrouble::other, {ErrorKind::cannotWrite, waits}}});
    return end;
}

// Whether two songs would be one in Version mode, with the files that are in the folder now.
bool wouldMixSongs(Disk& disk, const std::filesystem::path& song, const std::filesystem::path& newFile)
{
    std::vector<std::string> names;
    if (const auto songs = listSongs(disk, song.parent_path()))
        for (const auto& each : songs.value())
            names.push_back(textOf(each.file.stem()));
    return newNamesFor(textOf(song.stem()), textOf(newFile.stem()), names).wouldMixSongs;
}

std::string nextVersionOf(Disk& disk, const std::filesystem::path& song, std::vector<std::string> names)
{
    if (const auto songs = listSongs(disk, song.parent_path()))
        for (const auto& each : songs.value())
            names.push_back(textOf(each.file.stem()));
    return versionOf(textOf(song.stem()), names).next;
}

const SaveProblem isBusyNow{SaveTrouble::other, {ErrorKind::refused, "RibBit is busy with another file."}};

// The drive comes first. Without it, nobody can say whether the song has changed, and it can go once the drive is back.
SaveProblem whyNotDeleted(IsItStillThere found, Found there)
{
    if (there == Found::unreachable)
        return {SaveTrouble::other, cannotSave(DiskResult::unreachable), DiskResult::unreachable};
    if (found == IsItStillThere::yes || found == IsItStillThere::nobodyKnows)
        return {SaveTrouble::other,
                {ErrorKind::cannotWrite, "The system did not move it there."},
                DiskResult::failed};
    return {SaveTrouble::other,
            {ErrorKind::cannotWrite, "It has changed since the app asked."},
            there == Found::file ? DiskResult::notOurs : DiskResult::missing};
}
} // namespace

SongDesk::SongDesk(Editor& songEditor, Workspace& songWorkspace, juce::PropertySet& appSettings, SongFiles files)
    : editor(songEditor),
      workspace(songWorkspace),
      settings(appSettings),
      folders(std::move(files.folders)),
      lastFolders(appSettings, folders),
      moveToRecycleBin(std::move(files.moveToRecycleBin)),
      waitUntilFree(std::move(files.waitUntilFree)),
      showInFolder(std::move(files.showInFolder)),
      tidyUp(std::move(files.tidyUp)),
      browsed(std::move(files.browsed)),
      disk(files.disk),
      savedPlaces(realDisk(), folders),
      forSongs("songs", appSettings, "files.chosenSongFolder", folders.home, lastFolders.forNewFiles(folders.songs),
               browsed),
      forExports("exports", appSettings, "files.chosenExportFolder", folders.home,
                 lastFolders.forNewFiles(folders.exports), browsed),
      forSounds("sounds", appSettings, "files.chosenSoundFolder", folders.home, lastFolders.forNewFiles(folders.sounds),
                browsed),
      spare(folders, files.disk),
      smallFiles(folders.saves, files.disk,
                 [this](Question question, std::vector<Then> then) { ask(std::move(question), std::move(then)); }),
      windows(std::move(files.windows)),
      sound(std::move(files.sound)),
      keeper(std::move(files.keeper))
{
    keeper->onChange = [this] {
        changed();
        if (openSaveAs || toldFile != file()) // This can come in the middle of a call.
            keeper->whenNoSaveRuns([this] { saveAtLast(); });
    };
    keeper->onTrouble = [this](const KeeperTrouble& trouble) {
        if (trouble.kind == KeeperTrouble::Kind::filesLeft)
            return showFilesLeft(trouble.save);
        if (openSaveAs && openSaveAs->trouble.save.note == trouble.save.note)
            openSaveAs->trouble = trouble; // Now it has the number for giving up.
        ask(questions::trouble(trouble), {{}, [this, trouble] { giveUp(trouble); }});
    };
    // Or the next new file would go where the last one went.
    forSongs.onChoice = [this] { lastFolders.forget(songFolderSetting); };
    forExports.onChoice = [this] { lastFolders.forget(exportFolderSetting); };
    forSounds.onLook = [this] { tellWhereSoundsGo(); };
    forSounds.whyNotInUsual = "It is in the usual folder, so it is a folder of your list of sounds already.";
    forSongs.takesLong = forExports.takesLong = forSounds.takesLong = [this] {
        if (waitsForFolder)
            tellItWaitsForFolder();
    };
    sound->ask = [this](Question question, std::vector<Then> then) { ask(std::move(question), std::move(then)); };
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
    files.chosenFolderIsGone = [this] {
        forSounds.look([this] {
            if (forSounds.places().isGone)
                tellWhichAreGone();
        });
    };
    spare.soundsHaveCome = [&files] { files.lookForNew(); };
}

void SongDesk::tellWhereSoundsGo()
{
    const auto& places = forSounds.places();
    if (otherFiles != nullptr)
        otherFiles->newFilesGoTo(places.isGone ? juce::File{} : places.chosen);
}

void SongDesk::start()
{
    constexpr int millisecondsBetweenTicks = 1000;
    startTimer(millisecondsBetweenTicks);
    for (const auto& news : newsAboutHome(folders, settings))
        ask(news.message, {[this, news] { rememberTold(settings, news); }});
    lookForChosenFolders();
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
        tellKeeper();
}

// Undo can bring an older title back, and nobody has to see that.
SongState SongDesk::songIn(const juce::File& song) const
{
    const auto now = editor.snapshot();
    const auto name = titleIn(song).substring(0, longestSongName).toStdString();
    if (song == juce::File{} || now->name == name)
        return now;
    auto named = *now;
    named.name = name;
    return std::make_shared<const Song>(std::move(named));
}

void SongDesk::tellKeeper()
{
    toldFile = file();
    keeper->songChanged(songIn(toldFile));
}

juce::String SongDesk::title() const
{
    if (file() != juce::File{})
        return titleIn(file());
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

bool SongDesk::isFree() const
{
    return !isBusy && !isChangingFile && !isChoosingFile && filesToLookInto == 0 && questions.empty();
}

bool SongDesk::isFreeOrSaysWhy()
{
    if (waitsForFolder)
        tellItWaitsForFolder();
    return isFree();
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
    saveAtLast();
}

void SongDesk::openWaiting()
{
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
    saveAtLast();
}

// Another song

void SongDesk::newSong()
{
    if (!isFreeOrSaysWhy())
        return;
    isBusy = true;
    replaceSong({.name = "New song",
                 .read = [](const GiveSong& give) { give(ReadSong{makeNewSong(), {}, {}}); },
                 .couldNotRead = [](const Error& error) { return questions::couldNotOpen("New song", error); }});
}

void SongDesk::open(const juce::File& song)
{
    if (!isFreeOrSaysWhy()) {
        // The last one counts. A double click on Open asks twice for the one that is on its way.
        waitingToOpen = song == opening ? std::nullopt : std::optional{song};
        return;
    }
    isBusy = true;
    opening = song;
    const auto name = song.getFileName();
    replaceSong({.name = name,
                 .read = [this, song](const GiveSong& give) { keeper->read(pathTo(song), give); },
                 .couldNotRead = [name](const Error& error) { return questions::couldNotOpen(name, error); },
                 .askToSave = [other = song.getFileNameWithoutExtension()](const juce::String& openSong) {
                     return questions::losesChangesByOpening(openSong, other);
                 }});
}

// The new song is read before the old one is given up, so a file that does not open costs nobody anything.
void SongDesk::replaceSong(const Source& source)
{
    leaveSong(source.askToSave, [this, source](const Leaving& leaving) {
        source.read([this, source, leaving](Result<ReadSong> read) {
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
    auto song = read.song;
    if (!read.origin.file.empty())
        song.name = titleIn(fileOf(read.origin.file)).substring(0, longestSongName).toStdString();
    isPuttingSong = true;
    const auto opened = workspace.openSong(std::move(song));
    isPuttingSong = false;
    if (!opened) {
        tellKeeper(); // It stays, and may need its recovery copies again.
        return showNotOpened(source, opened.error());
    }
    keeper->songOpened(editor.snapshot(), read.origin);
    toldFile = file();
    openSaveAs.reset(); // It was one of the song before.
    saveWaits = false;
    newFileWaits.reset();
    savingLosesParts = read.report.losesParts;
    findFile(); // It can have come here at an earlier start.
    ++openedSongs;
    leftCopies.clear(); // One song is enough to go on with. The others are offered again next time.
    if (!read.origin.file.empty() && read.origin.recoveredIn == nullptr) {
        lastFolders.remember(songFolderSetting, fileOf(read.origin.file));
        ++openedFiles;
    }
    if (questions::hasSomethingToSay(read.report))
        ask(questions::openedWithReport(source.name, read.report), {});
    else if (!read.canBeSavedThere)
        ask(questions::openedFromUnsafeDrive(source.name), {});
    finish();
}

void SongDesk::showNotOpened(const Source& source, const Error& error)
{
    opening = juce::File{}; // The file can be repaired and arrive again before anybody answers.
    ask(source.couldNotRead(error), {[this] { finish(); }});
}

// Whether they still agree. If they went on editing after the answer, it was about another song, and this one stays.
bool SongDesk::isStillAgreed(const Leaving& leaving)
{
    workspace.finishRecording();
    if (editor.snapshot() == leaving.song)
        return true;
    tellKeeper(); // It needs its recovery copies again.
    return false;
}

void SongDesk::close(std::function<void()> then)
{
    if (!isFreeOrSaysWhy())
        return;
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
    leaveSong(questions::saveChanges, [this, close](const Leaving& leaving) {
        dropCopies(leaving,
                   [this, leaving, close] { noteAtLast([this, leaving, close] { closeAtLast(leaving, close); }); });
    });
}

// One more try for the places that are not noted. The app closes all the same if that fails.
void SongDesk::noteAtLast(const Then& then)
{
    if (arePlacesNoted && !noting.isRunning())
        return then();
    noting.run([this] { return savedPlaces.tryNow(); },
               [this, then](bool areNoted) {
                   arePlacesNoted = areNoted;
                   then();
               });
}

// Every step before this one could take a while, and the page could be used meanwhile.
void SongDesk::closeAtLast(const Leaving& leaving, const Then& close)
{
    if (!questions.empty()) {
        afterAllAnswers = [this, leaving, close] { closeAtLast(leaving, close); };
        return;
    }
    if (filesToLookInto > 0) {
        afterLookInto = [this, leaving, close] { closeAtLast(leaving, close); };
        return;
    }
    if (exportsRunning > 0) {
        afterExports = [this, leaving, close] { closeAtLast(leaving, close); };
        return;
    }
    if (!isStillAgreed(leaving))
        return closeSong(close);
    if (otherFiles != nullptr && !otherFiles->areFinished()) {
        tellKeeper(); // The person can still cancel, so it needs its recovery copies again.
        return finishOtherFiles(close);
    }
    close();
}

void SongDesk::leaveSong(const AskToSave& askToSave, std::function<void(const Leaving&)> then)
{
    keeper->whenNoSaveRuns([this, askToSave, then = std::move(then)] {
        if (failedSavesBeingAnswered > 0) {
            afterFailedSaves = [this, askToSave, then] { leaveSong(askToSave, then); };
            return;
        }
        workspace.finishRecording(); // Or its last note could come after the song was saved.
        if (!keeper->hasUnsavedChanges())
            return then({.song = editor.snapshot(), .isSaved = true});

        const auto saveFirst = [this, askToSave, then] {
            saveThen([this, askToSave, then](const SongState& saved) {
                if (saved == nullptr)
                    finish();
                // The dot can still show, when the disk does not let the app tidy up. The song is safe all the same.
                else if (saved == editor.snapshot())
                    then({.song = saved, .isSaved = true});
                else
                    leaveSong(askToSave, then);
            });
        };
        ask(askToSave(title()),
            {saveFirst, [this, then] { then({.song = editor.snapshot(), .isSaved = false}); }, [this] { finish(); }});
    });
}

void SongDesk::dropCopies(const Leaving& leaving, const Then& then)
{
    if (leaving.isSaved)
        return then();
    keeper->dropCopies([this, leaving, then](bool areGone) {
        if (areGone)
            return then();
        ask(questions::copyStaysBehind(),
            {[this, leaving, then] { dropCopies(leaving, then); }, [this] { finish(); }, then});
    });
}

// Saving

void SongDesk::save()
{
    // The open song can be the one that gets another place. A Save new that waits will have the same changes.
    saveWaits = saveWaits || isMovingSong || (waitsForFolder && !newFileWaits);
    if (!isFreeOrSaysWhy())
        return;
    if (savesAsRunning > 0) { // It belongs into the new file. The old one is what somebody wanted to keep.
        saveWaits = true;
        return keeper->whenNoSaveRuns([this] { saveAtLast(); });
    }
    saveThen([](const SongState&) {});
}

// The Save that waits goes ahead once the Save as has worked, and never into the old file.
void SongDesk::saveAtLast()
{
    if (!isBusy && toldFile != file())
        tellKeeper(); // A Save as that ended late has given the song another file, and with it another title.
    if (!isFree() || savesAsRunning > 0 || (openSaveAs && keeper->isStillTrying(openSaveAs->trouble.save)))
        return;
    if (openSaveAs && keeper->file() == openSaveAs->before)
        return tellSaveAsFailed([](const SongState&) {});
    openSaveAs.reset();
    const auto newFile = std::exchange(newFileWaits, std::nullopt);
    // A Save from before the Save new was for the file that the song has now. Without one, the new file is enough.
    const auto isForOwnFile = !newFile || keeper->nextSave() == NextSave::goesAhead;
    if (std::exchange(saveWaits, false) && isForOwnFile)
        save();
    if (newFile)
        saveNew(newFile->folder, newFile->title);
}

void SongDesk::tellSaveAsFailed(const ThenIfSaved& then)
{
    auto [place, trouble, before] = *std::exchange(openSaveAs, std::nullopt);
    saveWaits = false;
    trouble.save.finished = true;
    askAfterFailedSave(whenFailed(trouble.save, place, then, true));
}

void SongDesk::giveUp(const KeeperTrouble& trouble)
{
    keeper->giveUp(trouble.number);
    const auto isSaveAs = openSaveAs && openSaveAs->trouble.save.note == trouble.save.note;
    if (!isSaveAs || keeper->file() != openSaveAs->before) // It can have worked while the question was open.
        return;
    openSaveAs.reset();
    saveWaits = false;
}

void SongDesk::saveAs()
{
    if (isFreeOrSaysWhy())
        saveAsThen([](const SongState&) {});
}

void SongDesk::saveNew(const std::filesystem::path& folder, const juce::String& title)
{
    const auto name = title.toStdString();
    if (problemWithName(name))
        return;
    const Place place{.file = fileOf(folder / pathOf(name + std::string{songFile.ending})), .agreed = {}};
    if (savesAsRunning > 0 && place.file == savingAs) // As after a double click. It also gets what has changed since.
        return save();
    if (waitsForFolder)
        newFileWaits = NewFile{folder, title};
    if (!isFreeOrSaysWhy())
        return;
    const auto write = [this, place] { saveTo(place, [](const SongState&) {}, true); };
    const auto isInSongs = folder == pathTo(folders.songs);
    warnAboutLostParts([this, write, isInSongs] { isInSongs ? makeSongsFolder(write) : write(); }, {});
}

void SongDesk::saveNextVersion(const std::vector<std::string>& tried)
{
    if (savesAsRunning > 0) // As after a double click. The new version also gets what has changed since.
        return save();
    if (!isFreeOrSaysWhy() || file() == juce::File{})
        return;
    ++filesToLookInto;
    background.run([song = pathTo(file()), tried] { return nextVersionOf(realDisk(), song, tried); },
                   [this, tried](const std::string& next) {
                       --filesToLookInto;
                       auto names = tried;
                       names.push_back(next);
                       const Place place{.file = fileOf(besides(file(), next)), .agreed = {}, .triedVersions = names};
                       if (problemWithName(next))
                           ask(questions::nextVersionTooLong(toText(next)), {});
                       else
                           warnAboutLostParts([this, place] { saveTo(place, [](const SongState&) {}, true); }, {});
                       finishLook();
                   });
}

// Nobody has made it before the first song. One that is away with its drive stays away, and saving says so.
void SongDesk::makeSongsFolder(const Then& then)
{
    ++filesToLookInto;
    background.run(
        [folder = pathTo(folders.songs)] {
            auto& disk = realDisk();
            return !isDeleted(disk, folder) || disk.makeFolder(folder) == DiskResult::done;
        },
        [this, then](bool) {
            --filesToLookInto;
            then();
            finishLook();
        });
}

void SongDesk::overwrite(const juce::File& other, const juce::String& remark)
{
    if (!isFreeOrSaysWhy())
        return;
    lookInto(other, [this, other, remark](const Place& now) {
        if (!now.agreed)
            return now.isThere ? ask(questions::couldNotReplace(other.getFileName()),
                                     {[this, other, remark] { overwrite(other, remark); }, [this] { saveAs(); }, {}})
                               : ask(questions::songIsGone(other.getFileName()), {});
        const auto replace = [this, now] { saveTo(now, [](const SongState&) {}, true); };
        ask(questions::overwriteSong(titleIn(other), title(), remark),
            {[this, replace] { warnAboutLostParts(replace, {}); }, {}});
    });
}

bool SongDesk::needsOtherFile() const
{
    return keeper->nextSave() == NextSave::asksForName || savingLosesParts;
}

bool SongDesk::canRename() const
{
    const auto isSavingAs = savesAsRunning > 0 || openSaveAs; // The old file has to stay as it is.
    return file() != juce::File{} && keeper->nextSave() == NextSave::goesAhead && !savingLosesParts && !isSavingAs;
}

void SongDesk::rename(const juce::String& title)
{
    const auto name = title.toStdString();
    if (!isFreeOrSaysWhy() || !canRename() || problemWithName(name))
        return;
    isBusy = true;
    renameTo(besides(file(), name), {.file = file(), .agreed = {}}, {});
}

void SongDesk::renameAll(const juce::String& newTitle, const std::vector<FileStep>& others)
{
    const auto name = newTitle.toStdString();
    if (others.empty())
        return rename(newTitle);
    if (!isFreeOrSaysWhy() || !canRename() || problemWithName(name))
        return;
    isBusy = true;
    const Place now{.file = file(), .agreed = {}};
    std::vector<FileStep> all{{pathTo(now.file), besides(now.file, name)}};
    all.insert(all.end(), others.begin(), others.end());
    struct Looked {
        std::optional<FileThatStays> inTheWay;
        bool wouldMix;
    };
    background.run(
        [all] {
            auto& disk = realDisk();
            return Looked{whatIsInTheWay(disk, all), wouldMixSongs(disk, all.front().file, all.front().newFile)};
        },
        [this, all, now, others](const Looked& found) {
            if (!found.wouldMix && !found.inTheWay)
                return renameTo(all.front().newFile, now, others);
            filesMayHaveChanged();
            ask(found.wouldMix ? questions::versionsAreThere(title()) : questions::versionsNotRenamed(*found.inTheWay),
                {});
            finish();
        });
}

void SongDesk::renameTo(const std::filesystem::path& newFile, const Place& now, const std::vector<FileStep>& others)
{
    keeper->songChanged(songIn(fileOf(newFile)));
    keeper->rename(newFile, now.agreed, [this, newFile, now, others](const SaveEnd& save, const RenameEnd& end) {
        tellKeeper(); // Its title has to be that of the file, however this ended.
        if (!save.saved) {
            showFilesLeft(save);
            const auto saveElsewhere = [this, title = titleIn(fileOf(newFile))] {
                saveAsThen([this](const SongState&) { finish(); }, title);
            };
            return askAfterFailedSave(
                {.end = save,
                 .place = now,
                 .again = [this, newFile, others](const Place& agreed) { renameTo(newFile, agreed, others); },
                 .elsewhere = saveElsewhere,
                 .cancel = [this] { finish(); }});
        }
        end.renamed ? spare.renamed(end, save) : spare.saved(save);
        noteSaved(file());
        filesMayHaveChanged();
        if (end.renamed) {
            workspace.say("Renamed to " + file().getFileName() + ".");
        } else {
            putTitleBack();
            ask(questions::songNotRenamed(title(), end.error), {});
        }
        auto kept = save;
        kept.file = end.file; // The message about the old song names this one as it is called now.
        const auto goOn = [this, rest = end.renamed ? others : std::vector<FileStep>{}] { renameOthers(rest); };
        showFilesLeft(save, [this, kept, goOn] { tellAboutOldSong(kept, goOn); });
    });
}

void SongDesk::renameOthers(const std::vector<FileStep>& others)
{
    if (others.empty())
        return finish();
    isMovingSong = true; // So that Save waits for the end.
    const FileStep own{{}, pathTo(file())};
    changeFiles({.steps = others,
                 .doStep = [this](const FileStep& step, const auto& tried) { moveFile(step, tried); },
                 .where = "renamed",
                 .then =
                     [this](const SeveralFilesEnd& end) {
                         if (end.isWhole())
                             workspace.say("Renamed all " + juce::String{end.done.size()} + " versions.");
                         finish();
                     }},
                {own});
}

// The file was saved with the title that it did not get. Nobody has to hear if this does not work: then the dot stays.
void SongDesk::putTitleBack()
{
    if (keeper->nextSave() != NextSave::goesAhead)
        return;
    keeper->save(pathTo(file()), {}, [this](const SaveEnd& end) {
        if (end.saved)
            spare.saved(end);
        showFilesLeft(end);
    });
}

void SongDesk::saveThen(const ThenIfSaved& then)
{
    saveWaits = false; // This one has the same changes.
    if (openSaveAs && keeper->file() == openSaveAs->before) {
        if (!keeper->isStillTrying(openSaveAs->trouble.save))
            return tellSaveAsFailed(then);
        saveWaits = true;
        return ask(questions::trouble(openSaveAs->trouble), {[then] { then(nullptr); },
                                                             [this, then, trouble = openSaveAs->trouble] {
                                                                 giveUp(trouble);
                                                                 then(nullptr);
                                                             }});
    }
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
            lookInto(file(), askNow);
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
    ++filesToLookInto;
    const auto once = [this, then, mustAnswer = std::make_shared<bool>(true)](bool isKnown) {
        if (!std::exchange(*mustAnswer, false))
            return;
        --filesToLookInto;
        then(isKnown);
        finishLook();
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
    if (liesIn(file(), forSongs.places().chosen)) // It is where the person wants it, whatever home folder that is in.
        return;
    background.run(spare.isElsewhere(keeper->file()), [this, song = file(), wasRecovered](std::optional<bool> isIt) {
        if (isIt.value_or(wasRecovered))
            workspace.say(questions::savedElsewhere(song, isSongsFolderBesideTheApp()));
    });
}

void SongDesk::saveAsThen(const ThenIfSaved& then, const juce::String& suggestedTitle)
{
    const auto cancel = [then] { then(nullptr); };
    warnAboutLostParts(
        [this, then, cancel, suggestedTitle] {
            const auto hasNewTitle = file() != juce::File{} && suggestedTitle.isNotEmpty();
            const auto newFile = hasNewTitle
                                     ? fileOf(besides(file(), fileNameFor(suggestedTitle.toStdString())))
                                     : file();
            const NameToSuggest name{.heading = "Save the song as",
                                     .folderSetting = songFolderSetting,
                                     .folder = forSongs,
                                     .title = title(),
                                     .ending = toText(songFile.ending),
                                     .besides = newFile};
            chooseName(name, [this, then, cancel, waitedBefore = saveWaits](const std::optional<Place>& chosen) {
                // A Save that came while the app looked is in the chosen file, too. After Cancel it still goes into the
                // song's own one, but it does not ask for a name again.
                const auto isDone = chosen || keeper->nextSave() == NextSave::asksForName;
                saveWaits = saveWaits && (waitedBefore || !isDone);
                if (chosen)
                    newFileWaits.reset();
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

// The song's own file can have been moved since somebody was asked. What was meant for it goes along.
SongDesk::Place SongDesk::placeNow(const Place& asked, bool isOwnFile) const
{
    auto now = asked;
    if (isOwnFile)
        now.file = file();
    return now;
}

void SongDesk::saveTo(const Place& place, const ThenIfSaved& then, bool isSaveAs)
{
    const auto isOwnFile = !isSaveAs || place.file == file();
    if (isChangingFile) // It could be the same file.
        return afterChangingFile.push_back([this, place, then, isSaveAs, isOwnFile] {
            saveTo(placeNow(place, isOwnFile), then, isSaveAs);
        });
    if (isSaveAs || keeper->nextSave() == NextSave::goesAhead)
        return writeTo(place, then, isSaveAs);
    // The question was about the file that it had then.
    settleFile([this, place, then](bool isKnown) {
        if (!isKnown)
            tellCouldNotReplace(then);
        else
            place.file == file() ? writeTo(place, then, false) : askAboutRecoveredReplace(then, false);
    });
}

void SongDesk::writeTo(const Place& place, const ThenIfSaved& then, bool isSaveAs)
{
    // When an ordinary Save fails after the person has moved on to New or Open, that asks about unsaved changes anyway.
    const auto isPartOfMore = isBusy;
    const auto wasRecovered = keeper->nextSave() == NextSave::asksToReplace;
    if (isSaveAs) {
        ++savesAsRunning;
        savingAs = place.file;
    }
    keeper->songChanged(songIn(place.file));
    keeper->save(pathTo(place.file), place.agreed,
                 [this, place, then, isPartOfMore, isSaveAs, wasRecovered,
                  song = editor.snapshot()](const SaveEnd& end) {
                     savesAsRunning -= isSaveAs ? 1 : 0;
                     tellKeeper(); // With the title of the file that it has now.
                     if (end.saved) {
                         openSaveAs.reset(); // Whatever becomes of it, this one is newer.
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
                     const auto isLeaving = isBusy && !isPartOfMore;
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
                     if (isSaveAs && end.finished)
                         saveWaits = false;
                     else if (isSaveAs && end.file != keeper->file())
                         openSaveAs = {.place = place,
                                       .trouble = {.kind = KeeperTrouble::Kind::saveNotFinished,
                                                   .error = end.error,
                                                   .save = end},
                                       .before = keeper->file()};
                     askAfterFailedSave(whenFailed(end, place, whenAnswered, isSaveAs));
                 });
}

SongDesk::FailedSave SongDesk::whenFailed(const SaveEnd& end, const Place& place, const ThenIfSaved& then,
                                          bool isSaveAs)
{
    const auto isOwnFile = place.file == file();
    return {.end = end,
            .place = place,
            .again = [this, then, isSaveAs, isOwnFile](const Place& now) {
                saveTo(placeNow(now, isOwnFile), then, isSaveAs);
            },
            .elsewhere = [this, then] { saveAsThen(then); },
            .cancel = [then] { then(nullptr); },
            .isOwnFile = isOwnFile};
}

void SongDesk::exportProjectFile()
{
    if (!isFreeOrSaysWhy())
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
                             .folder = forExports,
                             .title = title(),
                             .ending = toText(songFile.ending)};
    warnAboutLostParts([this, copy = Export{name, write, tell}] { startExport(copy); }, {});
}

void SongDesk::exportSound()
{
    if (!isFreeOrSaysWhy() || sound->isRunning())
        return;
    const auto song = songIn(file());
    if (const auto why = whyNoNotesToExport(*song))
        return ask(questions::nothingToExport(*why), {});
    const auto question = questions::exportSong({rememberedExportChoices(settings), sound->whyNoMp3()});
    ask(question, {[this, song, offer = question.exportOffer, offered = question.exportOffer->choices] {
            rememberExportChoices(offered, offer->choices, settings);
            if (offer->choices.format == ExportFormat::midi)
                exportMidi(song);
            else if (const auto why = whyNothingToExport(*song)) // For sound, the volumes count too.
                ask(questions::nothingToExport(*why), {});
            else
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
    const auto isMp3 = choices.format == ExportFormat::mp3;
    startExport({{.heading = isMp3 ? "Export MP3" : "Export WAV",
                  .folderSetting = exportFolderSetting,
                  .folder = forExports,
                  .title = nameForSound(),
                  .ending = isMp3 ? ".mp3" : ".wav"},
                 write,
                 tell});
}

void SongDesk::exportMidi(const SongState& song)
{
    const auto tracksInFile = std::make_shared<int>(0);
    const auto write = [this, song, tracksInFile](const Place& place, const ThenEnd& then) {
        const auto saveIt = [song, tracksInFile, place](FileSaver& saver) {
            const auto midi = makeMidiFile(*song);
            *tracksInFile = midi.tracksWithNotes;
            return saveBytes(saver, midi.bytes, place.file, place.agreed);
        };
        smallFiles.save(place.file, saveIt, then);
    };
    const auto tell = [this, song, tracksInFile](const juce::File& file) {
        ask(questions::midiExported(file, questions::leftOut(leftOutTracks(*song)), *tracksInFile),
            {{}, [this, file] { showInFolder(file); }});
    };
    // The tempo is in the name for programs that do not take it from the file.
    startExport({{.heading = "Export MIDI",
                  .folderSetting = exportFolderSetting,
                  .folder = forExports,
                  .title = nameForSound(),
                  .ending = " " + juce::String(song->tempo.value()) + " BPM.mid"},
                 write,
                 tell});
}

void SongDesk::savePicture(const juce::File& song, std::function<juce::Image()> draw)
{
    if (!isFreeOrSaysWhy() || song == juce::File{})
        return;
    const juce::String ending = ".png";
    const auto picture = song.withFileExtension(ending);
    const auto write = [this, draw = std::move(draw)](const Place& place, const ThenEnd& then) {
        const auto saveIt = [draw, place](FileSaver& saver) {
            return savePng(saver, draw(), place.file, place.agreed);
        };
        smallFiles.save(place.file, saveIt, then);
    };
    const auto tell = [this](const juce::File& file) {
        ask(questions::pictureSaved(file), {{}, [this, file] { showInFolder(file); }});
    };
    const NameToSuggest otherName{.heading = "Save picture",
                                  .folderSetting = {}, // The exports go on where they were.
                                  .folder = forExports,
                                  .title = song.getFileNameWithoutExtension(),
                                  .ending = ending,
                                  .besides = picture};
    ++exportsRunning;
    exportTo({picture, {}}, {otherName, write, tell}); // Without an agreement, it asks before it replaces a file.
}

juce::String SongDesk::nameForSound() const
{
    const auto hasName = file() != juce::File{} || toText(editor.song().name).trim().isNotEmpty();
    return hasName ? title() : juce::String{"New song"};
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
    if (isChangingFile) // It could be the same file.
        return afterChangingFile.push_back([this, place, copy] { exportTo(place, copy); });
    copy.write(place, [this, place, copy](const SaveEnd& end) {
        if (end.saved) {
            if (copy.name.folderSetting.isNotEmpty())
                lastFolders.remember(copy.name.folderSetting, place.file);
            copy.tellThatItIsThere(place.file);
            return exportEnded();
        }
        askAfterFailedSave({.end = end,
                            .place = place,
                            .again = [this, copy](const Place& now) { exportTo(now, copy); },
                            .elsewhere = [this, copy] { choosePlaceFor(copy); },
                            .cancel = [this] { exportEnded(); }});
    });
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
    lookInto(placeNow(failed.place, failed.isOwnFile).file, [this, failed, name, afterUnreadable](const Place& now) {
        if (placeNow(now, failed.isOwnFile).file != now.file) // The song was moved meanwhile.
            return askAboutNameIsTaken(failed, afterUnreadable);
        if (!now.agreed && now.isThere)
            return ask(questions::couldNotReplace(name),
                       {[this, failed] { askAboutNameIsTaken(failed, true); }, failed.elsewhere, failed.cancel});
        if (afterUnreadable && !now.agreed) // The file is gone, so the save or export goes on.
            return failed.again(now);
        askAboutReplacing(now, [again = failed.again, now] { again(now); }, failed.elsewhere, failed.cancel);
    });
}

void SongDesk::askAfterFailedSave(const FailedSave& failed)
{
    const auto name = failed.place.file.getFileName();
    switch (failed.end.trouble) {
    case SaveTrouble::nameIsTaken:
        if (!failed.place.triedVersions.empty() && isFree())
            return saveNextVersion(failed.place.triedVersions);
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

void SongDesk::lookForChosenFolders()
{
    const auto all = chosenFolders();
    const auto left = std::make_shared<std::size_t>(all.size());
    for (auto* folder : all)
        folder->look([this, left] {
            if (--*left == 0)
                tellWhichAreGone();
        });
}

void SongDesk::lookForSongsFolder()
{
    if (forSongs.places().isGone)
        forSongs.lookBeforeUse([] {});
}

void SongDesk::tellWhichAreGone()
{
    std::vector<questions::GoneFolder> gone;
    for (const auto* folder : chosenFolders())
        if (const auto& places = folder->places(); places.isGone)
            gone.push_back({folder->files, places.chosen, places.usual});
    if (!gone.empty())
        ask(questions::foldersAreGone(gone), {[this] { lookForChosenFolders(); }});
}

void SongDesk::chooseFolder(ChosenFolder& folder)
{
    if (isFreeOrSaysWhy())
        openFolderWindow(folder);
}

void SongDesk::lookBeforeUse(ChosenFolder& folder, const Then& then)
{
    waitsForFolder = true;
    folder.lookBeforeUse([this, then] {
        folderHasAnswered();
        then();
    });
}

void SongDesk::tellItWaitsForFolder()
{
    waitMessage = saveWaits || newFileWaits ? "Waiting for the chosen folder. Save goes on after that."
                                            : "Waiting for the chosen folder.";
    workspace.say(waitMessage);
}

void SongDesk::folderHasAnswered()
{
    waitsForFolder = false;
    if (waitMessage.isNotEmpty())
        workspace.takeBack(std::exchange(waitMessage, {}));
}

void SongDesk::openFolderWindow(ChosenFolder& folder)
{
    isChoosingFile = true;
    lookBeforeUse(folder, [this, &folder] {
        // The usual folder is not made only for this window. Nobody may ever need it.
        background.run(
            [places = folder.places()] {
                return folderToStartIn({places.inUse(), places.usual.getParentDirectory()}, places.usual);
            },
            [this, &folder](const juce::File& startsIn) {
                windows->chooseFolder("Choose a folder", startsIn,
                                      [this, &folder](const std::optional<juce::File>& chosen) {
                                          chosen ? tryFolder(folder, *chosen) : windowHasClosed();
                                      });
            });
    });
}

void SongDesk::tryFolder(ChosenFolder& folder, const juce::File& chosen)
{
    waitsForFolder = true;
    folder.choose(chosen, [this, &folder, chosen](const juce::String& whyNot) {
        folderHasAnswered();
        if (whyNot.isNotEmpty())
            ask(questions::folderNotUsed(chosen, whyNot), {[this, &folder] { openFolderWindow(folder); }});
        windowHasClosed();
    });
}

void SongDesk::windowHasClosed()
{
    isChoosingFile = false;
    openWaiting();
    saveAtLast();
}

void SongDesk::chooseName(const NameToSuggest& name, std::function<void(const std::optional<Place>&)> then)
{
    isChoosingFile = true;
    lookBeforeUse(name.folder, [this, name, then = std::move(then)] { openNameWindow(name, then); });
}

void SongDesk::openNameWindow(const NameToSuggest& name, std::function<void(const std::optional<Place>&)> then)
{
    const auto fromTitle = toText(fileNameFor(name.title.toStdString())) + name.ending;
    // The last folder must not undo a choice, so it only counts inside the chosen one.
    const auto places = name.folder.places();
    const auto hasChoice = places.chosen != juce::File{};
    auto last = lastFolders.find(name.folderSetting);
    if (hasChoice)
        last = [inside = lastFolders.findInside(places.inUse(), name.folderSetting)] { return inside; };
    background.run(
        [this, name, fromTitle, places, hasChoice, last, chosenForSongs = forSongs.places().chosen] {
            const auto staysThere = name.besides == juce::File{} || liesIn(name.besides, chosenForSongs);
            const auto besides = staysThere ? name.besides : lastFolders.besides(name.besides);
            if (takesNewFiles(disk, besides.getParentDirectory()))
                return freeNameLike(besides);
            const auto ifUsable = [this](const juce::File& folder) {
                return takesNewFiles(disk, folder) ? folder : juce::File{};
            };
            const auto usual = lastFolders.forNewFiles(places.usual);
            const auto folder = hasChoice ? folderToStartIn({ifUsable(last()), places.inUse()}, usual)
                                          : folderToStartIn({ifUsable(lastFolders.forNewFiles(last()))}, usual);
            return freeNameLike(folder.getChildFile(besides == juce::File{} ? fromTitle : besides.getFileName()));
        },
        [this, name, then = std::move(then)](const juce::File& suggestion) {
            windows->chooseWhereToSave(
                name.heading, suggestion, [this, name, then](const std::optional<FileToWrite>& chosen) {
                    isChoosingFile = false;
                    if (chosen && chosen->mayReplace)
                        lookInto(chosen->file, [this, name, then](const Place& place) {
                            chooseWithPlace(name, then, place);
                        });
                    else
                        then(chosen ? std::optional{Place{chosen->file, {}}} : std::nullopt);
                    openWaiting();
                    saveAtLast();
                });
        });
}

void SongDesk::chooseWithPlace(const NameToSuggest& name, std::function<void(const std::optional<Place>&)> then,
                               const Place& place, bool afterUnreadable)
{
    if (!place.agreed && place.isThere)
        return ask(questions::couldNotReplace(place.file.getFileName()),
                   {[this, name, then, file = place.file] {
                        lookInto(file, [this, name, then](const Place& now) {
                            chooseWithPlace(name, then, now, true);
                        });
                    },
                    [this, name, then] { chooseName(name, then); },
                    [then] { then(std::nullopt); }});
    if (afterUnreadable && place.agreed)
        return askAboutReplacing(place, [then, place] { then(place); }, [this, name, then] { chooseName(name, then); },
                                 [then] { then(std::nullopt); });
    then(place);
}

void SongDesk::lookInto(const juce::File& file, std::function<void(const Place&)> then)
{
    struct Looked {
        Agreed agreed;
        bool isThere;
    };
    ++filesToLookInto;
    background.run(
        [path = pathTo(file)] {
            const auto found = realDisk().look(path);
            return Looked{contentNow(realDisk(), path), found == Found::file};
        },
        [this, file, then = std::move(then)](const Looked& found) {
            --filesToLookInto;
            then({file, found.agreed, found.isThere});
            finishLook();
        });
}

void SongDesk::finishLook()
{
    if (filesToLookInto == 0 && afterLookInto)
        std::exchange(afterLookInto, nullptr)();
    openWaiting();
    saveAtLast();
}

// Deleting

void SongDesk::deleteSong(const juce::File& song)
{
    const auto name = song.getFileName();
    askToDelete({song}, [name](bool hasCopy) { return questions::deleteSong(name, hasCopy); },
                [this, name](const SeveralFilesEnd& end) {
                    if (end.isWhole())
                        return;
                    const auto why = (end.inTheWay ? *end.inTheWay : end.stayed.front()).why.reason;
                    if (why == DiskResult::unreachable)
                        return ask(questions::notDeletedWithoutFolder(name), {});
                    const auto isThere = why != DiskResult::missing;
                    ask(isThere && why != DiskResult::notOurs ? questions::couldNotDelete(name)
                                                              : questions::changedSinceAsked(name, isThere),
                        {});
                });
}

void SongDesk::deleteVersions(const juce::String& title, const std::vector<juce::File>& versions)
{
    if (versions.size() == 1)
        return deleteSong(versions.front());
    juce::StringArray names;
    for (const auto& version : versions)
        names.add(version.getFileName());
    askToDelete(versions,
                [title, names](bool hasCopy) { return questions::deleteVersions(title, names, hasCopy); },
                [this, title](const SeveralFilesEnd& end) {
                    if (end.inTheWay)
                        ask(questions::notDeletedWithoutFolder(title), {});
                });
}

void SongDesk::askToDelete(const std::vector<juce::File>& songs, std::function<Question(bool)> question,
                           const ThenChanged& then)
{
    if (!isFreeOrSaysWhy() || songs.empty())
        return;
    struct Looked {
        std::map<std::filesystem::path, FileThen> songs;
        bool hasCopy = false;
    };
    std::vector<FileStep> steps;
    for (const auto& song : songs)
        steps.push_back({pathTo(song)});
    ++filesToLookInto;
    background.run(
        [steps, homes = spare.homesFor(songs.front()), keepsCopies = spare.keepsCopies(),
         copies = pathTo(folders.spareSongs)] {
            auto& disk = realDisk();
            Looked looked;
            for (const auto& step : steps) {
                const auto now = fileNow(disk, homes(), step.file);
                if (keepsCopies && now.content && !now.homeFolder.empty() && !looked.hasCopy)
                    looked.hasCopy = SpareCopies::hasCopyOf(disk, copies, now.homeFolder, step.file, *now.content);
                looked.songs[step.file] = now;
            }
            return looked;
        },
        [this, steps, question = std::move(question), then](const Looked& found) {
            --filesToLookInto;
            const FileWork work{.steps = steps,
                                .doStep = [this, asked = found.songs](
                                              const auto& step,
                                              const auto& tried) { deleteAsAsked(step, asked.at(step.file), tried); },
                                .where = questions::inRecycleBin(),
                                .then = then};
            ask(question(found.hasCopy), {[this, work] { changeFiles(work); }, {}});
            finishLook();
        });
}

void SongDesk::deleteAsAsked(const FileStep& step, const FileThen& then, const SeveralFilesParts::Tried& tried)
{
    struct Deleted {
        IsItStillThere found;
        bool isGone;
        Found there;
    };
    background.run(
        [path = step.file, open = keeper->file(), then, recovery = pathTo(folders.recovery),
         wait = waitUntilFree, move = moveToRecycleBin] {
            auto& disk = realDisk();
            wait(fileOf(path)); // First, because whoever holds the file can also change it.
            const auto found = isItStillThere(disk, path, then);
            if (leadsToOpenSong(disk, path, open) != LeadsToOpenSong::no) // Then nothing is noted about it either.
                return Deleted{IsItStillThere::nobodyKnows, false, disk.look(path)};
            const auto isIt = found == IsItStillThere::yes || found == IsItStillThere::gone;
            const auto notes = isIt && then.content ? RunFolder::notesOfAll(disk, recovery) : std::nullopt;
            if (notes)
                noteThatItIsSaved(disk, *notes, path, *then.content);
            const auto isGone = found == IsItStillThere::gone || (found == IsItStillThere::yes && move(fileOf(path)));
            if (notes && isGone && isFileDeleted(disk, path))
                noteThatItMayGo(disk, *notes, path, *then.content);
            return Deleted{found, isGone, disk.look(path)};
        },
        [this, path = step.file, then, tried](const Deleted& end) {
            if (end.isGone) {
                spare.deleted({path, then.content, then.home});
                return keeper->fileWasDeleted(path, [tried] { tried({}); });
            }
            tried(whyNotDeleted(end.found, end.there));
        });
}

// Moving

void SongDesk::moveSongs(const std::vector<juce::File>& songs, const juce::File& folder, ThenChanged then)
{
    std::vector<FileStep> steps;
    for (const auto& song : songs)
        steps.push_back({pathTo(song), pathTo(folder) / pathTo(song).filename()});
    if (steps.empty() || !isFree())
        return then({.inTheWay = FileThatStays{steps.empty() ? FileStep{} : steps.front(), isBusyNow}});
    isMovingSong = true;
    changeFiles({.steps = steps,
                 .doStep = [this](const FileStep& step, const auto& tried) { moveFile(step, tried); },
                 .where = "in " + folder.getFileName(),
                 .then = std::move(then)});
}

void SongDesk::moveFile(const FileStep& step, const SeveralFilesParts::Tried& tried)
{
    keeper->moveFile(step.file, step.newFile, [this, tried](const RenameEnd& end) {
        if (end.renamed) {
            spare.renamed(end);
            if (keeper->file() == end.file)
                noteSaved(file());
        }
        tried(problemOf(end));
    });
}

// Several files

// No save runs from the first file to the last one, and nothing else begins.
void SongDesk::changeFiles(const FileWork& work, const std::vector<FileStep>& doneBefore)
{
    isChangingFile = true;
    keeper->whenNoSaveRuns([this, work, doneBefore] {
        const auto isWaiting = [this](const FileStep& step) { return openSaveAs && openSaveAs->before == step.file; };
        const auto waiting = std::ranges::find_if(work.steps, isWaiting);
        if (waiting != work.steps.end()) // Another place would look as if that Save as had worked.
            return filesChanged(work, {.inTheWay = FileThatStays{*waiting, isBusyNow}});
        changeSeveral(work.steps,
                      {.onOtherThread = [this](auto look, auto seen) { background.run(look, seen); },
                       .doStep = work.doStep,
                       .disk = realDisk()},
                      [this, work, doneBefore](SeveralFilesEnd end) {
                          if (end.inTheWay && !doneBefore.empty())
                              end = allStay(work.steps, *std::exchange(end.inTheWay, std::nullopt));
                          end.done.insert(end.done.begin(), doneBefore.begin(), doneBefore.end());
                          filesChanged(work, end);
                      });
    });
}

void SongDesk::filesChanged(const FileWork& work, SeveralFilesEnd end)
{
    filesMayHaveChanged();
    const auto all = end.done.size() + end.stayed.size();
    if (end.stayed.empty() || all < 2) { // About a single one, everybody has words of their own.
        work.then(end);
        return finishChangingFile();
    }
    auto rest = work;
    rest.steps = end.left();
    // What has changed since the question needs a new one.
    std::erase_if(rest.steps, [&](const FileStep& step) {
        return std::ranges::any_of(end.stayed, [&](const FileThatStays& file) {
            return file.step == step && file.why.reason == DiskResult::notOurs;
        });
    });
    const auto accept = [then = work.then, end] { then(end); };
    const auto tryAgain = [this, rest, done = end.done] {
        isMovingSong = !rest.steps.front().newFile.empty();
        changeFiles(rest, done);
    };
    if (rest.steps.empty())
        ask(questions::versionsStayed(end, work.where, false), {accept});
    else
        ask(questions::versionsStayed(end, work.where, true), {tryAgain, accept});
    finishChangingFile();
}

void SongDesk::finishChangingFile()
{
    isChangingFile = isMovingSong = false;
    changed();
    for (const auto& next : std::exchange(afterChangingFile, {}))
        next();
    openWaiting();
    if (saveWaits)
        keeper->whenNoSaveRuns([this] { saveAtLast(); });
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
