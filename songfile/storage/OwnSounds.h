#pragma once

#include "core/model/Instrument.h"
#include "core/support/Result.h"
#include "songfile/format/ReadReport.h"
#include "songfile/storage/Disk.h"
#include "songfile/storage/FileSaver.h"
#include "songfile/storage/KindOfOwnFile.h"

#include <filesystem>
#include <optional>
#include <string>
#include <type_traits>
#include <vector>

namespace iconsequence {

// The sounds that a person has saved, each in a file of its own. All of this reads or writes files: use another
// thread than the screen's.
//
// Presets for effects are kept in the same way. So all of this is there for both, and `Content` is an Instrument or a
// NamedEffect. In the names and comments here, a sound stands for either.

template <typename Content>
struct OwnFileOf {
    Content sound;
    ReadReport report;
    std::filesystem::path file;
    Checksum content; ///< What was in the file. If something else is in it later, we leave it alone.
};
using OwnSound = OwnFileOf<Instrument>;

struct SoundThatDidNotOpen {
    std::filesystem::path file;
    Error error;
};

template <typename Content>
struct OwnFilesInFolder {
    /// In the order of their file names. When two have the same name, the second gets a number here and not in its
    /// file. Capital letters make no difference.
    std::vector<OwnFileOf<Content>> sounds;
    std::vector<SoundThatDidNotOpen> notOpened;
};
using SoundsInFolder = OwnFilesInFolder<Instrument>;

/// How saving a sound ended.
template <typename Content>
struct SavedFileOf {
    SaveEnd end;
    std::optional<OwnFileOf<Content>> sound; ///< Once it is saved.
    bool oldOneStays = false;                ///< After renaming: the file with the old name is still there.
};
using SavedSound = SavedFileOf<Instrument>;

template <typename Content>
using RulesFor = typename KindOfOwnFile<Content>::Rules;

/// Fails when the folder is there but cannot be read.
template <typename Content = Instrument>
Result<OwnFilesInFolder<Content>> readOwnSounds(Disk& disk, const std::filesystem::path& folder,
                                                const RulesFor<Content>& rules);

/// Makes a folder for sounds, unless it is there.
template <typename Content = Instrument>
Status makeSoundFolder(Disk& disk, const std::filesystem::path& folder);

/// Saves a sound in a new file, or in the file of the one that it takes the place of. That file stays when it is from
/// a newer app, was damaged or has been changed by something else. Then the sound gets a new file all the same.
template <typename Content>
SavedFileOf<Content> saveOwnSound(Disk& disk, FileSaver& saver, const std::filesystem::path& folder,
                                  const Content& sound, const RulesFor<Content>& rules,
                                  const std::type_identity_t<OwnFileOf<Content>>* inPlaceOf = nullptr);

/// The new name is written first, and then the old file goes. It stays in the same cases as above, and also when nobody
/// can tell whether both names lead to one file. A sound whose file is a link keeps its name, and nothing is written.
/// An earlier try can have written its file after all. That one stays until the new one is complete. When it holds this
/// very sound, nothing is written, and the answer has no note.
template <typename Content>
SavedFileOf<Content> renameOwnSound(Disk& disk, FileSaver& saver, const std::filesystem::path& folder,
                                    const OwnFileOf<Content>& sound, const std::string& newName,
                                    const RulesFor<Content>& rules,
                                    const std::type_identity_t<OwnFileOf<Content>>* earlierTry = nullptr);

/// Deletes it for good. Not when something else has changed the file, or when it is a link.
template <typename Content>
Status removeOwnSound(Disk& disk, const OwnFileOf<Content>& sound);

} // namespace iconsequence
