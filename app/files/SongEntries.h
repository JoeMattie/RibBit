#pragma once

#include "SongBrowser.h"

// What the list and the gallery of the SONG window have in common.
namespace iconsequence {

inline constexpr int scrollBarOfSongs = 12;

// Which clicks count on the entries of the browser. JUCE looks only at the time and the place. So the first click of a
// double click can have been on another entry, and the third one can be in the folder that the second one has opened.
class EntryClicks {
public:
    // Call it for every click on an entry, or with an empty path for one beside them. The visit is that of the browser.
    // False when the click was still meant for the folder that was shown before.
    bool mayChoose(const juce::MouseEvent&, const std::filesystem::path& entry, int visit);
    // Whether the last two clicks were both on this one.
    bool isDoubleClickOn(const std::filesystem::path& entry) const;

private:
    struct Click {
        std::filesystem::path path;
        int number = 0; // JUCE counts every click in the app.

        bool operator==(const Click&) const = default;
    };

    int visitOfFirstClick = 0; // Of the clicks that follow each other right now.
    juce::uint32 clickedAt = 0;
    Click firstClick; // The last one on an entry that can be the first half of a double click.
};

// The one with this path. Null when there is none.
const SongBrowser::Row* entryOf(const std::vector<SongBrowser::Row>&, const std::filesystem::path&);

juce::String textForScreenReader(const SongBrowser&, const SongBrowser::Row&);
// Such as "Open now", or "Open in B" for the other of two songs. In Version mode also "v3 open, newest v7" or "v3 open,
// v7 in B". Empty for a song that is not open.
juce::String openMark(const SongBrowser&, const SongBrowser::Row& song);
juce::String versionsOf(const SongBrowser::Row& song); // Such as "7 versions". Empty for a song with one.
juce::String timeSaved(const SongBrowser::Row& song);
juce::String daySaved(const SongBrowser::Row& song);

// The message in place of the entries. It is only painted, and it can change while somebody waits for the drive, so a
// screen reader has to hear of it.
void drawMessage(juce::Graphics&, juce::Rectangle<int> area, const juce::String& message);
void tellScreenReader(juce::Component& entries, const juce::String& message);

} // namespace iconsequence
