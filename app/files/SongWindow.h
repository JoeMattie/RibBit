#pragma once

#include "../controls/ToolButton.h"
#include "../shell/PanelHost.h"
#include "../synth/TextField.h"
#include "SongList.h"

namespace iconsequence {

struct AppContext;

// Everything about the song as a whole. On the left is the open song, with its title, author and comment and the
// buttons to save and export it. On the right are the folders and songs of the disk. It closes when a song was opened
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

    // Says beside the buttons what the app waits for, in two short lines.
    class WaitingText final : public juce::Component {
    public:
        WaitingText() { setInterceptsMouseClicks(false, false); }
        void show(const questions::WaitsForDrive*); // Null for nothing.
        void paint(juce::Graphics&) override;

    private:
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::staticText);
        }

        questions::WaitsForDrive text;
    };

    void connect(Field&, int longest);
    void connectBrowser();
    void refresh();
    void refreshButtons();
    void refreshBrowser();
    void closeLater();
    void changeListenerCallback(juce::ChangeBroadcaster*) override;

    AppContext& context;
    SongDesk& desk;
    SongBrowser browser;
    const int filesOpenedBefore = desk.filesOpened();

    TextField title{"Title"};
    TextField author{"Author"};
    TextField comment{"Comment"};
    std::array<Field, 3> fields;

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
    WaitingText waiting;
    juce::TextButton remove{"Delete"};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SongWindow)
};

} // namespace iconsequence
