#pragma once

#include "core/support/Result.h"
#include "songfile/storage/Disk.h"
#include "songfile/storage/FileSaver.h"
#include "songfile/storage/OwnSounds.h"

#include <filesystem>
#include <optional>

namespace iconsequence {

// Moves sounds between folders, and changes these folders. Like OwnSounds, all of this is for another thread than the
// screen's. Nothing here writes into a sound or replaces a file.

/// How it ended when a sound was to go into another folder.
template <typename Content>
struct MovedFileOf {
    RenameEnd end;
    std::optional<OwnFileOf<Content>> sound; ///< Once it is there: the same one, with its new place.
};
using MovedSound = MovedFileOf<Instrument>;

/// The folder has to be there, on the same drive. This is one step of the disk, so the file is complete in one of the
/// two folders whenever the app stops. When another file has its name there, it gets a free number, and the sound in it
/// keeps its name. The app need not understand all of the file. A link stays where it is.
template <typename Content>
MovedFileOf<Content> moveOwnSound(Disk& disk, FileSaver& saver, const std::filesystem::path& folder,
                                  const OwnFileOf<Content>& sound);

/// Gives a folder another name, in one step with everything in it. Never the name of something else.
Status renameSoundFolder(Disk& disk, const std::filesystem::path& folder, const std::filesystem::path& newFolder);

/// Refused for a link, because the sounds in it belong to another place. Ask before the first one is deleted.
Status mayRemoveSoundFolder(Disk& disk, const std::filesystem::path& folder);

/// Deletes a folder that holds nothing any more but what the system puts there by itself. With anything else in it, it
/// stays as it is.
Status removeSoundFolder(Disk& disk, const std::filesystem::path& folder);

} // namespace iconsequence
