#pragma once

#include "../controls/DeliberatePress.h"
#include "PresetList.h"
#include "TextField.h"

namespace iconsequence {

// A line to type a name for a sound or a folder, with a button to agree and one to go back.
class NameEntry final : public juce::Component {
public:
    enum class Names { sounds, folders };

    NameEntry(const PresetList&, Names);

    // Says what went wrong, or nothing when the name was taken. `toReplace` is the sound with this name in the folder,
    // when the line has warned about it, or nothing for a new sound.
    using Accept = std::function<Status(const juce::String& name, const std::optional<SoundId>& toReplace)>;

    // For a new preset in this folder. Another one with this name in there is replaced, after a warning.
    void openForSaving(const SoundFolder&, const juce::String& suggestion, Accept);
    // Another folder for it. A name that somebody has typed stays.
    void saveInto(const SoundFolder&, const juce::String& suggestion);
    // Where it goes. Nothing while the line gives an old sound another name.
    std::optional<SoundFolder> folderToSaveIn() const;
    // For a preset that has a name. It cannot take the name of another one in its folder.
    void openForRenaming(const juce::String& oldName, const SoundFolder&, Accept);
    void openForFolder(const juce::String& suggestion, Accept);
    void takeKeyboard(); // Somebody goes on with the name after something else.
    std::function<void()> onClose;

    // The list has changed without a choice on this line, such as own sounds arriving.
    void listChanged() { showWhatNameMeans(); }

    void resized() override;

private:
    enum class Purpose { newSound, oldSound, newFolder };

    void open(const juce::String& name, const SoundFolder&, Purpose, Accept);
    void showWhatNameMeans();
    void accept();
    void say(const juce::String&, juce::Colour = look::colour::warning);

    const PresetList& presets;
    juce::String startName; // The one that the line began with.
    SoundFolder folder;
    Purpose purpose;
    std::optional<SoundId> toReplace; // When there is one, Return does nothing. It takes a click on Replace.
    Accept acceptName;
    TextField name;
    juce::TextButton acceptButton;
    DeliberatePress replacing{acceptButton};
    juce::TextButton cancelButton{"Cancel"};
    juce::Label message;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NameEntry)
};

} // namespace iconsequence
