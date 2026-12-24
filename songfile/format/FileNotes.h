#pragma once

#include "songfile/format/FieldReader.h"
#include "songfile/format/ReadReport.h"

#include <string>
#include <string_view>

namespace iconsequence {

/// Such as "tempo, volume and 3 more", whatever a damaged file used as names.
std::string listOf(const FieldReader::Names& names);

/// Turns what the reader found into the report. What counts as a repair depends on the version of the file.
class FileNotes {
public:
    ReadReport report;

    void setFileVersion(int version);

    /// Adds what was wrong with one part of the file, such as "Track 3".
    void add(const std::string& part, const FieldReader& fields);

    void addRepair(const std::string& part, std::string_view what);
    void addNewer(const std::string& part, const FieldReader::Names& names);

    /// Adds fields that this app does not have. They are lost when the song is saved.
    void addUnknown(const std::string& part, const FieldReader::Names& names);

    /// "2 patterns had no number of their own and were left out." Says nothing when the count is 0.
    void addLeftOut(int count, std::string_view one, std::string_view many, std::string_view why);

private:
    bool fileIsOlder = false;
    bool fileIsNewer = false;
};

} // namespace iconsequence
