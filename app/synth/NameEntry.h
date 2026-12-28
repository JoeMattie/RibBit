#pragma once

#include "../controls/DeliberatePress.h"
#include "PresetList.h"
#include "TextField.h"

namespace iconsequence {

// A line to type a name for a sound, a wave or a folder, with a button to agree and one to go back.
class NameEntry final : public juce::Component {
public:
    enum class Names { sounds, folders }; // With a list of waves, the sounds are waves.

    NameEntry(const PresetList&, Names);

    // Says what went wrong, or nothing when the name was taken. `toReplace` is the sound with this name in the folder,
    // when the line has warned about it, or nothing for a new sound.
    using Accept = std::function<Status(const juce::String& name, const std::optional<SoundId>& toReplace)>;

    // For a new preset in this folder. Another one with this name in there is replaced, after a warning. With
    // `isFileGone`, the one that has the suggested name is only in the list any more, so saving it again loses nothing.
    void openForSaving(const SoundFolder&, const juce::String& suggestion, Accept, bool isFileGone = false);
    // Another folder for it. A name that somebody has typed stays.
    void saveInto(const SoundFolder&, const juce::String& suggestion);
    // Where it goes. Nothing while the line gives an old sound another name.
    std::optional<SoundFolder> folderToSaveIn() const;
    // For a preset that has a name. It cannot take the name of another one in its folder.
    void openForRenaming(const juce::String& oldName, const SoundFolder&, Accept);
    void openForFolder(const juce::String& suggestion, Accept);
    void openForRenamingFolder(const std::string& old, Accept);
    // For an own sound that goes into this folder, where it cannot keep its name.
    void openForMoving(const std::string& folder, const juce::String& suggestion, Accept);
    bool isForNewFolder() const { return purpose == Purpose::newFolder; }
    // For a new wave that is still being made. It leaves the keyboard where it is, and nobody can agree before
    // setReady(true). Another one with this name is replaced, after a warning.
    void openBesideWork(const OwnPresetId& suggestion, Accept);
    void setReady(bool);
    void takeKeyboard(); // Somebody goes on with the name after something else.
    std::function<void()> onClose;

    // The list has changed without a choice on this line, such as own sounds arriving.
    void listChanged() { showWhatNameMeans(); }

    void resized() override;

private:
    enum class Purpose { newSound, oldSound, movedSound, newFolder, oldFolder, newWave };

    void open(const juce::String& name, const SoundFolder&, Purpose, Accept);
    bool isForFolder() const { return purpose == Purpose::newFolder || purpose == Purpose::oldFolder; }
    bool mayReplace() const { return purpose == Purpose::newSound || purpose == Purpose::newWave; }
    std::optional<juce::String> problemWithSoundName(const juce::String& typed) const;
    void showWhatNameMeans();
    juce::String wordOnButton() const;
    juce::String whatButtonDoes() const;
    juce::String whatHappens() const;
    bool losesOther() const { return toReplace && toReplace != withoutFile; }
    void accept();
    void say(const juce::String&, look::ColourName = &look::Skin::warning);

    const PresetList& presets;
    juce::String startName; // The one that the line began with.
    SoundFolder folder;
    Purpose purpose;
    std::optional<SoundId> toReplace;   // While it would be lost, Return does nothing. It takes a click on Replace.
    std::optional<SoundId> withoutFile; // The one that is only in the list.
    Accept acceptName;
    bool isReady = true;
    TextField name;
    juce::TextButton acceptButton;
    DeliberatePress replacing{acceptButton};
    juce::TextButton cancelButton{"Cancel"};
    juce::Label message;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NameEntry)
};

} // namespace iconsequence
