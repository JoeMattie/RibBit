#pragma once

#include "songfile/storage/SongKeeper.h"

namespace iconsequence {

// Whether a row of the list is the open song, whichever way or link leads there. A second hard link is another song,
// because Save replaces only the open one.
enum class LeadsToOpenSong { nobodyKnows, no, yes };

// These look at the disk. The links in the path of the open song were followed when it was opened or saved, so only a
// file with the same name can be that one.

// Asks only the drive of the file, because that of the open song may not answer any more. Two things together prove that
// the file is another one: its drive has another number, and it holds something else than the open song did. The number
// alone does not, because a drive can come back with a new one, and there can be two ways to the same drive.
struct FirstLook {
    LeadsToOpenSong leads = LeadsToOpenSong::nobodyKnows;
    bool isOnOtherDrive = false; // As far as the numbers tell. Only says something while nobody knows where it leads.
};
FirstLook lookForOpenSong(Disk&, const std::filesystem::path& file, const SeenFile& open);

// Asks the drive of the open song as well, if the first look does not tell.
LeadsToOpenSong leadsToOpenSong(Disk&, const std::filesystem::path& file, const SeenFile& open);

} // namespace iconsequence
