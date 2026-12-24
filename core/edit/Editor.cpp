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

    if (!groupHasStep) {
        undoSteps.push_back({current, {command.label, command.pattern}});
        if (undoSteps.size() > options.mostUndoSteps)
            undoSteps.pop_front();
        groupHasStep = groupOpen;
    }
    redoSteps.clear();
    replaceSong(std::move(next));
    return Done{};
}

void Editor::beginGroup()
{
    groupOpen = true;
    groupHasStep = false;
}

void Editor::endGroup()
{
    // A drag that came back to where it began changed nothing, so it leaves no undo step.
    if (groupHasStep && !undoSteps.empty() && *undoSteps.back().song == *current) {
        current = std::move(undoSteps.back().song);
        undoSteps.pop_back();
    }
    groupOpen = false;
    groupHasStep = false;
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
