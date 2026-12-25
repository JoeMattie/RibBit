#pragma once

#include "Arranger.h"
#include "SongButton.h"
#include "SongStrip.h"

namespace iconsequence {

struct AppContext;

// The song as a grid of patterns, and beside it the buttons that arrange them.
class SongsArea final : public juce::Component, private Workspace::Listener, private juce::ChangeListener {
public:
    explicit SongsArea(AppContext&);
    ~SongsArea() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    using Action = songs::Action;
    using SongButton = songs::SongButton;

    // What an arrow changes for as long as it is held.
    struct Selected {
        Identity column;
        std::optional<int> row;

        friend bool operator==(const Selected&, const Selected&) = default;
    };

    void connect(SongButton&, Action);
    void connectArrow(SongButton&, Action, std::optional<Selected>& toChange);
    void perform(Action, HeldSlider heldButton = nullptr);
    bool canUseStrip() const;
    Selected selectedNow() const;

    void refresh();
    void refreshButtons();
    void explainButtons();
    void refreshScrolling();
    void refreshStrip();
    songs::StripState stripState() const;
    std::optional<int> playingPlace() const;

    void shownPlaceChanged() override { refresh(); }
    void playheadMoved() override { refreshStrip(); }
    void modeChanged() override { refresh(); }
    void changeListenerCallback(juce::ChangeBroadcaster*) override;

    AppContext& context;
    Workspace& workspace;
    songs::Arranger arranger{context};

    // Empty while nobody presses the arrow.
    std::optional<Selected> heldForNumberDown;
    std::optional<Selected> heldForNumberUp;

    songs::SongStrip strip;
    juce::Rectangle<int> stripPanel, buttonsPanel;
    SongButton addNew{"NEW", "New", {}};
    SongButton clone{"CLONE", "Clone", {}};
    SongButton repeat{"REPEAT", "Repeat", {}};
    SongButton remove{"DELETE", "Delete", {}};
    SongButton back{songs::Arrow::left, "Scroll back", "Shows earlier columns."};
    SongButton forward{songs::Arrow::right, "Scroll forward", "Shows later columns."};
    SongButton numberDown{songs::Arrow::down, "Lower pattern number", {}};
    SongButton numberUp{songs::Arrow::up, "Higher pattern number", {}};

    // STUB: these come with a later version of the trial. Until then they only keep their places.
    SongButton group{"GROUP", "Group", {}};
    SongButton copy{"Copy", "Copy group", {}};
    SongButton pasteClones{"Paste clone", "Paste group as clones", {}};
    SongButton pasteRepeats{"Paste repeat", "Paste group as repeats", {}};

    std::vector<std::pair<Action, SongButton*>> actionButtons;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SongsArea)
};

} // namespace iconsequence
