#pragma once

#include "songfile/storage/Disk.h"

#include <atomic>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <type_traits>
#include <vector>

namespace iconsequence {

/// What a person finds who looks for a song in a folder.
struct FolderContents {
    enum class State {
        read,
        stopped,    ///< Before it was read to its end.
        notThere,   ///< Somebody has deleted or renamed it.
        outOfReach, ///< Its drive is out, or the way there is closed.
        isFile,
        notAllowed, ///< This person may not look into it, or has not let the app do that on a Mac.
        failed
    };
    struct SongHere {
        std::filesystem::path file;
        std::optional<std::filesystem::file_time_type> changed; ///< Empty when it cannot be read.
        std::filesystem::path leadsTo = {}; ///< The file in another place, if this one is only a link to it.
    };

    State state = State::read;
    std::vector<std::filesystem::path> folders; ///< By name. The system's hidden ones are left out.
    std::vector<SongHere> songs;                ///< The newest first, and those without a date last.
};

/// Give it a whole path, from the drive on. It changes nothing, and stops early when goOn says no. A slow drive can hold
/// it up for as long as it likes, so see FolderReader. It leaves out the files for which isNoSong says yes.
FolderContents readFolder(Disk& disk, const std::filesystem::path& folder, const GoOn& goOn = {},
                          const std::function<bool(const std::filesystem::path& file)>& isNoSong = {});

/// Where the way up leads. Nothing at the top of a drive, because only the list of drives is above it. The drives are
/// those that the reader has, so that it also works for a drive that is not under /Volumes. No disk is asked, so it
/// also leads out of a drive that does not answer.
std::optional<std::filesystem::path> folderAbove(const std::filesystem::path& folder,
                                                 const std::vector<std::filesystem::path>& drives = {});

struct Drive {
    std::filesystem::path folder;
    std::string name; ///< Empty until the drive has said it.
};

inline std::optional<std::filesystem::path> folderAbove(const std::filesystem::path& folder,
                                                        const std::vector<Drive>& drives)
{
    std::vector<std::filesystem::path> folders;
    folders.reserve(drives.size());
    for (const Drive& drive : drives)
        folders.push_back(drive.folder);
    return folderAbove(folder, folders);
}

/// Reads folders for a person who looks around in them. Each folder has a thread of its own that nobody waits for. So a
/// drive that never answers holds up neither the screen, nor a save, nor another folder, nor the end of the app.
///
/// Use it on the screen's thread.
class FolderReader {
public:
    using ShowFolder = std::function<void(const FolderContents&)>;
    using ShowDrives = std::function<void(std::vector<Drive>)>;

    struct Parts {
        /// It has to be there until the app ends, because a thread can still use it when the reader is gone.
        Disk& disk;
        /// Runs this on the screen's thread, and never at once.
        std::function<void(std::function<void()>)> screen;
        /// What the person's system calls the drive. It can take as long as the drive does, and has a thread of its own.
        std::function<std::string(const std::filesystem::path& drive)> nameOfDrive;
        /// For a file that is called like a song. Runs on the thread that reads the folder.
        std::function<bool(const std::filesystem::path& file)> isNoSong = {};
    };

    explicit FolderReader(Parts parts);
    ~FolderReader(); ///< Nothing is shown any more.
    FolderReader(const FolderReader&) = delete;
    FolderReader& operator=(const FolderReader&) = delete;

    /// Shows this folder later, but only if nothing else was asked for by then. When an earlier look into the same
    /// folder is still under way, this waits for its end and looks again.
    void read(const std::filesystem::path& folder, ShowFolder show);
    /// Shows the drives at once, and again whenever one of them has said its name.
    void readDrives(ShowDrives show);
    /// Shows nothing of what was asked for. A folder that is being read is left as soon as its drive answers.
    void stop();

private:
    using Path = std::filesystem::path;
    struct Life;

    template <typename Work, typename Then>
    void inBackground(Work work, std::invoke_result_t<Work> ifFailed, Then then);
    void start(const Path& folder);
    void finish(const Path& folder, const FolderContents& found);
    void askForName(const Path& drive);

    const Parts parts;
    const std::shared_ptr<Life> life;
    std::map<Path, std::shared_ptr<std::atomic<bool>>> readings; ///< Those under way, and whether each should go on.
    Path wanted;
    ShowFolder showFolder;
    std::vector<Drive> drives;
    std::map<Path, std::string> names; ///< From the last time, until the drive answers again.
    std::set<Path> namesUnderWay;
    ShowDrives showDrives;
};

} // namespace iconsequence
