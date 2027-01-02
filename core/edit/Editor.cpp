#include "core/edit/Editor.h"

#include <algorithm>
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
    storeTrackInstruments(song);
    return Done{};
}

/// Two equal places that changed places count as a change, because the engine follows the one that plays.
bool isUnchanged(const Song& before, const Song& after)
{
    return before == after && haveSameIdentities(before, after);
}

} // namespace

EditedSong::EditedSong(Song song)
{
    if (const auto problem = findProblem(song))
        throw std::invalid_argument(*problem);
    current = std::make_shared<const Song>(std::move(song));
    saved = current;
}

Editor::Editor(Song song, EditorOptions editorOptions) : options(editorOptions), edited(std::move(song)) {}

Status Editor::apply(const Command& command)
{
    auto next = std::make_shared<Song>(*edited.current);
    if (const Status status = change(*next, command); !status)
        return status;
    if (isUnchanged(*edited.current, *next))
        return Done{};

    Entry before{edited.current, {command.label, command.place, command.changesOnlyVelocity, nextStepNumber++}};
    if (!groupOpen)
        addUndoStep(std::move(before));
    else if (!groupStart)
        groupStart = std::move(before);
    replaceSong(std::move(next));
    return Done{};
}

Status Editor::check(const Command& command) const
{
    Song copy = *edited.current;
    return change(copy, command);
}

void Editor::beginGroup()
{
    finishStep();
    groupOpen = true;
}

void Editor::endGroup()
{
    finishStep();
    groupOpen = false;
}

void Editor::takeBackGroup()
{
    if (const auto start = std::exchange(groupStart, std::nullopt); start && start->song != edited.current)
        replaceSong(start->song);
}

std::optional<HistoryStep> Editor::undo()
{
    if (!canUndo())
        return std::nullopt;
    finishStep();
    return swapWithHistory(edited.undoSteps, edited.redoSteps);
}

std::optional<HistoryStep> Editor::redo()
{
    if (!canRedo())
        return std::nullopt;
    finishStep();
    return swapWithHistory(edited.redoSteps, edited.undoSteps);
}

std::optional<std::size_t> Editor::undoStepNumber() const
{
    if (!canUndo())
        return std::nullopt;
    if (groupChangedSong())
        return groupStart->step.number;
    return edited.undoSteps.back().step.number;
}

bool Editor::holdsStep(std::size_t number) const
{
    if (groupChangedSong() && groupStart->step.number == number)
        return true;
    for (const auto& entry : edited.undoSteps)
        if (entry.step.number == number)
            return true;
    for (const auto& entry : edited.redoSteps)
        if (entry.step.number == number)
            return true;
    return false;
}

void Editor::foldCancellationInto(std::size_t keep, std::span<const std::size_t> temporarySteps,
                                  const std::function<void(Song&)>& restore)
{
    auto& steps = edited.undoSteps;
    if (groupStart || steps.size() < 3 || steps[steps.size() - 2].step.number != keep)
        return;

    const auto temporary = [&](const Entry& entry) {
        return std::ranges::find(temporarySteps, entry.step.number) != temporarySteps.end();
    };
    const auto first = std::ranges::find_if(steps, temporary);
    if (first == steps.end())
        return;

    // The first independent edit can reuse the snapshot from before the drawing.
    auto out = first;
    for (auto it = first + 1; it != steps.end() - 1; ++it) {
        if (temporary(*it))
            continue;
        if (out != first) {
            auto before = std::make_shared<Song>(*it->song);
            restore(*before);
            out->song = std::move(before);
        }
        out->step = std::move(it->step);
        ++out;
    }
    steps.erase(out, steps.end());
}

Status Editor::open(Song song)
{
    if (const auto problem = findProblem(song))
        return Error{ErrorKind::refused, *problem};
    endGroup();
    edited.undoSteps.clear();
    edited.redoSteps.clear();
    auto opened = std::make_shared<const Song>(std::move(song));
    edited.saved = opened;
    replaceSong(std::move(opened));
    return Done{};
}

void Editor::swapSong(EditedSong& other)
{
    endGroup();
    std::swap(edited, other);
    if (onChange)
        onChange();
}

void Editor::addUndoStep(Entry entry)
{
    edited.undoSteps.push_back(std::move(entry));
    if (edited.undoSteps.size() > options.mostUndoSteps)
        edited.undoSteps.pop_front();
    edited.redoSteps.clear();
}

bool Editor::groupChangedSong() const
{
    return groupStart && !isUnchanged(*groupStart->song, *edited.current);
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
    to.push_back({edited.current, entry.step});
    replaceSong(std::move(entry.song));
    return entry.step;
}

void Editor::replaceSong(std::shared_ptr<const Song> next)
{
    edited.current = std::move(next);
    if (onChange)
        onChange();
}

} // namespace iconsequence
