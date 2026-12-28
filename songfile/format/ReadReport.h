#pragma once

#include "songfile/format/FileKind.h"

#include <cstddef>
#include <string>
#include <vector>

namespace iconsequence {

/// Lines for the person. It keeps the first ones and counts the rest, because a damaged file can have millions.
class ReportLines {
public:
    static constexpr std::size_t mostKept = 200;

    void add(std::string line);

    bool empty() const { return total == 0; }
    std::size_t count() const { return total; }
    const std::vector<std::string>& kept() const { return lines; }

private:
    std::vector<std::string> lines;
    std::size_t total = 0;
};

/// What happened while a song or a sound was opened.
struct ReadReport {
    /// The file comes from a newer app, or holds a setting, choice or synth version that this app does not know.
    bool newer = false;

    /// The sounds and patterns that hold something newer.
    ReportLines newerParts;

    /// Saving would lose something that is in the file. The person should know before they save.
    bool losesParts = false;

    /// Each thing that was wrong and has been put right.
    ReportLines repairs;

    /// The instruments and saved sounds of a song, or the sound of a file of its own, that sound a little different than
    /// in the version that saved them.
    ReportLines differentSounds;

    /// The song comes from a file with patterns of 8 tracks, and now has the shape of this app. Nothing is lost, and the
    /// first save keeps a copy of that file.
    bool convertedShape = false;

    /// Which app wrote the file, for information only.
    std::string savedBy;

    /// The first save must then ask for a new name, so that the file stays as it was.
    bool keepOriginal() const { return newer || !repairs.empty(); }

    /// The same for a song. A save over the file would also end what its sounds were like.
    bool keepOriginalSong() const { return keepOriginal() || !differentSounds.empty(); }
};

/// What to tell the person above the lines of the report. Empty when all is well.
std::string openingMessage(const ReadReport& report, const FileKind& kind);

} // namespace iconsequence
