#pragma once

#include "../controls/ButtonShelf.h"
#include "../controls/DeliberatePress.h"
#include "../controls/DragOnto.h"
#include "NotePreview.h"
#include "OpenInstrument.h"

namespace iconsequence {

// Every sound to choose from: a list of folders, beside it the sounds in the chosen one, and on the right the buttons.
// It opens the folder of the sound that is in use, and again whenever that is another one.
//
// The folder of the song has two lists. In use has one line for each instrument, and nobody can change what is in
// there. Saved has what somebody has saved in the song. Every sound in use is in this folder, so it stays open whatever
// sound comes, and it is the one that opens for a sound that is in no other.
//
// A tap puts the sound into the open instrument, and plays it for a moment. While the song plays notes of that
// instrument, those let the new sound be heard, and only another tap plays it. The list stays open to try another.
//
// The mouse drags an own sound onto another own folder. What it drags into the folder of the song or out of it is
// copied, so nothing in the song hangs on a file. Rename and Delete are for what was pressed last: an own folder,
// or the sound that is in use.
class SoundList final : public juce::Component, private juce::Timer {
public:
    SoundList(OpenInstrument&, NotePreview&);

    std::function<void()> onDone;
    std::function<void()> onRename;
    std::function<void(const std::string& folder)> onRenameFolder;
    std::function<void()> onNewFolder;
    std::function<void(const OpenInstrument::AnySound&, const SoundFolder&)> onDrop; // Never into Defaults.

    // For a sound that is being saved: somebody wants it in this folder.
    std::function<void(const SoundFolder&)> onSaveInto;

    // Call when the song or the presets changed. While a sound is being saved, the list marks the folder that it goes
    // into, and only takes clicks on the folders that can have it.
    void refresh(const std::optional<SoundFolder>& folderToSaveIn = {});
    // As a press on this folder does.
    void choose(SoundFolder);
    std::optional<SoundFolder> openOwnFolder() const; // Nothing while This song or Defaults is open.
    // Above the sounds of a folder. The name of an own one stays as it was typed, because large letters would only come
    // out right from A to Z.
    static juce::String headingOf(const SoundFolder&, size_t count);
    // In place of the heading, for a few seconds. Many words take the place of New folder too.
    void say(const juce::String&);

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseUp(const juce::MouseEvent&) override;

private:
    using Shelf = ButtonShelf;
    class FolderButton;
    class SoundButton;
    class InstrumentButton;

    // A built-in one by its name too.
    using WhichSound = std::pair<SoundId, std::string>;
    static WhichSound whichIs(const PresetList::Entry&);

    using SoundDrag = DragOnto<OpenInstrument::AnySound, SoundFolder>;

    // What Rename and Delete are for: a sound of the person's own or of the song, or an own folder.
    struct Owned {
        std::optional<SoundId> sound; // Nothing for a folder.
        std::string folder = {};      // Nothing for a sound.
        juce::String shownName;       // That of a sound says its folder too.
        size_t soundsInside = 0;

        bool isFolder() const { return !sound; }
        bool operator==(const Owned&) const = default;
        juce::String words() const;
        juce::String question() const { return "Really delete " + words() + "?"; }
    };

    void showFolders();
    void showInstruments();
    void showSounds(const std::optional<WhichSound>& inUse);
    juce::String longWords() const;
    void showHeading();
    std::optional<SoundFolder> targetAt(juce::Point<int> placeInFolders) const;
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
    std::unique_ptr<Shelf> folders, sounds, instruments;
    SoundDrag drag;
    SoundDrag dragInUse; // Of the lines under In use.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SoundList)
};

} // namespace iconsequence
