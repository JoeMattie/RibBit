#pragma once

#include "songfile/format/FieldReader.h"
#include "songfile/format/FileKind.h"
#include "songfile/format/ReadReport.h"

#include <string>
#include <string_view>

namespace iconsequence {

/// Such as "tempo, volume and 3 more", whatever a damaged file used as names.
std::string listOf(const NameList& names);

/// How a message calls a pattern: "Pattern 00", with the number that the app shows.
std::string patternName(int number);

/// Turns what the reader found into the report. What counts as a repair depends on the version of the file.
class FileNotes {
public:
    ReadReport report;

    void setFileVersion(int version, const FileKind& kind);

    /// Adds what was wrong with one part of the file, such as "Track 3".
    void add(const std::string& part, const FieldReader& fields);

    void addRepair(const std::string& part, std::string_view what);
    void addNewer(const std::string& part, const NameList& names);

    /// Adds fields that this app does not have. They are lost when the song is saved.
    void addUnknown(const std::string& part, const NameList& names);

    /// "Left out: 2 patterns without a valid number of their own". Says nothing when the count is 0.
    void addLeftOut(int count, std::string_view one, std::string_view many);

    /// Whether the file is from before FileKind::plainVersion.
    bool isFileOlder() const { return fileIsOlder; }

private:
    bool fileIsOlder = false;
    bool fileIsNewer = false;
};

} // namespace iconsequence
