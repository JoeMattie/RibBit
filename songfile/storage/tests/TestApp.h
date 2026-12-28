#pragma once

#include "songfile/format/tests/TestSongs.h"
#include "songfile/storage/KeeperParts.h"
#include "songfile/storage/SongKeeper.h"
#include "songfile/storage/tests/FakeDisk.h"

#include <chrono>
#include <deque>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace iconsequence::test {

/// Two of these with the same name are different states with the same content.
SongState songNamed(const std::string& name);

/// The name of the song in this file. Nothing when there is no file. It must be a complete song.
std::optional<std::string> songIn(const FakeDisk& disk, const std::filesystem::path& file);

/// One run of the app. What a SongKeeper would do on its threads happens when the test says so.
class TestApp {
public:
    enum class Lane { saves, copies, screen };

    static const std::filesystem::path privateFolder;

    explicit TestApp(FakeDisk& usedDisk, const std::filesystem::path& home = {}, const UserFolders& user = {},
                     const SoundRules& rules = synthRules(), WhichSong openAs = WhichSong::a);

    /// Does the next thing in this line. False when there is none.
    bool step(Lane lane);
    void finishAll();
    /// The clock goes on second by second, as for a person who looks on.
    void wait(int seconds);

    void open(const std::string& song, SongOrigin origin = {});
    void change(const std::string& song) { keeper->songChanged(songNamed(song)); }
    /// Reads a file and opens the song.
    void openFile(const std::filesystem::path& file);
    SaveEnd save(const std::filesystem::path& file, Agreed agreed = {});
    SaveEnd saveCopy(const std::filesystem::path& file, Agreed agreed = {});
    SaveEnd saveCopy(const SongToExport& song, const std::filesystem::path& file, Agreed agreed = {});
    struct Renamed {
        SaveEnd save;
        RenameEnd rename;
    };
    /// Saves the song first.
    Renamed rename(const std::filesystem::path& newFile, Agreed agreed = {});
    RenameEnd renameFile(const std::filesystem::path& newFile);
    RenameEnd moveFile(const std::filesystem::path& file, const std::filesystem::path& newFile);
    /// The person says yes to replacing the file that has this name now.
    Agreed agree(const std::filesystem::path& file) { return contentNow(disk, file); }
    bool dropCopies();
    std::vector<LeftCopy> leftCopies();
    void recover(const LeftCopy& copy);
    bool deleteCopy(const LeftCopy& copy);

    /// The names of the songs that a start of the app right now would offer.
    static std::vector<std::string> offeredAfterKilling(FakeDisk disk);

    FakeDisk& disk;
    std::unique_ptr<SongKeeper> keeper;
    std::vector<KeeperTrouble> troubles;
    std::chrono::milliseconds now{0};

private:
    std::deque<std::function<void()>> saves;
    std::deque<std::function<void()>> copies;
    std::deque<std::function<void()>> screen;
};

} // namespace iconsequence::test
