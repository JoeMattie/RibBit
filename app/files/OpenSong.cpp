#include "OpenSong.h"
#include "Paths.h"

namespace iconsequence {

namespace {
bool areTwo(const std::string& oneDrive, const std::string& otherDrive)
{
    return !oneDrive.empty() && !otherDrive.empty() && oneDrive != otherDrive;
}

bool holdsSomethingElse(Disk& disk, const std::filesystem::path& file, const SeenFile& open)
{
    if (!open.content || disk.isOnlyInCloud(file)) // It would have to come from there first.
        return false;
    const auto content = contentNow(disk, file);
    return content && *content != *open.content;
}

std::filesystem::path placeOf(Disk& disk, const std::filesystem::path& file, const SeenFile& open)
{
    return file == open.file ? open.file : disk.resolved(file);
}
} // namespace

FirstLook lookForOpenSong(Disk& disk, const std::filesystem::path& file, const SeenFile& open)
{
    if (open.file.empty())
        return {LeadsToOpenSong::no};
    const auto real = placeOf(disk, file, open);
    if (real == open.file)
        return {LeadsToOpenSong::yes};
    if (!haveSameName(real, open.file))
        return {LeadsToOpenSong::no};
    const auto isOnOtherDrive = areTwo(disk.numberOfDrive(real.parent_path()), open.drive);
    if (isOnOtherDrive && holdsSomethingElse(disk, real, open))
        return {LeadsToOpenSong::no};
    return {LeadsToOpenSong::nobodyKnows, isOnOtherDrive};
}

LeadsToOpenSong leadsToOpenSong(Disk& disk, const std::filesystem::path& file, const SeenFile& open)
{
    if (const auto first = lookForOpenSong(disk, file, open); first.leads != LeadsToOpenSong::nobodyKnows)
        return first.leads;
    const auto real = placeOf(disk, file, open);
    const auto isSameFolder = disk.isSameFile(real.parent_path(), open.file.parent_path());
    const auto isSame = isSameFolder == true ? disk.isSameFile(real, open.file) : isSameFolder;
    if (!isSame)
        return LeadsToOpenSong::nobodyKnows;
    if (*isSame)
        return LeadsToOpenSong::yes;
    // Somebody can have put another drive in the place of the one with the open song. Then this says nothing about it.
    const auto isSwapped = areTwo(disk.numberOfDrive(open.file.parent_path()), open.drive);
    return isSwapped && !holdsSomethingElse(disk, real, open) ? LeadsToOpenSong::nobodyKnows : LeadsToOpenSong::no;
}

} // namespace iconsequence
