#include "SongBrowser.h"
#include "Paths.h"
#include "TypedPath.h"
#include "songfile/storage/FileNames.h"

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

juce::String nameOf(const std::filesystem::path& folder)
{
    return textFor(folder.has_filename() ? folder.filename() : folder); // The top of a drive has none.
}

Row rowOf(const Drive& drive)
{
    return {Row::Kind::drive, drive.folder, drive.name.empty() ? nameOf(drive.folder) : toText(drive.name)};
}

SaveProblem notMoved(DiskResult reason)
{
    return {SaveTrouble::other, cannotSave(reason), reason};
}

} // namespace

// Going somewhere

SongBrowser::SongBrowser(SongDesk& songDesk)
    : desk(songDesk),
      disk(songDesk.diskToBrowse()),
      openFile(pathTo(songDesk.file())),
      chosenFolder(pathTo(songDesk.chosenSongsFolder())),
      filesChanged(songDesk.filesChanged()),
      songsOpened(songDesk.songsOpened()),
      reader({.disk = disk.disk,
              .screen = [](auto work) { juce::MessageManager::callAsync(std::move(work)); },
              .nameOfDrive = disk.nameOfDrive})
{
    forFolder.changed = forSong.changed = forMove.changed = [this] { changes.sendChangeMessage(); };
    forSong.gaveUp = [this] {
        checking.forget(); // Nobody expects the song to open by then.
        refresh();         // The folder shows again when the drive does answer.
    };
    forMove.gaveUp = [this] {
        lookingToMove.forget();
        moveEnded(notMoved(DiskResult::unreachable));
    };
    desk.changes.addChangeListener(this);
    desk.chosenFolders().front()->changes.addChangeListener(this);
}

SongBrowser::~SongBrowser()
{
    desk.chosenFolders().front()->changes.removeChangeListener(this);
    desk.changes.removeChangeListener(this);
}

void SongBrowser::goHome()
{
    goTo(homeFolder(), Path{openFile});
    desk.lookForSongsFolder();
}

SongBrowser::Path SongBrowser::homeFolder() const
{
    if (!openFile.empty())
        return openFile.parent_path();
    const auto chosen = desk.chosenSongsFolder();
    return pathTo(chosen == juce::File{} ? desk.usualSongsFolder() : chosen);
}

bool SongBrowser::isAway() const
{
    const auto* row = chosen();
    return showsDrives || isLost || folder != homeFolder() || (row != nullptr && !isOpenSong(*row));
}

