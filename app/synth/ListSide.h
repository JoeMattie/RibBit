#pragma once

#include "../controls/ButtonShelf.h"
#include "../controls/DeliberatePress.h"
#include "NamesInList.h"

namespace iconsequence {

// What stands at the right of a list of sounds or of presets for effects: what the list is for, the way back, New
// folder, and Rename and Delete for what the person has pressed last. Delete asks first, in the place of New folder.
class ListSide final : public juce::Component, private juce::Timer {
public:
    // What Rename and Delete are for: a sound of the person's own or of the song, or an own folder.
    struct Owned {
        std::optional<SoundId> sound; // Nothing for a folder.
        std::string folder = {};      // Nothing for a sound.
        juce::String shownName;       // That of a sound says its folder too.
        size_t soundsInside = 0;
        size_t list = 0; // Each kind of effect numbers its own presets, so a number alone could mean another one.

        bool isFolder() const { return !sound; }
        bool operator==(const Owned&) const = default;
    };

    struct Texts {
        juce::String noun; // Such as "sound".
        juce::String done;
        juce::String whereDoneLeads;
        // What becomes of a song when such a one is deleted, or a folder with some of them.
        juce::String afterDelete;
        juce::String afterDeleteFolder;
    };
    explicit ListSide(Texts, juce::Button* confirm = nullptr);

    // Set all of these.
    std::function<void()> onDone, onNewFolder;
    std::function<void()> onRename; // Also with nothing in hand: the news of a change may still be on its way.
    std::function<void(const std::string& folder)> onRenameFolder;
    std::function<Status(const Owned&)> onDelete; // After the question. The side says what went wrong.
    std::function<std::optional<Owned>()> inHand; // What Rename and Delete are for now.

    // Call when the list has changed. While something is being saved, there is only New folder.
    void refresh(const juce::String& whatListIsFor, bool isSaving, bool canBeDone);
    // In place of the heading, for a few seconds. Many words take the place of New folder too.
    void say(const juce::String&);

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseUp(const juce::MouseEvent&) override;

private:
    juce::String wordsFor(const Owned&) const;
    juce::String questionAbout(const Owned& owned) const { return "Really delete " + wordsFor(owned) + "?"; }
    juce::String longWords() const;
    void showHeading();
    void showWhatIsInHand(const std::optional<Owned>&);
    // Asks about this one only. Choosing another one, or waiting, takes the question back.
    void askBeforeDeleting(std::optional<Owned>);
    void pressDelete();
    void timerCallback() override;

    const Texts texts;
    juce::Label heading;
    juce::TextButton newFolder{"New folder"};
    juce::TextButton done;
    juce::Button* const confirm;
    juce::TextButton rename{"Rename"};
    juce::TextButton remove;
    DeliberatePress deleting{remove};
    std::optional<Owned> toDelete; // While the question is open.
    juce::String usualHeading, said;
    juce::Rectangle<int> questionArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ListSide)
};

} // namespace iconsequence
