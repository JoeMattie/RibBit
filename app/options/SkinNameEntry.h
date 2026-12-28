#pragma once

#include "../synth/TextField.h"

namespace iconsequence {

// A line to type another name for a skin, with a button to agree and one to go back.
class SkinNameEntry final : public juce::Component {
public:
    SkinNameEntry();

    // Set all of these.
    std::function<bool(const juce::String& name)> isTaken; // By another skin.
    std::function<void(const juce::String& newName)> onRename;
    std::function<void()> onClose;

    void open(const juce::String& oldName);

    void resized() override;

private:
    juce::String typed() const { return name.getText().trim(); }
    void showWhatNameMeans();
    void accept();

    juce::String oldName;
    TextField name{"Name of the skin"};
    juce::TextButton rename{"Rename", "Gives your skin and its file this name"};
    juce::TextButton cancel{"Cancel", "Goes back and changes nothing"};
    juce::Label message;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SkinNameEntry)
};

} // namespace iconsequence
