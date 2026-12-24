#include "core/edit/Editor.h"

#include <stdexcept>
#include <utility>

namespace iconsequence {

Editor::Editor(Song song, EditorOptions editorOptions) : options(editorOptions)
{
    if (const auto problem = findProblem(song))
        throw std::invalid_argument(*problem);
    current = std::make_shared<const Song>(std::move(song));
    saved = current;
}

Status Editor::apply(const Command& command)
{
    auto next = std::make_shared<Song>(*current);
    if (const Status status = command.change(*next); !status)
        return status;
    if (const auto problem = findProblem(*next))
        return Error{ErrorKind::refused, *problem};
    if (*next == *current)
        return Done{};

    Entry before{current, {command.label, command.pattern}};
    if (!groupOpen)
        addUndoStep(std::move(before));
    else if (!groupStart)
        groupStart = std::move(before);
    replaceSong(std::move(next));
    return Done{};
}

void Editor::beginGroup()
{
    endGroup();
    groupOpen = true;
}

void Editor::endGroup()
{
    if (groupChangedSong())
        addUndoStep(std::move(*groupStart));
    else if (groupStart)
        current = groupStart->song;
    groupStart.reset();
    groupOpen = false;
}

std::optional<HistoryStep> Editor::undo()
{
    return swapWithHistory(undoSteps, redoSteps);
}

std::optional<HistoryStep> Editor::redo()
{
    return swapWithHistory(redoSteps, undoSteps);
}

Status Editor::open(Song song)
{
    if (const auto problem = findProblem(song))
        return Error{ErrorKind::refused, *problem};
    endGroup();
    undoSteps.clear();
    redoSteps.clear();
    auto opened = std::make_shared<const Song>(std::move(song));
    saved = opened;
    replaceSong(std::move(opened));
    return Done{};
}

void Editor::addUndoStep(Entry entry)
{
    undoSteps.push_back(std::move(entry));
    if (undoSteps.size() > options.mostUndoSteps)
        undoSteps.pop_front();
    redoSteps.clear();
}

std::optional<HistoryStep> Editor::swapWithHistory(std::deque<Entry>& from, std::deque<Entry>& to)
{
    endGroup();
    if (from.empty())
        return std::nullopt;
    Entry entry = std::move(from.back());
    from.pop_back();
    to.push_back({current, entry.step});
    replaceSong(std::move(entry.song));
    return entry.step;
}

void Editor::replaceSong(std::shared_ptr<const Song> next)
{
    current = std::move(next);
    if (onChange)
        onChange();
}

} // namespace iconsequence
