#pragma once

#include "SongPlaces.h"

namespace iconsequence::songs {

// What the buttons do. "This position" is the one on screen.
enum class Action {
    addNew,      // An empty pattern after this position
    clone,       // A copy of this pattern after it
    repeat,      // The same pattern again after it
    remove,      // Takes out the group, or this position when no group is selected
    numberDown,  // Plays the next lower pattern number at this position
    numberUp,    // Plays the next higher one
    copyGroup,   // Remembers the group
    pasteClones, // Puts new copies of its patterns after this position
    pasteRepeats // Puts the same patterns after this position
};

// Turns buttons and drags into commands for the core, which knows the rules, and afterwards shows the position
// that the person expects to be on.
class Arranger final {
public:
    Arranger(AppContext&, SongPlaces&);

    // Why this cannot be done now, in words for the person. Empty when it can.
    std::optional<juce::String> whyNot(Action) const;

    // Does it, or says why not. What a button does while it is held down is one step to undo.
    void perform(Action, HeldSlider heldButton = nullptr);

    // A box was dragged to another place.
    void move(int from, int to);

    // Call this after every change to the song. A group copied from another song cannot be pasted.
    void songChanged();

private:
    // One change to the song and what comes with it.
    struct Plan {
        Command command;
        std::optional<PlaceRange> group; // What is selected afterwards
        int shownPlace;                  // What is on screen afterwards
    };

    Result<Plan> plan(Action) const;
    Plan planToAdd(Command, int place, int count) const;
    Plan planToRemove(const PlaceRange&) const;
    void carryOut(const Plan&, HeldSlider heldButton = nullptr);
    void rememberGroup();

    const Editor& editor; // Changes go through the Workspace.
    Workspace& workspace;
    SongPlaces& places;
    std::vector<Pattern> copied; // As they were when Copy was pressed

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Arranger)
};

} // namespace iconsequence::songs
