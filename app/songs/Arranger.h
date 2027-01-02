#pragma once

#include "../controls/Workspace.h"
#include "../grid/EraseStroke.h"
#include "Places.h"
#include "core/edit/SongCommands.h"
#include "songfile/storage/WhichSong.h"

namespace iconsequence {
struct AppContext;
class SongDesk;
}

namespace iconsequence::songs {

// What the buttons do. They act on what is selected in the arranger: one slot, or the whole column on screen. A new
// column comes right after the one on screen. A new pattern goes into the slot to the right, or into a column of its own
// when that slot is taken.
enum class Action {
    addNew,      // An empty pattern. In an empty slot, it goes there. For a whole column, one in every row
    clone,       // A copy
    repeat,      // The same pattern or patterns again
    remove,      // Takes out whichever the person chose last, the group or the selected place
    numberDown,  // Plays the next lower pattern number in this slot
    numberUp,    // Plays the next higher one
    copyGroup,   // Remembers the group
    pasteClones, // Puts new copies of its patterns after this column
    pasteRepeats // Puts the same patterns after this column
};

// Turns buttons and drags into commands for the core, which knows the rules, and afterwards selects what the person
// expects to go on with.
class Arranger final {
public:
    explicit Arranger(AppContext&);

    // Why this cannot be done now, in words for the person. Empty when it can.
    std::optional<juce::String> whyNot(Action) const;

    // The group that DELETE takes out now: the group while it was chosen last, otherwise nothing.
    std::optional<PlaceRange> deleteGroup() const;

    // Does it, or says why not. What a button does while it is held down is one step to undo. CLONE and REPEAT put
    // copies of a box to its right, into the empty rectangle there or into new columns, so the box never holds a
    // pattern that was not in it before.
    void perform(Action, HeldSlider heldButton = nullptr);
    // Whether the last change has taken out a copy that a right click had just made, so its source is selected now.
    bool hasTakenOutCopy() const { return tookOutCopy; }

    // These three say whether they have changed the song.
    // A column was dragged by its number to another place.
    bool moveColumn(int from, int to);

    // Copies of neighbouring columns were dragged to this place, in the same order. The last of them is then on screen,
    // as after a Paste, unless Loop repeats the column on screen, as below. What Copy has remembered stays.
    bool copyColumns(PlaceRange from, int place, CopyOfPattern);
    bool canCopyColumns(PlaceRange from, int place, CopyOfPattern) const;

    // A pattern, or a copy of it, was dragged to another slot. The place after the last column is allowed, too. It is
    // then selected. But while Loop repeats the column on screen, another column does not come to the screen, because
    // the music would go there.
    bool dropPattern(OrderSlot from, const DropTarget&, std::optional<CopyOfPattern>);
    bool canDropPattern(OrderSlot from, const DropTarget&, std::optional<CopyOfPattern>) const;

    // The box around several patterns, which DELETE takes out. Any other change of the song than a drag of the box ends
    // it, and Undo of that brings it back. One around nothing is none.
    void selectBlock(std::optional<PatternBlock>);
    std::optional<PatternBlock> block() const;
    void selectCells(const CellSelection&);
    std::optional<CellSelection> selectedCells() const;
    // Moves or copies its patterns. The box is around them at their new place then. What is on screen stays there.
    bool dropBlock(const PatternBlock&, const DropTarget&, std::optional<CopyOfPattern>);
    bool canDropBlock(const PatternBlock&, const DropTarget&, std::optional<CopyOfPattern>) const;

    // The slot plays this pattern from now on, and is selected as after a drop.
    bool changeNumber(OrderSlot, PatternId);

    // Puts a new, empty pattern into an empty slot and selects it. The place after the last column is allowed, too.
    bool addPatternIn(OrderSlot);

    std::vector<Column> previewRepeats(const BoxRepeats&) const;
    bool rotate(const std::vector<Column>& order);
    bool repeatBox(const BoxRepeats&);
    bool eraseStroke(const EraseStroke&);
    bool eraseRow(const PatternBlock&);

    // A right click clears a filled slot or repeats the selection. A middle click clones.
    RightClicked copyAt(OrderSlot, std::optional<OrderSlot> selected, CopyOfPattern);

    // Remove one pattern. On an empty slot a pen click places an independent copy instead.
    RightClicked takeOutOrCopyInto(OrderSlot, std::optional<OrderSlot> selected);

    // Call this after every change to the song. A group from before Instrument Track Lock Mode was switched cannot be
    // pasted: its notes hold other instruments than they play.
    void songChanged();

private:
    // One change to the song and what comes with it.
    struct Plan {
        Command command;
        int shownPlace; // What is on screen afterwards
        bool emptiesSelected = false;
    };

    Result<Plan> plan(Action) const;
    Result<Plan> planForSlot(Action, OrderSlot) const;
    Result<Plan> planForColumn(Action) const;
    Result<Plan> planForBlock(Action, const PatternBlock&) const;
    // A group can only be pasted into its own song. It waits there while the other of two songs is in view.
    std::optional<Error> whyNotPaste() const;
    Plan planToRemove(const PlaceRange&) const;
    Plan planToErase(std::vector<OrderSlot>) const;
    Plan planToEmpty(OrderSlot) const;
    RightClicked placeCopy(OrderSlot source, OrderSlot slot, CopyOfPattern);
    std::optional<PatternId> patternIn(OrderSlot) const;
    void selectAfterDrop(OrderSlot landing, Identity shownBefore, bool isNew);
    std::optional<int> placeKeptByLoop(Identity shownBefore) const;
    bool carryOut(const Plan&, HeldSlider heldButton = nullptr, bool isNew = false);
    void rememberGroup();
    void rememberBlock(const PatternBlock&);
    DropTarget rightOf(const PatternBlock&) const;

    const Editor& editor; // Changes go through the Workspace.
    Workspace& workspace;
    const SongDesk& desk;
    CopiedColumns copied; // As they were when Copy was pressed
    std::optional<Identity> copiedFrom; // The song
    WhichSong copiedIn = WhichSong::a;  // Where that song is open
    bool copiedInTrackLock = false;
    bool tookOutCopy = false;

    struct BlockInOrder {
        std::vector<Column> order;
        CellSelection cells;
    };
    std::deque<BlockInOrder> blocks; // The one box, where it was in each song since it was drawn, for Undo and Redo

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Arranger)
};

} // namespace iconsequence::songs
