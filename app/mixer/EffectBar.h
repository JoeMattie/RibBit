#pragma once

#include "../controls/KeysField.h"
#include "../synth/NameEntry.h"
#include "../synth/SmallButtons.h"
#include "PlaceOfEffect.h"
#include "EffectMixBox.h"
#include "EffectSettings.h"
#include "GoalButton.h"
#include "SliderBox.h"

#include <map>

namespace iconsequence::mixer {

// The row right above the effects while the mixer is open: place and names of the effect that was touched last, with
// arrows to the one before it in its rack and the one after. An empty place has a number, too. Beside that stands how
// the sound goes through it, and then the preset that this effect has, with arrows as well, and Save and Save as. The
// editor of an instrument has the same for its sound in this place. A line to type a name takes the place of all that
// is behind the effect.
//
// Between the two is the field with the hotkeys, because the row lies over the one beside Cut. While somebody types a
// name, the line for it takes that place too.
class EffectBar final : public juce::Component {
public:
    EffectBar(PanelHost&, const NamesInList& namesOfPresets);

    struct State {
        int place; // As in PlaceOfEffect.h.
        juce::String preset;
        bool canStep, canSave, isListOpen;
    };
    void show(const Song&, const State&);
    void addVolume(int place, const EffectKind&, SliderBox&);
    void showMix(const Song&, int place);
    void forgetInput() { mix.forgetInput(); }
    void focusPreset() { preset.grabKeyboardFocus(); }
    GoalButton& goalButton() { return goal; }
    EffectMixBox& mixBox() { return mix; }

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
    // The place stands small above both names, and has its short name there, as on the pedals.
    class NameButton final : public juce::Button {
    public:
        NameButton();
        void show(int place, const Effect&);

    private:
        void paintButton(juce::Graphics&, bool isHovered, bool isPressed) override;

        juce::String place, names; // No names for an empty place.
    };

    void step(int place);
    void stepPreset(int direction);
    void allow(juce::Button&, bool isThereOne);
    void showLine();
    void lineHasClosed(bool& namesIt);

    int shown = 0;
    std::optional<int> before, after; // Where the arrows lead.
    ArrowButton previous{"Previous effect", ArrowButton::Points::left};
    NameButton name;
    ArrowButton next{"Next effect", ArrowButton::Points::right};
    GoalButton goal;
    EffectMixBox mix;
    std::map<std::pair<int, const EffectKind*>, SliderBox*> volumes;
    SliderBox* volume = nullptr;
    bool showsMix = false;
    bool showsGoal = true;
    KeysField hotkeys;
    ArrowButton previousPreset{"Previous preset", ArrowButton::Points::left};
    SoundNameButton preset{"Preset", SoundNameButton::Room::narrow};
    ArrowButton nextPreset{"Next preset", ArrowButton::Points::right};
    juce::TextButton save{"Save"}, saveAs{"Save as"};
    NameEntry lineForPreset, lineForFolder;
    bool namesPreset = false, namesFolder = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EffectBar)
};

} // namespace iconsequence::mixer
