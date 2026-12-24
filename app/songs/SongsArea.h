#pragma once

#include "Arranger.h"
#include "SongStrip.h"

namespace iconsequence {

struct AppContext;

// The song as a row of positions, and the buttons that arrange them.
class SongsArea final : public juce::Component, private Workspace::Listener, private juce::ChangeListener {
public:
    explicit SongsArea(AppContext&);
    ~SongsArea() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    using Action = songs::Action;
    using SongButton = songs::SongButton;

    void connect(SongButton&, Action);
    void connectArrow(SongButton&, Action, std::optional<Identity>& placeToChange);
    void perform(Action, HeldSlider heldButton = nullptr);
    void pressGroup();
    bool canUseStrip() const;
    void tapPlace(int place);
    std::optional<int> firstOfNewGroup() const;
    std::optional<Identity> shownPlaceIdentity() const;

    void refresh();
    void refreshButtons();
    void refreshGroupButton();
    void refreshStrip();
    songs::StripState stripState() const;
    std::optional<int> playingPlace() const;

    void shownPatternChanged() override { refresh(); }
    void playheadMoved() override { refreshStrip(); }
    void modeChanged() override { refresh(); }
    void changeListenerCallback(juce::ChangeBroadcaster*) override;

    AppContext& context;
    Workspace& workspace;
    songs::Arranger arranger{context};

    // GROUP asks for the first position and then for the last. Nothing is selected until both are known.
    bool isChoosingGroup = false;
    std::optional<Identity> chosenFirst;

    // Empty while nobody presses the arrow.
    std::optional<Identity> placeForNumberDown;
    std::optional<Identity> placeForNumberUp;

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

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SongsArea)
};

} // namespace iconsequence
