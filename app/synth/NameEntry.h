#pragma once

#include "../controls/DeliberatePress.h"
#include "PresetList.h"
#include "TextField.h"

namespace iconsequence {

// A line to type a name for a sound or a folder, with a button to agree and one to go back.
class NameEntry final : public juce::Component {
public:
    NameEntry(const PresetList&, const juce::String& whatItAsksFor);

    // Says what went wrong, or nothing when the name was taken. `toReplace` is the sound with this name in the folder,
    // when the line has warned about it, or 0 for a new sound.
    using Accept = std::function<Status(const juce::String& name, OwnPresetNumber toReplace)>;

    // For a new preset in this folder. Another one with this name in there is replaced, after a warning.
    void openForSaving(const std::string& folder, const juce::String& suggestion, Accept);
    // Another folder for it. A name that somebody has typed stays.
    void saveInto(const std::string& folder, const juce::String& suggestion);
    // Where it goes. Nothing while the line gives an old sound another name.
    std::optional<std::string> folderToSaveIn() const;
    // For a preset that has a name. It cannot take the name of another one in its folder.
    void openForRenaming(const OwnPresetId& old, Accept);
    void openForFolder(const juce::String& suggestion, Accept);
    void takeKeyboard(); // Somebody goes on with the name after something else.
    std::function<void()> onClose;

    // The list has changed without a choice on this line, such as own sounds arriving.
    void ownPresetsChanged() { showWhatNameMeans(); }

    void resized() override;

private:
    enum class Purpose { newSound, oldSound, newFolder };

    void open(const OwnPresetId& start, Purpose, Accept);
    void showWhatNameMeans();
    void accept();
    void say(const juce::String&, juce::Colour = look::colour::warning);

    const PresetList& presets;
    OwnPresetId start; // The name that the line began with, and the folder.
    Purpose purpose = Purpose::newSound;
    OwnPresetNumber toReplace = 0; // When there is one, Return does nothing. It takes a click on Replace.
    Accept acceptName;
    TextField name;
    juce::TextButton acceptButton;
    DeliberatePress replacing{acceptButton};
    juce::TextButton cancelButton{"Cancel"};
    juce::Label message;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NameEntry)
};

} // namespace iconsequence
