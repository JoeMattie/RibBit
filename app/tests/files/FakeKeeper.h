#pragma once

#include "app.h"

#include <doctest/doctest.h>

#include <map>

namespace iconsequence::test {

// Stands in for the real keeper. The files are in memory, and the test says when each save ends and how.
//
// It follows the same rules for the dot as far as the desk can see them: a save counts from when it ends, and
// the dot waits for saves that run.
class FakeKeeper final : public SongKeeper {
public:
    using Files = std::map<std::filesystem::path, ReadSong>;

    FakeKeeper() = default;
    explicit FakeKeeper(Files& sameDisk) : files(sameDisk) {} // For the second of two open songs.

    struct PendingSave {
        std::filesystem::path file;
        Agreed agreed;
        bool isCopy;
        SongState song;
        std::function<void(const SaveEnd&)> then;
    };

    void tick() override { ++ticks; }

    bool hasUnsavedChanges() const override { return isSaving() || isDirty; }
    bool isSaving() const override;
    std::filesystem::path file() const override { return origin.file; }
    NextSave nextSave() const override;

    void songChanged(SongState song) override;
    void songOpened(SongState song, SongOrigin from) override;

    void read(const std::filesystem::path&, std::function<void(Result<ReadSong>)>) override;
    void save(const std::filesystem::path&, Agreed, std::function<void(const SaveEnd&)>) override;
    SongToExport songToExport() const override { return {current, origin.keepOriginal ? origin.file : ""}; }
    void saveCopy(const SongToExport&, const std::filesystem::path&, Agreed,
                  std::function<void(const SaveEnd&)>) override;
    void renameFile(const std::filesystem::path&, std::function<void(const RenameEnd&)>) override;
    void moveFile(const std::filesystem::path&, const std::filesystem::path&,
                  std::function<void(const RenameEnd&)>) override;
    void whenNoSaveRuns(std::function<void()>) override;
    void dropCopies(std::function<void(bool)>) override;
    void giveUp(std::uint64_t save) override;
    bool isStillTrying(const SaveEnd& save) const override { return unfinished && unfinished->file == save.note; }
    void filesWereShown(const SaveEnd& save) override { shown.push_back(save.file); }
    void fileWasDeleted(const std::filesystem::path&, std::function<void()> then) override;
    void findFile(std::function<void(bool)> then) override;

    void findLeftCopies(std::function<void(std::vector<LeftCopy>)>) override;
    void recover(const LeftCopy&, std::function<void(Result<ReadSong>)>) override;
    void deleteCopy(const LeftCopy&, std::function<void(bool)>) override;

    // Does everything that waits, except saves while they are held back.
    void deliver();
    bool isWaiting() const { return !waiting.empty(); }
    void endSave(const SaveEnd&); // The oldest one that runs.
    void endSaveWell(const std::optional<Checksum>& replaced = {});
    void endSaveBadly(SaveTrouble, const std::string& why = "Because.");
    // The drive goes away during the oldest one that runs. Later it turns out whether the new file has its name.
    void endSaveUnfinished();
    void endUnfinished(bool isSaved);
    void letDropGo(); // The one that was held back.
    bool isReadHeld() const { return heldRead != nullptr; }
    void letReadGo();

    // The disk.
    Files ownFiles;
    Files& files = ownFiles;
    std::vector<LeftCopy> leftCopies;
    std::map<std::string, Result<ReadSong>> recoverable; // By title.
    std::map<std::filesystem::path, std::filesystem::path> links; // Where they lead. Only for a save without an end.
    std::filesystem::path foundAt; // Where findFile() finds the file of a recovered song, if it was brought over.

    // What goes wrong.
    bool holdsSavesBack = false;
    bool holdsDropsBack = false;
    bool holdsReadsBack = false;
    std::deque<SaveTrouble> nextTroubles; // One for each save from now on. None means that it works.
    int failingDrops = 0;
    int failingDeletes = 0;

    // What happened.
    int ticks = 0;
    std::vector<PendingSave> allSaves;
    std::vector<std::uint64_t> givenUp;
    std::vector<std::filesystem::path> shown; // The saves whose files the person has seen.
    std::vector<std::string> events;          // Such as "drop" and "opened", in order.
    SongState current;
    bool writesCopies = true; // Whether it would write recovery copies of the open song now.

private:
    void later(std::function<void()> work) { waiting.push_back(std::move(work)); }
    void changed();
    RenameEnd rename(const std::filesystem::path& file, const std::filesystem::path& path);
    void add(PendingSave);
    void hasItsFile(const PendingSave&);

    std::deque<std::function<void()>> waiting;
    std::function<void()> heldDrop, heldRead;
    std::deque<PendingSave> running;
    std::optional<PendingSave> unfinished;
    std::uint64_t unfinishedSaves = 0;
    std::vector<std::function<void()>> waitingForSaves;
    SongState saved;
    SongOrigin origin;
    bool isDirty = false;
};

} // namespace iconsequence::test
