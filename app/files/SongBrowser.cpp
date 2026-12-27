#include "SongBrowser.h"
#include "Paths.h"
#include "TypedPath.h"

namespace iconsequence {

namespace {
using Row = SongBrowser::Row;
using State = FolderContents::State;

const juce::String notThere = "This folder is not there. It may have been moved, renamed or deleted.";

juce::String troubleWith(State state)
{
    switch (state) {
    case State::read:
    case State::stopped:
    case State::isFile:
        return {};
    case State::notThere:
        return notThere;
    case State::outOfReach:
        return "This drive is not connected. Connect it, then open the folder again.";
    case State::notAllowed:
#if JUCE_MAC
        return "macOS does not let RibBit open this folder. You can allow it in System Settings, under Privacy & "
               "Security, Files & Folders.";
#else
        return "Windows does not let RibBit open this folder.";
#endif
    case State::failed:
        break;
    }
    return "RibBit could not read this folder. Try again, or choose another one.";
}

juce::String textFor(const std::filesystem::path& path)
{
    return toText(textOf(path));
}

std::vector<Row> rowsOf(const FolderContents& found)
{
    std::vector<Row> rows;
    rows.reserve(found.folders.size() + found.songs.size());
    for (const auto& folder : found.folders)
        rows.push_back({Row::Kind::folder, folder, textFor(folder.filename())});
    for (const auto& song : found.songs)
        rows.push_back({Row::Kind::song, song.file, textFor(song.file.stem()), song.changed, song.leadsTo});
    return rows;
}

// A link whose song has gone is still there itself, so that somebody can delete it.
bool leadsToSong(Disk& disk, const std::filesystem::path& file)
{
    const auto real = disk.resolved(file);
    if (real != file)
        return disk.look(real) == Found::file;
    return !disk.isLink(file) || disk.sizeOf(file).has_value();
}

Row rowOf(const Drive& drive)
{
    const auto name = drive.folder.has_filename() ? drive.folder.filename() : drive.folder;
    return {Row::Kind::drive, drive.folder, drive.name.empty() ? textFor(name) : toText(drive.name)};
}

} // namespace

// A drive that takes long

void SongBrowser::Wait::begin(const BrowsedDisk& times, bool isQuiet)
{
    says = Says::nothing;
    millisecondsMore = isQuiet ? 0 : times.millisecondsUntilNoAnswer - times.millisecondsUntilReading;
    startTimer(isQuiet ? times.millisecondsUntilNoAnswer : times.millisecondsUntilReading);
}

void SongBrowser::Wait::end()
{
    stopTimer();
    says = Says::nothing;
}

juce::String SongBrowser::Wait::text() const
{
    switch (says) {
    case Says::nothing:
        break;
    case Says::reading:
        return juce::String::fromUTF8("Reading\xe2\x80\xa6");
    case Says::noAnswer:
        return "This drive does not answer. You can go on with another folder.";
    }
    return {};
}

void SongBrowser::Wait::timerCallback()
{
    const auto goesOn = millisecondsMore > 0;
    says = goesOn ? Says::reading : Says::noAnswer;
    goesOn ? startTimer(std::exchange(millisecondsMore, 0)) : stopTimer();
    changed();
}

// Going somewhere

SongBrowser::SongBrowser(SongDesk& songDesk)
    : desk(songDesk),
      disk(songDesk.diskToBrowse()),
      openFile(pathTo(songDesk.file())),
      filesChanged(songDesk.filesChanged()),
      reader({.disk = disk.disk,
              .screen = [](auto work) { juce::MessageManager::callAsync(std::move(work)); },
              .nameOfDrive = disk.nameOfDrive})
{
    forFolder.changed = waiting.becameLong = [this] { changes.sendChangeMessage(); };
    desk.changes.addChangeListener(this);
}

SongBrowser::~SongBrowser()
{
    desk.changes.removeChangeListener(this);
}

void SongBrowser::goHome()
{
    openFile.empty() ? goTo(pathTo(desk.songsFolder())) : goTo(openFile.parent_path(), openFile);
}

void SongBrowser::goTo(const Path& newFolder, const Path& toChoose)
{
    leave();
    folder = newFolder;
    chosenPath = toChoose;
    followsOpenSong = !toChoose.empty() && toChoose == openFile;
    if (folder.empty()) { // The app has no folder for songs.
        isRead = true;
        return;
    }
    forFolder.begin(disk);
    read();
}

void SongBrowser::goToTyped(const juce::String& typed)
{
    if (typed.trim().isEmpty())
        return showsDrives ? showDrives({}) : goTo(Path{folder});
    const auto home = juce::File::getSpecialLocation(juce::File::userHomeDirectory);
    const auto path =
        wholePath(typed.toStdString(), {.folder = textOf(folder), .home = home.getFullPathName().toStdString()});
    if (!path.empty())
        return goTo(pathOf(path));
    const auto visitsBefore = visited; // What was typed stays, so that it can be put right.
    leave();
    visited = visitsBefore;
    trouble = notThere;
    isRead = true;
}

void SongBrowser::goUp()
{
    if (showsDrives)
        return;
    const auto from = folder;
    if (const auto above = folderAbove(from, disk.disk.drives()))
        goTo(*above, from);
    else
        showDrives(from);
}

void SongBrowser::showDrives(const Path& toChoose)
{
    leave();
    folder.clear();
    showsDrives = true;
    chosenPath = toChoose;
    isRead = true;
    reader.readDrives([this](const std::vector<Drive>& drives) {
        all.clear();
        for (const auto& drive : drives)
            all.push_back(rowOf(drive));
        changes.sendChangeMessage();
    });
}

void SongBrowser::leave()
{
    reader.stop();
    stopChecking();
    comparing.forget();
    forFolder.end();
    showsDrives = isReading = isRead = false;
    trouble.clear();
    all.clear();
    chosenPath.clear();
    followsOpenSong = false;
    openRows.clear();
    ++visited;
    changes.sendChangeMessage();
}

void SongBrowser::refresh()
{
    if (showsDrives || folder.empty())
        return;
    if (!forFolder.isOn())
        forFolder.begin(disk, true);
    read();
}

void SongBrowser::read()
{
    isReading = true;
    reader.read(folder, [this](const FolderContents& found) { show(found); });
}

void SongBrowser::show(const FolderContents& found)
{
    if (found.state == State::isFile)
        return goTo(Path{folder.parent_path()}, Path{folder});
    forFolder.end();
    isReading = false;
    isRead = true;
    // The app makes the Songs folder when it first saves a song.
    const auto isYetToCome = found.state == State::notThere && folder == pathTo(desk.songsFolder());
    trouble = isYetToCome ? juce::String{} : troubleWith(found.state);
    all = rowsOf(found);
    const auto isChosen = [this](const Row& row) { return row.path == chosenPath; };
    if (chosenPath != openFile && std::ranges::none_of(all, isChosen))
        chosenPath.clear();
    findOpenSong();
    changes.sendChangeMessage();
}

juce::String SongBrowser::message() const
{
    if (const auto text = forFolder.text(); text.isNotEmpty())
        return text;
    if (!isRead || !all.empty())
        return {};
    if (trouble.isNotEmpty())
        return trouble;
    if (desk.isLookingForOldSongs() && folder == pathTo(desk.songsFolder()))
        return juce::String::fromUTF8("Looking for your songs\xe2\x80\xa6\nYou can work meanwhile.");
    return "No folders or songs here.";
}

juce::String SongBrowser::pathText() const
{
    return textFor(folder);
}

// The open song

void SongBrowser::changeListenerCallback(juce::ChangeBroadcaster*)
{
    const auto file = pathTo(desk.file());
    const auto isOther = std::exchange(openFile, file) != file;
    const auto mayBeOthers = std::exchange(filesChanged, desk.filesChanged()) != desk.filesChanged();
    if (isOther && !file.empty())
        return goHome(); // It was saved under a new name.
    if (isOther)
        findOpenSong();
    if (mayBeOthers)
        refresh();
    changes.sendChangeMessage();
}

void SongBrowser::findOpenSong()
{
    comparing.forget();
    std::vector<Path> certain, marked, alike;
    for (const auto& row : all) {
        if (openFile.empty() || row.kind != Row::Kind::song)
            continue;
        const auto& real = row.leadsTo.empty() ? row.path : row.leadsTo;
        const auto isCertain = row.path == openFile || real == openFile;
        if (!isCertain && !haveSameName(real, openFile))
            continue;
        (isCertain ? certain : alike).push_back(row.path);
        if (isCertain || isOpenSong(row)) // One that is marked stays so until the drive has answered.
            marked.push_back(row.path);
    }
    markOpenSong(marked);
    if (alike.empty())
        return;
    comparing.ask(
        [&drive = disk.disk, alike, certain, open = desk.fileAsSeen()] {
            auto found = certain;
            for (const auto& song : alike)
                if (leadsToOpenSong(drive, song, open) == LeadsToOpenSong::yes)
                    found.push_back(song);
            return found;
        },
        [this](const std::vector<Path>& rows) { markOpenSong(rows); });
}

void SongBrowser::markOpenSong(std::vector<Path> rows)
{
    openRows = std::move(rows);
    const auto chooseFirst = [this](const auto& isWanted) {
        const auto found = std::ranges::find_if(all, [&](const Row& row) { return isOpenSong(row) && isWanted(row); });
        if (found == all.end())
            return false;
        chosenPath = found->path;
        return true;
    };
    if (followsOpenSong && !chooseFirst([](const Row& row) { return row.leadsTo.empty(); }))
        chooseFirst([](const Row&) { return true; });
    changes.sendChangeMessage();
}

// The chosen row

void SongBrowser::choose(const Path& path)
{
    if (std::exchange(chosenPath, path) == path)
        return;
    followsOpenSong = false;
    stopChecking(); // Somebody who goes on does not expect the last song to open any more.
    changes.sendChangeMessage();
}

const Row* SongBrowser::chosen() const
{
    const auto found = std::ranges::find(rows(), chosenPath, &Row::path);
    return found == rows().end() ? nullptr : &*found;
}

void SongBrowser::openChosen()
{
    const auto* row = chosen();
    if (row != nullptr && row->kind != Row::Kind::song)
        goTo(Path{row->path});
    else
        check([this](const juce::File& song) { desk.open(song); }, false);
}

void SongBrowser::deleteChosen()
{
    check([this](const juce::File& song) { desk.deleteSong(song); }, true);
}

// A drive that does not answer at all must not get any further, because the whole desk would wait for it. And another
// program can have renamed or deleted the song.
void SongBrowser::check(const ThenWithSong& then, bool isDelete)
{
    const auto* row = chosen();
    if (row == nullptr || row->kind != Row::Kind::song || isOpenSong(*row) || waitsForDrive() != nullptr)
        return;
    stopChecking();
    const auto song = fileOf(row->path);
    waiting.begin(isDelete ? questions::waitsToDelete(song) : questions::waitsToOpen(song),
                  disk.millisecondsUntilReading);
    checking.ask(
        {disk.millisecondsUntilNoAnswer},
        [&drive = disk.disk, song = row->path, leadsTo = row->leadsTo, open = desk.fileAsSeen(),
         isDelete](const DriveQuestions::HasAnswered&) {
            Checked found{.file = drive.resolved(song.parent_path()) / song.filename()};
            if (drive.look(found.file) != Found::file)
                found.notThere = found.file;
            else if (!isDelete && !leadsToSong(drive, found.file))
                found.notThere = leadsTo.empty() ? found.file : leadsTo;
            else
                found.look = lookForOpenSong(drive, found.file, open);
            return found;
        },
        [this, then, isDelete, song = row->path](const std::optional<Checked>& found) {
            if (found && !found->file.empty() && found->notThere.empty())
                return compare(song, *found, then, isDelete);
            const auto isGone = found && !found->notThere.empty();
            stopChecking();
            refresh(); // The folder shows again when the drive does answer.
            desk.ask(isGone ? questions::songIsGone(fileOf(found->notThere).getFileName())
                            : questions::songsDriveDoesNotAnswer(),
                     {});
        });
}

// The drive of the song has answered. That of the open one may not. Open does not need to know for certain, so if the
// two are on different drives, it goes on before anybody notices that it waits.
void SongBrowser::compare(const Path& row, const Checked& song, const ThenWithSong& then, bool isDelete)
{
    const auto decide = [this, row, song, then, isDelete](LeadsToOpenSong leads) {
        stopChecking();
        if (leads == LeadsToOpenSong::yes)
            showAsOpen(row);
        else if (isDelete && leads == LeadsToOpenSong::nobodyKnows)
            desk.ask(questions::mayBeOpenSong(fileOf(song.file)), {});
        else
            then(fileOf(song.file));
    };
    if (song.look.leads != LeadsToOpenSong::nobodyKnows)
        return decide(song.look.leads);
    const auto isHurried = song.look.isOnOtherDrive && !isDelete;
    checking.ask(
        {isHurried ? disk.millisecondsUntilReading : disk.millisecondsUntilNoAnswer},
        [&drive = disk.disk, file = song.file, open = desk.fileAsSeen()](const DriveQuestions::HasAnswered&) {
            return leadsToOpenSong(drive, file, open);
        },
        [decide](std::optional<LeadsToOpenSong> leads) { decide(leads.value_or(LeadsToOpenSong::nobodyKnows)); });
}

void SongBrowser::stopChecking()
{
    checking.forget();
    waiting.end();
    changes.sendChangeMessage();
}

// The list did not know it yet, or a link leads to it only since then.
void SongBrowser::showAsOpen(const Path& row)
{
    auto rows = openRows;
    rows.push_back(row);
    markOpenSong(std::move(rows));
    refresh();
}

} // namespace iconsequence
