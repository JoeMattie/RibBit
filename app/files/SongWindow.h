#pragma once

#include "../synth/TextField.h"
#include "SongList.h"

namespace iconsequence {

struct AppContext;

// One place for everything about the song as a whole: its title, author and comment, the buttons to save and
// open it, and the list of songs. It closes when a song was opened from a file, to show that song in the grid.
class SongWindow final : public juce::Component, private juce::ChangeListener {
public:
    SongWindow(AppContext&, SongDesk&);
    ~SongWindow() override;

    void paint(juce::Graphics&) override;
    void resized() override;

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
    void refresh();
    void refreshButtons();
    void changeListenerCallback(juce::ChangeBroadcaster*) override;

    AppContext& context;
    SongDesk& desk;
    SongFinder& finder;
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

    SongList songs;
    juce::Rectangle<int> listHeading;
    juce::TextButton open{"Open"};
    juce::TextButton openOther{"Open other"};
    juce::TextButton remove{"Delete"};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SongWindow)
};

} // namespace iconsequence
