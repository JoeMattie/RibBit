#pragma once

#include "../Messages.h"
#include "../controls/Rig.h"
#include "../HiddenWindow.h"
#include "grid/GridArea.h"
#include "shell/LargePanel.h"

namespace iconsequence::test {

inline const juce::String cloneTitle = "Clone notes", selectTitle = "Select between two slots";

// The page in a window that JUCE takes for a real one, with the cursor on a note.
struct PageWithButtons : Rig {
    static constexpr SlotPosition start{1, 4};
    static constexpr auto pen = juce::MouseInputSource::InputSourceType::pen; // JUCE knows no fingers on a Mac.

    PageWithButtons()
    {
        put(start.track, start.step, noteWith(60));
        put(4, 9, noteWith(67));
        workspace.tapSlot(start);
        song = app.editor.song();
        window.clickAt(page, {1.0f, 1.0f}, 1, pen); // The first event of a new source can be lost.
        deliverMessages();
    }

    void clickAt(juce::Component& target, juce::Point<float> place)
    {
        window.clickAt(target, place, time += 1000); // Far apart, so no click counts as the second of a double click.
        deliverMessages();
    }
    void clickButton(const juce::String& title)
    {
        auto& button = find(page, title);
        clickAt(button, button.getLocalBounds().toFloat().getCentre());
    }
    void clickPickerEdit()
    {
        auto& list = find<juce::Component>(page, "Sounds");
        for (auto* button : all<juce::Button>())
            if (list.isParentOf(button) && button->getButtonText() == "Edit" && button->isShowing())
                return clickAt(*button, button->getLocalBounds().toFloat().getCentre());
        FAIL("No Edit button in the picker");
    }
    // As a second finger does, beside the mouse, which may still hold something.
    void touchButton(const juce::String& title)
    {
        auto& button = find(page, title);
        window.clickAt(button, button.getLocalBounds().toFloat().getCentre(), time += 1000, pen);
        deliverMessages();
    }
    juce::Point<float> centreOf(SlotPosition slot) { return grid.slotPlaces().slot(slot).getCentre(); }
    void pressSlot(SlotPosition slot)
    {
        window.pressAt(grid, centreOf(slot), time += 1000);
        deliverMessages();
        REQUIRE(workspace.isGridHeld());
    }
    void releaseSlot(SlotPosition slot)
    {
        window.releaseAt(grid, centreOf(slot), time += 1000);
        deliverMessages();
        CHECK_FALSE(workspace.isGridHeld());
    }
    // Every part of the page of this kind, however deep.
    template <typename Kind>
    std::vector<Kind*> all()
    {
        std::vector<Kind*> found;
        const std::function<void(juce::Component&)> search = [&](juce::Component& component) {
            for (auto* child : component.getChildren()) {
                if (auto* match = dynamic_cast<Kind*>(child))
                    found.push_back(match);
                search(*child);
            }
        };
        search(page);
        return found;
    }
    bool isPanelOpen() { return !all<LargePanel>().empty(); }

    void clickSlot(SlotPosition slot) { clickAt(grid, centreOf(slot)); }

    void type(const juce::KeyPress& key)
    {
        window.getPeer()->handleKeyPress(key);
        window.getPeer()->handleKeyUpOrDown(false);
        deliverMessages();
    }
    void type(int keyCode) { type(juce::KeyPress{keyCode}); }
    void pressWithReturn(const juce::String& title)
    {
        auto& button = find(page, title);
        button.grabKeyboardFocus();
        REQUIRE(button.hasKeyboardFocus(false));
        type(juce::KeyPress::returnKey);
    }

    Workspace& workspace = app.workspace;
    PageView page{model};
    HiddenWindow window{page};
    GridArea& grid = find<GridArea>(page, "Grid");
    Song song = app.editor.song();
    juce::int64 time = juce::Time::currentTimeMillis();
};

} // namespace iconsequence::test
