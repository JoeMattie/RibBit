// The list of what an automation note changes, on the whole page and with a real mouse.

#include "PageWithButtons.h"
#include "controls/NoteChanges.h"
#include "synth/ControlTile.h"

#include <set>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

constexpr SlotPosition place{0, 4};

struct NotePage : PageWithButtons {
    NotePage()
    {
        clickButton("Automation");
        workspace.putAutomationNote(place);
        workspace.setArmed(true);
        REQUIRE(workspace.isArmed());
        settle();
    }

    void settle()
    {
        deliverMessages();
        deliverChanges();
    }
    ControlChanges changes() const { return app.workspace.shownAutomation().at(place).changes; }
    std::set<std::string> names() const
    {
        std::set<std::string> found;
        for (const auto& [name, value] : changes())
            found.insert(name);
        return found;
    }
    void put(Control control, double value)
    {
        const auto& info = controlInfo(control);
        REQUIRE(workspace.moveControl(*ControlName::from("instrument.1." + std::string{info.id}), toStore(info, value)));
        settle();
    }
    std::vector<juce::Button*> takeOutButtons()
    {
        auto found = all<juce::Button>();
        std::erase_if(found, [](const auto* button) { return !button->getTitle().startsWith("Take out "); });
        return found;
    }
    bool isWithinReach(juce::Component& part)
    {
        return page.getComponentAt(page.getLocalPoint(&part, part.getLocalBounds().getCentre())) == &part;
    }
    void clickText(const juce::String& text)
    {
        const auto buttons = all<juce::Button>();
        const auto found = std::ranges::find(buttons, text, &juce::Button::getButtonText);
        REQUIRE(found != buttons.end());
        clickAt(**found, (*found)->getLocalBounds().toFloat().getCentre());
        settle();
    }
    /// By one notch, up or down.
    void turn(const juce::String& title, int upOrDown)
    {
        const auto tiles = all<ControlTile>();
        const auto isWanted = [&](const auto* tile) { return tile->isShowing() && tile->getTitle() == title; };
        const auto tile = std::ranges::find_if(tiles, isWanted);
        REQUIRE(tile != tiles.end());
        const juce::MouseWheelDetails wheel{0.0f, 60.0f / 256.0f * static_cast<float>(upOrDown), false, false, false};
        window.turnWheelAt(**tile, (*tile)->getLocalBounds().toFloat().getCentre(), wheel, time += 1000);
        settle();
    }
};

} // namespace

TEST_CASE("a Length that was set in the Edit panel before Length sync is not in the list any more")
{
    NotePage rig;
    rig.clickText("Edit");
    rig.turn("Envelope Length", -1);
    REQUIRE(rig.names() == std::set<std::string>{"instrument.1.length_ms"});
    rig.turn("Envelope Length sync", 1);
    rig.turn("Envelope Length", -1);
    CHECK(rig.names() == std::set<std::string>{"instrument.1.length_steps", "instrument.1.length_sync"});
    rig.clickText("Close");
    CHECK(rig.takeOutButtons().size() == 2);
}

TEST_CASE("each line of the list goes with a click, also the one of two that are called Length")
{
    for (const bool isArmed : {true, false})
        for (std::size_t line = 0; line < 3; ++line) {
            CAPTURE(isArmed);
            CAPTURE(line);
            NotePage rig;
            rig.put(Control::lengthMs, 500);
            rig.put(Control::lengthSync, 1);
            rig.put(Control::lengthSteps, 2);
            rig.workspace.setArmed(isArmed);
            rig.settle();
            const std::array<std::string, 3> inOrder{"instrument.1.length_sync", "instrument.1.length_ms",
                                                     "instrument.1.length_steps"};
            const auto buttons = rig.takeOutButtons();
            REQUIRE(buttons.size() == inOrder.size());
            REQUIRE(rig.isWithinReach(*buttons[line]));
            rig.clickAt(*buttons[line], buttons[line]->getLocalBounds().toFloat().getCentre());
            rig.settle();
            CHECK(rig.changes().size() == 2);
            CHECK_FALSE(rig.names().contains(inOrder.at(line)));
        }
}
