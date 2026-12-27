#pragma once

#include "SongDesk.h"
#include "SongFinder.h"

namespace iconsequence {

// The songs that the finder has found, newest first. A tap chooses one, and a double tap opens it.
//
// Two songs in different folders can have the same name. So one that is not in the Songs folder shows its folder, and
// everything here goes by the whole path.
class SongList final : public juce::Component, private juce::ListBoxModel {
public:
    SongList(SongDesk&, SongFinder&);
    ~SongList() override;

    std::optional<juce::File> chosen() const;
    // Where the chosen one is, as people know it. Empty while all songs in the list are in the same folder.
    juce::String folderOfChosen() const;
    std::function<void()> onChoose; // Another one is chosen, or none.
    std::function<void()> onOpen;
    std::function<void()> onDelete;

    // Call when the desk or the finder has changed. The same song stays chosen.
    void refresh();

    juce::String textWithoutSongs() const; // What stands in the empty list.
    // Folders in this one are shown without the way to it. Change it only before the list is drawn.
    juce::File home = juce::File::getSpecialLocation(juce::File::userHomeDirectory);

    // Stands below the songs, because those of this folder are missing. Empty when each Songs folder can be read.
    juce::String textAboutUnreadable() const;

    void paintOverChildren(juce::Graphics&) override;
    void resized() override;

private:
    void tellScreenReader();

    int getNumRows() override { return static_cast<int>(songs.size()); }
    juce::String getNameForRow(int row) override;
    juce::String getTooltipForRow(int row) override;
    void paintListBoxItem(int row, juce::Graphics&, int width, int height, bool isChosen) override;
    void selectedRowsChanged(int) override { onChoose(); }
    void listBoxItemClicked(int row, const juce::MouseEvent&) override;
    void listBoxItemDoubleClicked(int row, const juce::MouseEvent&) override;
    void returnKeyPressed(int) override { onOpen(); }
    void deleteKeyPressed(int) override { onDelete(); }

    const FoundSong* songAt(int row) const;
    int rowOf(const std::filesystem::path& song) const; // -1 when it is not in the list.
    juce::String folderOf(const FoundSong&) const;      // Empty for the Songs folder.
    juce::String shortFolderOf(const FoundSong&, int width);

    struct Click {
        std::filesystem::path song;
        int number = 0; // JUCE counts every click in the app.

        bool operator==(const Click&) const = default;
    };

    SongDesk& desk;
    SongFinder& finder;
    std::vector<FoundSong> songs;
    Click firstClick; // The last one on a song that can be the first half of a double click.
    std::map<std::pair<juce::String, int>, juce::String> shortFolders; // As they are drawn in this width.
    juce::StringArray folders; // Those that the short ones have to differ from. Songs is one of them.
    juce::String textInList;   // Besides the songs.
    juce::ListBox list;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SongList)
};

} // namespace iconsequence
