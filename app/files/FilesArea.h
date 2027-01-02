#pragma once

#include "../controls/ButtonKey.h"
#include "../controls/WindowKeys.h"
#include "QuestionBox.h"
#include "SongDesk.h"
#include "SongSwitch.h"
#if !defined(__EMSCRIPTEN__)
#include "SongWindow.h"
#endif

namespace iconsequence {

struct AppContext;

// The corner of the page with the title of the song, the dot for unsaved changes, and the buttons for the SONG
// window, cancelling an edit and switching songs. It also has the shortcuts, and shows
// the questions of the desk and how far an export is.
class FilesArea final : public juce::Component, private juce::ChangeListener {
public:
    explicit FilesArea(AppContext&);
    ~FilesArea() override;

    // New, Save, Save as and the other song. They work wherever the focus is in the window, except in front of a
    // question.
    bool isShortcut(const juce::KeyPress&) const;

    // With the keyboard in the list of songs.
    void openSongWindow();
    bool isSongWindowOpen() const { return songWindow != nullptr; }
    void refreshButtons();
    void placeOptions(juce::TextButton&);

    // Where the logo and the title are when the area has these bounds.
    static juce::Rectangle<int> logoPlace(juce::Rectangle<int> area);
    static juce::Rectangle<int> titlePlace(juce::Rectangle<int> area);
    static juce::Rectangle<int> messagePlace(juce::Rectangle<int> area);

    // The other song has come into view, or a switch is allowed or not any more.
    std::function<void()> onSongsShown = [] {};

    // For tests, which have no real keys.
    WindowKeys& windowKeys() { return keys; }

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    // The title with the dot in front of it. The dot is a shape and has words, so it does not depend on colour.
    class SongTitle;
    struct ButtonWithKey final : juce::TextButton, HasKey {
        using juce::TextButton::TextButton;
    };

    void showTitle();
    void showSongs();
    void showQuestion();
    void saveSong();
    bool useShortcut(const juce::KeyPress&);
    void changeListenerCallback(juce::ChangeBroadcaster*) override
    {
        showTitle();
        showSongs();
        showQuestion();
        if (questionBox != nullptr && desk.isClosingHeldUp())
            questionBox->sayThatClosingWaits();
    }

    AppContext& context;
    SongDesk& desk;
    std::unique_ptr<SongTitle> title;
    ButtonWithKey song{"Song"};
    juce::TextButton* options = nullptr;
    ButtonWithKey cancel{"Cancel"};
    SongSwitch songs;
    bool canChangeSongs = true; // As the switch shows it.
    // The desk does not tell of each short time in which it refuses the other song, such as a look at the disk.
    juce::TimedCallback refusals{[this] {
        if (desk.canChangeSongs() != canChangeSongs)
            showSongs();
    }};
    WindowKeys keys{*this};
#if defined(__EMSCRIPTEN__)
    SafePointer<juce::Component> songWindow;
#else
    SafePointer<SongWindow> songWindow; // While it is open.
#endif
    SafePointer<QuestionBox> questionBox; // While it is in front.
    std::pair<int, bool> shown; // The number of the question, and whether it is the export instead.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(FilesArea)
};

} // namespace iconsequence
