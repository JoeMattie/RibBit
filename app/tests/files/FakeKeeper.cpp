#include "FakeKeeper.h"

namespace iconsequence::test {

void FakeKeeper::changed()
{
    if (onChange)
        onChange();
}

bool FakeKeeper::isSaving() const
{
    return std::ranges::any_of(running, [](const PendingSave& save) { return !save.isCopy; });
}

NextSave FakeKeeper::nextSave() const
{
    if (origin.recoveredIn != nullptr && !origin.file.empty())
        return NextSave::asksToReplace;
    return origin.file.empty() || origin.keepOriginal ? NextSave::asksForName : NextSave::goesAhead;
}

void FakeKeeper::songChanged(SongState song)
{
    current = std::move(song);
    writesCopies = true;
    isDirty = saved == nullptr || *current != *saved;
    changed();
}

void FakeKeeper::songOpened(SongState song, SongOrigin from)
{
    events.push_back("opened");
    writesCopies = true;
    current = std::move(song);
    origin = std::move(from);
    const auto isRecovered = origin.recoveredIn != nullptr;
    saved = isRecovered ? nullptr : current;
    isDirty = isRecovered;
    changed();
}

void FakeKeeper::read(const std::filesystem::path& path, std::function<void(Result<ReadSong>)> then)
{
    auto readIt = [this, path, then = std::move(then)] {
        events.push_back("read");
        const auto found = files.find(path);
        if (found == files.end())
            return then(Error{ErrorKind::fileMissing, "The file is not there."});
        auto read = found->second;
        read.origin.file = path;
        read.origin.keepOriginal = read.report.keepOriginalSong();
        then(std::move(read));
    };
    if (holdsReadsBack)
        heldRead = std::move(readIt);
    else
        later(std::move(readIt));
}

void FakeKeeper::letReadGo()
{
    REQUIRE(heldRead != nullptr);
    later(std::exchange(heldRead, nullptr));
}

void FakeKeeper::add(PendingSave save)
{
    allSaves.push_back(save);
    running.push_back(std::move(save));
    if (!holdsSavesBack)
        later([this] {
            if (running.empty())
                return;
            auto trouble = SaveTrouble::none;
            if (!nextTroubles.empty()) {
                trouble = nextTroubles.front();
                nextTroubles.pop_front();
            }
            trouble == SaveTrouble::none ? endSaveWell() : endSaveBadly(trouble);
        });
    changed();
}

void FakeKeeper::save(const std::filesystem::path& path, Agreed agreed, std::function<void(const SaveEnd&)> then)
{
    REQUIRE(current != nullptr);
    add({path, agreed, false, current, std::move(then)});
}

void FakeKeeper::saveCopy(const SongToExport& copy, const std::filesystem::path& path, Agreed agreed,
                          std::function<void(const SaveEnd&)> then)
{
    if (path != origin.file)
        return add({path, agreed, true, copy.song, std::move(then)});
    later([then = std::move(then)] {
        SaveEnd end;
        end.trouble = SaveTrouble::other;
        end.error = {ErrorKind::refused, "This is the song's own file."};
        then(end);
    });
}

void FakeKeeper::renameFile(const std::filesystem::path& path, std::function<void(const RenameEnd&)> then)
{
    later([this, path, then = std::move(then)] { then(rename(origin.file, path)); });
}

void FakeKeeper::moveFile(const std::filesystem::path& file, const std::filesystem::path& path,
                          std::function<void(const RenameEnd&)> then)
{
    later([this, file, path, then = std::move(then)] { then(rename(file, path)); });
}

RenameEnd FakeKeeper::rename(const std::filesystem::path& file, const std::filesystem::path& path)
{
    RenameEnd end{.before = file, .file = file};
    auto moved = files.contains(path) ? std::map<std::filesystem::path, ReadSong>::node_type{} : files.extract(file);
    end.renamed = !moved.empty();
    if (!end.renamed) {
        const auto isTaken = files.contains(path);
        end.trouble = isTaken ? SaveTrouble::nameIsTaken : SaveTrouble::other;
        end.reason = isTaken ? DiskResult::taken : DiskResult::missing;
        return end;
    }
    moved.key() = path;
    files.insert(std::move(moved));
    end.file = path;
    if (origin.file == file)
        origin.file = path;
    return end;
}

void FakeKeeper::endSaveWell(const std::optional<Checksum>& replaced)
{
    SaveEnd end;
    end.saved = true;
    end.replaced = replaced;
    if (Checksum content; !running.empty() && realDisk().checksum(running.front().file, content) == DiskResult::done)
        end.content = content; // What the test has put there.
    endSave(end);
}

void FakeKeeper::endSaveBadly(SaveTrouble trouble, const std::string& why)
{
    SaveEnd end;
    end.trouble = trouble;
    end.error = {ErrorKind::cannotWrite, why};
    endSave(end);
}

void FakeKeeper::hasItsFile(const PendingSave& save)
{
    files.insert_or_assign(save.file, ReadSong{*save.song, {}, {}});
    if (save.isCopy)
        return;
    saved = save.song;
    origin = {};
    origin.file = save.file;
    isDirty = *current != *saved;
}

void FakeKeeper::endSaveUnfinished()
{
    REQUIRE_FALSE(running.empty());
    unfinished = running.front();
    SaveEnd end;
    end.finished = false;
    end.trouble = SaveTrouble::other;
    end.error = {ErrorKind::cannotWrite, "The drive is gone."};
    end.file = end.note = unfinished->file;
    if (const auto link = links.find(end.file); link != links.end())
        end.file = link->second;
    endSave(end);
    later([this, end, number = ++unfinishedSaves] {
        onTrouble({KeeperTrouble::Kind::saveNotFinished, end.error, end, number});
    });
}

void FakeKeeper::endUnfinished(bool isSaved)
{
    REQUIRE(unfinished);
    const auto save = *std::exchange(unfinished, std::nullopt);
    if (isSaved)
        hasItsFile(save);
    changed();
}

void FakeKeeper::giveUp(std::uint64_t save)
{
    givenUp.push_back(save);
    unfinished.reset();
}

void FakeKeeper::endSave(const SaveEnd& asGiven)
{
    REQUIRE_FALSE(running.empty());
    const auto save = std::move(running.front());
    running.pop_front();
    auto end = asGiven;
    end.file = save.file;
    if (end.saved)
        hasItsFile(save);
    changed();
    save.then(end);
    if (!isSaving())
        for (const auto& then : std::exchange(waitingForSaves, {}))
            later(then);
}

void FakeKeeper::whenNoSaveRuns(std::function<void()> then)
{
    if (isSaving())
        waitingForSaves.push_back(std::move(then));
    else
        later(std::move(then));
}

void FakeKeeper::dropCopies(std::function<void(bool)> then)
{
    auto drop = [this, then = std::move(then)] {
        const auto works = failingDrops == 0;
        failingDrops -= works ? 0 : 1;
        events.push_back(works ? "drop" : "drop failed");
        writesCopies = !works;
        then(works);
    };
    if (holdsDropsBack)
        heldDrop = std::move(drop);
    else
        later(std::move(drop));
}

void FakeKeeper::letDropGo()
{
    REQUIRE(heldDrop != nullptr);
    later(std::exchange(heldDrop, nullptr));
}

void FakeKeeper::findFile(std::function<void(bool)> then)
{
    later([this, then = std::move(then)] {
        if (origin.recoveredIn != nullptr && !foundAt.empty()) {
            origin.file = foundAt;
            changed();
        }
        then(true);
    });
}

// It has to look at the disk first, so the dot comes a moment later.
void FakeKeeper::fileWasDeleted(const std::filesystem::path& path, std::function<void()> then)
{
    later([this, path, then = std::move(then)] {
        files.erase(path);
        if (path == origin.file) {
            saved = nullptr;
            isDirty = true;
            changed();
        }
        then();
    });
}

void FakeKeeper::findLeftCopies(std::function<void(std::vector<LeftCopy>)> then)
{
    later([this, then = std::move(then)] { then(leftCopies); });
}

void FakeKeeper::recover(const LeftCopy& copy, std::function<void(Result<ReadSong>)> then)
{
    later([this, copy, then = std::move(then)] {
        const auto found = recoverable.find(copy.title);
        REQUIRE(found != recoverable.end());
        then(found->second);
    });
}

void FakeKeeper::deleteCopy(const LeftCopy& copy, std::function<void(bool)> then)
{
    later([this, copy, then = std::move(then)] {
        const auto works = failingDeletes == 0;
        failingDeletes -= works ? 0 : 1;
        events.push_back((works ? "delete copy of " : "failed to delete copy of ") + copy.title);
        then(works);
    });
}

void FakeKeeper::deliver()
{
    while (!waiting.empty()) {
        const auto next = std::move(waiting.front());
        waiting.pop_front();
        next();
    }
}

} // namespace iconsequence::test
