#pragma once

#include "SongDesk.h"

namespace iconsequence {

// The songs in the Songs folder, newest first. A tap chooses one, and a double tap opens it.
class SongList final : public juce::Component, private juce::ListBoxModel {
public:
    explicit SongList(SongDesk&);
    ~SongList() override;

    std::optional<juce::File> chosen() const;
    std::function<void()> onChoose; // Another one is chosen, or none.
    std::function<void()> onOpen;
    std::function<void()> onDelete;

    // Call when the desk has changed. The same song stays chosen.
    void refresh();

    juce::String textWithoutSongs() const; // What stands in the empty list.

    void paintOverChildren(juce::Graphics&) override;
    void resized() override;

private:
    void tellScreenReader();

    struct Row {
        juce::File file;
        juce::String saved;
        bool isOpen;
    };

    int getNumRows() override { return static_cast<int>(songs.size()); }
    juce::String getNameForRow(int row) override;
    void paintListBoxItem(int row, juce::Graphics&, int width, int height, bool isChosen) override;
    void selectedRowsChanged(int) override { onChoose(); }
    void listBoxItemDoubleClicked(int, const juce::MouseEvent&) override { onOpen(); }
    void returnKeyPressed(int) override { onOpen(); }
    void deleteKeyPressed(int) override { onDelete(); }

    SongDesk& desk;
    std::vector<Row> songs;
    juce::String textInList; // Only while there are no songs in it.
    juce::ListBox list;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SongList)
};

} // namespace iconsequence
