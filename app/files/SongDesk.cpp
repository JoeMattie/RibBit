#include "SongDesk.h"
#include "HomeNews.h"
#include "NewProject.h"
#include "Paths.h"
#include "SongTemplate.h"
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
    return folder != juce::File{} && folder.isDirectory() && disk.canSaveSafely(pathTo(folder));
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

Question alsoSaying(const juce::String& text, Question question)
{
    if (text.isNotEmpty())
        question.text = text + "\n" + question.text;
    return question;
}

juce::String whyTheyStay(const std::vector<FileThatStays>& files)
{
    juce::StringArray lines;
    for (const auto& [step, problem] : files)
        lines.add(questions::quoted(fileOf(step.file).getFileName()) + " stays. " + toText(problem.error.message));
    return lines.joinIntoString("\n");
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
      makeKeeperForB(std::move(files.makeKeeperForB)),
      browsed(std::move(files.browsed)),
      disk(files.disk),
      shipDefaultTemplate(files.shipDefaultTemplate),
      savedPlaces(realDisk(), folders),
      forSongs("songs", appSettings, "files.chosenSongFolder", folders.home, lastFolders.forNewFiles(folders.songs),
               browsed),
      forExports("exports", appSettings, "files.chosenExportFolder", folders.home,
                 lastFolders.forNewFiles(folders.exports), browsed),
      forSounds("sounds", appSettings, "files.chosenSoundFolder", folders.home, lastFolders.forNewFiles(folders.sounds),
                browsed),
      forPresets("presets", appSettings, "files.chosenPresetFolder", folders.home,
                 lastFolders.forNewFiles(folders.effects), browsed),
      spare(folders, files.disk),
      smallFiles(folders.saves, files.disk,
                 [this](Question question, std::vector<Then> then) { ask(std::move(question), std::move(then)); }),
      windows(std::move(files.windows)),
      sound(std::move(files.sound)),
      songA{.keeper = std::move(files.keeper)}
{
    if (shipDefaultTemplate)
        initDefaultTemplateSetting(settings, folders);
    listenTo(songA);
    waitForSong.changed = [this] { driveTakesLong(); };
    // Or the next new file would go where the last one went.
    forSongs.onChoice = [this] { lastFolders.forget(songFolderSetting); };
    forExports.onChoice = [this] { lastFolders.forget(exportFolderSetting); };
    for (auto* folder : {&forSounds, &forPresets})
        folder->onLook = [this, folder] { tellWhereNewOnesGo(*folder); };
    forSounds.whyNotInUsual = "It is in the usual folder, so it is a folder of your list of sounds already.";
    forPresets.whyNotInUsual = "It is in the usual folder, which your lists of presets show already.";
    forSounds.otherList = &forPresets;
    forPresets.otherList = &forSounds;
    for (auto* folder : chosenFolders())
        folder->takesLong = [this] {
            if (waitsForFolder)
                tellItWaitsForFolder();
        };
    sound->ask = [this](Question question, std::vector<Then> then) { ask(std::move(question), std::move(then)); };
    spare.ask = sound->ask;
    spare.say = [this](const juce::String& news) { workspace.say(news); };
    spare.songsHaveCome = [this] {
        filesMayHaveChanged();
        for (auto* own : allSongs())
            findFile(*own);
    };
    spare.otherFilesHaveCome = [this] { std::ranges::for_each(otherFiles, &OtherFiles::lookForNew); };
    songA.keeper->songOpened(editor.snapshot(), {}); // The new song that the app starts with.
    workspace.addListener(this);
}

SongDesk::~SongDesk()
{
    workspace.removeListener(this);
}

juce::File SongDesk::OpenSong::file() const
{
    return fileOf(keeper->file());
}

std::vector<std::filesystem::path> SongDesk::OpenSong::ownFiles() const
{
    std::vector<std::filesystem::path> all;
    if (!keeper->file().empty())
        all.push_back(keeper->file());
    if (openSaveAs)
        all.push_back(openSaveAs->trouble.save.file); // The keeper has followed its links.
    if (savesAsRunning > 0)
        all.push_back(savingAs.real.empty() ? pathTo(savingAs.file) : savingAs.real);
    return all;
}

OpenElsewhere SongDesk::OpenSong::files(WhichSong itsPlace) const
{
    OpenElsewhere all{.place = itsPlace, .files = ownFiles()};
    if (!opening.real.empty())
        all.files.push_back(opening.real);
    else if (opening.file != juce::File{})
        all.unanswered.push_back(pathTo(opening.file));
    if (savesAsRunning > 0 && savingAs.real.empty())
        all.unanswered.push_back(pathTo(savingAs.file));
    return all;
}

juce::File SongDesk::NewFile::file() const
{
    return fileOf(folder / pathOf(title.toStdString() + std::string{songFile.ending}));
}

void SongDesk::OpenSong::leaveSaveToSaveAs()
{
    saveWaits = saveWaits && isSavingAs();
}

void SongDesk::listenTo(OpenSong& own)
{
    own.keeper->asWritten = [this](const SongState& song) { return asWritten ? asWritten(song) : song; };
    own.keeper->onChange = [this, &own] {
        changed();
        if (own.openSaveAs || own.toldFile != own.file()) // This can come in the middle of a call.
            own.keeper->whenNoSaveRuns([this, &own] { saveAtLast(own); });
    };
    own.keeper->onTrouble = [this, &own](const KeeperTrouble& trouble) {
        if (trouble.kind == KeeperTrouble::Kind::filesLeft)
            return showFilesLeft(own, trouble.save);
        if (own.openSaveAs && own.openSaveAs->trouble.save.note == trouble.save.note)
            own.openSaveAs->trouble = trouble; // Now it has the number for giving up.
        askAbout(own, questions::trouble(trouble), {{}, [this, &own, trouble] { giveUp(own, trouble); }});
    };
}

void SongDesk::finishBeforeClosing(OtherFiles& files)
{
    otherFiles.push_back(&files);
    files.fileWasSaved = [this](const SaveEnd& end) { spare.saved(end); };
    files.fileIsGone = [this](const DeletedFile& file) { spare.deleted(file); };
    files.fileWasRenamed = [this](const RenameEnd& end) { spare.renamed(end); };
}

void SongDesk::finishInChosen(OtherFiles& files, ChosenFolder& folder)
{
    finishBeforeClosing(files);
    inChosen.emplace(&folder, &files);
    files.chosenFolderIsGone = [this, &folder] {
        folder.look([this, &folder] {
            if (folder.places().isGone)
                tellWhichAreGone();
        });
    };
    files.lookBeforeNewFile = [this, &folder](std::function<void()> then) {
        const auto wasGone = folder.places().isGone;
        folder.lookBeforeUse([this, &folder, wasGone, then = std::move(then)] {
            if (!wasGone && folder.places().isGone)
                tellWhichAreGone();
            then();
        });
    };
}

void SongDesk::tellWhereNewOnesGo(const ChosenFolder& folder)
{
    const auto& places = folder.places();
    const auto [first, last] = inChosen.equal_range(&folder);
    for (auto next = first; next != last; ++next)
        next->second->newFilesGoTo(places.isGone ? juce::File{} : places.chosen);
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
    startWith(songA);
    isStarting = true;
    lookingForLeftCopies = true;
    songA.keeper->findLeftCopies([this, initial = editor.snapshot()](std::vector<LeftCopy> copies) {
        lookingForLeftCopies = false;
        leftCopies = std::move(copies);
        // For each place the newest one first, because only one song can come back there at this start.
        std::ranges::stable_sort(leftCopies, {},
                                 [](const LeftCopy& copy) { return std::pair{copy.openAs, -copy.secondsSince1970}; });
        const auto file = shipDefaultTemplate ? defaultTemplate() : activeDefaultTemplate();
        if (file == juce::File{})
            return finish();
        readTemplate(file, [this, initial](Song song) {
            // The window is already usable. A take can have keys waiting for a chord before the first edit.
            if (editor.snapshot() == initial && !waitingToOpen && !songA.keeper->hasUnsavedChanges() &&
                !workspace.isRecording() && !workspace.hasOpenTake()) {
                isPuttingSong = true;
                const auto opened = workspace.openSong(std::move(song), 0);
                isPuttingSong = false;
                if (opened)
                    songA.keeper->songOpened(editor.snapshot(), {});
                modeChanged();
            }
            finish();
        });
    });
}

void SongDesk::songChanged()
{
    if (!isPuttingSong)
        tellKeeper(*inView);
}

// Undo can bring an older title back, and nobody has to see that.
SongState SongDesk::songIn(const OpenSong& own, const juce::File& song) const
{
    const auto now = snapshotOf(own);
    const auto name = titleIn(song).substring(0, longestSongName).toStdString();
    if (song == juce::File{} || now->name == name)
        return now;
    auto named = *now;
    named.name = name;
    return std::make_shared<const Song>(std::move(named));
}

void SongDesk::tellKeeper(OpenSong& own)
{
    own.toldFile = own.file();
    own.keeper->songChanged(songIn(own, own.toldFile));
}

juce::String SongDesk::title() const
{
    return titleOf(*inView);
}

juce::String SongDesk::titleOf(const OpenSong& own) const
{
    if (own.file() != juce::File{})
        return titleIn(own.file());
    const auto name = toText(snapshotOf(own)->name).trim();
    return name.isEmpty() ? juce::String{"Untitled song"} : name;
}

juce::String SongDesk::titleWithPlace(const OpenSong& own) const
{
    return isBOpen ? titleOf(own) + " (" + questions::letterOf(placeOf(own)) + ")" : titleOf(own);
}

juce::File SongDesk::file() const
{
    return inView->file();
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

// Two songs

bool SongDesk::isOpen(WhichSong song) const
{
    return song == WhichSong::a || isBOpen;
}

bool SongDesk::hasOpen(Identity song) const
{
    return editor.song().identity.value == song || (isBOpen && aside->snapshot()->identity.value == song);
}

bool SongDesk::hasUnsavedChanges(WhichSong song) const
{
    return isOpen(song) && (song == WhichSong::a ? songA : *songB).keeper->hasUnsavedChanges();
}

std::optional<WhichSong> SongDesk::songPlaying() const
{
    if (workspace.isPlayingInBackground())
        return inView == &songA ? WhichSong::b : WhichSong::a;
    return workspace.isPlaying() ? std::optional{songInView()} : std::nullopt;
}

void SongDesk::modeChanged()
{
    if (isPuttingSong) // The Workspace has got the other song already, and this has not.
        return;
    const auto playing = songPlaying();
    if (std::exchange(toldPlaying, playing) != playing)
        changed();
}

SongState SongDesk::snapshotOf(const OpenSong& own) const
{
    return &own == inView ? editor.snapshot() : aside->snapshot();
}

OpenElsewhere SongDesk::otherSong() const
{
    const auto other = elsewhere(*inView);
    if (other.isEmpty())
        return other;
    return {.place = other.place, .files = (other.place == WhichSong::a ? songA : *songB).ownFiles()};
}

OpenElsewhere SongDesk::elsewhere(const OpenSong& own) const
{
    if (&own != &songA) // Song A is always open.
        return songA.files(WhichSong::a);
    return isBOpen ? songB->files(WhichSong::b) : OpenElsewhere{.place = WhichSong::b, .files = {}};
}

SongDesk::OpenSong& SongDesk::songAt(PressedIn place)
{
    const auto wanted = place.value_or(songInView());
    if (wanted == WhichSong::a)
        return songA;
    if (!isBOpen)
        makeSongB();
    return *songB;
}

std::vector<SongDesk::OpenSong*> SongDesk::allSongs()
{
    return songB == nullptr ? std::vector{&songA} : std::vector{&songA, songB.get()};
}

void SongDesk::show(WhichSong song)
{
    if (song == songInView() || waitingToShow != song)
        waitingToShow.reset(); // This choice is newer.
    if (song == songInView() || !isFreeOrSaysWhy() || inView->savesAsRunning > 0)
        return;
    if (!isBOpen) {
        makeSongB();
        const auto templateFile = activeDefaultTemplate();
        if (templateFile != juce::File{}) {
            // Prepare Y before the switch. Opening it in view would reset the shared selection and copy position.
            startWith(*songB);
            return readTemplate(templateFile, [this](Song song) {
                const auto opened = workspace.openAside(*aside, std::move(song), 0);
                if (!opened)
                    return ask(questions::couldNotOpen("New song", opened.error(), titleWithPlace(*songB)),
                               {[this] { finish(); }});
                songB->keeper->songOpened(aside->snapshot(), {});
                changeSongs();
                finish();
            });
        }
    }
    waitingToShow.reset();
    changeSongs();
    closeUntouchedB();
}

void SongDesk::changeSongs()
{
    auto& left = *inView;
    isPuttingSong = true; // Nobody is to hear of one song as if it were the other.
    workspace.swapSong(*aside);
    isPuttingSong = false;
    inView = &left == &songA ? songB.get() : &songA;
    tellKeeper(left); // What a hand had begun has ended in it.
    ++openedSongs;
    modeChanged();
    changed();
}

void SongDesk::showWhenFree(WhichSong song)
{
    waitingToShow = song;
    if (inView->savesAsRunning > 0)
        inView->keeper->whenNoSaveRuns([this] { doWhatWaits(); });
    doWhatWaits();
    if (waitingToShow && questions.empty())
        workspace.say("RibBit is busy with a file. " + questions::letterOf(song) + " comes into view after that.");
}

void SongDesk::makeSongB()
{
    aside = std::make_unique<SongAside>(makeNewProject(), 0);
    if (songB == nullptr) {
        songB = std::make_unique<OpenSong>();
        songB->keeper = makeKeeperForB();
        listenTo(*songB);
    }
    isBOpen = true;
    songB->keeper->songOpened(aside->snapshot(), {});
}

// As if nobody had ever shown it. So it is a new song again next time.
void SongDesk::closeUntouchedB()
{
    const auto isUntouched = isBOpen && inView == &songA && !songB->isNewFromFile &&
                             songB->files(WhichSong::b).isEmpty() && !songB->newFileWaits &&
                             !songB->keeper->hasUnsavedChanges() && !aside->hasHistory();
    if (!isUntouched || workspace.isPlayingInBackground())
        return;
    isBOpen = false;
    songB->saveWaits = false; // There is nothing to save, and nobody should be asked for its name.
}

void SongDesk::whenNoSaveRuns(const Then& then)
{
    songA.keeper->whenNoSaveRuns([this, then] { songB == nullptr ? then() : songB->keeper->whenNoSaveRuns(then); });
}

void SongDesk::openUnlessOther(OpenSong& own, const juce::File& song, const Then& open)
{
    if (!isBOpen)
        return open();
    struct Look {
        std::filesystem::path real;
        LeadsToOpenSong isOther = LeadsToOpenSong::nobodyKnows;
    };
    const auto other = elsewhere(own);
    waitForDrive(song.getFileName());
    lookToOpen.ask([&givenDisk = disk, path = pathTo(song),
                    other] { return Look{givenDisk.resolved(path), other.hasOnceAnswered(givenDisk, path)}; },
                   [this, &own, song, open, place = other.place](const Look& found) {
                       driveHasAnswered();
                       own.opening.real = found.real;
                       if (found.isOther == LeadsToOpenSong::no)
                           return open();
                       const auto isCertain = found.isOther == LeadsToOpenSong::yes;
                       auto question = questions::alreadyOpen(song.getFileName(), place, isCertain);
                       if (place == songInView()) // It shows already.
                           question.answers.pop_back();
                       ask(std::move(question), {{}, [this, place] { showWhenFree(place); }});
                       finish();
                   });
}

void SongDesk::unlessOther(const OpenSong& own, const juce::File& file, const Then& goAhead, const ThenEnd& refuse)
{
    const auto other = elsewhere(own);
    if (other.isEmpty())
        return goAhead();
    ++filesToLookInto;
    background.run([this, path = pathTo(file), other] { return other.has(disk, path); },
                   [this, name = file.getFileName(), place = other.place, goAhead, refuse](LeadsToOpenSong isOther) {
                       --filesToLookInto;
                       if (isOther == LeadsToOpenSong::no) {
                           goAhead();
                       } else {
                           const auto why =
                               questions::isOpenIn(questions::quoted(name), place, isOther == LeadsToOpenSong::yes);
                           SaveEnd end;
                           end.trouble = SaveTrouble::other;
                           end.error = {ErrorKind::refused, (why + " Choose another name.").toStdString()};
                           refuse(end);
                       }
                       finishLook();
                   });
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
    else if (!isFree() && !isChoosingFile && questions.empty())
        tellWhatItWaitsFor();
    return isFree();
}

void SongDesk::tellWhatItWaitsFor()
{
    isHeldUp = nameAwaited.isNotEmpty();
    if (isHeldUp && (isBOpen || readingTemplate) && waitForSong.text().isNotEmpty()) {
        ask(questions::driveDoesNotAnswer(nameAwaited, placeOf(*busyWith)),
            {[this] { waitForDrive(nameAwaited); }, [this] { openNothing(); }});
        askedToWait = questionsAsked;
        return;
    }
    const auto saveWaits =
        std::ranges::any_of(allSongs(), [](const OpenSong* own) { return own->saveWaits || own->newFileWaits; });
    waitMessage = whatItWaitsFor() + (saveWaits ? " Save goes on after that." : "");
    workspace.say(waitMessage);
}

juce::String SongDesk::whatItWaitsFor()
{
    if (nameAwaited.isNotEmpty()) {
        const auto place = isBOpen ? " in " + questions::letterOf(placeOf(*busyWith)) : juce::String{};
        const auto noAnswer = waitForSong.text().isNotEmpty() ? " Its drive does not answer." : "";
        return "Waiting for " + questions::quoted(nameAwaited) + place + "." + noAnswer;
    }
    for (const auto* own : allSongs())
        if (isBeingLeft(*own) && own->keeper->isSaving())
            return "Waiting until " + questions::quoted(titleWithPlace(*own)) + " is saved.";
    return lookingForLeftCopies ? "RibBit is looking for unsaved songs." : "RibBit is busy with a file.";
}

void SongDesk::waitForDrive(const juce::String& fileName)
{
    nameAwaited = fileName;
    isHeldUp = false;
    askedToWait = 0;
    waitForSong.begin(browsed, true);
}

void SongDesk::driveHasAnswered()
{
    readingTemplate = false;
    nameAwaited.clear();
    waitForSong.end();
    const auto isAboutIt = [this](const Asked& asked) { return asked.number == askedToWait; };
    if (askedToWait > 0 && std::erase_if(questions, isAboutIt) > 0)
        changed();
    askedToWait = 0;
}

void SongDesk::driveTakesLong()
{
    if ((isHeldUp || readingTemplate) && questions.empty())
        tellWhatItWaitsFor();
}

// The song before it is as it was, because it is only given up once the new one has been read.
void SongDesk::openNothing()
{
    lookToOpen.forget();
    ++songsRead; // An answer that still comes is too late.
    driveHasAnswered();
    finish();
}

void SongDesk::startWith(OpenSong& own)
{
    isBusy = true;
    busyWith = &own;
}

void SongDesk::finish()
{
    isClosing = false;
    for (auto* own : allSongs())
        own->opening = {};
    closeUntouchedB(); // Such as after a song that did not come back in there.
    isBusy = !leftCopies.empty();
    if (isBusy)
        askAboutNextCopy();
    else if (std::exchange(isStarting, false))
        spare.lookForSongsElsewhere();
    changed();
    doWhatWaits();
    saveAtLast();
}

void SongDesk::doWhatWaits()
{
    if (isFree()) {
        closeUntouchedB(); // It opens again for something that was pressed there, and that can have led to nothing.
        if (waitMessage.isNotEmpty())
            workspace.takeBack(std::exchange(waitMessage, {}));
    }
    if (waitingToShow && canChangeSongs())
        show(*std::exchange(waitingToShow, std::nullopt));
    if (!waitingToOpen || !isFree())
        return;
    const auto next = *std::exchange(waitingToOpen, std::nullopt);
    open(next.file, next.place);
}

void SongDesk::ask(Question question, std::vector<Then> then)
{
    then.resize(question.answers.size());
    questions.push_back({std::move(question), std::move(then), ++questionsAsked});
    changed();
}

void SongDesk::askAbout(const OpenSong& own, Question question, std::vector<Then> then)
{
    ask(isBOpen ? questions::about(titleWithPlace(own), std::move(question)) : std::move(question), std::move(then));
}

void SongDesk::answer(int index, int number)
{
    if (questions.empty() || questions.front().number != number)
        return;
    const auto asked = std::move(questions.front());
    questions.pop_front();
    changed();
    if (const auto& then = asked.then.at(static_cast<size_t>(index)))
        then();
    if (questions.empty() && afterAllAnswers)
        std::exchange(afterAllAnswers, nullptr)();
    doWhatWaits();
    saveAtLast();
}

// Another song

juce::File SongDesk::defaultTemplate() const
{
    return configuredDefaultTemplate(settings, folders);
}

juce::File SongDesk::activeDefaultTemplate() const
{
    return savedDefaultTemplate(settings, folders);
}

void SongDesk::setDefaultTemplate(const juce::File& song)
{
    if (song == juce::File{})
        return;
    setDefaultTemplateSetting(settings, folders, song);
    changed();
}

void SongDesk::newSong()
{
    if (!isFreeOrSaysWhy())
        return;
    startNewSong(*inView, activeDefaultTemplate());
}

void SongDesk::startNewSong(OpenSong& own, const juce::File& templateFile)
{
    startWith(own);
    replaceSong(own,
                {.name = "New song",
                 .read =
                     [this, templateFile](const GiveSong& give) {
                         if (templateFile == juce::File{})
                             return give(ReadSong{makeNewProject(), {}, {}});
                         readTemplate(templateFile, [give](Song song) { give(ReadSong{std::move(song), {}, {}}); });
                     },
                 .couldNotRead =
                     [this, &own](const Error& error) {
                         return questions::couldNotOpen("New song", error,
                                                        isBOpen ? titleWithPlace(own) : juce::String{});
                     },
                 .selectedRow = 0, // So NEW puts a pattern to the right of the first one.
                 .comesIntoView = true});
}

void SongDesk::readTemplate(const juce::File& file, std::function<void(Song)> then)
{
    readingTemplate = true;
    waitForDrive(file.getFileName());
    lookToOpen.ask(
        [&usedDisk = disk, file, ship = isStarting && shipDefaultTemplate, places = folders] {
            if (ship)
                ensureShippedTemplate(usedDisk, places);
            return loadStartingSong(usedDisk, file);
        },
        [this, then = std::move(then)](Song song) {
            driveHasAnswered();
            then(std::move(song));
        });
}

void SongDesk::newFromFile(const juce::File& song, PressedIn pressedIn)
{
    if (!isFreeOrSaysWhy())
        return;
    auto& own = songAt(pressedIn);
    startWith(own);
    const auto name = song.getFileName();
    const auto couldNotRead = [this, &own, name](const Error& error) {
        return questions::couldNotOpen(name, error, isBOpen ? titleWithPlace(own) : juce::String{});
    };
    const Source source{.name = name,
                        .read =
                            [this, &own, song, name](const GiveSong& give) {
                                waitForDrive(name);
                                own.keeper->read(pathTo(song), [this, give, number = ++songsRead](Result<ReadSong> read) {
                                    if (number != songsRead)
                                        return;
                                    driveHasAnswered();
                                    if (!read)
                                        return give(std::move(read));
                                    auto detached = std::move(read).value();
                                    detached.song = detachedFromTemplate(std::move(detached.song));
                                    detached.origin = {};
                                    detached.canBeSavedThere = true;
                                    give(std::move(detached));
                                });
                            },
                        .couldNotRead = couldNotRead,
                        .selectedRow = 0,
                        .askToSave =
                            [other = song.getFileNameWithoutExtension()](const juce::String& openSong) {
                                return questions::losesChangesByOpening(openSong, other);
                            },
                        .isNewFromFile = true};
    replaceSong(own, source);
}

void SongDesk::open(const juce::File& song, PressedIn pressedIn)
{
    const auto place = pressedIn.value_or(songInView());
    if (!isFreeOrSaysWhy()) {
        // The last one counts. A double click on Open asks twice for the one that is on its way.
        const auto* its = place == WhichSong::a ? &songA : songB.get();
        const auto isOnItsWay = its != nullptr && its->opening.file == song;
        const auto before =
            std::exchange(waitingToOpen, isOnItsWay ? std::nullopt : std::optional{FileToOpen{song, place}});
        if (before && waitingToOpen && before->file != song)
            workspace.say(questions::quoted(song.getFileName()) + " opens after that, and " +
                          questions::quoted(before->file.getFileName()) + " does not.");
        return;
    }
    auto& own = songAt(place);
    startWith(own);
    own.opening = {song};
    const auto name = song.getFileName();
    const auto couldNotRead = [this, &own, name](const Error& error) {
        return questions::couldNotOpen(name, error, isBOpen ? titleWithPlace(own) : juce::String{});
    };
    const Source source{.name = name,
                        .read =
                            [this, &own, song, name](const GiveSong& give) {
                                waitForDrive(name);
                                own.keeper->read(pathTo(song), [this, give, number = ++songsRead](auto read) {
                                    if (number != songsRead)
                                        return;
                                    driveHasAnswered();
                                    give(std::move(read));
                                });
                            },
                        .couldNotRead = couldNotRead,
                        .askToSave =
                            [other = song.getFileNameWithoutExtension()](const juce::String& openSong) {
                                return questions::losesChangesByOpening(openSong, other);
                            }};
    openUnlessOther(own, song, [this, &own, source] { replaceSong(own, source); });
}

// The new song is read before the old one is given up, so a file that does not open costs nobody anything.
void SongDesk::replaceSong(OpenSong& own, const Source& source)
{
    leaveSong(own, source.askToSave, [this, &own, source](const Leaving& leaving) {
        source.read([this, &own, source, leaving](Result<ReadSong> read) {
            if (!read)
                return showNotOpened(own, source, read.error());
            if (!isStillAgreed(leaving))
                return replaceSong(own, source);
            const auto song = std::make_shared<const ReadSong>(std::move(read).value());
            dropCopies({leaving}, [this, &own, source, leaving, song] {
                isStillAgreed(leaving) ? putOnDesk(own, source, *song) : replaceSong(own, source);
            });
        });
    });
}

void SongDesk::putOnDesk(OpenSong& own, const Source& source, const ReadSong& read)
{
    const auto hasCome = source.comesIntoView && &own != inView;
    if (hasCome)
        changeSongs();
    const auto isInView = &own == inView;
    auto song = read.song;
    if (!read.origin.file.empty())
        song.name = titleIn(fileOf(read.origin.file)).substring(0, longestSongName).toStdString();
    isPuttingSong = true;
    const auto opened = isInView ? workspace.openSong(std::move(song), source.selectedRow)
                                 : workspace.openAside(*aside, std::move(song), source.selectedRow);
    isPuttingSong = false;
    modeChanged();
    if (!opened) {
        if (hasCome)
            changeSongs();
        tellKeeper(own); // It stays, and may need its recovery copies again.
        return showNotOpened(own, source, opened.error());
    }
    if (!read.origin.file.empty() || read.origin.recoveredIn != nullptr)
        workspace.setWriting(false);
    own.keeper->songOpened(snapshotOf(own), read.origin);
    own.toldFile = own.file();
    own.openSaveAs.reset(); // It was one of the song before.
    own.saveWaits = false;
    own.newFileWaits.reset();
    own.isNewFromFile = source.isNewFromFile;
    own.savingLosesParts = read.report.losesParts;
    findFile(own); // It can have come here at an earlier start.
    openedSongs += isInView ? 1 : 0;
    // One song in each place is enough to go on with. The others are offered again next time.
    std::erase_if(leftCopies, [place = placeOf(own)](const LeftCopy& copy) { return copy.openAs == place; });
    const auto isFileOpened = !read.origin.file.empty() && read.origin.recoveredIn == nullptr;
    if (isFileOpened && read.canBeSavedThere) // Or the last one that takes files would be forgotten.
        lastFolders.remember(songFolderSetting, fileOf(read.origin.file));
    if (isInView && (isFileOpened || source.isNewFromFile))
        ++openedFiles;
    if (!isInView)
        workspace.say("Opened " + source.name + " in " + questions::letterOf(placeOf(own)) + ".");
    if (questions::hasSomethingToSay(read.report))
        askAbout(own, questions::openedWithReport(source.name, read.report), {});
    else if (!read.canBeSavedThere)
        askAbout(own, questions::openedFromUnsafeDrive(source.name), {});
    if (source.tellMore)
        source.tellMore();
    finish();
}

void SongDesk::showNotOpened(OpenSong& own, const Source& source, const Error& error)
{
    own.opening = {}; // The file can be repaired and arrive again before anybody answers.
    ask(source.couldNotRead(error), {[this] { finish(); }});
}

// Whether they still agree. If they went on editing after the answer, it was about another song, and this one stays. A
// press on Save is newer than the answer, too.
bool SongDesk::isStillAgreed(const Leaving& leaving)
{
    auto& own = leaving.own;
    if (&own == inView)
        workspace.finishRecording();
    const auto isToBeSaved = own.newFileWaits || (own.saveWaits && !leaving.isSaved);
    if (!isToBeSaved && snapshotOf(own) == leaving.song)
        return true;
    tellKeeper(own); // It needs its recovery copies again.
    return false;
}

bool SongDesk::areStillAgreed(const std::vector<Leaving>& all)
{
    if (std::ranges::all_of(all, [this](const Leaving& leaving) { return isStillAgreed(leaving); }))
        return true;
    stayWith(all);
    return false;
}

void SongDesk::close(std::function<void()> then)
{
    readMessageInFront();
    if (!questions.empty()) {
        auto& front = questions.front();
        front.holdsUpClosing = !front.question.isMessage(); // Closing again takes a message, without an answer.
        return changed();
    }
    if (!isFreeOrSaysWhy())
        return;
    startWith(*inView);
    stopPlaying();
    leaveExport(then);
}

// Whoever closes the app has seen it. The ones behind it have not been on the screen yet, so they still come.
void SongDesk::readMessageInFront()
{
    if (questions.empty() || !questions.front().question.isMessage())
        return;
    const auto next = std::exchange(waitingToOpen, std::nullopt); // Closing is newer. After Cancel, it opens.
    answer(questions.front().question.escape, questions.front().number);
    waitingToOpen = next;
}

void SongDesk::stopPlaying()
{
    if (workspace.isPlaying())
        workspace.togglePlay();
    workspace.stopInBackground();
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

// One after the other, because each of them can ask something.
void SongDesk::finishOtherFiles(const Then& close, std::size_t first)
{
    if (first == otherFiles.size())
        return closeSong(close);
    otherFiles[first]->finish(
        [this, close, first](bool mayClose) { mayClose ? finishOtherFiles(close, first + 1) : finish(); });
}

void SongDesk::closeSong(const Then& close)
{
    isClosing = true;
    leaveAllSongs([this, close](const std::vector<Leaving>& all) {
        if (!areStillAgreed(all)) // The first one can be edited while the other one is still being saved.
            return closeSong(close);
        // Not before every answer. After Cancel for the last song, none of them may have lost its copies.
        dropCopies(all, [this, all, close] { noteAtLast([this, all, close] { closeAtLast(all, close); }); });
    });
}

void SongDesk::leaveAllSongs(std::function<void(const std::vector<Leaving>&)> then)
{
    if (!isBOpen)
        return leaveSong(*inView, questions::saveChanges, [then](const Leaving& only) { then({only}); });
    auto& other = inView == &songA ? *songB : songA;
    leaveSong(*inView, questions::saveChanges, [this, then, &other](const Leaving& first) {
        leaveSong(other, questions::saveChanges, [then, first](const Leaving& second) { then({first, second}); });
    });
}

// The person can still cancel or go on, so they need their recovery copies again.
void SongDesk::stayWith(const std::vector<Leaving>& all)
{
    for (const auto& leaving : all)
        tellKeeper(leaving.own);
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
void SongDesk::closeAtLast(const std::vector<Leaving>& all, const Then& close)
{
    const auto again = [this, all, close] { closeAtLast(all, close); };
    if (!questions.empty()) {
        afterAllAnswers = again;
        return;
    }
    if (filesToLookInto > 0) {
        afterLookInto = again;
        return;
    }
    if (exportsRunning > 0) {
        afterExports = again;
        return;
    }
    if (!areStillAgreed(all))
        return closeSong(close);
    if (!std::ranges::all_of(otherFiles, &OtherFiles::areFinished)) {
        stayWith(all);
        return finishOtherFiles(close);
    }
    close();
}

void SongDesk::leaveSong(OpenSong& own, const AskToSave& askToSave, std::function<void(const Leaving&)> then)
{
    own.keeper->whenNoSaveRuns([this, &own, askToSave, then = std::move(then)] {
        if (own.failedSavesBeingAnswered > 0) {
            own.afterFailedSaves = [this, &own, askToSave, then] { leaveSong(own, askToSave, then); };
            return;
        }
        if (&own == inView)
            workspace.finishRecording(); // Or its last note could come after the song was saved.
        if (!own.newFileWaits && !own.keeper->hasUnsavedChanges())
            return then({.own = own, .song = snapshotOf(own), .isSaved = true});

        const auto afterSave = [this, &own, askToSave, then](const SongState& saved) {
            if (saved == nullptr)
                finish();
            // The dot can still show, when the disk does not let the app tidy up. The song is safe all the same.
            else if (saved == snapshotOf(own) && !own.newFileWaits)
                then({.own = own, .song = saved, .isSaved = true});
            else
                leaveSong(own, askToSave, then);
        };
        // Whoever has pressed Save is not asked again, unless nobody knows yet how an earlier Save as ended.
        if (own.isSaveForOwnFile() && !own.openSaveAs)
            return saveThen(own, afterSave);
        if (own.newFileWaits)
            return saveNewThen(own, *std::exchange(own.newFileWaits, std::nullopt), afterSave);

        const auto dropIt = [this, &own, then] {
            own.saveWaits = false; // This answer is newer.
            own.newFileWaits.reset();
            then({.own = own, .song = snapshotOf(own), .isSaved = false});
        };
        askAbout(own, askToSave(titleWithPlace(own)),
                 {[this, &own, afterSave] { saveThen(own, afterSave); }, dropIt, [this] { finish(); }});
    });
}

void SongDesk::dropCopies(const std::vector<Leaving>& all, const Then& then, std::size_t first)
{
    if (first == all.size())
        return then();
    const auto goOn = [this, all, then, first] { dropCopies(all, then, first + 1); };
    if (all[first].isSaved)
        return goOn();
    all[first].own.keeper->dropCopies([this, all, then, first, goOn](bool areGone) {
        if (areGone)
            return goOn();
        const auto cancel = [this, all] {
            stayWith(all);
            finish();
        };
        askAbout(all[first].own, questions::copyStaysBehind(),
                 {[this, all, then, first] { dropCopies(all, then, first); }, cancel, goOn});
    });
}

// Saving

void SongDesk::saveSong(OpenSong& own)
{
    // Whatever is in the way, and however that ends. Only a Save new that waits will have the same changes, unless the
    // song is getting another place just now.
    own.saveWaits = own.saveWaits || (!isFree() && (isMovingSong || !own.newFileWaits));
    if (!isFreeOrSaysWhy())
        return;
    if (own.savesAsRunning > 0) { // It belongs into the new file. The old one is what somebody wanted to keep.
        own.saveWaits = true;
        return own.keeper->whenNoSaveRuns([this, &own] { saveAtLast(own); });
    }
    saveThen(own, [](const SongState&) {});
}

void SongDesk::saveAtLast()
{
    for (auto* own : allSongs())
        saveAtLast(*own);
}

// The Save that waits goes ahead once the Save as has worked, and never into the old file.
void SongDesk::saveAtLast(OpenSong& own)
{
    if (!isBusy && own.toldFile != own.file())
        tellKeeper(own); // A Save as that ended late has given the song another file, and with it another title.
    if (!isFree() || own.savesAsRunning > 0)
        return;
    if (own.openSaveAs && own.keeper->isStillTrying(own.openSaveAs->trouble.save))
        return;
    if (own.openSaveAs && own.keeper->file() == own.openSaveAs->before)
        return tellSaveAsFailed(own, [](const SongState&) {});
    own.openSaveAs.reset();
    const auto isForOwnFile = own.isSaveForOwnFile();
    const auto newFile = std::exchange(own.newFileWaits, std::nullopt);
    own.saveWaits = false;
    if (isForOwnFile)
        saveSong(own);
    if (newFile)
        saveNew(own, *newFile);
}

void SongDesk::tellSaveAsFailed(OpenSong& own, const ThenIfSaved& then)
{
    auto [place, trouble, before] = *std::exchange(own.openSaveAs, std::nullopt);
    own.saveWaits = false;
    trouble.save.finished = true;
    askAfterFailedSave(whenFailed(own, trouble.save, place, then, true));
}

void SongDesk::giveUp(OpenSong& own, const KeeperTrouble& trouble)
{
    own.keeper->giveUp(trouble.number);
    const auto isSaveAs = own.openSaveAs && own.openSaveAs->trouble.save.note == trouble.save.note;
    if (!isSaveAs || own.keeper->file() != own.openSaveAs->before) // It can have worked while the question was open.
        return;
    own.openSaveAs.reset();
    own.saveWaits = false;
}

void SongDesk::saveSongAs(OpenSong& own)
{
    if (isBusy && own.file() == juce::File{}) // Save asks for a name, too, and can wait.
        return saveSong(own);
    if (isFreeOrSaysWhy())
        saveAsThen(own, [](const SongState&) {});
}

void SongDesk::saveNew(OpenSong& own, const NewFile& wanted)
{
    if (problemWithName(wanted.title.toStdString()))
        return;
    // As after a double click. It also gets what has changed since.
    if (own.savesAsRunning > 0 && wanted.file() == own.savingAs.file)
        return saveSong(own);
    if (waitsForFolder || isBusy)
        own.newFileWaits = wanted;
    if (isFreeOrSaysWhy())
        saveNewThen(own, wanted, [](const SongState&) {});
}

void SongDesk::saveNewThen(OpenSong& own, const NewFile& wanted, const ThenIfSaved& then)
{
    const Place place{.file = wanted.file(), .agreed = {}};
    const auto write = [this, &own, place, then] { saveTo(own, place, then, true); };
    const auto isInSongs = wanted.folder == pathTo(folders.songs);
    warnAboutLostParts(
        own, [this, write, isInSongs] { isInSongs ? makeSongsFolder(write) : write(); }, [then] { then(nullptr); });
}

void SongDesk::saveNextVersion(OpenSong& own, const std::vector<std::string>& tried)
{
    if (own.savesAsRunning > 0) // As after a double click. The new version also gets what has changed since.
        return saveSong(own);
    if (!isFreeOrSaysWhy() || own.file() == juce::File{})
        return;
    ++filesToLookInto;
    background.run([song = pathTo(own.file()), tried] { return nextVersionOf(realDisk(), song, tried); },
                   [this, &own, tried](const std::string& next) {
                       --filesToLookInto;
                       auto names = tried;
                       names.push_back(next);
                       const Place place{.file = fileOf(besides(own.file(), next)),
                                         .agreed = {},
                                         .triedVersions = names};
                       const auto write = [this, &own, place] { saveTo(own, place, [](const SongState&) {}, true); };
                       own.leaveSaveToSaveAs();
                       if (problemWithName(next))
                           askAbout(own, questions::nextVersionTooLong(toText(next)), {});
                       else
                           warnAboutLostParts(own, write, {});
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

void SongDesk::overwrite(const juce::File& other, const juce::String& remark, PressedIn place)
{
    if (isFreeOrSaysWhy())
        overwrite(songAt(place), other, remark);
}

void SongDesk::overwrite(OpenSong& own, const juce::File& other, const juce::String& remark)
{
    if (!isFreeOrSaysWhy())
        return;
    const auto askFirst = [this, &own, other, remark](const Place& now) {
        own.leaveSaveToSaveAs();
        if (!now.agreed)
            return now.isThere ? askAbout(own, questions::couldNotReplace(other.getFileName()),
                                          {[this, &own, other, remark] { overwrite(own, other, remark); },
                                           [this, &own] { saveSongAs(own); },
                                           {}})
                               : ask(questions::songIsGone(other.getFileName()), {});
        const auto replace = [this, &own, now] { saveTo(own, now, [](const SongState&) {}, true); };
        askAbout(own, questions::overwriteSong(titleIn(other), titleWithPlace(own), remark),
                 {[this, &own, replace] { warnAboutLostParts(own, replace, {}); }, {}});
    };
    const auto refuse = [this, &own](const SaveEnd& end) {
        own.leaveSaveToSaveAs();
        askAbout(own, questions::cannotSaveThere(end.error), {[this, &own] { saveSongAs(own); }, {}});
    };
    unlessOther(own, other, [this, other, askFirst] { lookInto(other, askFirst); }, refuse);
}

bool SongDesk::needsOtherFile() const
{
    const auto& own = *inView;
    return own.keeper->nextSave() == NextSave::asksForName || own.savingLosesParts;
}

bool SongDesk::canRename() const
{
    const auto& own = *inView;
    return own.file() != juce::File{} && own.keeper->nextSave() == NextSave::goesAhead && !own.savingLosesParts &&
           !own.isSavingAs();
}

void SongDesk::rename(const juce::String& title)
{
    auto& own = *inView;
    const auto name = title.toStdString();
    if (!isFreeOrSaysWhy() || !canRename() || problemWithName(name))
        return;
    renameFrom(own, name, {});
}

void SongDesk::renameAll(const juce::String& newTitle, const std::vector<FileStep>& others)
{
    auto& own = *inView;
    const auto name = newTitle.toStdString();
    if (others.empty())
        return rename(newTitle);
    if (isFreeOrSaysWhy() && canRename() && !problemWithName(name))
        renameFrom(own, name, others);
}

void SongDesk::renameFrom(OpenSong& own, const std::string& newTitle, const std::vector<FileStep>& others)
{
    startWith(own);
    const Place now{.file = own.file(), .agreed = {}};
    std::vector<FileStep> all{{pathTo(now.file), besides(now.file, newTitle)}};
    all.insert(all.end(), others.begin(), others.end());
    const auto hasVersions = !others.empty();
    const auto other = elsewhere(own);
    if (!hasVersions && other.isEmpty())
        return renameTo(own, all.front().newFile, now, others);
    struct Looked {
        std::optional<OpenElsewhere::Hit> isOpen;
        std::optional<FileThatStays> inTheWay = {};
        bool wouldMix = false;
    };
    background.run(
        [this, all, hasVersions, other] {
            Looked looked{.isOpen = other.firstOf(disk, all)};
            if (looked.isOpen || !hasVersions) // Whatever is in the way of a single one, the keeper finds it.
                return looked;
            looked.inTheWay = whatIsInTheWay(realDisk(), all);
            looked.wouldMix = wouldMixSongs(realDisk(), all.front().file, all.front().newFile);
            return looked;
        },
        [this, &own, all, now, others, hasVersions, place = other.place](const Looked& found) {
            if (!found.isOpen && !found.wouldMix && !found.inTheWay)
                return renameTo(own, all.front().newFile, now, others);
            filesMayHaveChanged();
            if (found.isOpen) {
                const auto name = questions::quoted(fileOf(found.isOpen->file).getFileName());
                const auto isCertain = found.isOpen->isIt == LeadsToOpenSong::yes;
                askAbout(own,
                         questions::notRenamedHere(titleWithPlace(own), hasVersions,
                                                   questions::isOpenIn(name, place, isCertain)),
                         {});
            } else {
                askAbout(own,
                         found.wouldMix ? questions::versionsAreThere(titleWithPlace(own))
                                        : questions::versionsNotRenamed(*found.inTheWay),
                         {});
            }
            finish();
        });
}

void SongDesk::renameTo(OpenSong& own, const std::filesystem::path& newFile, const Place& now,
                        const std::vector<FileStep>& others)
{
    own.saveWaits = false; // It is saved with this, also when the file does not get the name.
    own.keeper->songChanged(songIn(own, fileOf(newFile)));
    const auto renamed = [this, &own, newFile, now, others](const SaveEnd& save, const RenameEnd& end) {
        tellKeeper(own); // Its title has to be that of the file, however this ended.
        own.saveWaits = own.saveWaits && own.keeper->hasUnsavedChanges();
        if (!save.saved) {
            showFilesLeft(own, save);
            const auto saveElsewhere = [this, &own, title = titleIn(fileOf(newFile))] {
                saveAsThen(own, [this](const SongState&) { finish(); }, title);
            };
            return askAfterFailedSave(
                {.own = own,
                 .end = save,
                 .place = now,
                 .again = [this, &own, newFile, others](const Place& agreed) {
                     renameTo(own, newFile, agreed, others);
                 },
                 .elsewhere = saveElsewhere,
                 .cancel = [this] { finish(); },
                 .answersSave = true});
        }
        if (end.renamed && activeDefaultTemplate() == fileOf(end.before))
            setDefaultTemplate(fileOf(end.file));
        end.renamed ? spare.renamed(end, save) : spare.saved(save);
        noteSaved(own.file());
        filesMayHaveChanged();
        if (end.renamed) {
            workspace.say("Renamed to " + own.file().getFileName() + ".");
        } else {
            putTitleBack(own);
            askAbout(own, questions::songNotRenamed(titleWithPlace(own), end.error), {});
        }
        auto kept = save;
        kept.file = end.file; // The message about the old song names this one as it is called now.
        const auto rest = end.renamed ? others : std::vector<FileStep>{};
        const auto goOn = [this, &own, rest] { renameOthers(own, rest); };
        showFilesLeft(own, save, [this, &own, kept, goOn] { tellAboutOldSong(own, kept, goOn); });
    };
    own.keeper->rename(newFile, now.agreed, renamed);
}

void SongDesk::renameOthers(OpenSong& own, const std::vector<FileStep>& others)
{
    if (others.empty())
        return finish();
    isMovingSong = true; // So that Save waits for the end.
    const FileStep first{{}, pathTo(own.file())};
    changeFiles({.own = own,
                 .steps = others,
                 .doStep = [this, &own](const FileStep& step, const auto& tried) { moveFile(own, step, tried); },
                 .where = "renamed",
                 .then =
                     [this](const SeveralFilesEnd& end) {
                         if (end.isWhole())
                             workspace.say("Renamed all " + juce::String{end.done.size()} + " versions.");
                         finish();
                     }},
                {first});
}

// The file was saved with the title that it did not get. Nobody has to hear if this does not work: then the dot stays.
void SongDesk::putTitleBack(OpenSong& own)
{
    if (own.keeper->nextSave() != NextSave::goesAhead)
        return;
    own.keeper->save(pathTo(own.file()), {}, [this, &own](const SaveEnd& end) {
        if (end.saved)
            spare.saved(end);
        showFilesLeft(own, end);
    });
}

void SongDesk::saveThen(OpenSong& own, const ThenIfSaved& then)
{
    own.saveWaits = false; // This one has the same changes.
    if (own.openSaveAs && own.keeper->file() == own.openSaveAs->before) {
        if (!own.keeper->isStillTrying(own.openSaveAs->trouble.save))
            return tellSaveAsFailed(own, then);
        own.saveWaits = true;
        const auto giveItUp = [this, &own, then, trouble = own.openSaveAs->trouble] {
            giveUp(own, trouble);
            then(nullptr);
        };
        return askAbout(own, questions::trouble(own.openSaveAs->trouble), {[then] { then(nullptr); }, giveItUp});
    }
    switch (own.keeper->nextSave()) {
    case NextSave::goesAhead:
        return saveTo(own, {.file = own.file(), .agreed = {}}, then);
    case NextSave::asksToReplace:
        return askAboutRecoveredReplace(own, then);
    case NextSave::asksForName:
        return saveAsThen(own, then);
    }
}

void SongDesk::askAboutRecoveredReplace(OpenSong& own, const ThenIfSaved& then)
{
    const auto askNow = [this, &own, then](const Place& place) {
        if (place.hasTwoNames) // The save is refused, and that says what to do. Nobody has agreed to anything yet.
            return saveTo(own, {.file = place.file, .agreed = {}}, then);
        if (!place.agreed && place.isThere)
            return tellCouldNotReplace(own, then);
        if (!place.agreed) // The file is gone, so there is nothing to replace.
            return saveTo(own, place, then);
        own.saveWaits = false; // A second Save would only ask the same again.
        askAbout(own, questions::replaceWithRecovered(place.file.getFileName()),
                 {[this, &own, then] { saveAsThen(own, then); },
                  [this, &own, place, then] { saveTo(own, place, then); }, [then] { then(nullptr); }});
    };
    settleFile(own, [this, &own, then, askNow](bool isKnown) {
        if (!isKnown)
            tellCouldNotReplace(own, then);
        else if (own.keeper->nextSave() != NextSave::asksToReplace) // Its file here is gone, so it needs a name.
            saveThen(own, then);
        else
            lookInto(own.file(), askNow);
    });
}

void SongDesk::tellCouldNotReplace(OpenSong& own, const ThenIfSaved& then)
{
    own.saveWaits = false; // A second Save would only ask the same again.
    askAbout(own, questions::couldNotReplace(own.file().getFileName()),
             {[this, &own, then] { askAboutRecoveredReplace(own, then); },
              [this, &own, then] { saveAsThen(own, then); }, [then] { then(nullptr); }});
}

void SongDesk::settleFile(OpenSong& own, const std::function<void(bool)>& then)
{
    ++filesToLookInto;
    const auto once = [this, then, mustAnswer = std::make_shared<bool>(true)](bool isKnown) {
        if (!std::exchange(*mustAnswer, false))
            return;
        --filesToLookInto;
        then(isKnown);
        finishLook();
    };
    spare.whenNoSongsCome([this, &own, once] { findFile(own, once); });
    juce::Timer::callAfterDelay(millisecondsForSongs, [once, stillThere = std::weak_ptr<bool>{alive}] {
        if (stillThere.lock())
            once(false);
    });
}

void SongDesk::findFile(OpenSong& own, const std::function<void(bool)>& then)
{
    ++looksForFile;
    own.keeper->findFile([this, then](bool isKnown) {
        --looksForFile;
        if (then)
            then(isKnown);
    });
}

void SongDesk::tellWhereItIs(const OpenSong& own, bool wasRecovered)
{
    const auto song = own.file();
    if (liesIn(song, forSongs.places().chosen)) // It is where the person wants it, whatever home folder that is in.
        return;
    background.run(spare.isElsewhere(own.keeper->file()), [this, song, wasRecovered](std::optional<bool> isIt) {
        if (isIt.value_or(wasRecovered))
            workspace.say(questions::savedElsewhere(song, isSongsFolderBesideTheApp()));
    });
}

void SongDesk::saveAsThen(OpenSong& own, const ThenIfSaved& then, const juce::String& suggestedTitle)
{
    const auto cancel = [then] { then(nullptr); };
    warnAboutLostParts(
        own,
        [this, &own, then, cancel, suggestedTitle] {
            const auto hasNewTitle = own.file() != juce::File{} && suggestedTitle.isNotEmpty();
            const auto newFile = hasNewTitle
                                     ? fileOf(besides(own.file(), fileNameFor(suggestedTitle.toStdString())))
                                     : own.file();
            const NameToSuggest name{.own = own,
                                     .heading = isBOpen ? "Save " + questions::quoted(titleWithPlace(own)) + " as"
                                                        : juce::String{"Save the song as"},
                                     .folderSetting = songFolderSetting,
                                     .folder = forSongs,
                                     .title = suggestedTitle.isEmpty() ? titleOf(own) : suggestedTitle,
                                     .ending = toText(songFile.ending),
                                     .besides = newFile};
            const auto waitedBefore = own.saveWaits;
            chooseName(name, [this, &own, then, cancel, waitedBefore](const std::optional<Place>& chosen) {
                // After Cancel, a Save that came meanwhile still goes into the song's own file, but it does not ask for
                // a name again.
                if (!chosen && !waitedBefore && own.keeper->nextSave() == NextSave::asksForName)
                    own.saveWaits = false;
                if (chosen)
                    own.newFileWaits.reset();
                chosen ? saveTo(own, *chosen, then, true) : cancel();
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
    for (auto* own : allSongs())
        own->keeper->tick();
    if (!arePlacesNoted && !noting.isRunning()) // A slow drive must not collect a queue of these.
        noting.run([this] { return savedPlaces.tryWhenDue(); }, [this](bool areNoted) { arePlacesNoted = areNoted; });
    ticksOfLook = spare.isLookingForSongs() ? ticksOfLook + 1 : 0;
    const auto takesLong = ticksOfLook > 1;
    if (std::exchange(looksForLong, takesLong) != takesLong)
        changed();
}

// The song's own file can have been moved since somebody was asked. What was meant for it goes along.
SongDesk::Place SongDesk::placeNow(const OpenSong& own, const Place& asked, bool isOwnFile) const
{
    auto now = asked;
    if (isOwnFile)
        now.file = own.file();
    return now;
}

void SongDesk::saveTo(OpenSong& own, const Place& place, const ThenIfSaved& then, bool isSaveAs)
{
    const auto isOwnFile = !isSaveAs || place.file == own.file();
    if (isChangingFile) // It could be the same file.
        return afterChangingFile.push_back([this, &own, place, then, isSaveAs, isOwnFile] {
            saveTo(own, placeNow(own, place, isOwnFile), then, isSaveAs);
        });
    if (isSaveAs)
        return unlessOther(own, place.file, [this, &own, place, then] { writeTo(own, place, then, true); },
                           [this, &own, place, then](const SaveEnd& refused) {
                               auto end = refused;
                               if (!place.triedVersions.empty()) // Then the next number is tried.
                                   end.trouble = SaveTrouble::nameIsTaken;
                               askAfterFailedSave(whenFailed(own, end, place, then, true));
                           });
    if (own.keeper->nextSave() == NextSave::goesAhead)
        return writeTo(own, place, then, false);
    // The question was about the file that it had then.
    settleFile(own, [this, &own, place, then](bool isKnown) {
        if (!isKnown)
            return tellCouldNotReplace(own, then);
        if (place.file != own.file())
            return askAboutRecoveredReplace(own, then);
        unlessOther(own, place.file, [this, &own, place, then] { writeTo(own, place, then, false); },
                    [this, &own, place, then](const SaveEnd& end) {
                        askAfterFailedSave(whenFailed(own, end, place, then, false));
                    });
    });
}

void SongDesk::writeTo(OpenSong& own, const Place& place, const ThenIfSaved& then, bool isSaveAs)
{
    // When an ordinary Save fails after the person has moved on to New or Open, that asks about unsaved changes anyway.
    const auto isPartOfMore = isBeingLeft(own);
    const auto wasRecovered = own.keeper->nextSave() == NextSave::asksToReplace;
    if (isSaveAs) {
        ++own.savesAsRunning;
        own.savingAs = {place.file};
        own.lookAtNewFile.forget();
        if (isBOpen) // Else there is no other song that could get the same file.
            own.lookAtNewFile.ask([&givenDisk = disk, path = pathTo(place.file)] { return givenDisk.resolved(path); },
                                  [&own](const std::filesystem::path& real) { own.savingAs.real = real; });
    }
    own.saveWaits = false; // What it was for is in here. If this fails, it does not go into the old file.
    own.keeper->songChanged(songIn(own, place.file));
    const auto answered = [this, &own, place, then, isPartOfMore, isSaveAs, wasRecovered,
                           song = snapshotOf(own)](const SaveEnd& end) {
        own.savesAsRunning -= isSaveAs ? 1 : 0;
        tellKeeper(own); // With the title of the file that it has now.
        if (end.saved) {
            own.openSaveAs.reset(); // Whatever becomes of it, this one is newer.
            own.savingLosesParts = false;
            lastFolders.remember(songFolderSetting, place.file);
            noteSaved(place.file);
            spare.saved(end);
            workspace.say("Saved " + place.file.getFileName() + ".");
            tellWhereItIs(own, wasRecovered);
            filesMayHaveChanged();
            if (waitingToShow) // Or it would come at some later time, in the middle of something else.
                own.keeper->whenNoSaveRuns([this] { doWhatWaits(); });
            return showFilesLeft(
                own, end, [this, &own, end, then, song] { tellAboutOldSong(own, end, [then, song] { then(song); }); });
        }
        showFilesLeft(own, end);
        const auto isLeaving = isBeingLeft(own) && !isPartOfMore;
        if (isLeaving && !isSaveAs && own.keeper->hasUnsavedChanges())
            return then(nullptr);
        auto whenAnswered = then;
        if (isLeaving) {
            ++own.failedSavesBeingAnswered;
            whenAnswered = [&own, then](const SongState& saved) {
                then(saved); // Before leaving goes on, which can close the app.
                if (--own.failedSavesBeingAnswered == 0 && own.afterFailedSaves)
                    std::exchange(own.afterFailedSaves, nullptr)();
            };
        }
        if (isSaveAs && end.finished)
            own.saveWaits = false;
        else if (isSaveAs && end.file != own.keeper->file())
            own.openSaveAs = {.place = place,
                              .trouble = {.kind = KeeperTrouble::Kind::saveNotFinished,
                                          .error = end.error,
                                          .save = end},
                              .before = own.keeper->file()};
        askAfterFailedSave(whenFailed(own, end, place, whenAnswered, isSaveAs));
    };
    own.keeper->save(pathTo(place.file), place.agreed, answered);
}

SongDesk::FailedSave SongDesk::whenFailed(OpenSong& own, const SaveEnd& end, const Place& place,
                                          const ThenIfSaved& then, bool isSaveAs)
{
    const auto isOwnFile = place.file == own.file();
    const auto newTitle = isOwnFile ? juce::String{} : titleIn(place.file);
    return {.own = own,
            .end = end,
            .place = place,
            .again = [this, &own, then, isSaveAs, isOwnFile](const Place& now) {
                saveTo(own, placeNow(own, now, isOwnFile), then, isSaveAs);
            },
            .elsewhere = [this, &own, then, newTitle] { saveAsThen(own, then, newTitle); },
            .cancel = [then] { then(nullptr); },
            .isOwnFile = isOwnFile,
            .answersSave = !isSaveAs || !own.isSavingAs()};
}

void SongDesk::exportProjectFile()
{
    auto& own = *inView;
    if (!isFreeOrSaysWhy())
        return;
    const auto write = [this, &own, song = own.keeper->songToExport()](const Place& place, const ThenEnd& then) {
        const auto saveIt = [this, &own, song, place, then] {
            own.keeper->saveCopy(song, pathTo(place.file), place.agreed, [this, &own, then](const SaveEnd& end) {
                showFilesLeft(own, end);
                tellAboutOldSong(own, end, [then, end] { then(end); });
            });
        };
        unlessOther(own, place.file, saveIt, then);
    };
    const auto tell = [this](const juce::File& file) {
        workspace.say("Exported " + file.getFileName() + ".");
        filesMayHaveChanged(); // A person can export into a folder with songs too.
    };
    const NameToSuggest name{.own = own,
                             .heading = "Export a project file",
                             .folderSetting = exportFolderSetting,
                             .folder = forExports,
                             .title = titleOf(own),
                             .ending = toText(songFile.ending)};
    warnAboutLostParts(own, [this, copy = Export{name, write, tell}] { startExport(copy); }, {});
}

void SongDesk::exportSound()
{
    if (!isFreeOrSaysWhy() || sound->isRunning())
        return;
    const auto song = songIn(*inView, file());
    if (const auto why = whyNoNotesToExport(*song))
        return askAboutSong(questions::nothingToExport(*why), {});
    const auto question = questions::exportSong({rememberedExportChoices(settings), sound->whyNoMp3()});
    ask(question, {[this, song, offer = question.exportOffer, offered = question.exportOffer->choices] {
            rememberExportChoices(offered, offer->choices, settings);
            if (offer->choices.format == ExportFormat::midi)
                exportMidi(song);
            else if (const auto why = whyNothingToExport(*song)) // For sound, the volumes count too.
                askAboutSong(questions::nothingToExport(*why), {});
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
        ask(questions::exported(file, sound->leftOut(), sound->loudness()), {{}, [this, file] { showInFolder(file); }});
    };
    const auto isMp3 = choices.format == ExportFormat::mp3;
    startExport({{.own = *inView,
                  .heading = isMp3 ? "Export MP3" : "Export WAV",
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
    startExport({{.own = *inView,
                  .heading = "Export MIDI",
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
    const NameToSuggest otherName{.own = *inView,
                                  .heading = "Save picture",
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
        askAfterFailedSave({.own = copy.name.own,
                            .end = end,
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

void SongDesk::askAboutReplacing(const OpenSong& own, const Place& place, Then replaceIt, Then elsewhere, Then cancel)
{
    const auto name = place.file.getFileName();
    if (place.file == own.file())
        askAbout(own, questions::fileChangedOnDisk(name), {elsewhere, replaceIt, cancel});
    else
        askAbout(own, questions::nameIsTaken(name), {replaceIt, elsewhere, cancel});
}

void SongDesk::askAboutFailed(const FailedSave& failed, Question question, std::vector<Then> then)
{
    if (failed.answersSave)
        failed.own.saveWaits = false;
    askAbout(failed.own, std::move(question), std::move(then));
}

void SongDesk::askAboutNameIsTaken(const FailedSave& failed, bool afterUnreadable)
{
    const auto name = failed.place.file.getFileName();
    const auto file = placeNow(failed.own, failed.place, failed.isOwnFile).file;
    lookInto(file, [this, failed, name, afterUnreadable](const Place& now) {
        if (placeNow(failed.own, now, failed.isOwnFile).file != now.file) // The song was moved meanwhile.
            return askAboutNameIsTaken(failed, afterUnreadable);
        if (!now.agreed && now.isThere)
            return askAboutFailed(
                failed, questions::couldNotReplace(name),
                {[this, failed] { askAboutNameIsTaken(failed, true); }, failed.elsewhere, failed.cancel});
        if (afterUnreadable && !now.agreed) // The file is gone, so the save or export goes on.
            return failed.again(now);
        if (failed.answersSave)
            failed.own.saveWaits = false;
        askAboutReplacing(failed.own, now, [again = failed.again, now] { again(now); }, failed.elsewhere,
                          failed.cancel);
    });
}

void SongDesk::askAfterFailedSave(const FailedSave& failed)
{
    const auto name = failed.place.file.getFileName();
    switch (failed.end.trouble) {
    case SaveTrouble::nameIsTaken:
        if (!failed.place.triedVersions.empty() && isFree())
            return saveNextVersion(failed.own, failed.place.triedVersions);
        return askAboutNameIsTaken(failed);
    case SaveTrouble::mayNotBeChanged:
        return askAboutFailed(failed, questions::fileIsReadOnly(name), {failed.elsewhere, failed.cancel});
    case SaveTrouble::driveIsNotSafe:
    case SaveTrouble::dataHasTwoNames:
        return askAboutFailed(failed, questions::cannotSaveThere(failed.end.error), {failed.elsewhere, failed.cancel});
    case SaveTrouble::none:
    case SaveTrouble::cancelled:
        return failed.cancel();
    case SaveTrouble::driveIsFull:
    case SaveTrouble::other:
        if (!failed.end.finished) // Whoever saves it tells about it, and goes on trying.
            return failed.cancel();
        if (failed.end.error.kind == ErrorKind::refused) // Such as an export over the song's own file.
            return askAboutFailed(failed, questions::cannotSaveThere(failed.end.error),
                                  {failed.elsewhere, failed.cancel});
        return askAboutFailed(failed, questions::couldNotSave(name, failed.end.error),
                              {[failed] { failed.again(failed.place); }, failed.elsewhere, failed.cancel});
    }
}

void SongDesk::showFilesLeft(OpenSong& own, const SaveEnd& end, const Then& then)
{
    if (end.finished && !end.leftThere.empty())
        askAbout(own, questions::filesLeft(end), {[&own, end, then] {
                     own.keeper->filesWereShown(end);
                     if (then)
                         then();
                 }});
    else if (then)
        then();
}

void SongDesk::tellAboutOldSong(const OpenSong& own, const SaveEnd& end, const Then& then)
{
    if (end.oldSong.empty())
        return then();
    askAbout(own, questions::keptOldSong(end), {then});
}

void SongDesk::warnAboutLostParts(OpenSong& own, const Then& goOn, const Then& cancel)
{
    if (own.savingLosesParts)
        askAbout(own, questions::savingLosesParts(), {goOn, cancel});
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
    waitMessage = inView->saveWaits || inView->newFileWaits
                      ? "Waiting for the chosen folder. Save goes on after that."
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
    changed();
    doWhatWaits();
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
    const auto isForExport = &name.folder != &forSongs;
    const auto song = isForExport ? std::filesystem::path{} : name.own.keeper->file();
    const auto suggest = [&usedDisk = disk, usedFolders = lastFolders, beside = name.besides, fromTitle, places,
                          hasChoice, last, song, chosenForSongs = forSongs.places().chosen] {
        // As long as the data of the song has two names, its drive needs a repair before anything new goes there.
        const auto needsRepair = !song.empty() && sharesItsData(usedDisk, song) == true;
        const auto isUsable = [&](const juce::File& folder) {
            return takesNewFiles(usedDisk, folder) &&
                   !(needsRepair && usedDisk.numberOfDrive(pathTo(folder)) == usedDisk.numberOfDrive(song.parent_path()));
        };
        const auto staysThere = beside == juce::File{} || liesIn(beside, chosenForSongs);
        const auto besides = staysThere ? beside : usedFolders.besides(beside);
        if (isUsable(besides.getParentDirectory()))
            return freeNameLike(besides);
        const auto ifUsable = [&](const juce::File& folder) { return isUsable(folder) ? folder : juce::File{}; };
        const auto usual = usedFolders.forNewFiles(places.usual);
        const auto folder = hasChoice ? folderToStartIn({ifUsable(last()), ifUsable(places.inUse())}, usual)
                                      : folderToStartIn({ifUsable(usedFolders.forNewFiles(last()))}, usual);
        return freeNameLike(folder.getChildFile(besides == juce::File{} ? fromTitle : besides.getFileName()));
    };
    const auto chosenFile = [this, name, then](const std::optional<FileToWrite>& chosen) {
        isChoosingFile = false;
        changed();
        if (chosen && chosen->mayReplace)
            lookInto(chosen->file, [this, name, then](const Place& place) { chooseWithPlace(name, then, place); });
        else
            then(chosen ? std::optional{Place{chosen->file, {}}} : std::nullopt);
        doWhatWaits();
        saveAtLast();
    };
    const auto show = [this, heading = name.heading, chosenFile](const juce::File& suggestion) {
        windows->chooseWhereToSave(heading, suggestion, chosenFile);
    };
    if (song.empty())
        return background.run(suggest, show);

    // Finding a suggestion can wait forever on the open song's drive. No write has begun.
    waitForName.changed = [this, chosenFile] {
        findName.forget();
        waitForName.end();
        workspace.say("Save as could not start because the drive did not answer.");
        chosenFile(std::nullopt);
    };
    waitForName.begin(browsed, true);
    findName.ask(suggest, [this, show](const juce::File& suggestion) {
        waitForName.end();
        waitForName.changed = {};
        show(suggestion);
    });
}

void SongDesk::chooseWithPlace(const NameToSuggest& name, std::function<void(const std::optional<Place>&)> then,
                               const Place& place, bool afterUnreadable)
{
    if (&name.folder == &forSongs) // Not for an export.
        name.own.leaveSaveToSaveAs();
    if (!place.agreed && place.isThere)
        return askAbout(name.own, questions::couldNotReplace(place.file.getFileName()),
                        {[this, name, then, file = place.file] {
                             const auto choose = [this, name, then](const Place& now) {
                                 chooseWithPlace(name, then, now, true);
                             };
                             lookInto(file, choose);
                         },
                         [this, name, then] { chooseName(name, then); }, [then] { then(std::nullopt); }});
    if (afterUnreadable && place.agreed)
        return askAboutReplacing(name.own, place, [then, place] { then(place); },
                                 [this, name, then] { chooseName(name, then); }, [then] { then(std::nullopt); });
    then(place);
}

void SongDesk::lookInto(const juce::File& file, std::function<void(const Place&)> then)
{
    struct Looked {
        Agreed agreed;
        bool isThere;
        bool hasTwoNames;
    };
    ++filesToLookInto;
    background.run(
        [&givenDisk = disk, path = pathTo(file)] {
            const auto found = realDisk().look(path);
            return Looked{contentNow(realDisk(), path), found == Found::file, sharesItsData(givenDisk, path) == true};
        },
        [this, file, then = std::move(then)](const Looked& found) {
            --filesToLookInto;
            then({.file = file,
                  .agreed = found.agreed,
                  .isThere = found.isThere,
                  .hasTwoNames = found.hasTwoNames});
            finishLook();
        });
}

void SongDesk::finishLook()
{
    changed();
    if (filesToLookInto == 0 && afterLookInto)
        std::exchange(afterLookInto, nullptr)();
    doWhatWaits();
    saveAtLast();
}

// Deleting

void SongDesk::deleteSong(const juce::File& song)
{
    deleteVersions(titleIn(song), {song});
}

void SongDesk::deleteVersions(const juce::String& title, const std::vector<juce::File>& versions, PressedIn place)
{
    if (!isFreeOrSaysWhy() || versions.empty())
        return;
    auto& own = songAt(place);
    const auto other = elsewhere(own);
    if (other.isEmpty())
        return versions.size() == 1 ? askToDeleteSong(own, versions.front(), {})
                                    : askToDeleteVersions(own, title, versions, {});
    std::vector<FileStep> all;
    for (const auto& version : versions)
        all.push_back({pathTo(version)});
    ++filesToLookInto;
    background.run(
        [this, all, other] { return other.sorted(disk, all); },
        [this, &own, title](const OpenElsewhere::Sorted& sorted) {
            --filesToLookInto;
            const auto why = whyTheyStay(sorted.stay);
            std::vector<juce::File> songs;
            for (const auto& step : sorted.steps)
                songs.push_back(fileOf(step.file));
            if (songs.empty())
                ask(questions::notDeleted(fileOf(sorted.stay.front().step.file).getFileName(),
                                          sorted.stay.front().why.error),
                    {});
            else if (songs.size() == 1)
                askToDeleteSong(own, songs.front(), why);
            else
                askToDeleteVersions(own, title, songs, why);
            finishLook();
        });
}

void SongDesk::askToDeleteSong(OpenSong& own, const juce::File& song, const juce::String& alsoSay)
{
    const auto name = song.getFileName();
    askToDelete(
        own, {song},
        [name, alsoSay](const auto&, bool hasCopy) {
            return alsoSaying(alsoSay, questions::deleteSong(name, hasCopy));
        },
        [this](const SeveralFilesEnd& end) { tellWhyNotDeleted(end); });
}

void SongDesk::tellWhyNotDeleted(const SeveralFilesEnd& end)
{
    if (end.isWhole())
        return;
    const auto& [step, problem] = end.inTheWay ? *end.inTheWay : end.stayed.front();
    const auto name = fileOf(step.file).getFileName();
    if (problem.trouble == SaveTrouble::dataHasTwoNames)
        return ask(questions::notDeleted(name, problem.error), {});
    const auto why = problem.reason;
    if (why == DiskResult::unreachable)
        return ask(questions::notDeletedWithoutFolder(name), {});
    const auto isThere = why != DiskResult::missing;
    ask(isThere && why != DiskResult::notOurs ? questions::couldNotDelete(name)
                                              : questions::changedSinceAsked(name, isThere),
        {});
}

void SongDesk::askToDeleteVersions(OpenSong& own, const juce::String& title, const std::vector<juce::File>& versions,
                                   const juce::String& alsoSay)
{
    askToDelete(
        own, versions,
        [title, alsoSay](const std::vector<FileStep>& steps, bool hasCopy) {
            juce::StringArray names;
            for (const auto& step : steps)
                names.add(fileOf(step.file).getFileName());
            return alsoSaying(alsoSay, names.size() == 1 ? questions::deleteSong(names[0], hasCopy)
                                                         : questions::deleteVersions(title, names, hasCopy));
        },
        [this, title](const SeveralFilesEnd& end) {
            if (end.inTheWay)
                ask(questions::notDeletedWithoutFolder(title), {});
            else if (end.stayed.size() == 1 && end.done.empty()) // The others were not even asked about.
                tellWhyNotDeleted(end);
        });
}

void SongDesk::askToDelete(OpenSong& own, const std::vector<juce::File>& songs, const DeleteQuestion& question,
                           const ThenChanged& then)
{
    if (!isFreeOrSaysWhy() || songs.empty())
        return;
    struct Looked {
        std::map<std::filesystem::path, FileThen> songs;
        bool allHaveCopies = true;
        std::vector<FileStep> canGo = {};
        std::vector<FileThatStays> mustStay = {};
    };
    std::vector<FileStep> steps;
    for (const auto& song : songs)
        steps.push_back({pathTo(song)});
    ++filesToLookInto;
    background.run(
        [&givenDisk = disk, steps, homes = spare.homesFor(songs.front()), keepsCopies = spare.keepsCopies(),
         copies = pathTo(folders.spareSongs)] {
            auto& disk = realDisk();
            Looked looked;
            for (const auto& step : steps) {
                if (const auto why = whyItMustStay(givenDisk, step.file);
                    why && why->trouble == SaveTrouble::dataHasTwoNames) {
                    looked.mustStay.push_back({step, *why});
                    continue;
                }
                looked.canGo.push_back(step);
                const auto now = fileNow(disk, homes(), step.file);
                looked.allHaveCopies = looked.allHaveCopies && keepsCopies && now.content && !now.homeFolder.empty() &&
                                       SpareCopies::hasCopyOf(disk, copies, now.homeFolder, step.file, *now.content);
                looked.songs[step.file] = now;
            }
            return looked;
        },
        [this, &own, question, then](const Looked& found) {
            --filesToLookInto;
            if (found.canGo.empty()) {
                const auto& first = found.mustStay.front();
                ask(questions::notDeleted(fileOf(first.step.file).getFileName(), first.why.error), {});
                return finishLook();
            }
            const auto doStep = [this, &own, asked = found.songs](const auto& step, const auto& tried) {
                deleteAsAsked(own, step, asked.at(step.file), tried);
            };
            const FileWork work{.own = own,
                                .steps = found.canGo,
                                .doStep = doStep,
                                .where = questions::inRecycleBin(),
                                .then = then};
            ask(alsoSaying(whyTheyStay(found.mustStay), question(found.canGo, found.allHaveCopies)),
                {[this, work] { changeFiles(work); }, {}});
            finishLook();
        });
}

void SongDesk::deleteAsAsked(OpenSong& own, const FileStep& step, const FileThen& then,
                             const SeveralFilesParts::Tried& tried)
{
    struct Deleted {
        IsItStillThere found;
        bool isGone;
        Found there;
        std::optional<SaveProblem> whyNot = {}; // Such as two names for its data since the question.
    };
    background.run(
        [&givenDisk = disk, path = step.file, open = own.keeper->file(), other = elsewhere(own), then,
         recovery = pathTo(folders.recovery), wait = waitUntilFree, move = moveToRecycleBin] {
            auto& disk = realDisk();
            wait(fileOf(path)); // First, because whoever holds the file can also change it.
            const auto found = isItStillThere(disk, path, then);
            const auto isOpen = leadsToOpenSong(disk, path, open) != LeadsToOpenSong::no ||
                                other.has(givenDisk, path) != LeadsToOpenSong::no;
            if (isOpen) // Then nothing is noted about it either.
                return Deleted{IsItStillThere::nobodyKnows, false, disk.look(path)};
            if (auto whyNot = found == IsItStillThere::yes ? whyItMustStay(givenDisk, path) : std::nullopt)
                return Deleted{found, false, disk.look(path), std::move(whyNot)};
            const auto isIt = found == IsItStillThere::yes || found == IsItStillThere::gone;
            const auto notes = isIt && then.content ? RunFolder::notesOfAll(disk, recovery) : std::nullopt;
            if (notes)
                noteThatItIsSaved(disk, *notes, path, *then.content);
            const auto isGone = found == IsItStillThere::gone || (found == IsItStillThere::yes && move(fileOf(path)));
            if (notes && isGone && isFileDeleted(disk, path))
                noteThatItMayGo(disk, *notes, path, *then.content);
            return Deleted{found, isGone, disk.look(path)};
        },
        [this, &own, path = step.file, then, tried](const Deleted& end) {
            if (end.isGone) {
                if (activeDefaultTemplate() == fileOf(path))
                    setDefaultTemplate(shippedTemplateFile(folders));
                spare.deleted({path, then.content, then.home});
                return own.keeper->fileWasDeleted(path, [tried] { tried({}); });
            }
            if (end.whyNot)
                return tried(end.whyNot);
            tried(whyNotDeleted(end.found, end.there));
        });
}

// Moving

void SongDesk::moveSongs(const std::vector<juce::File>& songs, const juce::File& folder, ThenChanged then,
                         PressedIn place)
{
    std::vector<FileStep> steps;
    for (const auto& song : songs)
        steps.push_back({pathTo(song), pathTo(folder) / pathTo(song).filename()});
    if (steps.empty() || !isFree())
        return then({.inTheWay = FileThatStays{steps.empty() ? FileStep{} : steps.front(), isBusyNow}});
    isMovingSong = true;
    auto& own = songAt(place);
    changeFiles({.own = own,
                 .steps = steps,
                 .doStep = [this, &own](const FileStep& step, const auto& tried) { moveFile(own, step, tried); },
                 .where = "in " + folder.getFileName(),
                 .then = [this, then = std::move(then)](const SeveralFilesEnd& end) {
                     then(end);
                     tellWhyNotMoved(end);
                 }});
}

// The note beside the list has only one line for the reason, and this one comes with advice.
void SongDesk::tellWhyNotMoved(const SeveralFilesEnd& end)
{
    const auto isOne = !end.inTheWay && end.done.empty() && end.stayed.size() == 1; // Or else it is among the versions.
    const auto* stays = end.inTheWay ? &*end.inTheWay : isOne ? &end.stayed.front() : nullptr;
    if (stays != nullptr && stays->why.trouble == SaveTrouble::dataHasTwoNames)
        ask(questions::notMoved(fileOf(stays->step.file).getFileName(), stays->why.error), {});
}

void SongDesk::moveFile(OpenSong& own, const FileStep& step, const SeveralFilesParts::Tried& tried)
{
    own.keeper->moveFile(step.file, step.newFile, [this, &own, tried](const RenameEnd& end) {
        if (end.renamed) {
            if (activeDefaultTemplate() == fileOf(end.before))
                setDefaultTemplate(fileOf(end.file));
            spare.renamed(end);
            if (own.keeper->file() == end.file)
                noteSaved(own.file());
        }
        tried(problemOf(end));
    });
}

// Several files

// No save runs from the first file to the last one, and nothing else begins.
void SongDesk::changeFiles(const FileWork& work, const std::vector<FileStep>& doneBefore)
{
    isChangingFile = true;
    whenNoSaveRuns([this, work, doneBefore] {
        const auto other = elsewhere(work.own);
        if (other.isEmpty())
            return changeThese(work, doneBefore);
        background.run(
            [this, steps = work.steps, other] { return other.sorted(disk, steps); },
            [this, work, doneBefore](const OpenElsewhere::Sorted& sorted) {
                auto rest = work;
                rest.steps = sorted.steps;
                rest.leftOut = sorted.stay;
                changeThese(rest, doneBefore);
            });
    });
}

void SongDesk::changeThese(const FileWork& work, const std::vector<FileStep>& doneBefore)
{
    const auto tell = [this, work, doneBefore](SeveralFilesEnd end) {
        // Nothing more has happened then. When there is more to say than that, each file has a line of its own.
        if (end.inTheWay && (!doneBefore.empty() || !work.leftOut.empty() || !work.told.empty()))
            end = allStay(work.steps, *std::exchange(end.inTheWay, std::nullopt));
        end.done.insert(end.done.begin(), doneBefore.begin(), doneBefore.end());
        end.stayed.insert(end.stayed.end(), work.leftOut.begin(), work.leftOut.end());
        filesChanged(work, end);
    };
    if (work.steps.empty())
        return tell({});
    const auto waiting = std::ranges::find_if(work.steps, [&saveAs = work.own.openSaveAs](const FileStep& step) {
        return saveAs && saveAs->before == step.file;
    });
    if (waiting != work.steps.end()) // Another place would look as if that Save as had worked.
        return tell({.inTheWay = FileThatStays{*waiting, isBusyNow}});
    changeSeveral(work.steps,
                  {.onOtherThread = [this](auto look, auto seen) { background.run(look, seen); },
                   .doStep = work.doStep,
                   .disk = realDisk()},
                  tell);
}

void SongDesk::filesChanged(const FileWork& work, SeveralFilesEnd end)
{
    filesMayHaveChanged();
    auto rest = work;
    rest.steps = end.left();
    const auto isNews = !end.stayed.empty();
    end.stayed.insert(end.stayed.end(), work.told.begin(), work.told.end());
    const auto all = end.done.size() + end.stayed.size();
    if (!isNews || all < 2) { // About a single one, everybody has words of their own.
        work.then(end);
        return finishChangingFile();
    }
    // What has changed since the question needs a new one, and what is open in the other place stays anyway.
    std::erase_if(rest.steps, [&](const FileStep& step) {
        const auto isIt = [&step](const FileThatStays& file) { return file.step == step; };
        return std::ranges::any_of(work.leftOut, isIt) || std::ranges::any_of(end.stayed, [&](const auto& file) {
                   return isIt(file) && file.why.reason == DiskResult::notOurs;
               });
    });
    rest.leftOut.clear();
    rest.told = end.stayed; // If there is another message, it names them again.
    std::erase_if(rest.told, [&rest](const FileThatStays& file) {
        return std::ranges::find(rest.steps, file.step) != rest.steps.end();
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
    doWhatWaits();
    for (auto* own : allSongs())
        if (own->saveWaits)
            own->keeper->whenNoSaveRuns([this, own] { saveAtLast(*own); });
}

// After a crash

void SongDesk::askAboutNextCopy()
{
    const auto copy = leftCopies.front();
    leftCopies.erase(leftCopies.begin());
    ask(questions::recoverSong(copy),
        {[this, copy] { recover(copy); }, [this, copy] { deleteCopy(copy); }, [this] { finish(); }});
}

void SongDesk::recover(const LeftCopy& found)
{
    auto copy = found;
    if (copy.openAs == WhichSong::b) {
        copy.otherWorkStays = true; // Song A's keeper goes on with what else is in that folder.
        if (!isBOpen)
            makeSongB();
    }
    auto& own = copy.openAs == WhichSong::a ? songA : *songB;
    startWith(own);
    const auto title = toText(copy.title);
    const auto whyNoFile = std::make_shared<juce::String>();
    replaceSong(own,
                {.name = title,
                 .read =
                     [this, &own, copy, whyNoFile](const GiveSong& give) {
                         own.keeper->recover(copy, [this, &own, whyNoFile, give](const Result<ReadSong>& read) {
                             read ? withoutOthersFile(own, read.value(), whyNoFile, give) : give(read);
                         });
                     },
                 .couldNotRead = [title](const Error& error) { return questions::couldNotRecover(title, error); },
                 .comesIntoView = true,
                 .tellMore =
                     [this, &own, whyNoFile] {
                         if (whyNoFile->isNotEmpty())
                             ask(questions::cameBackWithoutFile(titleWithPlace(own), *whyNoFile), {});
                     }});
}

void SongDesk::withoutOthersFile(const OpenSong& own, const ReadSong& read, const std::shared_ptr<juce::String>& whyNot,
                                 const GiveSong& give)
{
    const auto file = read.origin.file;
    const auto other = elsewhere(own);
    whyNot->clear(); // It can be read twice, and by then the other song can have another file.
    if (file.empty() || other.isEmpty())
        return give(read);
    background.run([this, file, other] { return other.has(disk, file); },
                   [read, whyNot, place = other.place, give](LeadsToOpenSong isOther) {
                       auto song = read;
                       if (isOther != LeadsToOpenSong::no) {
                           const auto name = questions::quoted(fileOf(song.origin.file).getFileName());
                           *whyNot = questions::isOpenIn(name, place, isOther == LeadsToOpenSong::yes);
                           if (song.origin.keepOriginal && song.origin.protectedFile.empty())
                               song.origin.protectedFile = song.origin.file;
                           song.origin.file.clear();
                       }
                       give(song);
                   });
}

void SongDesk::deleteCopy(const LeftCopy& copy)
{
    songA.keeper->deleteCopy(copy, [this, copy](bool isGone) { // It has found them all, also those of B.
        if (isGone)
            return finish();
        ask(questions::copyNotDeleted(), {[this, copy] { deleteCopy(copy); }, [this] { finish(); }});
    });
}

Status SongDesk::openSongDirect(Song song, const juce::File& file, std::optional<Checksum> content,
                                const ReadReport& report)
{
    if (!canChangeSongs() || isSaving() || inView->isSavingAs())
        return Error{ErrorKind::refused, "Another song operation, save, or dialog is currently active."};

    std::filesystem::path resolved;
    if (file != juce::File{}) {
        resolved = disk.resolved(pathTo(file));
        if (elsewhere(*inView).hasOnceAnswered(disk, resolved) != LeadsToOpenSong::no)
            return Error{ErrorKind::refused, "This song file is already open in the other song slot."};
        if (song.name.empty())
            song.name = titleIn(file).substring(0, longestSongName).toStdString();
    }

    isPuttingSong = true;
    const Status opened = workspace.openSong(std::move(song), 0);
    isPuttingSong = false;
    modeChanged();
    if (!opened)
        return opened;

    editor.markSaved();
    SongOrigin origin{};
    if (file != juce::File{}) {
        origin.file = resolved;
        origin.content = content;
        origin.keepOriginal = report.keepOriginalSong();
        if (origin.keepOriginal)
            origin.protectedFile = origin.file;
    }
    inView->keeper->songOpened(editor.snapshot(), origin);
    inView->toldFile = inView->file();
    inView->openSaveAs.reset();
    inView->saveWaits = false;
    inView->newFileWaits.reset();
    inView->savingLosesParts = report.losesParts;
    ++openedSongs;
    if (file != juce::File{})
        ++openedFiles;
    changed();
    return Done{};
}

Result<juce::File> SongDesk::saveSongDirect(const std::optional<juce::File>& explicitPath,
                                            std::string_view serializedText)
{
    if (!canChangeSongs() || isSaving() || inView->isSavingAs())
        return Error{ErrorKind::refused, "Cannot save while another song operation, save, or dialog is active."};

    const juce::File currentFile = file();
    const juce::File target = explicitPath ? *explicitPath : currentFile;
    if (target == juce::File{})
        return Error{ErrorKind::refused,
                     "Current song has no file path yet. Provide a 'path' argument ending in .rib."};

    if (!isNamedLike(songFile, target.getFileName().toStdString()))
        return Error{ErrorKind::refused, "Target path must name a .rib song file."};

    const auto targetPath = pathTo(target);
    if (elsewhere(*inView).hasOnceAnswered(disk, targetPath) != LeadsToOpenSong::no)
        return Error{ErrorKind::refused, "Cannot overwrite a file that is open in the other song slot."};

    const auto currentPath =
        currentFile != juce::File{} ? disk.resolved(pathTo(currentFile)) : std::filesystem::path{};
    const bool sameAsCurrent =
        !currentPath.empty() && leadsToOpenSong(disk, targetPath, currentPath) == LeadsToOpenSong::yes;

    const auto protectedOriginal = inView->keeper->songToExport().original;
    const bool targetsProtectedOriginal =
        !protectedOriginal.empty() && leadsToOpenSong(disk, targetPath, protectedOriginal) != LeadsToOpenSong::no;
    const bool currentNeedsOther = needsOtherFile() || inView->keeper->nextSave() != NextSave::goesAhead;

    if (targetsProtectedOriginal || ((!explicitPath || sameAsCurrent) && currentNeedsOther))
        return Error{ErrorKind::refused,
                     "This song's original file is protected and must not be overwritten. Provide a distinct new .rib "
                     "path."};

    if (!sameAsCurrent && target.exists())
        return Error{ErrorKind::refused,
                     "Target file already exists and is not the currently open song. Choose a new .rib path."};

    if (target.isDirectory())
        return Error{ErrorKind::refused, "Target path is a directory."};

    const juce::File parent = target.getParentDirectory();
    if (parent != juce::File{} && !parent.exists() && !parent.createDirectory().wasOk())
        return Error{ErrorKind::cannotWrite,
                     ("Could not create parent folder: " + parent.getFullPathName()).toStdString()};

    juce::TemporaryFile temp{target};
    {
        auto stream = temp.getFile().createOutputStream();
        if (stream == nullptr || !stream->write(serializedText.data(), serializedText.size()))
            return Error{ErrorKind::cannotWrite,
                         ("Could not write temporary file for: " + target.getFullPathName()).toStdString()};
        stream->flush();
    }
    if (!temp.overwriteTargetFileWithTemporary())
        return Error{ErrorKind::cannotWrite,
                     ("Could not replace target file: " + target.getFullPathName()).toStdString()};

    const auto savedPath = disk.resolved(targetPath);
    editor.markSaved();
    SongOrigin origin{};
    origin.file = savedPath;
    origin.content = checksumOf(serializedText);
    inView->keeper->songOpened(editor.snapshot(), origin);
    inView->toldFile = inView->file();
    inView->openSaveAs.reset();
    inView->saveWaits = false;
    inView->savingLosesParts = false;
    changed();
    return fileOf(savedPath);
}

} // namespace iconsequence
