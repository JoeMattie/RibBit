#include "songfile/storage/SaveNote.h"

#include "songfile/format/JsonTree.h"
#include "songfile/format/JsonWriter.h"

#include <charconv>
#include <system_error>
#include <utility>

namespace iconsequence {

namespace {

constexpr std::string_view noFile = "none";

/// One line of the form {"name":"value","name":"value"}. Numbers are written as text too, to keep every digit.
class Line {
public:
    Line& add(std::string_view name, std::string_view value)
    {
        text += text.empty() ? "\n{" : ",";
        appendQuoted(text, name);
        text += ':';
        appendQuoted(text, value);
        return *this;
    }

    std::string finish() { return std::move(text) + "}\n"; }

private:
    std::string text;
};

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
    else if (name == "backup")
        note.backup = value;
    else if (name == "replaces")
        note.replaced = Checksum::fromText(value);
    else if (name == "newestCopy")
        note.newestCopy = numberFrom(value);
    else if (name == "checked")
        note.checksum = Checksum::fromText(value);
    else if (name == "result")
        note.saved = value == "saved";
}

} // namespace

std::string firstLine(const SaveNote& note)
{
    Line line;
    line.add("folder", textOf(note.folder))
        .add("name", note.name)
        .add("temporary", note.temporary)
        .add("backup", note.backup)
        .add("replaces", note.replaced ? note.replaced->toText() : std::string(noFile));
    if (note.newestCopy)
        line.add("newestCopy", std::to_string(*note.newestCopy));
    return line.finish();
}

std::string checkedLine(const Checksum& checksum)
{
    return Line().add("checked", checksum.toText()).finish();
}

std::string savedLine()
{
    return Line().add("result", "saved").finish();
}

std::optional<SaveNote> noteFromText(std::string_view text)
{
    SaveNote note;
    for (std::size_t end = text.find('\n'); end != std::string_view::npos; end = text.find('\n')) {
        JsonProblem problem{};
        const auto line = JsonTree::read(text.substr(0, end), problem);
        text.remove_prefix(end + 1);
        if (!line)
            continue;
        for (const JsonMember& member : line->root().members())
            if (const auto value = member.value.text())
                apply(member.name, std::string(*value), note);
    }
    if (note.folder.empty() || note.name.empty() || note.temporary.empty() || note.backup.empty())
        return std::nullopt;
    return note;
}

} // namespace iconsequence
