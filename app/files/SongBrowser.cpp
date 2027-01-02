#include "SongBrowser.h"
#include "Paths.h"
#include "TypedPath.h"
#include "songfile/storage/FileNames.h"
#include "songfile/storage/VersionName.h"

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

// Each song once, with all its versions. The folders come first, as they are.
std::vector<Row> withVersions(const std::vector<Row>& files)
{
    const auto firstSong = std::ranges::find(files, Row::Kind::song, &Row::kind);
    std::vector<Row> rows{files.begin(), firstSong};
    std::vector<NamedSongFile> names;
    for (auto song = firstSong; song != files.end(); ++song)
        names.push_back({textOf(song->path.stem()), song->changed});
    const auto fileAt = [&](size_t place) -> const Row& { return firstSong[static_cast<std::ptrdiff_t>(place)]; };
    for (const auto& song : songsWithVersions(names)) {
        auto& row = rows.emplace_back(fileAt(song.newest()));
        row.name = toText(song.name);
        if (song.versions.size() > 1)
            for (const auto version : song.versions)
                row.versions.push_back(fileAt(version).path);
    }
    return rows;
}

FolderReader::Parts partsOf(const BrowsedDisk& disk)
{
    return {.disk = disk.disk,
            .screen = [](auto work) { juce::MessageManager::callAsync(std::move(work)); },
            .nameOfDrive = disk.nameOfDrive,
            .isNoSong = disk.isNoSong};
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

juce::String SongBrowser::Row::fileName() const
{
    return textFor(path.stem());
}

// Going somewhere

SongBrowser::SongBrowser(SongDesk& songDesk)
    : desk(songDesk),
      disk(songDesk.diskToBrowse()),
      openFile(pathTo(songDesk.file())),
      otherSong(songDesk.otherSong()),
      chosenFolder(pathTo(songDesk.chosenSongsFolder())),
      filesChanged(songDesk.filesChanged()),
      songsOpened(songDesk.songsOpened()),
      inView(songDesk.songInView()),
      reader(partsOf(disk)),
      homeReader(partsOf(disk))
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

// In the folder that is shown already. Its rows stay in sight while it is read again.
void SongBrowser::chooseOpenSong()
{
    stopChecking();
    lastMoved.reset();
    chosenPath = openFile;
    followsOpenSong = true;
    ++visited;
    findOpenSongs();
    refresh();
}

void SongBrowser::goTo(const Path& newFolder, const Path& toChoose)
{
    leave();
    folder = newFolder;
    chosenPath = toChoose;
    followsOpenSong = !toChoose.empty() && toChoose == openFile;
    showWaysOut();
    lookBesideOpenSong();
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

void SongBrowser::showWaysOut(bool isChosenFolder)
{
    parent = folderAbove(folder, disk.disk.drives()).value_or(Path{});
    waysOut = {{Row::Kind::above, folder / "..", ".."}};
    const auto usual = pathTo(desk.usualSongsFolder()), chosen = pathTo(desk.chosenSongsFolder());
    if (chosen.empty())
        return;
    if (folder != usual && folder != chosen && !isChosenFolder) {
        // Opening a song resolves links in its folder. The setting keeps the original path.
        if (showsFolderOfOpenSong())
            comparingFolder.ask(
                [&drive = disk.disk, here = folder, chosen] { return isOneFolder(drive, here, chosen); },
                [this, chosen](bool same) {
                    if (same && chosen == pathTo(desk.chosenSongsFolder())) {
                        showWaysOut(true);
                        makeRows();
                        changes.sendChangeMessage();
                    }
                });
        return;
    }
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
    comparingFolder.forget();
    comparing.forget();
    forFolder.end();
    stopChecking();
    showsDrives = isLost = isReading = isRead = false;
    trouble.clear();
    parent.clear();
    waysOut.clear();
    inFolder.clear();
    all.clear();
    chosenPath.clear();
    lastMoved.reset();
    followsOpenSong = false;
    openRows.clear();
    otherRows.clear();
    ++visited;
    changes.sendChangeMessage();
}

// Somebody who goes on does not expect the last song to open any more. But when only the other song comes into view,
// what was pressed goes ahead for the one before.
void SongBrowser::stopChecking()
{
    if (keepsChecking)
        return;
    checking.forget();
    forSong.end();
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

void SongBrowser::setVersionMode(bool isOn)
{
    if (isGrouped == isOn)
        return;
    const auto* before = chosen();
    if (before != nullptr && before->kind == Row::Kind::song) {
        const auto open = openFileIn(*before);
        chosenPath = open.empty() ? before->path : Path{open};
    }
    isGrouped = isOn;
    if (!showsDrives && isRead)
        makeRows();
    lookBesideOpenSong();
    changes.sendChangeMessage();
}

void SongBrowser::makeRows()
{
    all = waysOut;
    std::ranges::move(isGrouped ? withVersions(inFolder) : inFolder, std::back_inserter(all));
}

void SongBrowser::show(const FolderContents& contents)
{
    if (contents.state == State::isFile)
        return goTo(Path{folder.parent_path()}, Path{folder});
    forFolder.end();
    if (!checking.isWaiting())
        forSong.end();
    isReading = false;
    isRead = true;
    // The app makes the usual folder when it first saves a song there.
    const auto isYetToCome = contents.state == State::notThere && folder == pathTo(desk.usualSongsFolder());
    trouble = isYetToCome ? juce::String{} : troubleWith(contents.state);
    inFolder = rowsOf(contents);
    makeRows();
    if (showsFolderOfOpenSong())
        noteBesideOpenSong(folder, contents.songs);
    const auto isChosen = [this](const Row& row) { return row.stands(chosenPath); };
    if (chosenPath != openFile && std::ranges::none_of(all, isChosen))
        chosenPath.clear();
    findOpenSongs();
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

// The versions of the open song belong to it wherever somebody looks around meanwhile.
void SongBrowser::lookBesideOpenSong()
{
    if (!isGrouped || openFile.empty() || showsFolderOfOpenSong())
        return;
    isReadingHome = true;
    homeReader.read(openFile.parent_path(), [this, itsFolder = openFile.parent_path()](const FolderContents& contents) {
        isReadingHome = false;
        noteBesideOpenSong(itsFolder, contents.songs);
        changes.sendChangeMessage();
    });
}

void SongBrowser::noteBesideOpenSong(const Path& itsFolder, const std::vector<FolderContents::SongHere>& songs)
{
    besideOpen.folder = itsFolder;
    besideOpen.files.clear();
    std::ranges::transform(songs, std::back_inserter(besideOpen.files), &FolderContents::SongHere::file);
}

std::vector<std::filesystem::path> SongBrowser::songsBesideOpenOne() const
{
    const auto isRight = isGrouped && !openFile.empty() && besideOpen.folder == openFile.parent_path();
    return isRight ? besideOpen.files : std::vector<Path>{};
}

void SongBrowser::changeListenerCallback(juce::ChangeBroadcaster*)
{
    followMove();
    const auto file = pathTo(desk.file());
    const auto isOther = std::exchange(openFile, file) != file;
    const auto isOtherSong = std::exchange(songsOpened, desk.songsOpened()) != desk.songsOpened();
    const auto mayBeOthers = std::exchange(filesChanged, desk.filesChanged()) != desk.filesChanged();
    const auto isFromOtherPlace = std::exchange(inView, desk.songInView()) != desk.songInView();
    const auto otherBefore = std::exchange(otherSong, desk.otherSong());
    if (isFromOtherPlace)
        std::swap(openRows, otherRows);
    if (isOther && !file.empty()) { // It was saved under a new name, or it is the other one of two.
        const auto lastMove = lastMoved;
        const juce::ScopedValueSetter<bool> goesAhead{keepsChecking, isFromOtherPlace};
        isFromOtherPlace && folderToSaveIn() == openFile.parent_path() ? chooseOpenSong() : goHome();
        if (lastMove && lastMove->whyNot)
            lastMoved = lastMove; // Nobody has gone on from there, and may not have seen yet that the song stays.
        return;
    }
    const auto chosenBefore = std::exchange(chosenFolder, pathTo(desk.chosenSongsFolder()));
    const auto isAtUsual = !showsDrives && !isLost && folder == pathTo(desk.usualSongsFolder());
    if (chosenBefore.empty() && !chosenFolder.empty() && openFile.empty() && isAtUsual && chosenPath.empty() &&
        !hasPathDraft())
        return goHome(); // The chosen folder is back, and nobody has gone on from here.
    if (chosenBefore != chosenFolder && isAtUsual) {
        showWaysOut(); // The row that leads there comes or goes.
        refresh();
    }
    if (isOtherSong) { // A new one, which has no row.
        chosenPath.clear();
        followsOpenSong = false;
    }
    if (isOther || otherBefore.files != otherSong.files)
        findOpenSongs();
    if (mayBeOthers) {
        refresh();
        lookBesideOpenSong();
    }
    changes.sendChangeMessage();
}

// The rows that lead to an open song. The drive has to say so for those that only have the same name.
struct SongBrowser::RowsOfSong {
    std::vector<Path> files; // Of the song.
    std::vector<Path> certain, alike, marked;

    std::vector<Path> askAbout(Disk& drive) const
    {
        auto found = certain;
        std::ranges::copy_if(alike, std::back_inserter(found), [&](const Path& row) {
            return std::ranges::any_of(
                files, [&](const Path& file) { return leadsToOpenSong(drive, row, file) == LeadsToOpenSong::yes; });
        });
        return found;
    }
};

SongBrowser::RowsOfSong SongBrowser::rowsLeadingTo(const std::vector<Path>& files,
                                                   const std::vector<Path>& markedBefore) const
{
    RowsOfSong found{.files = files, .certain = {}, .alike = {}, .marked = {}};
    for (const auto& row : inFolder) {
        if (row.kind != Row::Kind::song)
            continue;
        const auto& real = row.leadsTo.empty() ? row.path : row.leadsTo;
        const auto isIt = [&](const Path& file) { return row.path == file || real == file; };
        const auto isCertain = std::ranges::any_of(files, isIt);
        if (!isCertain && std::ranges::none_of(files, [&](const Path& file) { return haveSameName(real, file); }))
            continue;
        (isCertain ? found.certain : found.alike).push_back(row.path);
        // One that is marked stays so until the drive has answered.
        if (isCertain || std::ranges::find(markedBefore, row.path) != markedBefore.end())
            found.marked.push_back(row.path);
    }
    return found;
}

void SongBrowser::findOpenSongs()
{
    comparing.forget();
    const auto ofOpen = rowsLeadingTo(openFile.empty() ? std::vector<Path>{} : std::vector{openFile}, openRows);
    const auto ofOther = rowsLeadingTo(otherSong.files, otherRows);
    otherRows = ofOther.marked;
    markOpenSong(ofOpen.marked);
    if (ofOpen.alike.empty() && ofOther.alike.empty())
        return;
    comparing.ask([&drive = disk.disk, ofOpen,
                   ofOther] { return std::pair{ofOpen.askAbout(drive), ofOther.askAbout(drive)}; },
                  [this](const auto& found) {
                      otherRows = found.second;
                      markOpenSong(found.first);
                  });
}

void SongBrowser::markOpenSong(std::vector<Path> rows)
{
    openRows = std::move(rows);
    const auto chooseFirst = [this](const auto& isWanted) {
        const auto isRight = [&](const Row& row) { return isOpenSong(row) && isWanted(row); };
        const auto open = std::ranges::find_if(inFolder, isRight);
        if (open == inFolder.end())
            return false;
        chosenPath = open->path;
        return true;
    };
    if (followsOpenSong && !chooseFirst([](const Row& row) { return row.leadsTo.empty(); }))
        chooseFirst([](const Row&) { return true; });
    changes.sendChangeMessage();
}

SongBrowser::Path SongBrowser::fileAmong(const std::vector<Path>& files, const Row& row)
{
    const auto file = std::ranges::find_if(files, [&row](const Path& each) { return row.stands(each); });
    return file != files.end() ? *file : Path{};
}

bool SongBrowser::canOpen(const Row& row) const
{
    return row.kind != Row::Kind::song || std::ranges::find(openRows, row.path) == openRows.end();
}

bool SongBrowser::canDelete(const Row& row) const
{
    const auto isFree = [this](const Path& file) { return std::ranges::find(otherRows, file) == otherRows.end(); };
    return row.kind == Row::Kind::song && !isOpenSong(row) && std::ranges::any_of(row.files(), isFree);
}

bool SongBrowser::canOverwrite(const Row& row) const
{
    return std::ranges::find(otherRows, row.path) == otherRows.end();
}

std::filesystem::path SongBrowser::folderToSaveIn() const
{
    return isRead && !showsDrives && !isLost && trouble.isEmpty() ? folder : Path{};
}

const SongBrowser::Row* SongBrowser::otherSongCalled(const juce::String& name) const
{
    const auto other = std::ranges::find_if(inFolder, [&, wanted = name.toStdString()](const Row& row) {
        return row.kind == Row::Kind::song && !isOpenSong(row) && isSameFileName(row.name.toStdString(), wanted);
    });
    return other != inFolder.end() ? &*other : nullptr;
}

// The chosen row

void SongBrowser::choose(const Path& path)
{
    if (std::exchange(chosenPath, path) == path)
        return;
    followsOpenSong = false;
    lastMoved.reset();
    stopChecking();
    changes.sendChangeMessage();
}

const Row* SongBrowser::chosen() const
{
    const auto row = std::ranges::find_if(rows(), [this](const Row& each) { return each.stands(chosenPath); });
    return row == rows().end() ? nullptr : &*row;
}

void SongBrowser::openChosen()
{
    const auto* row = chosen();
    if (row != nullptr && row->kind == Row::Kind::above)
        goUp();
    else if (row != nullptr && row->kind != Row::Kind::song)
        goTo(Path{row->path});
    else
        check(row, [this](const auto& files, WhichSong place) { desk.open(files.back(), place); }, Reason::open);
}

void SongBrowser::newFromChosen()
{
    check(
        chosen(), [this](const auto& files, WhichSong place) { desk.newFromFile(files.back(), place); },
        Reason::newFromFile);
}

void SongBrowser::setDefaultChosen()
{
    const auto* row = chosen();
    if (row == nullptr || row->kind != Row::Kind::song)
        return;
    desk.setDefaultTemplate(fileOf(row->leadsTo.empty() ? row->path : row->leadsTo));
}

void SongBrowser::deleteChosen()
{
    if (const auto* row = chosen())
        check(
            row,
            [this, song = row->name](const auto& files, WhichSong place) { desk.deleteVersions(song, files, place); },
            Reason::remove);
}

void SongBrowser::overwrite(const Row& song, const juce::String& remark)
{
    check(
        &song, [this, remark](const auto& files, WhichSong place) { desk.overwrite(files.back(), remark, place); },
        Reason::overwrite);
}

// What comes after this uses the thread that saves, so a drive that does not answer must not get that far. And another
// program can have renamed or deleted the song.
void SongBrowser::check(const Row* row, ThenDo then, Reason reason)
{
    const auto isAllowed = row != nullptr && row->kind == Row::Kind::song &&
                           (reason == Reason::open          ? canOpen(*row)
                            : reason == Reason::newFromFile ? true
                                                            : !isOpenSong(*row));
    if (!isAllowed)
        return;
    const auto files = reason == Reason::remove ? row->files() : std::vector{row->path};
    forSong.begin(disk);
    checking.ask([&drive = disk.disk, files, open = openFile] { return lookBefore(drive, files, open); },
                 [this, then = std::move(then), reason, open = openFile, newest = row->path,
                  place = inView](const Checked& now) {
                     forSong.end();
                     changes.sendChangeMessage();
                     const auto name = fileOf(newest).getFileName();
                     if (now.files.empty()) {
                         refresh();
                         return desk.ask(questions::songIsGone(name), {});
                     }
                     if (reason != Reason::open && reason != Reason::newFromFile &&
                         now.isOpen == LeadsToOpenSong::yes)
                         return refresh(); // Then it is marked.
                     if (reason == Reason::remove && now.isOpen == LeadsToOpenSong::nobodyKnows)
                         return desk.ask(questions::couldNotDelete(name), {});
                     if (now.isOpen == LeadsToOpenSong::yes)
                         return then({fileOf(open)}, place);
                     std::vector<juce::File> there;
                     std::ranges::transform(now.files, std::back_inserter(there), fileOf);
                     then(there, place);
                 });
}

SongBrowser::Checked SongBrowser::lookBefore(Disk& drive, const std::vector<Path>& files, const Path& open)
{
    Checked now;
    const auto itsFolder = drive.resolved(files.front().parent_path());
    for (const auto& song : files) {
        const auto file = itsFolder / song.filename();
        if (drive.look(file) != Found::file)
            continue;
        now.files.push_back(file);
        if (const auto isOpen = leadsToOpenSong(drive, file, open);
            isOpen == LeadsToOpenSong::yes || now.isOpen == LeadsToOpenSong::no)
            now.isOpen = isOpen;
    }
    return now;
}

// Moving a song

SongBrowser::Path SongBrowser::folderBehind(const Row& row) const
{
    if (isMoving)
        return {}; // One after the other.
    return row.kind == Row::Kind::folder ? row.path : row.kind == Row::Kind::above ? parent : Path{};
}

// As in check(), a drive that does not answer must not get as far as the thread that saves.
void SongBrowser::moveSong(const Row& song, const Row& onto)
{
    const auto target = folderBehind(onto);
    if (target.empty())
        return;
    isMoving = true;
    const auto files = song.files();
    // Both the usual and the chosen folder can be called Songs, so those go by the names of their rows.
    nowMoving = {.name = files.size() > 1 ? song.name : song.fileName(),
                 .folder = onto.where.isEmpty() ? nameOf(target) : onto.name,
                 .files = static_cast<int>(files.size())};
    lastMoved.reset();
    changes.sendChangeMessage();
    forMove.begin(disk, true);
    const auto mayMakeUsual = onto.where.isNotEmpty() && target == pathTo(desk.usualSongsFolder());
    lookingToMove.ask(
        [&drive = disk.disk, files, target, open = openFile, mayMakeUsual] {
            return lookBeforeMove(drive, files, target, open, mayMakeUsual);
        },
        [this, place = inView](const ToMove& now) {
            forMove.end();
            if (now.found != DiskResult::done) {
                refresh();
                return moveEnded(notMoved(now.found));
            }
            movesTo = now.folder;
            nowMoving.files = static_cast<int>(now.files.size());
            if (nowMoving.files == 1)
                nowMoving.name = textFor(now.files.front().stem());
            std::vector<juce::File> songs;
            std::ranges::transform(now.files, std::back_inserter(songs), fileOf);
            const auto tell = [this, isHere = std::weak_ptr{life}](const SeveralFilesEnd& end) {
                if (!isHere.expired())
                    severalMoved(end);
            };
            desk.moveSongs(songs, fileOf(now.folder), tell, place);
        });
}

void SongBrowser::severalMoved(const SeveralFilesEnd& end)
{
    const auto isOne = nowMoving.files == 1;
    if (end.inTheWay && !isOne && end.inTheWay->why.reason == DiskResult::taken)
        nowMoving.name = textFor(end.inTheWay->step.file.stem()); // The note says which one it is.
    if (end.inTheWay)
        return moveEnded(end.inTheWay->why);
    if (end.stayed.empty())
        return moveEnded({});
    moveEnded(end.stayed.front().why);
    if (!isOne)
        lastMoved.reset(); // The desk has asked about them, and has said it all.
}

SongBrowser::ToMove SongBrowser::lookBeforeMove(Disk& drive, const std::vector<Path>& files, const Path& target,
                                                const Path& open, bool mayMakeUsual)
{
    ToMove now{.files = {}, .folder = drive.resolved(target), .found = DiskResult::unreachable};
    const auto found = drive.look(now.folder);
    const auto needsFolder = mayMakeUsual && found == Found::nothing && !drive.isLink(target);
    if (found != Found::folder && !needsFolder)
        return now;
    const auto itsFolder = drive.resolved(files.front().parent_path());
    for (const auto& song : files) {
        const auto file = itsFolder / song.filename();
        const auto there = drive.look(file);
        if (there == Found::unreachable)
            return now;
        if (there != Found::file)
            continue;
        // The desk knows the open song by its own path. A link to it is not the song.
        const auto isOpen = !drive.isLink(file) && leadsToOpenSong(drive, file, open) == LeadsToOpenSong::yes;
        now.files.push_back(isOpen ? open : file);
    }
    now.found = now.files.empty() ? DiskResult::missing : DiskResult::done;
    if (needsFolder && !now.files.empty()) {
        // Only the app's own Songs folder may be new. Its parent and the source must already be reachable.
        const auto home = now.folder.parent_path();
        if (drive.look(home) != Found::folder || !drive.canRenameSafely(home) ||
            std::ranges::any_of(now.files, [&](const Path& file) { return drive.isLink(file); }))
            now.found = DiskResult::unreachable;
        else {
            const auto from = drive.numberOfDrive(itsFolder), to = drive.numberOfDrive(home);
            now.found = !from.empty() && !to.empty() && from != to ? DiskResult::otherDrive
                                                                   : drive.makeFolder(now.folder);
        }
    }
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
    if (!isMoving || movesTo.empty() || file == openFile || file != movesTo / openFile.filename())
        return;
    openFile = file;
    lookBesideOpenSong();
}

} // namespace iconsequence
