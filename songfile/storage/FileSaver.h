#pragma once

#include "songfile/storage/RunFolder.h"
#include "songfile/storage/SafeSave.h"

#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <vector>

namespace iconsequence {

/// Saves sounds and exports with the same steps as songs, and changes nothing about the open song. File work can be
/// slow: use another thread than the screen's and the sound's. Use one of these from one thread at a time, and
/// several for work that should not wait for each other.
class FileSaver {
public:
    /// The folder is a private one of the app, and not the one for recovery copies. Several FileSavers and several
    /// running copies of the app can share it. The home folder is as for SafeSave. Give none for exports.
    FileSaver(Disk& usedDisk, std::filesystem::path privateFolder, std::filesystem::path homeOfSongs = {});
    ~FileSaver();
    FileSaver(const FileSaver&) = delete;
    FileSaver& operator=(const FileSaver&) = delete;

    /// Why a file of this size could not be saved here. Ask before the work for an export starts.
    std::optional<SaveProblem> whyNot(const std::filesystem::path& target, std::uint64_t bytes);

    SaveEnd save(const FileToSave& file);

    /// Gives a file with this content another name or another folder on the same drive. See SafeSave::rename().
    RenameEnd rename(const std::filesystem::path& file, const std::filesystem::path& newFile,
                     const Checksum& content);

    /// Looks how the saves ended that a crash or a failing drive has cut short, and tidies up. Call it at the start,
    /// and every 10 seconds. Only what the person should hear comes back, and only once: a save that cannot finish, one
    /// of these that has ended after all, and one that left files somewhere.
    std::vector<SaveEnd> settle();

    /// Nobody has told the person how this save ended, because another try came after it. When it left files or is not
    /// finished, settle() says so.
    void wasNotTold(const SaveEnd& save) { told.erase(save.note); }

    /// Stops trying to finish a save. Its files stay where they are, and the answer's leftThere says where that is, as
    /// after any other save. Nothing comes back when the app cannot look at its own folder: then it goes on trying.
    std::optional<SaveEnd> giveUp(const SaveEnd& save);

    /// The person has seen where the files of this save are. Until you say so, the next start tells it again. For a save
    /// that left no files or is not finished, this does nothing.
    void filesWereShown(const SaveEnd& save);

    /// For large files that nobody needs after a crash. Name them "export-<anything>.tmp", and remove them when they
    /// are not needed any more. If that does not happen, the next start does it. Empty when there is no such folder.
    std::filesystem::path scratchFolder();

private:
    /// What one run of the app has left, or this one.
    struct Run {
        Run(Disk& disk, std::unique_ptr<RunFolder> itsFolder, const std::filesystem::path& home);
        Run(const Run&) = delete;
        Run& operator=(const Run&) = delete;

        std::unique_ptr<RunFolder> folder;
        SafeSave saves;
    };

    bool haveOwn();
    void settleAll();
    void addNews(const std::vector<SaveEnd>& ends);
    void wasTold(const SaveEnd& end);
    Run* runOf(const SaveEnd& save);
    void removeWithScratchFiles(Run& run);

    Disk& disk;
    std::filesystem::path allFolders;
    std::filesystem::path home;
    std::unique_ptr<Run> own; ///< Empty until it is needed, and while it cannot be made.
    std::optional<std::vector<std::unique_ptr<Run>>> earlier; ///< Empty until the first look.
    std::vector<SaveEnd> news;
    /// The notes of saves that the person has heard of, and whether these had ended then.
    std::map<std::filesystem::path, bool> told;
};

} // namespace iconsequence
