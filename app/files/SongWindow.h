#pragma once

#include "../shell/PanelHost.h"
#include "../synth/TextField.h"
#include "MovedNote.h"
#include "SaveButtons.h"
#include "SongGallery.h"
#include "SongList.h"
#include "SongPictureBox.h"
#include "SongPreview.h"

namespace iconsequence {

struct AppContext;

// Everything about the song as a whole. On the left is the open song, with its title and author, the buttons to save
// and export it, and its picture. On the right are the folders and songs of the disk. It closes when a song was opened
// from a file, to show that song in the grid. When the other of two open songs comes into view, it stays open and shows
// that one.
//
// While another song is selected on the right, the left side shows that one, as it was last saved. Then nothing there
// can be changed, and Save still saves the open song. In Version mode, that is the newest version of the selected song.
// But when any of its versions is the open song, the left side shows the open song.
//
// The title is the name of the song's file. So another title does nothing by itself: Save turns into Rename, and beside
// it is Save new, or Overwrite when another song has that name. SaveButtons.h says when. The title of a song without a
// file is a part of the song until it has one.
//
// Its heading and Close stand above the right half only, so that the left one has the whole height.
class SongWindow final : public juce::Component,
                         public PanelWithoutTitle,
                         public PanelWithStepBack,
                         private juce::ChangeListener {
public:
    static inline const juce::String asListSetting = "files.songsAsList"; // Without it, they are a gallery.
    static inline const juce::String versionModeSetting = "files.versionMode";

    SongWindow(AppContext&, SongDesk&);
    ~SongWindow() override;

    void focusSongs();
    // Beside another song only while the open one has unsaved changes.
    bool canSave() const { return !preview.isOn() || desk.hasUnsavedChanges(); }
    bool goBack() override;

    // For tests, which have to wait for it.
    SongBrowser& songBrowser() { return browser; }
    const SongPictureBox& songPicture() const { return picture; }
    const SongGallery& songGallery() const { return gallery; }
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
    void connectViews();
    void showAsList(bool);
    void refresh();
    void refreshSaving();
    juce::String typedTitle() const;
    void lookForNewNames();
    const SongBrowser::Row* songToOverwrite() const; // None while no song has this title.
    SaveButtons saveButtons() const;
    void pressFirst();
    void pressSecond();
    void refreshSavePicture();
    juce::File fileOfShownSong() const;
    void showPicture();
    void refreshMessage();
    void refreshBrowser();
    void placePicture();
    void placeNotes();
    juce::String textOf(const Field&) const; // Of the song that is shown.
    void closeLater();
    void changeListenerCallback(juce::ChangeBroadcaster*) override;

    AppContext& context;
    SongDesk& desk;
    SongBrowser browser;
    SongPreview preview; // Of another song that is selected.
    bool showsOther = false;
    std::optional<juce::String> newTitle; // Typed for the open song, whose file still has another name.
    juce::File titledFile;                // The file that this was for.
    int titledSong = 0; // Counted as in the desk.
    // In Version mode, what Rename does to the other versions. The window says how many there are, and exactly these
    // get their new names.
    std::vector<FileStep> otherVersions;
    juce::String sameSong; // With the new title, it would be one song with the versions of this one.
    std::optional<juce::uint32> secondPressedAt; // In JUCE's milliseconds.
    const int filesOpenedBefore = desk.filesOpened();

    TextField title{"Title"};
    TextField author{"Author"};
    std::array<Field, 2> fields;

    juce::TextButton newSong{"New"};
    juce::TextButton save{"Save"};
    juce::TextButton saveNew{"Save new"};
    juce::TextButton exportFile{"Export project file"};
    juce::TextButton exportSound{"Export WAV, MP3 or MIDI"};
    juce::TextButton savePicture{"Save picture"};
    juce::Rectangle<int> pictureArea;
    SongPictureBox picture;
    juce::Label message; // About the song that is selected, below its picture or in place of it.

    juce::Rectangle<int> heading;
    juce::ToggleButton versionMode{"Version mode"};
    juce::TextButton asGallery{"Gallery"};
    juce::TextButton asList{"List"};
    juce::TextButton close{"Close"};
    TextField path{"Path"};
    int visit = 0; // Whose path the field shows.
    SongList songs;
    SongGallery gallery; // In the same place. One of the two shows.
    juce::TextButton newFromFile{"New from File"};
    juce::TextButton setDefault{"Set Default"};
    juce::Rectangle<int> defaultNoteBounds;
    juce::String defaultNoteText;
    juce::TextButton open{"Open"};
    juce::TextButton cancel{"Cancel"};
    juce::Rectangle<int> notePlace; // Beside Cancel, for these three.
    juce::Label reason;             // Why a button is grey, or how many files Rename changes.
    std::unique_ptr<juce::Component> unsavedNote;
    MovedNote movedNote;
    juce::TextButton remove{"Delete"};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SongWindow)
};

} // namespace iconsequence
