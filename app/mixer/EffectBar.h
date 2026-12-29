#pragma once

#include "../synth/NameEntry.h"
#include "../synth/SmallButtons.h"
#include "PlaceOfEffect.h"
#include "EffectSettings.h"

namespace iconsequence::mixer {

// The row right above the effects while the mixer is open: number and name of the effect that was touched last, with
// arrows to the one before it and the one after. An empty place of the rack has a number, too, but the arrows pass by
// those of Master, because they stand in its strip. Beside that stands the preset that this effect has, with arrows as
// well, and Save and Save as. All of it is where the editor of an instrument has the same for its sound. A line to type
// a name takes the place of the preset and its buttons.
class EffectBar final : public juce::Component {
public:
    explicit EffectBar(const NamesInList& namesOfPresets);

    struct State {
        int place; // As in PlaceOfEffect.h.
        juce::String preset;
        bool canStep, canSave, isListOpen;
    };
    void show(const Song&, const State&);
    void focusPreset() { preset.grabKeyboardFocus(); }

    // An arrow or the name was pressed. The name is for an effect that has slid out of view.
    std::function<void(int place)> onGoTo = [](int) {};
    std::function<void(int direction)> onStepPreset = [](int) {}; // 1 for the next one, and -1.
    std::function<void()> onPreset = [] {};                       // Its name was pressed.
    std::function<void()> onSave = [] {}, onSaveAs = [] {};

    // The line for a preset comes back, with what is on it, after somebody has named a new folder in between.
    NameEntry& openLineForPreset();
    NameEntry& openLineForFolder();
    void closeLines();
    bool isNamingPreset() const { return namesPreset; }
    bool isNamingNewFolder() const { return namesFolder && lineForFolder.isForNewFolder(); }
    void goOnNamingFolder() { lineForFolder.takeKeyboard(); }
    bool isNaming() const { return namesPreset || namesFolder; }
    std::optional<SoundFolder> folderToSaveIn() const; // While a preset is being saved.
    NameEntry& namingLine() { return lineForPreset; }
    void listChanged();
    std::function<void()> onNamingEnd = [] {};

    void resized() override;

private:
    // The number stands out from the name.
    class NameButton final : public juce::Button {
    public:
        NameButton();
        void show(const juce::String& number, const Effect&);

    private:
        void paintButton(juce::Graphics&, bool isHovered, bool isPressed) override;

        juce::String place, kind, shortKind; // No kind for an empty place.
    };

    void allow(juce::Button&, bool isThereOne);
    void showLine();
    void lineHasClosed(bool& namesIt);

    int shown = 0;
    std::optional<int> before, after; // Where the arrows lead.
    ArrowButton previous{"Previous effect", ArrowButton::Points::left};
    NameButton name;
    ArrowButton next{"Next effect", ArrowButton::Points::right};
    ArrowButton previousPreset{"Previous preset", ArrowButton::Points::left};
    SoundNameButton preset{"Preset"};
    ArrowButton nextPreset{"Next preset", ArrowButton::Points::right};
    juce::TextButton save{"Save"}, saveAs{"Save as"};
    NameEntry lineForPreset, lineForFolder;
    bool namesPreset = false, namesFolder = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EffectBar)
};

} // namespace iconsequence::mixer
