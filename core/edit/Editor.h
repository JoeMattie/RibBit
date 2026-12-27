#pragma once

#include "core/edit/Command.h"

#include <cstddef>
#include <deque>
#include <functional>
#include <memory>
#include <optional>
#include <string>

namespace iconsequence {

struct EditorOptions {
    std::size_t mostUndoSteps = 200;
};

/// What an undo or redo changed back.
struct HistoryStep {
    std::string label;
    std::optional<int> place; ///< The column that it was in, counted from 0. Empty when it was not in a single one.
    bool changesOnlyVelocity; ///< The step wrote nothing but velocities, so a held chord goes on through it.
    std::size_t number;       ///< Tells one step from another, and never used again.
};

/// Holds the open song and is the only way to change it. Use it from one thread, the screen's.
class Editor {
public:
    explicit Editor(Song song = makeNewSong(), EditorOptions options = {});

    const Song& song() const { return *current; }

    /// The song as it is now. It never changes, so it is safe to hand to another thread.
    std::shared_ptr<const Song> snapshot() const { return current; }

    /// Makes one change. On an Error the song is untouched. A change that alters nothing adds no undo step.
    Status apply(const Command& command);

    /// Whether apply() would allow this change now, and if not, why. For buttons that are greyed out.
    Status check(const Command& command) const;

    /// Everything applied between these two is undone in one go: a whole drag, or one turn of a knob.
    /// When the song ends up as it began, undo and redo stay as they were.
    /// Undo in the middle takes back the changes so far. What follows is then one step of its own.
    void beginGroup();
    void endGroup();
    /// Makes the song as it was before the first change in the open group, as if nobody had made any. Undo and redo stay
    /// as they were, and the group goes on.
    void takeBackGroup();

    /// These always say what undo() and redo() would do now, also inside a group.
    bool canUndo() const { return options.mostUndoSteps > 0 && (!undoSteps.empty() || groupChangedSong()); }
    bool canRedo() const { return !redoSteps.empty() && !groupChangedSong(); }
    std::optional<HistoryStep> undo();
    std::optional<HistoryStep> redo();
    /// Whether the song differs now from the one with which the open group began.
    bool groupChangedSong() const;
    /// The number of the step that undo() would take back now, also inside a group.
    std::optional<std::size_t> undoStepNumber() const;
    /// Whether the history still holds the step with this number, to undo or to redo.
    bool holdsStep(std::size_t number) const;

    /// Starts or opens another song and forgets the undo history.
    /// Fails, and keeps the open song, when findProblem() finds something wrong.
    Status open(Song song);

    void markSaved() { saved = current; }
    /// Whether the song differs from the saved one, however it got there.
    bool hasUnsavedChanges() const { return current != saved && *current != *saved; }

    /// Called after every change, undo, redo and open. The place to send the song to the sound engine.
    std::function<void()> onChange;

private:
    struct Entry {
        std::shared_ptr<const Song> song;
        HistoryStep step;
    };

    void addUndoStep(Entry entry);
    void finishStep();
    HistoryStep swapWithHistory(std::deque<Entry>& from, std::deque<Entry>& to);
    void replaceSong(std::shared_ptr<const Song> next);

    EditorOptions options;
    std::shared_ptr<const Song> current;
    std::shared_ptr<const Song> saved;
    std::deque<Entry> undoSteps;
    std::deque<Entry> redoSteps;
    std::size_t nextStepNumber = 1;
    bool groupOpen = false;
    std::optional<Entry> groupStart; ///< From before the first change in the group. Not an undo step yet.
};

} // namespace iconsequence
