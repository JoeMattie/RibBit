// The list of what an automation note changes, on the whole page and with a real mouse.

#include "PageWithButtons.h"
#include "controls/NoteChanges.h"
#include "core/edit/AutomationCommands.h"
#include "core/playback/PlayOrder.h"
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
    rig.clickButton("Instrument Edit");
    rig.clickPickerEdit();
    rig.turn("Envelope Length", -1);
    REQUIRE(rig.names() == std::set<std::string>{"instrument.1.length_ms"});
    rig.turn("Envelope Length sync", 1);
    rig.turn("Envelope Length", -1);
    CHECK(rig.names() == std::set<std::string>{"instrument.1.length_steps", "instrument.1.length_sync"});
    rig.clickText("Piano");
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

TEST_CASE("New adds automation at the cursor and Piano keeps Auto Step and Break")
{
    for (const int width : {960, 1280}) {
        CAPTURE(width);
        PageWithButtons rig;
        rig.page.setSize(width, width * 5 / 8);
        rig.window.setSize(width, width * 5 / 8);
        rig.clickButton("Auto Step");
        rig.clickButton("Automation");
        auto& step = find(rig.page, "Auto Step");
        auto& end = find(rig.page, "Pattern break");
        CHECK_FALSE(step.isShowing());
        CHECK(end.isShowing());
        CHECK(end.isEnabled());
        CHECK(std::ranges::none_of(rig.all<juce::Button>(), [](auto* button) {
            return button->isShowing() && button->getButtonText() == "Add note";
        }));
        auto& add = find(rig.page, "New automation note");
        REQUIRE(add.getButtonText() == "New");
        const auto position = rig.page.getLocalArea(&add, add.getLocalBounds());
        auto& song = find<juce::Component>(rig.page, "Song");
        CHECK(position.getY() >= rig.page.getLocalArea(&song, song.getLocalBounds()).getBottom());
        CHECK(position.getBottom() <= rig.page.getLocalArea(&rig.grid, rig.grid.getLocalBounds()).getY());
        const auto checkNew = [&](bool enabled) {
            REQUIRE(add.isShowing());
            CHECK(add.isEnabled() == enabled);
            CHECK(rig.page.getLocalArea(&add, add.getLocalBounds()) == position);
        };
        checkNew(true);
        rig.clickButton("Mixer");
        add.grabKeyboardFocus();
        REQUIRE(add.hasKeyboardFocus(false));
        rig.clickButton("RACK");
        REQUIRE(rig.workspace.isGridCovered());
        CHECK_FALSE(add.hasKeyboardFocus(false));
        checkNew(false);
        rig.clickButton("RACK");
        rig.clickButton("Mixer");
        checkNew(true);
        rig.clickButton("New automation note");
        checkNew(false);
        const auto cursor = rig.start;
        REQUIRE(rig.workspace.shownAutomation().contains(cursor));
        CHECK(rig.workspace.cursor() == cursor);
        REQUIRE(rig.noteAt(cursor.track, cursor.step));
        rig.clickButton("Automation");
        CHECK_FALSE(add.isShowing());
        REQUIRE(step.isShowing());
        CHECK(step.getToggleState());
        rig.clickButton("Pattern break");
        CHECK(std::holds_alternative<PatternBreak>(rig.workspace.shownContents(cursor)));
        CHECK(rig.workspace.cursor() == cursor);
        CHECK(rig.workspace.shownAutomation().contains(cursor));
    }
}

TEST_CASE("Break on either side ends playback at the selected slot and Undo restores both sides")
{
    for (const auto& [width, height] : {std::pair{960, 600}, {1280, 800}}) {
        for (const auto side : {PatternSide::automation, PatternSide::notes}) {
            CAPTURE(width);
            CAPTURE(side);
            PageWithButtons rig;
            rig.page.setSize(width, height);
            rig.window.setSize(width, height);
            const SlotPosition target{4, 9};
            const AutomationNote change{.changes = {{"track.3.volume", 50.0}}, .glide = true};
            REQUIRE(rig.workspace.change(setAutomationNote(0, target, change)));
            REQUIRE(rig.workspace.change(setAutomationNote(0, rig.start, change)));
            if (side == PatternSide::automation)
                rig.clickButton("Automation");
            REQUIRE(rig.workspace.cursor() == rig.start);
            rig.clickSlot(target);
            REQUIRE(rig.workspace.cursor() == target);
            const auto before = rig.app.editor.song();
            auto expected = rig.workspace.shownSlots();
            REQUIRE(std::holds_alternative<Note>(expected.at(target)));
            expected.at(target) = PatternBreak{};
            const auto events = rig.workspace.shownAutomation();
            CHECK(find(rig.page, "Pattern break").isEnabled());
            rig.clickButton("Pattern break");
            CHECK(rig.workspace.side() == side);
            CHECK(rig.workspace.cursor() == target);
            CHECK(rig.workspace.shownSlots() == expected);
            CHECK(rig.workspace.shownAutomation() == events);
            const auto& song = rig.app.editor.song();
            CHECK(canPlay(song, {0, 8}));
            CHECK_FALSE(canPlay(song, {0, 9}));
            CHECK(nextStep(song, {0, 8}, {.loopPattern = true}) == PlayPosition{0, 0});
            rig.clickButton("Undo");
            CHECK(rig.app.editor.song() == before);
        }
    }
}
