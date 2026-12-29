#pragma once

#include "EffectBarPage.h"

namespace iconsequence::test {

inline const juce::String arrowBack = "Previous preset", arrowOn = "Next preset";

// The mixer with a Pumper in FX 5, which the row shows.
struct PresetPage : BarPage {
    PresetPage()
    {
        putEffect(5, Pumper{});
        REQUIRE(shown() == "FX 5 Pumper");
    }

    const Effect& effect(int place = 5) const { return app.editor.song().effects.at(static_cast<size_t>(place - 1)); }
    juce::String preset() { return inRowAfter("Preset: "); }
    void press(const juce::String& title)
    {
        clickButton(title);
        settle();
    }
    void undo()
    {
        workspace.undo();
        settle();
    }
    void moveSlider(const juce::String& name)
    {
        slider(name).grabKeyboardFocus();
        type(juce::KeyPress::upKey);
        settle();
    }

    mixer::EffectPresetList& list() { return *all<mixer::EffectPresetList>().front(); }
    bool isListOpen() { return list().isShowing(); }
    void pressName() { press("Preset: " + preset()); }
    void openList()
    {
        pressName();
        REQUIRE(isListOpen());
    }

    // The buttons in the list, without its folders.
    const ButtonShelf::Buttons& inList()
    {
        const ButtonShelf* last = nullptr;
        for (auto* child : list().getChildren())
            if (const auto* found = dynamic_cast<ButtonShelf*>(child))
                last = found;
        REQUIRE(last != nullptr);
        return last->all();
    }
    juce::StringArray namesInList()
    {
        juce::StringArray names;
        for (const auto& button : inList())
            names.add(button->getButtonText());
        return names;
    }
    juce::String lit()
    {
        juce::StringArray names;
        for (const auto& button : inList())
            if (button->getToggleState())
                names.add(button->getButtonText());
        return names.joinIntoString(" and ");
    }
    void choose(const juce::String& name)
    {
        for (const auto& button : inList())
            if (button->getButtonText() == name) {
                clickAt(*button, button->getLocalBounds().toFloat().getCentre());
                return settle();
            }
        FAIL("The list has no ", name);
    }
    const juce::Label& heading()
    {
        for (const auto* label : all<juce::Label>())
            if (list().isParentOf(label) && dynamic_cast<const ListSide*>(label->getParentComponent()) != nullptr)
                return *label;
        throw std::runtime_error("The list has no heading");
    }
    // One that can be seen, by the word on it.
    juce::TextButton* wordButton(const juce::String& word)
    {
        for (auto* button : all<juce::TextButton>())
            if (button->getButtonText() == word && button->isShowing())
                return button;
        return nullptr;
    }
    juce::TextButton& wayBack()
    {
        auto* const button = wordButton("Back to the pedals");
        REQUIRE(button != nullptr);
        return *button;
    }
};

} // namespace iconsequence::test
