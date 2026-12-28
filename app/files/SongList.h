#pragma once

#include "SongDrag.h"
#include "SongEntries.h"

namespace iconsequence {

// The rows of the browser. A click chooses one, and a double click opens a song or goes into a folder. A song can be
// dragged into a folder.
class SongList final : public juce::Component, private juce::ListBoxModel {
public:
    explicit SongList(SongBrowser&);
    ~SongList() override;

    // Call when the browser has changed.
    void refresh();
    void showChosen(); // Scrolls to it.
    void focusRows();

    void paintOverChildren(juce::Graphics&) override;
    void resized() override { list.setBounds(getLocalBounds()); }

private:
    using Row = SongBrowser::Row;

    int getNumRows() override { return static_cast<int>(rows.size()); }
    juce::String getNameForRow(int row) override;
    juce::String getTooltipForRow(int row) override;
    void paintListBoxItem(int row, juce::Graphics&, int width, int height, bool isChosen) override;
    void selectedRowsChanged(int row) override;
    void listBoxItemClicked(int row, const juce::MouseEvent&) override;
    void backgroundClicked(const juce::MouseEvent& click) override { clicks.mayChoose(click, {}, visit); }
    void listBoxItemDoubleClicked(int row, const juce::MouseEvent&) override;
    void returnKeyPressed(int) override { browser.openChosen(); }
    void deleteKeyPressed(int) override { browser.deleteChosen(); }

    const Row* rowAt(int row) const;
    std::optional<SongDrag::Entry> songOn(juce::Component&) const;
    int folderAt(juce::Point<int> placeInView) const; // Its row, or -1.
    int chosenRow() const;                            // -1 when none is.
    void chooseAgain();

    SongBrowser& browser;
    std::vector<Row> rows;
    int visit = 0; // Whose rows these are.
    EntryClicks clicks;
    bool isRefreshing = false;
    juce::String message; // In place of the rows.
    juce::ListBox list;
    SongDrag drag;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SongList)
};

} // namespace iconsequence
