#pragma once

#include "Arranger.h"
#include "SongPlaces.h"
#include "SongStrip.h"

namespace iconsequence {

struct AppContext;

// The song as a row of positions, and the buttons that arrange them.
class SongsArea final : public juce::Component,
                        private Workspace::Listener,
                        private juce::ChangeListener,
                        private juce::Timer {
public:
    explicit SongsArea(AppContext&);
    ~SongsArea() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;

private:
    using Action = songs::Action;
    using SongButton = songs::SongButton;

    void connect(SongButton&, Action);
    void makeHoldOneUndoStep(SongButton&);
    void pressGroup();
    void tapPlace(int place);
    std::optional<songs::PlaceRange> firstOfNewGroup() const;
    void setFirstOfNewGroup(std::optional<songs::PlaceRange>);
    void followOrder();
    void say(const juce::String&);

    void refresh();
    void refreshButtons();
    void refreshGroupButton();
    void refreshStrip();
    songs::StripState stripState() const;

    void shownPatternChanged() override { refresh(); }
    void playheadMoved() override { refreshStrip(); }
    void modeChanged() override { refreshStrip(); }
    void changeListenerCallback(juce::ChangeBroadcaster*) override;
    void timerCallback() override;

    AppContext& context;
    Workspace& workspace;
    songs::SongPlaces places{context};
    songs::Arranger arranger{context, places};

    // GROUP asks for the first position and then for the last. Nothing is selected until both are known.
    bool isChoosingGroup = false;
    songs::FollowedPlaces chosenFirst;

    songs::SongStrip strip;
    SongButton addNew{"NEW", "New pattern", "Adds an empty pattern after this position."};
    SongButton clone{"CLONE", "Clone pattern",
                     "Adds a copy of this pattern after it. Edits to one leave the other alone."};
    SongButton repeat{"REPEAT", "Repeat pattern", "Plays this pattern once more after it. An edit changes both."};
    SongButton remove{"DELETE", "Delete", {}};
    SongButton numberDown{songs::Arrow::down, "Lower pattern number", {}};
    SongButton numberUp{songs::Arrow::up, "Higher pattern number", {}};
    SongButton group{"GROUP", "Group", {}};
    SongButton copy{"Copy", "Copy group", "Remembers the selected positions."};
    SongButton pasteClones{"Paste (clone)", "Paste group as clones",
                           "Adds the copied positions after this one, as new patterns."};
    SongButton pasteRepeats{"Paste (repeat)", "Paste group as repeats",
                            "Adds the copied positions after this one, with the same patterns."};
    std::vector<std::pair<Action, SongButton*>> actionButtons;
    juce::Label message;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SongsArea)
};

} // namespace iconsequence
