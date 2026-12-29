#pragma once

#include "../HiddenWindow.h"
#include "MixerRig.h"
#include "core/edit/AutomationCommands.h"
#include "core/model/Racks.h"
#include "mixer/pedals/TheBlack.h"

namespace iconsequence::test {

// Both parts of the mixer in one window, as in the app, for what goes from one to the other.
struct RackRig : MixerRig {
    RackRig()
    {
        content.setSize(board().getWidth(), board().getHeight() + spaceBetween + panel->getHeight());
        window = std::make_unique<HiddenWindow>(content);
        putIntoWindow();
    }

    void putIntoWindow()
    {
        content.addAndMakeVisible(board());
        content.addAndMakeVisible(*panel);
        panel->setTopLeftPosition(0, board().getHeight() + spaceBetween);
        settle();
    }
    void closeAndOpenMixer()
    {
        const auto ofBoard = board().getBounds(), ofPanel = panel->getBounds();
        panel.reset(); // As in the app, the old one is gone before the next one opens.
        panel = std::make_unique<MixerPanel>(app, positions);
        board().setBounds(ofBoard);
        panel->setBounds(ofPanel);
        putIntoWindow();
    }

    void settle()
    {
        deliverMessages();
        deliverChanges();
    }
    void change(const Command& command)
    {
        REQUIRE(app.workspace.change(command));
        settle();
    }
    void fillRack()
    {
        for (int place = 0; place < effectPlaceCount; ++place)
            change(setEffect(place, TrackFilter{}));
    }
    void press(const juce::String& name)
    {
        find(content, name).onClick();
        settle();
    }
    // From the list of the plus above a fader. The shelf has a plus for the same place, too.
    void chooseAbove(const juce::String& place, const juce::String& kind)
    {
        ListsInside lists{content};
        find(board(), "Add an effect to " + place).onClick();
        lists.choose(kind);
        settle();
    }

    static constexpr SlotPosition slotOfNote{0, 8};
    void putArmedNote()
    {
        app.workspace.showSide(PatternSide::automation);
        app.workspace.putAutomationNote(slotOfNote);
        app.workspace.setArmed(true);
        settle();
        REQUIRE(app.workspace.isArmed());
    }
    ControlChanges changes() const { return app.workspace.shownAutomation().at(slotOfNote).changes; }

    const Song& song() const { return app.editor.song(); }
    mixer::EffectCard& card(const juce::String& name) { return find<mixer::EffectCard>(*panel, name); }
    mixer::EffectShelf& shelf() { return *card("FX 1").findParentComponentOfClass<mixer::EffectShelf>(); }
    juce::Range<int> onShelf(const juce::String& name) { return card(name).getBounds().getHorizontalRange(); }
    bool isWhole(const juce::String& name)
    {
        return shelf().getViewArea().getHorizontalRange().contains(onShelf(name));
    }
    // From left to right.
    juce::StringArray namesOnShelf()
    {
        juce::StringArray names;
        for (auto* child : shelf().getViewedComponent()->getChildren())
            if (child->isVisible())
                names.add(child->getName());
        return names;
    }
    // Such as "FX 1-8", "Tracks 5-8" and "Master".
    juce::TextButton& buttonOf(const juce::String& rack) { return find<juce::TextButton>(*panel, rack + " rack"); }
    void showRack(const juce::String& name) { press(name + " rack"); }
    bool isChosen(const juce::String& name) { return buttonOf(name).getToggleState(); }
    // The pedal of a gate has to be in view.
    bool hasOpenDoors(const juce::String& name)
    {
        const auto doors = mixer::theBlack()->screen;
        const auto middle = card(name).createComponentSnapshot(doors).getPixelAt(doors.getWidth() / 2, 30);
        return middle.getGreen() > 128; // Light comes through between them.
    }
    void hearAWhile()
    {
        for (int pictures = 0; pictures < 6; ++pictures) {
            record(2400);
            letTimeGoBy(50);
        }
    }
    void openSong(const Song& other)
    {
        REQUIRE(app.workspace.openSong(other).ok());
        settle();
    }

    static constexpr int spaceBetween = 7;
    juce::Component content;
    std::unique_ptr<HiddenWindow> window;
};

} // namespace iconsequence::test
