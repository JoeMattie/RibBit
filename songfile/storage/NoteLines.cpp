#include "songfile/storage/NoteLines.h"

#include "songfile/format/JsonTree.h"
#include "songfile/format/JsonWriter.h"

#include <cstddef>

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

} // namespace iconsequence
