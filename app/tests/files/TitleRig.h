#pragma once

#include "PageRig.h"

namespace iconsequence::test {

// The SONG window over the open song Bus, which is saved.
struct BusRig : PageRig {
    BusRig()
    {
        saveOpenSongAs("Bus");
        openSongWindow();
        settle();
    }

    juce::TextEditor& title() { return test::find<juce::TextEditor>(*songWindow(), "Title"); }
    void typeTitle(const juce::String& text)
    {
        title().selectAll();
        title().insertTextAtCaret(text);
        settle();
    }
    // The buttons that save, as they are now.
    juce::Button& first() { return oneOf({"Save", "Rename", "Save (Current)"}); }
    juce::Button& second() { return oneOf({"Save new", "Overwrite"}); }
    // Both, such as "Rename, (Save new)". A grey one is in brackets.
    juce::String buttons()
    {
        const auto shown = [](const juce::Button& button) {
            return button.isEnabled() ? button.getButtonText() : "(" + button.getButtonText() + ")";
        };
        return shown(first()) + ", " + shown(second());
    }
    juce::Button& oneOf(const juce::StringArray& texts)
    {
        for (auto* child : songWindow()->getChildren())
            if (auto* button = dynamic_cast<juce::Button*>(child))
                if (texts.contains(button->getButtonText()))
                    return *button;
        FAIL("The button is not there.");
        return button(*songWindow(), "Close");
    }
    bool isInKeeper(const juce::String& name) const { return keeper->files.contains(pathTo(song(name))); }
    const Song& savedAs(const juce::String& name) const { return keeper->files.at(pathTo(song(name))).song; }
};

} // namespace iconsequence::test