void SongBrowser::goTo(const Path& newFolder, const Path& toChoose)
{
    leave();
    folder = newFolder;
    chosenPath = toChoose;
    followsOpenSong = !toChoose.empty() && toChoose == openFile;
    showWaysOut();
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
    isLost = isRead = true;
    showWaysOut();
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

void SongBrowser::showWaysOut()
{
    parent = folderAbove(folder, disk.disk.drives()).value_or(Path{});
    waysOut = {{Row::Kind::above, folder / "..", ".."}};
    const auto usual = pathTo(desk.usualSongsFolder()), chosen = pathTo(desk.chosenSongsFolder());
    if (chosen.empty() || (folder != usual && folder != chosen))
        return;
    const auto isUsual = folder == usual;
    const auto& other = isUsual ? chosen : usual;
    if (other.parent_path() != folder) // Else it has a row of its own already.
        waysOut.push_back({.kind = Row::Kind::folder,
                           .path = other,
                           .name = isUsual ? "Chosen folder" : "Usual folder",
                           .where = textFor(other)});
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
    checking.forget();
    comparing.forget();
    forFolder.end();
    forSong.end();
    showsDrives = isLost = isReading = isRead = false;
    trouble.clear();
    parent.clear();
    waysOut.clear();
    all.clear();
    chosenPath.clear();
    lastMoved.reset();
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
    if (!checking.isWaiting())
        forSong.end();
    isReading = false;
    isRead = true;
    // The app makes the usual folder when it first saves a song there.
    const auto isYetToCome = found.state == State::notThere && folder == pathTo(desk.usualSongsFolder());
    trouble = isYetToCome ? juce::String{} : troubleWith(found.state);
    all = waysOut;
    std::ranges::move(rowsOf(found), std::back_inserter(all));
    const auto isChosen = [this](const Row& row) { return row.path == chosenPath; };
    if (chosenPath != openFile && std::ranges::none_of(all, isChosen))
        chosenPath.clear();
    findOpenSong();
    changes.sendChangeMessage();
}

juce::String SongBrowser::message() const
{
    for (const auto& text : {forFolder.text(), forSong.text()})
        if (text.isNotEmpty())
            return text;
    if (!isRead || all.size() > waysOut.size())
        return {};
    if (trouble.isNotEmpty())
        return trouble;
    if (desk.isLookingForOldSongs() && folder == pathTo(desk.usualSongsFolder()))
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
    followMove();
    const auto file = pathTo(desk.file());
    const auto isOther = std::exchange(openFile, file) != file;
    const auto isOtherSong = std::exchange(songsOpened, desk.songsOpened()) != desk.songsOpened();
    const auto mayBeOthers = std::exchange(filesChanged, desk.filesChanged()) != desk.filesChanged();
    if (isOther && !file.empty()) { // It was saved under a new name.
        const auto lastMove = lastMoved;
        goHome();
        if (lastMove && lastMove->whyNot)
            lastMoved = lastMove; // Nobody has gone on from there, and may not have seen yet that the song stays.
        return;
    }
    const auto chosenBefore = std::exchange(chosenFolder, pathTo(desk.chosenSongsFolder()));
    const auto isAtUsual = !showsDrives && !isLost && folder == pathTo(desk.usualSongsFolder());
    if (chosenBefore.empty() && !chosenFolder.empty() && openFile.empty() && isAtUsual && chosenPath.empty())
        return goHome(); // The chosen folder is back, and nobody has gone on from here.
    if (chosenBefore != chosenFolder && isAtUsual) {
        showWaysOut(); // The row that leads there comes or goes.
        refresh();
    }
    if (isOtherSong) { // A new one, which has no row.
        chosenPath.clear();
        followsOpenSong = false;
    }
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
        [&drive = disk.disk, alike, certain, open = openFile] {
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

std::filesystem::path SongBrowser::folderToSaveIn() const
{
    return isRead && !showsDrives && !isLost && trouble.isEmpty() ? folder : Path{};
}

const SongBrowser::Row* SongBrowser::otherSongCalled(const juce::String& name) const
{
    const auto found = std::ranges::find_if(all, [&, wanted = name.toStdString()](const Row& row) {
        return row.kind == Row::Kind::song && !isOpenSong(row) && isSameFileName(row.name.toStdString(), wanted);
    });
    return found != all.end() ? &*found : nullptr;
}

// The chosen row

void SongBrowser::choose(const Path& path)
{
    if (std::exchange(chosenPath, path) == path)
        return;
    followsOpenSong = false;
    lastMoved.reset();
    checking.forget(); // Somebody who goes on does not expect the last song to open any more.
    forSong.end();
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
    if (row != nullptr && row->kind == Row::Kind::above)
        goUp();
    else if (row != nullptr && row->kind != Row::Kind::song)
        goTo(Path{row->path});
    else
        check(row, [this](const juce::File& song) { desk.open(song); }, Reason::open);
}

void SongBrowser::deleteChosen()
{
    check(chosen(), [this](const juce::File& song) { desk.deleteSong(song); }, Reason::remove);
}

void SongBrowser::overwrite(const Row& song, const juce::String& remark)
{
    check(&song, [this, remark](const juce::File& file) { desk.overwrite(file, remark); }, Reason::overwrite);
}

// What comes after this uses the thread that saves, so a drive that does not answer must not get that far. And another
// program can have renamed or deleted the song.
void SongBrowser::check(const Row* row, std::function<void(const juce::File&)> then, Reason reason)
{
    if (row == nullptr || row->kind != Row::Kind::song || isOpenSong(*row))
        return;
    forSong.begin(disk);
    checking.ask(
        [&drive = disk.disk, song = row->path, open = openFile] {
            Checked found{.file = drive.resolved(song.parent_path()) / song.filename()};
            found.isThere = drive.look(found.file) == Found::file;
            if (found.isThere)
                found.isOpen = leadsToOpenSong(drive, found.file, open);
            return found;
        },
        [this, then = std::move(then), reason, open = openFile](const Checked& found) {
            forSong.end();
            changes.sendChangeMessage();
            const auto file = fileOf(found.file);
            if (!found.isThere) {
                refresh();
                return desk.ask(questions::songIsGone(file.getFileName()), {});
            }
            if (reason != Reason::open && found.isOpen == LeadsToOpenSong::yes)
                return refresh(); // Then it is marked.
            if (reason == Reason::remove && found.isOpen == LeadsToOpenSong::nobodyKnows)
                return desk.ask(questions::couldNotDelete(file.getFileName()), {});
            then(found.isOpen == LeadsToOpenSong::yes ? fileOf(open) : file);
        });
}

// Moving a song

SongBrowser::Path SongBrowser::folderBehind(const Row& row) const
{
    if (isMoving)
        return {}; // One after the other.
    return row.kind == Row::Kind::folder ? row.path : row.kind == Row::Kind::above ? parent : Path{};
}

// As in check(), a drive that does not answer must not get as far as the thread that saves.
void SongBrowser::moveSong(const Path& song, const Row& onto)
{
    const auto target = folderBehind(onto);
    if (target.empty())
        return;
    isMoving = true;
    // Both the usual and the chosen folder can be called Songs, so those go by the names of their rows.
    nowMoving = {.name = textFor(song.stem()), .folder = onto.where.isEmpty() ? nameOf(target) : onto.name};
    lastMoved.reset();
    changes.sendChangeMessage();
    forMove.begin(disk, true);
    lookingToMove.ask(
        [&drive = disk.disk, song, target, open = openFile] { return lookBeforeMove(drive, song, target, open); },
        [this, song](const ToMove& now) {
            forMove.end();
            if (now.found != DiskResult::done) {
                refresh();
                return moveEnded(notMoved(now.found));
            }
            movesTo = now.folder;
            desk.moveSongs({fileOf(now.song)}, fileOf(now.folder),
                           [this, isHere = std::weak_ptr{life}](const SeveralFilesEnd& end) {
                               if (isHere.expired())
                                   return;
                               auto stays = end.inTheWay;
                               if (!end.stayed.empty())
                                   stays = end.stayed.front();
                               moveEnded(stays ? std::optional{stays->why} : std::nullopt);
                           });
        });
}

SongBrowser::ToMove SongBrowser::lookBeforeMove(Disk& drive, const Path& song, const Path& target, const Path& open)
{
    ToMove now{.song = drive.resolved(song.parent_path()) / song.filename(), .folder = drive.resolved(target)};
    const auto file = drive.look(now.song);
    if (file == Found::unreachable || drive.look(now.folder) != Found::folder)
        now.found = DiskResult::unreachable;
    else
        now.found = file == Found::file ? DiskResult::done : DiskResult::missing;
    // The desk knows the open song by its own path. A link to it is not the song.
    if (now.found == DiskResult::done && !drive.isLink(now.song) &&
        leadsToOpenSong(drive, now.song, open) == LeadsToOpenSong::yes)
        now.song = open;
    return now;
}

void SongBrowser::moveEnded(const std::optional<SaveProblem>& whyNot)
{
    followMove();
    isMoving = false;
    movesTo.clear();
    lastMoved = nowMoving;
    lastMoved->whyNot = whyNot;
    changes.sendChangeMessage();
}

// Nobody has gone anywhere when the open song gets another place with the others, so this is no reason to go there.
void SongBrowser::followMove()
{
    const auto file = pathTo(desk.file());
    if (isMoving && !movesTo.empty() && file == movesTo / openFile.filename())
        openFile = file;
}

} // namespace iconsequence
