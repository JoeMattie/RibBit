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
    auto read = [this, path, then = std::move(then)] {
        events.push_back("read");
        const auto found = files.find(path);
        if (found == files.end())
            return then(Error{ErrorKind::fileMissing, "The file is not there."});
        auto song = found->second;
        song.origin.file = path;
        song.origin.keepOriginal = song.report.keepOriginal();
        then(std::move(song));
    };
    if (holdsReadsBack)
        heldReads.push_back(std::move(read));
    else
        later(std::move(read));
}

void FakeKeeper::letReadsGo()
{
    holdsReadsBack = false;
    for (auto& read : std::exchange(heldReads, {}))
        later(std::move(read));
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

void FakeKeeper::endSave(const SaveEnd& asGiven)
{
    REQUIRE_FALSE(running.empty());
    const auto save = std::move(running.front());
    running.pop_front();
    auto end = asGiven;
    end.file = save.file;
    if (end.saved) {
        files.insert_or_assign(save.file, ReadSong{*save.song, {}, {}});
        if (!save.isCopy) {
            saved = save.song;
            origin = {.file = save.file, .content = end.content, .drive = end.home.drive};
            isDirty = *current != *saved;
        }
    }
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

// No song was ever brought over here.
void FakeKeeper::findFile(std::function<void(bool)> then)
{
    later([then = std::move(then)] { then(true); });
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
