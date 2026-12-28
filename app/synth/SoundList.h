#pragma once

#include "../controls/DeliberatePress.h"
#include "../controls/DragOnto.h"
#include "NotePreview.h"
#include "OpenInstrument.h"

namespace iconsequence {

// Every sound to choose from: a list of folders, beside it the sounds in the chosen one, and on the right the buttons.
// It opens the folder of the sound that is in use, and again whenever that is another one.
//
// A tap puts the sound into the open instrument, and plays it for a moment. While the song plays notes of that
// instrument, those let the new sound be heard, and only another tap plays it. The list stays open to try another.
//
// The mouse drags an own sound onto another own folder. Rename and Delete are for what was pressed last: an own folder,
// or the sound that is in use.
class SoundList final : public juce::Component, private juce::Timer {
public:
    SoundList(OpenInstrument&, NotePreview&);

    std::function<void()> onDone;
    std::function<void()> onRename;
    std::function<void(const std::string& folder)> onRenameFolder;
    std::function<void()> onNewFolder;
    std::function<void(OwnPresetNumber, const std::string& folder)> onMove;

    // For a sound that is being saved: somebody wants it in this folder.
    std::function<void(const std::string& folder)> onSaveInto;

    // Call when the song or the presets changed. While a sound is being saved, the list marks the folder that it goes
    // into, and only takes clicks on the person's folders.
    void refresh(const std::optional<std::string>& folderToSaveIn = {});
    // As a press on this folder does.
    void choose(SoundFolder);
    // In place of the heading, for a few seconds. Many words take the place of New folder too.
    void say(const juce::String&);

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseUp(const juce::MouseEvent&) override;

private:
    class Shelf;
    class FolderButton;
    class SoundButton;

    // One of the person's own sounds by its number, and a built-in one by its name.
    using WhichSound = std::pair<OwnPresetNumber, std::string>;
    using SoundDrag = DragOnto<OwnPresetNumber, std::string>; // The folder is an own one.

    // What Rename and Delete are for.
    struct Owned {
        bool isFolder;
        OwnPresetId id;      // For a folder it has no name.
        size_t soundsInside; // For a sound it is 0.

        bool isSameAs(const Owned& other) const
        {
            return isFolder == other.isFolder && isSamePreset(id, other.id) && soundsInside == other.soundsInside;
        }
        juce::String words() const;
        juce::String question() const { return "Really delete " + words() + "?"; }
    };

    void showFolders();
    void showSounds(const std::optional<WhichSound>& inUse);
    juce::String longWords() const;
    void showHeading();
    void showTarget();
    std::optional<Owned> inHand() const;
    void showWhatIsInHand(const std::optional<Owned>&);
    void deleteOwned(const Owned&);
    // Asks about this one only. Choosing another one, or waiting, takes the question back.
    void askBeforeDeleting(std::optional<Owned>);
    void timerCallback() override;

    OpenInstrument& instrument;
    NotePreview& preview;
    juce::Label heading;
    juce::TextButton newFolder{"New folder"};
    juce::TextButton done{"Edit"};
    juce::TextButton rename{"Rename"};
    juce::TextButton remove;
    DeliberatePress deleting{remove};
    std::optional<Owned> toDelete; // While the question is open.
    juce::String said;
    juce::Rectangle<int> questionArea;
    SoundFolder chosen;
    bool wasFolderPressed = false; // After the last sound.
    bool isSaving = false;
    std::optional<SoundFolder> shown; // The one whose sounds are on the buttons.
    std::optional<WhichSound> lastInUse;
    std::unique_ptr<Shelf> folders, sounds;
    SoundDrag drag;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SoundList)
};

} // namespace iconsequence
