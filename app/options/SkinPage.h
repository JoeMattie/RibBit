#pragma once

#include "../controls/Workspace.h"
#include "../look/Skins.h"
#include "../shell/PanelHost.h"

namespace iconsequence {

struct AppContext;
class SkinTile;

// The large panel in which somebody changes the skin that they made and that the app has now.
//
// The whole app gets every change at once, and the settings hold it, so closing the panel or the app loses nothing.
// Save puts the skin into its file. Before that replaces an older state, it has to be pressed again.
class SkinPage final : public juce::Component,
                       public PanelTitleRow,
                       private juce::ChangeListener,
                       private Workspace::Listener {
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
    using Number = std::optional<int> look::OwnSkin::*; // Visual C++ cannot read this between the angle brackets.
    using Numbers = std::vector<Number>;
    struct Tile {
        Numbers values; // One for each end.
        std::vector<juce::Colour> colours;
        std::unique_ptr<SkinTile> tile;
    };

    void addTile(const Numbers&, const std::vector<juce::Colour>&, std::unique_ptr<SkinTile>);
    void change(look::OwnSkin);
    void refresh();
    void openPicker(ColourField&);
    void goBackToFirst();
    void save();
    void rename(const juce::String& newName);
    look::OwnSkinWithFile withFile() const { return {skin, file}; }
    void takeNameAndFile(const look::OwnSkinWithFile&);
    void takeChosen();
    void remove();
    void openAllSkins();
    void showNotes();
    void changeListenerCallback(juce::ChangeBroadcaster*) override;
    void modeChanged() override { showNotes(); }

    AppContext& context;
    look::OwnSkin skin;
    std::optional<look::FileOfSkin> file; // Of this skin, if it has one.
    look::OwnSkin beforeDrag;
    std::optional<look::OwnSkin> beforeGoingBack; // Until the next change.

    std::unique_ptr<TitleRow> title;
    juce::OwnedArray<ColourField> colourFields;
    std::vector<Tile> tiles;
    std::unique_ptr<AllNotes> allNotes;
    juce::String headingOfNotes;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SkinPage)
};

} // namespace iconsequence
