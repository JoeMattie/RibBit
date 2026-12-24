#include "core/edit/Editor.h"

#include <stdexcept>
#include <utility>

namespace iconsequence {

namespace {

Status change(Song& song, const Command& command)
{
    if (const Status status = command.change(song); !status)
        return status;
    if (const auto problem = findProblem(song))
        return Error{ErrorKind::refused, *problem};
    return Done{};
}

/// Two equal places that changed places count as a change, because the engine follows the one that plays.
bool isUnchanged(const Song& before, const Song& after)
{
    return before == after && haveSameIdentities(before, after);
}

} // namespace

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
    if (const Status status = change(*next, command); !status)
        return status;
    if (isUnchanged(*current, *next))
        return Done{};

    Entry before{current, {takeLabel.value_or(command.label), command.pattern}};
    if (!groupOpen && !takeLabel)
        addUndoStep(std::move(before));
    else if (!groupStart)
        groupStart = std::move(before);
    replaceSong(std::move(next));
    return Done{};
}

Status Editor::check(const Command& command) const
{
    Song copy = *current;
    return change(copy, command);
}

void Editor::beginGroup()
{
    if (!takeLabel)
        finishStep();
    groupOpen = true;
}

void Editor::endGroup()
{
    if (!takeLabel)
        finishStep();
    groupOpen = false;
}

void Editor::beginTake(std::string label)
{
    finishStep();
    takeLabel = std::move(label);
}

void Editor::endTake()
{
    finishStep();
    takeLabel.reset();
}

std::optional<HistoryStep> Editor::undo()
{
    if (!canUndo())
        return std::nullopt;
    finishStep();
    return swapWithHistory(undoSteps, redoSteps);
}

std::optional<HistoryStep> Editor::redo()
{
    if (!canRedo())
        return std::nullopt;
    finishStep();
    return swapWithHistory(redoSteps, undoSteps);
}

Status Editor::open(Song song)
{
    if (const auto problem = findProblem(song))
        return Error{ErrorKind::refused, *problem};
    endTake();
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

bool Editor::groupChangedSong() const
{
    return groupStart && !isUnchanged(*groupStart->song, *current);
}

/// Turns what the open group did so far into an undo step, if it did anything.
void Editor::finishStep()
{
    if (groupChangedSong())
        addUndoStep(std::move(*groupStart));
    groupStart.reset();
}

HistoryStep Editor::swapWithHistory(std::deque<Entry>& from, std::deque<Entry>& to)
{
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
