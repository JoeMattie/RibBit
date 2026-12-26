#include "songfile/storage/NoteLines.h"

#include "songfile/format/JsonTree.h"
#include "songfile/format/JsonWriter.h"

#include <cstddef>
#include <memory>

namespace iconsequence {

NoteLine& NoteLine::add(std::string_view name, std::string_view value)
{
    text += text.empty() ? "\n{" : ",";
    appendQuoted(text, name);
    text += ':';
    appendQuoted(text, value);
    return *this;
}

std::vector<std::vector<NoteValue>> linesOfNote(std::string_view text)
{
    std::vector<std::vector<NoteValue>> lines;
    for (std::size_t end = text.find('\n'); end != std::string_view::npos; end = text.find('\n')) {
        JsonProblem problem{};
        const auto line = JsonTree::read(text.substr(0, end), problem);
        text.remove_prefix(end + 1);
        if (!line)
            continue;
        lines.emplace_back();
        for (const JsonMember& member : line->root().members())
            if (const auto value = member.value.text())
                lines.back().push_back({std::string(member.name), std::string(*value)});
    }
    return lines;
}

DiskResult lookAtNote(Disk& disk, const std::filesystem::path& note)
{
    constexpr std::size_t longestNote = 64 * 1024 * 1024;
    std::string text;
    const DiskResult result = disk.readPatiently(note, longestNote, text);
    return result == DiskResult::done || isFileDeleted(disk, note) ? DiskResult::done : result;
}

DiskResult addToNote(Disk& disk, const std::filesystem::path& note, std::string_view lines, std::string_view beginning)
{
    if (const DiskResult added = disk.append(note, lines); added != DiskResult::missing)
        return added;
    {
        std::unique_ptr<NewFile> file;
        DiskResult made = disk.makeFile(note, file);
        if (made == DiskResult::done)
            made = file->flush(); // The name must still be there after a power cut.
        if (made != DiskResult::done && made != DiskResult::taken)
            return made;
    }
    return disk.append(note, std::string(beginning) + std::string(lines));
}

} // namespace iconsequence
