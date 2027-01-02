#pragma once

#include "CellSelection.h"
#include "PlaceGroup.h"
#include "SideCommands.h"
#include "core/edit/Editor.h"
#include "core/edit/Selection.h"

#include <cstddef>
#include <deque>
#include <memory>
#include <optional>
#include <variant>
#include <vector>

namespace iconsequence {

/// An automation note: its slot on screen, and the pattern that has it on its back.
struct AutomationNoteAt {
    SlotPosition slot;
    Identity pattern;

    friend bool operator==(const AutomationNoteAt&, const AutomationNoteAt&) = default;
};

/// A gesture edits a particular note, or writes from an armed cursor even as playback advances.
struct ArmedInput {
    SlotPosition cursor;
    bool follows;
    int history;
    bool operator==(const ArmedInput& other) const
    {
        return history == other.history && follows == other.follows && cursor.track == other.cursor.track &&
               (follows || cursor.step == other.cursor.step);
    }
};
using AutomationInput = std::variant<AutomationNoteAt, ArmedInput>;

/// What the Workspace knows about a song and does not write into it. Each song that is open has its own.
struct StateOfSong {
    struct Selected {
        SlotPosition cursor;
        CellSelection cells;
        bool operator==(const Selected&) const = default;
    };
    /// What was selected in which song, right before copySelectionTo() or eraseToTheLeft() and right after it, and the
    /// step it made.
    struct MovedSelection {
        std::size_t step;
        struct Side {
            std::shared_ptr<const Song> song;
            Selected selected;
            std::vector<Selected> passed{}; ///< Where eraseToTheLeft() has been in this song without erasing anything.
            bool has(const Selected&) const;
        };
        Side before, after;
    };
    /// The same for a copy of a pattern by right click, and for the step that takes out this copy again.
    struct PlacedPattern {
        std::size_t step;
        OrderSlot source, copy;
        Identity sourceColumn;
        PatternId sourcePattern, copiedPattern;
        int choiceBefore, choiceAfter; // Before and after the copy was placed. See choice.
        bool isTakenOut = false;
    };
    /// Where the group was in the orders that it has been through since it was selected.
    struct GroupInOrder {
        std::vector<Column> order;
        PlaceRange places;
    };

    int shown = 0; // Counts in knownOrder. An edit can take it out of the song, so read shownPlace().
    std::optional<int> chosenRow = 0; // Of the new song that the app starts with.
    // Each other column or slot that the person selects gets a new number. The music moves on without one.
    int choice = 0;
    std::optional<Identity> heldColumn; // Has the slot that the screen stays at, see staysAtSlot().
    bool holdsCopy = false;             // This slot has got a copy by right click, so it need not be empty.
    PatternSide sideInView = PatternSide::notes;
    std::deque<MovedSelection> movedSelections;
    std::deque<PlacedPattern> placedPatterns;
    Velocity nextVelocity{Velocity::highest};
    InstrumentNumber currentInstrument{1};
    // The selected note, once it has been on the controls with an instrument that it changes. From then on, the person
    // chooses the instrument.
    std::optional<AutomationNoteAt> openedNote;
    // The one that was open before such a note opened another one. New notes on the front get it again.
    std::optional<InstrumentNumber> instrumentOfFront;

    std::optional<PlaceRange> selectedGroup; // Counts in knownOrder. An edit can move it, so read group().
    // DELETE takes out the group. Only a choice or something new in the song changes this, no other edit.
    bool groupWasChosenLast = false;
    std::vector<Column> knownOrder;
    std::deque<GroupInOrder> earlierGroups;

    bool looping = false;
    std::optional<Identity> loopBeforeCopy; // While the note grid shows a copy and the song strip follows the loop.
    /// Where the playhead is while nothing plays, and its place in the order, also while an edit has taken that out.
    /// All songs share the step. See Workspace::swapSong().
    PlayPosition waitingPlayhead;
    std::optional<Identity> waitingPlace;
};

/// A song that is open and not in view, just as it was left: with its undo history, its column and its group. See
/// Workspace::swapSong().
class SongAside {
public:
    /// A new song, as the app starts with one.
    SongAside() : SongAside(makeNewSong(), 0) {}
    /// As after Workspace::openSong(). Throws std::invalid_argument when findProblem() finds a problem.
    explicit SongAside(Song, std::optional<int> selectedRow = std::nullopt);

    std::shared_ptr<const Song> snapshot() const { return edited.snapshot(); }
    /// Whether there is something to undo or to redo.
    bool hasHistory() const { return edited.hasHistory(); }

private:
    friend class Workspace;

    EditedSong edited;
    StateOfSong state;
};

} // namespace iconsequence
