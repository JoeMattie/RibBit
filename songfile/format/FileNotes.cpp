#include "songfile/format/FileNotes.h"

#include "songfile/format/CleanText.h"
#include "songfile/format/FileKind.h"
#include "songfile/format/OldSongs.h"

#include <algorithm>
#include <utility>

namespace iconsequence {

std::string patternName(int number)
{
    return (number < 10 ? "Pattern 0" : "Pattern ") + std::to_string(number);
}

void ReportLines::add(std::string line)
{
    ++total;
    if (lines.size() < mostKept)
        lines.push_back(std::move(line));
}

std::string openingMessage(const ReadReport& report, const FileKind& kind)
{
    const std::string noun(kind.noun);
    std::string message;
    const auto addLine = [&](const std::string& line) { message += (message.empty() ? "" : "\n") + line; };
    if (report.convertedShape)
        addLine("This " + noun + " was made with " + std::to_string(oldTrackCount) + " tracks. It has "
                + std::to_string(trackCount) + " now.");
    if (report.newer)
        addLine("This " + noun + " was made with a newer version. Some of it will be missing or sound different.");
    if (!report.repairs.empty())
        addLine("Some of this " + noun + " was damaged and has been repaired.");
    if (!report.differentSounds.empty())
        addLine(std::string("Roll and the arpeggiator have changed. So ")
                + (kind.noun == soundFile.noun ? "this sound" : "some sounds") + " may be a little different.");
    return message;
}

std::string listOf(const NameList& names)
{
    constexpr std::size_t mostNames = 8;
    constexpr int longestName = 40;
    const std::size_t shown = std::min(names.first().size(), mostNames);
    std::string list;
    for (std::size_t index = 0; index < shown; ++index) {
        if (index > 0)
            list += ", ";
        list += firstCharacters(names.first()[index], longestName);
    }
    if (names.count() > shown)
        list += " and " + std::to_string(names.count() - shown) + " more";
    return list;
}

void FileNotes::setFileVersion(int version, const FileKind& kind)
{
    fileIsOlder = version < kind.plainVersion;
    fileIsNewer = version > kind.version;
    report.newer = report.newer || fileIsNewer;
}

void FileNotes::add(const std::string& part, const FieldReader& fields)
{
    if (!fields.repaired().empty())
        addRepair(part, listOf(fields.repaired()));
    // Every version writes all the fields it has, so only a file from before some of them can lack one without being
    // damaged.
    if (!fields.missing().empty() && !fileIsOlder)
        addRepair(part, listOf(fields.missing()) + " missing");
    addUnknown(part, fields.unknown());
}

void FileNotes::addUnknown(const std::string& part, const NameList& names)
{
    if (names.empty())
        return;
    report.losesParts = true;
    if (fileIsNewer)
        addNewer(part, names);
    else
        addRepair(part, listOf(names) + " not known, and left out");
}

void FileNotes::addRepair(const std::string& part, std::string_view what)
{
    report.repairs.add(part + ": " + std::string(what));
}

void FileNotes::addNewer(const std::string& part, const NameList& names)
{
    report.newer = true;
    report.newerParts.add(part + ": " + listOf(names));
}

void FileNotes::addLeftOut(int count, std::string_view one, std::string_view many)
{
    if (count > 0)
        report.repairs.add("Left out: " + std::to_string(count) + " " + std::string(count == 1 ? one : many));
}

} // namespace iconsequence
