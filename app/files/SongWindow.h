#pragma once

#include "../controls/ToolButton.h"
#include "../shell/PanelHost.h"
#include "../synth/TextField.h"
#include "SongList.h"
#include "SongPreview.h"

namespace iconsequence {

struct AppContext;

// Everything about the song as a whole. On the left is the open song, with its title, author and comment and the
// buttons to save and export it. On the right are the folders and songs of the disk. It closes when a song was opened
// from a file, to show that song in the grid.
//
// While another song is selected on the right, the left side shows what that one is. Then nothing there can be changed,
// and Save still saves the open song.
//
// Its heading and Close stand above the right half only, so that the left one has the whole height.
class SongWindow final : public juce::Component,
                         public PanelWithoutTitle,
                         public PanelWithStepBack,
                         private juce::ChangeListener {
public:
    SongWindow(AppContext&, SongDesk&);
    ~SongWindow() override;

    void focusSongs() { songs.focusRows(); }
    // Beside another song only while the open one has unsaved changes.
    bool canSave() const { return !preview.isOn() || desk.hasUnsavedChanges(); }
    bool goBack() override;

    // For tests, which have to wait for it.
    SongBrowser& songBrowser() { return browser; }
    bool isWorking() const { return browser.isWorking() || preview.isWorking(); }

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

        void place(juce::Rectangle<int>);
    };

    void connect(Field&, int longest);
    void connectBrowser();
    void refresh();
    void refreshSaving();
    void refreshMessage();
    void refreshBrowser();
    void placeComment();
    juce::String textOf(const Field&) const; // Of the song that is shown.
    void closeLater();
    void changeListenerCallback(juce::ChangeBroadcaster*) override;

    AppContext& context;
    SongDesk& desk;
    SongBrowser browser;
    SongPreview preview; // Of another song that is selected.
    bool showsOther = false;
    const int filesOpenedBefore = desk.filesOpened();

    TextField title{"Title"};
    TextField author{"Author"};
    TextField comment{"Comment"};
    std::array<Field, 3> fields;
    juce::Rectangle<int> commentArea;
    juce::Label message; // About the song that is selected, in the place of the comment or below it.

    juce::TextButton newSong{"New"};
    juce::TextButton save{"Save"};
    juce::TextButton saveAs{"Save as"};
    juce::TextButton exportFile{"Export project file"};
    juce::TextButton exportSound{"Export WAV or MP3"};

    juce::Rectangle<int> heading;
    juce::TextButton close{"Close"};
    TextField path{"Path"};
    int visit = 0; // Whose path the field shows.
    ToolButton up{Icon::up, {}, "Folder above"};
    SongList songs;
    juce::TextButton open{"Open"};
    juce::TextButton cancel{"Cancel"};
    std::unique_ptr<juce::Component> unsavedNote;
    juce::TextButton remove{"Delete"};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SongWindow)
};

} // namespace iconsequence
