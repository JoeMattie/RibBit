#pragma once

#include "../controls/ButtonKey.h"
#include "../controls/WindowKeys.h"
#include "QuestionBox.h"
#include "SongDesk.h"
#include "SongWindow.h"

namespace iconsequence {

struct AppContext;

// The corner of the page with the title of the song, the dot for unsaved changes, and the buttons for the SONG
// window and for Save. The page puts the logo above the title. It also has the shortcuts, and shows the questions of
// the desk and how far an export is.
class FilesArea final : public juce::Component, private juce::ChangeListener {
public:
    explicit FilesArea(AppContext&);
    ~FilesArea() override;

    // New, Save and Save as. They work wherever the focus is in the window, except in front of a question.
    static bool isShortcut(const juce::KeyPress&);

    // With the keyboard in the list of songs.
    void openSongWindow();

    // Where the logo and the title are when the area has these bounds.
    static juce::Rectangle<int> logoPlace(juce::Rectangle<int> area);
    static juce::Rectangle<int> titlePlace(juce::Rectangle<int> area);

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
    void showQuestion();
    void saveSong();
    bool useShortcut(const juce::KeyPress&);
    void changeListenerCallback(juce::ChangeBroadcaster*) override
    {
        showTitle();
        showQuestion();
        if (questionBox != nullptr && desk.isClosingHeldUp())
            questionBox->sayThatClosingWaits();
    }

    AppContext& context;
    SongDesk& desk;
    std::unique_ptr<SongTitle> title;
    ButtonWithKey song{"Song"};
    ButtonWithKey save{"Save"};
    WindowKeys keys{*this};
    SafePointer<SongWindow> songWindow; // While it is open.
    SafePointer<QuestionBox> questionBox; // While it is in front.
    std::pair<int, bool> shown; // The number of the question, and whether it is the export instead.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(FilesArea)
};

} // namespace iconsequence
