#pragma once

#include "../controls/ToolButton.h"
#include "../shell/PanelHost.h"
#include "../synth/TextField.h"
#include "SongList.h"
#include "SongPictureBox.h"

namespace iconsequence {

struct AppContext;

// Everything about the song as a whole. On the left is the open song, with its title and author, the buttons to save
// and export it, and its picture. On the right are the folders and songs of the disk. It closes when a song was opened
// from a file, to show that song in the grid.
//
// Its heading and Close stand above the right half only, so that the left one has the whole height.
class SongWindow final : public juce::Component, public PanelWithoutTitle, private juce::ChangeListener {
public:
    SongWindow(AppContext&, SongDesk&);
    ~SongWindow() override;

    void focusSongs() { songs.focusRows(); }

    // For tests, which have to wait for it.
    SongBrowser& songBrowser() { return browser; }
    const SongPictureBox& songPicture() const { return picture; }

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;

private:
    // A line of text that belongs to the song. What is typed in one go is one undo step.
    struct Field {
        juce::String label;
        juce::TextEditor& editor;
        std::string Song::* text;
        Command (*change)(std::string);
        juce::String known; // What the song and the field agreed on last.
        juce::Rectangle<int> labelBounds;
    };

    void connect(Field&, int longest);
    void connectBrowser();
    void refresh();
    void refreshBrowser();
    void closeLater();
    void changeListenerCallback(juce::ChangeBroadcaster*) override;

    AppContext& context;
    SongDesk& desk;
    SongBrowser browser;
    const int filesOpenedBefore = desk.filesOpened();

    TextField title{"Title"};
    TextField author{"Author"};
    std::array<Field, 2> fields;

    juce::TextButton newSong{"New"};
    juce::TextButton save{"Save"};
    juce::TextButton saveAs{"Save as"};
    juce::TextButton exportFile{"Export project file"};
    juce::TextButton exportSound{"Export WAV or MP3"};
    juce::TextButton savePicture{"Save picture"};
    SongPictureBox picture;

    juce::Rectangle<int> heading;
    juce::TextButton close{"Close"};
    TextField path{"Path"};
    int visit = 0; // Whose path the field shows.
    ToolButton up{Icon::up, {}, "Folder above"};
    SongList songs;
    juce::TextButton open{"Open"};
    juce::TextButton cancel{"Cancel"};
    juce::TextButton remove{"Delete"};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SongWindow)
};

} // namespace iconsequence
