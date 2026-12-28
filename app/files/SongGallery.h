#pragma once

#include "SongDrag.h"
#include "SongEntries.h"
#include "SongIcons.h"

namespace iconsequence {

// The rows of the browser as icons, four beside each other. A song shows the picture of its chips, as its file was last
// saved. Clicks, keys and dragging do the same as in the list.
class SongGallery final : public juce::Component {
public:
    SongGallery(SongBrowser&, Disk&);
    ~SongGallery() override;

    // Call when the browser has changed.
    void refresh();
    void showChosen(); // Scrolls to it.

    // For tests, which have to wait for it and have no other way to find a place.
    bool isWorking() const { return icons.isWorking(); }
    juce::Rectangle<int> placeOf(int entry) const;

    juce::String tooltipOf(int entry) const; // Only a name that is cut off has one.

    void paint(juce::Graphics&) override;
    void paintOverChildren(juce::Graphics&) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress&) override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

private:
    using Row = SongBrowser::Row;

    class Board;
    class Entry;
    class View;
    class Table;

    int size() const { return static_cast<int>(rows.size()); }
    const Row* rowAt(int entry) const;
    int chosenEntry() const; // -1 when none is.
    std::optional<SongDrag::Entry> songOn(const juce::MouseEvent&) const;
    std::optional<std::filesystem::path> folderAt(juce::Point<int> placeInView) const;
    std::pair<int, int> entriesInView() const; // The first one, and the one after the last.
    std::vector<Row> songsToDraw() const;

    void choose(int entry);
    void openChosen(int entry);
    void clicked(int entry, const juce::MouseEvent&);
    void doubleClicked(int entry);
    void placeEntries();
    void paintEntry(juce::Graphics&, const Entry&);
    void paintIcon(juce::Graphics&, const Entry&, const Row&, juce::Rectangle<int> area) const;

    SongBrowser& browser;
    std::vector<Row> rows;
    int visit = 0; // Whose rows these are.
    EntryClicks clicks;
    juce::String message; // In place of the rows.
    SongIcons icons;
    std::unique_ptr<Board> board;
    std::vector<std::unique_ptr<Entry>> entries; // Only for what is in view.
    std::unique_ptr<View> view;
    SongDrag drag;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SongGallery)
};

} // namespace iconsequence
