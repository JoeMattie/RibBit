#pragma once

#include "../controls/DeliberatePress.h"
#include "NotePreview.h"
#include "OpenInstrument.h"

namespace iconsequence {

// Every sound to choose from: a list of folders, beside it the sounds in the chosen one, and on the right the buttons.
// It opens the folder of the sound that is in use, and again whenever that is another one.
//
// A tap puts the sound into the open instrument, and plays it for a moment. While the song plays notes of that
// instrument, those let the new sound be heard, and only another tap plays it. The list stays open to try another.
class SoundList final : public juce::Component, private juce::Timer {
public:
    SoundList(OpenInstrument&, NotePreview&);

    std::function<void()> onDone;
    std::function<void()> onRename;
    std::function<void()> onNewFolder;

    // For a sound that is being saved: somebody wants it in this folder.
    std::function<void(const std::string& folder)> onSaveInto;

    // Call when the song or the presets changed. While a sound is being saved, the list marks the folder that it goes
    // into, and only takes clicks on the person's folders.
    void refresh(const std::optional<std::string>& folderToSaveIn = {});
    // As a press on this folder does.
    void choose(SoundFolder);

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    class Shelf;
    class FolderButton;
    class SoundButton;

    // One of the person's own sounds by its number, and a built-in one by its name.
    using WhichSound = std::pair<OwnPresetNumber, std::string>;

    void showFolders();
    void showSounds(const std::optional<WhichSound>& inUse);
    std::optional<OwnPresetId> ownSoundInUse() const;
    void deleteOwn();
    // Asks about this one sound only. Choosing another one, or waiting, takes the question back.
    void askBeforeDeleting(std::optional<OwnPresetId>);
    void timerCallback() override { askBeforeDeleting(std::nullopt); }

    OpenInstrument& instrument;
    NotePreview& preview;
    juce::Label heading;
    juce::TextButton newFolder{"New folder"};
    juce::TextButton done{"Edit"};
    juce::TextButton rename{"Rename"};
    juce::TextButton remove;
    DeliberatePress deleting{remove};
    std::optional<OwnPresetId> soundToDelete; // While the question is open.
    juce::Rectangle<int> questionArea;
    SoundFolder chosen;
    bool isSaving = false;
    std::optional<SoundFolder> shown; // The one whose sounds are on the buttons.
    std::optional<WhichSound> lastInUse;
    std::unique_ptr<Shelf> folders, sounds;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SoundList)
};

} // namespace iconsequence
