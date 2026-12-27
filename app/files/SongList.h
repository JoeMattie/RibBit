#pragma once

#include "SongBrowser.h"
#include "SongDrag.h"

namespace iconsequence {

// The rows of the browser. A click chooses one, and a double click opens a song or goes into a folder. A song can be
// dragged into a folder.
class SongList final : public juce::Component, private juce::ListBoxModel {
public:
    explicit SongList(SongBrowser&);
    ~SongList() override;

    // Call when the browser has changed.
    void refresh();
    void focusRows();

    void paintOverChildren(juce::Graphics&) override;
    void resized() override { list.setBounds(getLocalBounds()); }

private:
    using Row = SongBrowser::Row;

    void tellScreenReader();

    int getNumRows() override { return static_cast<int>(rows.size()); }
    juce::String getNameForRow(int row) override;
    juce::String getTooltipForRow(int row) override;
    void paintListBoxItem(int row, juce::Graphics&, int width, int height, bool isChosen) override;
    void selectedRowsChanged(int row) override;
    void listBoxItemClicked(int row, const juce::MouseEvent&) override;
    void backgroundClicked(const juce::MouseEvent&) override { clickedAt = juce::Time::getMillisecondCounter(); }
    void listBoxItemDoubleClicked(int row, const juce::MouseEvent&) override;
    void returnKeyPressed(int) override { browser.openChosen(); }
    void deleteKeyPressed(int) override { browser.deleteChosen(); }

    const Row* rowAt(int row) const;
    const Row* rowOf(const std::filesystem::path&) const;
    std::optional<SongDrag::Song> songOn(juce::Component&) const;
    std::filesystem::path folderAt(juce::Point<int>) const;
    int chosenRow() const; // -1 when none is.

    struct Click {
        std::filesystem::path path;
        int number = 0; // JUCE counts every click in the app.

        bool operator==(const Click&) const = default;
    };

    SongBrowser& browser;
    std::vector<Row> rows;
    int visit = 0;             // Whose rows these are.
    int visitOfFirstClick = 0; // Of the clicks that follow each other right now.
    juce::uint32 clickedAt = 0;
    Click firstClick; // The last one on a row that can be the first half of a double click.
    bool isRefreshing = false;
    juce::String message; // In place of the rows.
    juce::ListBox list;
    SongDrag drag;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SongList)
};

} // namespace iconsequence
