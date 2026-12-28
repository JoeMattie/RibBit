#include "songfile/storage/SaveNote.h"

#include "songfile/storage/NoteLines.h"

#include <charconv>
#include <system_error>

namespace iconsequence {

namespace {

constexpr std::string_view noFile = "none";

std::optional<std::uint64_t> numberFrom(const std::string& text)
{
    std::uint64_t number = 0;
    const char* const end = text.data() + text.size();
    const auto read = std::from_chars(text.data(), end, number);
    return read.ec == std::errc{} && read.ptr == end ? std::optional(number) : std::nullopt;
}

void apply(std::string_view name, const std::string& value, SaveNote& note)
{
    if (name == "folder")
        note.folder = pathOf(value);
    else if (name == "name")
        note.name = value;
    else if (name == "temporary")
        note.temporary = value;
    else if (name == "whole")
        note.whole = value;
    else if (name == "backup")
        note.backup = value;
    else if (name == "replaces")
        note.replaced = Checksum::fromText(value);
    else if (name == "newestCopy")
        note.newestCopy = numberFrom(value);
    else if (name == "home")
        note.home = pathOf(value);
    else if (name == "mark")
        note.mark = value;
    else if (name == "drive")
        note.drive = value;
    else if (name == "checked")
        note.checksum = Checksum::fromText(value);
    else if (name == "result") {
        note.saved = value == "saved";
        note.wasRead = note.mayGo = false; // Each line begins with the result.
    } else if (name == "read")
        note.wasRead = note.saved && value == "yes";
    else if (name == "mayGo")
        note.mayGo = note.wasRead && value == "yes";
    else if (name == "twoNames")
        note.hadTwoNames = value == "yes";
}

} // namespace

std::string firstLine(const SaveNote& note)
{
    NoteLine line;
    line.add("folder", textOf(note.folder))
        .add("name", note.name)
        .add("temporary", note.temporary)
        .add("backup", note.backup)
        .add("replaces", note.replaced ? note.replaced->toText() : std::string(noFile));
    if (!note.whole.empty())
        line.add("whole", note.whole);
    if (note.newestCopy)
        line.add("newestCopy", std::to_string(*note.newestCopy));
    if (!note.mark.empty())
        line.add("home", textOf(note.home)).add("mark", note.mark);
    if (!note.drive.empty())
        line.add("drive", note.drive);
    return line.finish();
}

std::string checkedLine(const Checksum& checksum)
{
    return NoteLine().add("checked", checksum.toText()).finish();
}

std::string savedLine()
{
    return NoteLine().add("result", "saved").add("read", "yes").finish();
}

std::string mayGoLine()
{
    return NoteLine().add("result", "saved").add("read", "yes").add("mayGo", "yes").finish();
}

std::string notSavedLine()
{
    return NoteLine().add("result", "not saved").finish();
}

std::string twoNamesLine()
{
    return NoteLine().add("result", "not saved").add("twoNames", "yes").finish();
}

std::optional<SaveNote> noteFromText(std::string_view text)
{
    SaveNote note;
    for (const auto& line : linesOfNote(text))
        for (const auto& [name, value] : line)
            apply(name, value, note);
    if (note.folder.empty() || note.name.empty() || note.temporary.empty() || note.backup.empty())
        return std::nullopt;
    return note;
}

} // namespace iconsequence
