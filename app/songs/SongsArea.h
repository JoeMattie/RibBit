#pragma once

#include "../patterns/PatternPictures.h"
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

    // The clock for a portion of the chips. Tests replace it, as DeliberatePress::millisecondsNow.
    static inline double (*millisecondsNow)() = [] { return juce::Time::getMillisecondCounterHiRes(); };

    struct EditButtons {
        songs::SongButton &addNew, &clone, &repeat, &remove, &copy, &pasteClones, &pasteRepeats;
    };
    EditButtons editButtons() { return {addNew, clone, repeat, remove, copy, pasteClones, pasteRepeats}; }

    songs::SongButton& groupButton() { return group; }
    void setRotateMode(std::function<bool()> active) { strip.isRotateOn = std::move(active); }
    bool canRotatePatterns() const { return rotationAvailable; }
    void pressSelect();
    void moveSelector(SlotDistance);
    void setSelectorColour(look::ColourName colour) { strip.setSelectorColour(colour); }
    void wheelOutsideStrip(const juce::MouseEvent& event) { strip.wheelOutside(event); }

    void deleteSelection()
    {
        if (remove.isEnabled())
            perform(Action::remove);
    }

    void changePatternNumber(int step) { perform(step > 0 ? Action::numberUp : Action::numberDown); }
    bool canChangePatternNumber(int step) const
    {
        return !arranger.whyNot(step > 0 ? Action::numberUp : Action::numberDown);
    }

    std::function<void()> onShelfButtonsChanged;

    bool isTappingSlot() const { return tappingSlot; }

    void paint(juce::Graphics&) override;
    void resized() override;
    void lookAndFeelChanged() override;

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
    void pressGroup();
    void tap(int place, std::optional<int> row);
    void doubleClickEmpty(OrderSlot);
    void selectGroup(PlaceRange places);
    void selectCells(const CellSelection&, bool requirePattern);
    std::optional<int> firstOfNewGroup() const;
    bool canTapStrip() const;
    bool canUseStrip() const;
    Selected selectedNow() const;

    void arrange(const std::function<void()>& change);
    void refresh();
    void refreshButtons();
    void explainButtons();
    void refreshGroupButtons();
    void refreshScrolling();
    void refreshStrip();
    void showInStrip();
    bool hasOtherPatterns(const Column& before) const;
    void tellStrip();
    bool haveSoundsMoved();
    void soundsRestTimer();
    void chipsTimerCallback();
    songs::StripState stripState() const;
    std::optional<int> playingPlace() const;

    void letGoOfSong() override;
    void shownPlaceChanged() override { refresh(); }
    void historyLedHere(bool hasArranged) override;
    void playheadMoved() override { refreshStrip(); }
    void modeChanged() override { refresh(); }
    void changeListenerCallback(juce::ChangeBroadcaster*) override;

    AppContext& context;
    Workspace& workspace;
    songs::Arranger arranger{context};

    std::optional<Column> columnBefore; // The one on screen, while arrange() changes the song
    bool tappingSlot = false;
    bool isStripWaiting = false; // For the end of Undo or Redo
    bool hasHistoryArranged = false; // For the strip, see historyLedHere().

    // GROUP asks for the first column and then for the last. Nothing is selected until both are known.
    bool isChoosingGroup = false;
    bool didTapChooseGroup = false; // The last one
    std::optional<Identity> chosenFirst;

    // Empty while nobody presses the arrow.
    std::optional<Selected> heldForNumberDown;
    std::optional<Selected> heldForNumberUp;

    patterns::PatternPictures pictures;
    juce::uint32 lastSoundChange = 0;
    juce::TimedCallback soundsRest{[this] { soundsRestTimer(); }};
    juce::TimedCallback chipsTimer{[this] { chipsTimerCallback(); }};
    songs::SongStrip strip;
    bool rotationAvailable = false;
    juce::Rectangle<int> stripPanel, buttonsPanel;
    SongButton addNew{"NEW", "New", {}};
    SongButton clone{"CLONE", "Clone", {}};
    SongButton repeat{"REPEAT", "Repeat", {}};
    SongButton remove{"DELETE", "Delete", {}};
    SongButton back{songs::Arrow::left, "Scroll back", "Shows earlier columns."};
    SongButton forward{songs::Arrow::right, "Scroll forward", "Shows later columns."};
    SongButton numberDown{songs::Arrow::down, "Lower pattern number", {}};
    SongButton numberUp{songs::Arrow::up, "Higher pattern number", {}};
    SongButton group{"GROUP", "Group", {}};
    SongButton copy{"Copy", "Copy group", "Remembers the columns of the group."};
    SongButton pasteClones{"Paste clone", "Paste group as clones",
                           "Adds the copied columns after this one, with new patterns."};
    SongButton pasteRepeats{"Paste repeat", "Paste group as repeats",
                            "Adds the copied columns after this one, with the same patterns."};
    std::vector<std::pair<Action, SongButton*>> actionButtons;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SongsArea)
};

} // namespace iconsequence
