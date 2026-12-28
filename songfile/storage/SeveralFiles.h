#pragma once

#include "songfile/storage/Disk.h"
#include "songfile/storage/SaveEnd.h"

#include <filesystem>
#include <functional>
#include <optional>
#include <vector>

namespace iconsequence {

/// One of several files that get another place or another name, or are deleted.
struct FileStep {
    std::filesystem::path file;
    std::filesystem::path newFile = {}; ///< Its whole path afterwards. Empty when it is to be deleted.

    bool operator==(const FileStep&) const = default;
};

struct FileThatStays {
    FileStep step;
    SaveProblem why;
};

/// How it went with several files.
struct SeveralFilesEnd {
    /// This was in the way, and so nothing was begun. All files are where they were.
    std::optional<FileThatStays> inTheWay;
    std::vector<FileStep> done;        ///< In the order in which they were done.
    std::vector<FileThatStays> stayed; ///< Each was tried once. They are complete, under their old names.

    bool isWhole() const { return !inTheWay && stayed.empty(); }
    /// For Try again. Without the files that somebody else has taken away meanwhile.
    std::vector<FileStep> left() const;
};

/// What would stop one of these steps, before anything is done: a new name that is taken or too long, a folder that is
/// not there or cannot be used, or a drive that does not answer. A file that is gone itself stops nobody.
///
/// It only looks. A slow drive can hold it up for as long as it likes.
std::optional<FileThatStays> whatIsInTheWay(Disk& disk, const std::vector<FileStep>& steps);

/// Empty when it went well.
std::optional<SaveProblem> problemOf(const RenameEnd& end);

/// What changeSeveral() needs from the app. Both give their answers later on the screen's thread, and never at once.
struct SeveralFilesParts {
    using Look = std::function<std::optional<FileThatStays>()>;
    using Seen = std::function<void(const std::optional<FileThatStays>&)>;
    using Tried = std::function<void(const std::optional<SaveProblem>&)>;

    std::function<void(Look, Seen)> onOtherThread;
    /// Does one step, and never replaces a file. The answer is empty when it went well.
    std::function<void(const FileStep&, Tried)> doStep;
    Disk& disk;
};

/// Moves, renames or deletes several files as one piece of work, such as all versions of a song.
///
/// First it looks at all of them. If anything is in the way, it does nothing. Then it does one after the other, in this
/// order. A file that cannot go stays, and the next one has its turn. Nothing is taken back, and only these files are
/// touched, whatever else comes into the folder meanwhile. When the app stops in between, every file is complete in its
/// old or its new place, and the same work can be begun again with the files that are left.
///
/// Hold saves back until the end. If what the parts use goes away first, the end never comes.
void changeSeveral(std::vector<FileStep> steps, SeveralFilesParts parts,
                   std::function<void(const SeveralFilesEnd&)> then);

} // namespace iconsequence
