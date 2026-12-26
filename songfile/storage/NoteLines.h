#pragma once

#include "songfile/storage/Disk.h"

#include <filesystem>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace iconsequence {

// The app writes notes for its next start as lines of the form {"name":"value","name":"value"}. Lines are only ever
// added, and one that was cut short does not count.

class NoteLine {
public:
    /// Numbers are written as text too, to keep every digit.
    NoteLine& add(std::string_view name, std::string_view value);
    /// It begins with a line break, in case the line before was cut short.
    std::string finish() { return std::move(text) + "}\n"; }

private:
    std::string text;
};

struct NoteValue {
    std::string name;
    std::string value;
};

/// Every line that was completely written. Anything else in the text is left out.
std::vector<std::vector<NoteValue>> linesOfNote(std::string_view text);

/// Whether the note can be read. done also when there is none yet.
DiskResult lookAtNote(Disk& disk, const std::filesystem::path& note);

/// Adds the lines at the end. When there is no such note yet, it begins with this text.
///
/// Two copies of the app can do this at the same moment, also with a new note, and none of their lines is lost. This
/// is why it does not use writeNewFile(), which takes a file away again when it finds something else in it. If the note
/// is in use for longer than the disk waits, the result says so, and the lines are not in it.
DiskResult addToNote(Disk& disk, const std::filesystem::path& note, std::string_view lines,
                     std::string_view beginning = {});

} // namespace iconsequence
