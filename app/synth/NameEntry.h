#pragma once

#include "PresetList.h"
#include "TextField.h"

namespace iconsequence {

// A line to type a name for a sound, with a button to agree and one to go back.
class NameEntry final : public juce::Component {
public:
    explicit NameEntry(const PresetList&);

    // Says what went wrong, or nothing when the name was taken. `toReplace` are the person's sounds with this name
    // that the line has warned about, or none for a new sound.
    using Accept = std::function<Status(const juce::String& name, const std::vector<OwnPresetNumber>& toReplace)>;

    // For a new preset. Another one of the person's own with this name is replaced, after a warning.
    void openForSaving(const juce::String& suggestion, Accept);
    // For a preset that has a name. It cannot take the name of another one.
    void openForRenaming(const juce::String& oldName, Accept);
    std::function<void()> onClose;

    // The list has changed without a choice on this line, such as own sounds arriving.
    void ownPresetsChanged() { showWhatNameMeans(); }

    void resized() override;
    void mouseDown(const juce::MouseEvent&) override; // Of the button too.
    void mouseUp(const juce::MouseEvent&) override;

private:
    void open(const juce::String& suggestion, Accept);
    void showWhatNameMeans();
    bool warningHasWaitedLongEnough() const;
    void beginPress();
    void accept();
    void say(const juce::String&);

    const PresetList& presets;
    std::optional<juce::String> renamedFrom;
    std::vector<OwnPresetNumber> toReplace; // When there are any, Return does nothing. It takes a click on Replace.
    double warningShownSince = 0;
    std::optional<std::vector<OwnPresetNumber>> pressMayReplace; // Those that it had warned about for long enough.
    bool isHeldByMouse = false;
    Accept acceptName;
    TextField name{"Name of the sound"};
    juce::TextButton acceptButton;
    juce::TextButton cancelButton{"Cancel"};
    juce::Label message;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NameEntry)
};

} // namespace iconsequence
