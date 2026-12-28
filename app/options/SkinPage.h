#pragma once

#include "../look/OwnSkin.h"
#include "../shell/PanelHost.h"

namespace iconsequence {

struct AppContext;
class SkinTile;

// The large panel in which somebody changes the skin that they made and that the app has now.
//
// The whole app gets every change at once, and the settings hold it, so closing the panel or the app loses nothing.
// Save puts the skin into its file. Before that replaces an older state, it has to be pressed again.
class SkinPage final : public juce::Component, public PanelTitleRow, private juce::ChangeListener, private juce::Timer {
public:
    explicit SkinPage(AppContext&);
    ~SkinPage() override;

    juce::Component& titleRow() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    class TitleRow;
    class ColourField;
    class AllNotes;
    using Numbers = std::vector<std::optional<int> look::OwnSkin::*>;
    struct Tile {
        Numbers values; // One for each end.
        std::vector<juce::Colour> colours;
        std::unique_ptr<SkinTile> tile;
    };

    void addTile(const Numbers&, const std::vector<juce::Colour>&, std::unique_ptr<SkinTile>);
    void change(const look::OwnSkin&);
    void refresh();
    void openPicker(ColourField&);
    void goBackToFirst();
    void save();
    void askBeforeReplacing(bool isAsking);
    void changeListenerCallback(juce::ChangeBroadcaster*) override { refresh(); }
    void timerCallback() override { askBeforeReplacing(false); }

    AppContext& context;
    look::OwnSkin skin;
    look::OwnSkin beforeDrag;
    std::optional<look::OwnSkin> beforeGoingBack; // Until the next change.
    bool isAskingToReplace = false;

    std::unique_ptr<TitleRow> title;
    juce::OwnedArray<ColourField> colourFields;
    std::vector<Tile> tiles;
    std::unique_ptr<AllNotes> allNotes;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SkinPage)
};

} // namespace iconsequence
