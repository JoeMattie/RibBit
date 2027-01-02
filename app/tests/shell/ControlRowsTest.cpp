#include "PageWithButtons.h"
#include "../ButtonLook.h"
#include "../DoubleClickTime.h"
#include "controls/ControlsArea.h"
#include "core/edit/InstrumentCommands.h"
#include "core/edit/TrackLockCommands.h"
#include "grid/AutomationGraph.h"
#include "mixer/EffectShelf.h"
#include "songs/ColumnBox.h"

#include <map>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

struct RowsPage : PageWithButtons {
    void setPageSize(juce::Point<int> size)
    {
        page.setSize(size.x, size.y);
        window.setSize(size.x, size.y);
    }

    void openPanel(const juce::String& textOnButton)
    {
        const auto buttons = all<juce::Button>();
        const auto button = std::ranges::find(buttons, textOnButton, [](auto* one) { return one->getButtonText(); });
        REQUIRE(button != buttons.end());
        clickAt(**button, (*button)->getLocalBounds().toFloat().getCentre());
        REQUIRE(isPanelOpen());
    }

    /// Without the rounding to whole pixels, which can make equal parts of a small window differ by one.
    juce::Rectangle<float> placeOf(const juce::Component& part) const
    {
        return page.getLocalArea(&part, part.getLocalBounds().toFloat());
    }
    juce::Rectangle<float> placeOfButton(const char* title) { return placeOf(find(page, title)); }
    /// The whole control, including the readout.
    juce::Rectangle<float> placeOfNumber(const char* name)
    {
        return placeOf(*find<juce::Slider>(page, name).getParentComponent());
    }

    std::vector<juce::Component*> visibleParts() const
    {
        std::vector<juce::Component*> parts;
        for (auto* child : controls.getChildren())
            if (child->isVisible())
                parts.push_back(child);
        return parts;
    }
    std::vector<juce::Rectangle<float>> places() const
    {
        std::vector<juce::Rectangle<float>> found;
        for (const auto* part : visibleParts())
            found.push_back(placeOf(*part));
        return found;
    }

    ControlsArea& controls = *all<ControlsArea>().front();
    juce::Component& message = find<juce::Component>(page, "Message");
};

bool isInOrder(const std::vector<juce::Rectangle<float>>& row)
{
    return std::ranges::adjacent_find(
               row, [](const auto& left, const auto& right) { return left.getRight() >= right.getX(); }) == row.end();
}

bool isSameColumn(juce::Rectangle<float> above, juce::Rectangle<float> below)
{
    const auto rounding = juce::absoluteTolerance(0.01f);
    return juce::approximatelyEqual(above.getX(), below.getX(), rounding) &&
           juce::approximatelyEqual(above.getRight(), below.getRight(), rounding) && above.getBottom() <= below.getY();
}

const std::vector<juce::Point<int>> sizes{{1280, 800}, {960, 600}};

} // namespace

TEST_CASE("disjoint controls work with an empty cursor and Select all also enables Offset")
{
    RowsPage rig;
    rig.app.toggles.set(Toggle::velocityChangesSelection, true);
    rig.put(2, 5, noteWith(63));
    CellSelection cells{{4, 1, 1, 1}};
    cells.select({8, 4, 2, 1}, {8, 4}, true);
    rig.workspace.selectCells(cells);
    deliverMessages();
    SUBCASE("Delay only the selected notes")
    {
        REQUIRE(find(rig.page, "Offset").isShowing());
        rig.clickButton("Offset");
        rig.clickButton("Offset up");
        CHECK(rig.noteAt(1, 4)->offset == NoteOffset{3});
        CHECK(rig.noteAt(2, 5)->offset == NoteOffset{});
        CHECK(rig.noteAt(4, 9)->offset == NoteOffset{3});
    }
    SUBCASE("Delete leaves the gap alone")
    {
        rig.clickButton("Delete notes");
        CHECK_FALSE(rig.noteAt(1, 4));
        CHECK(rig.noteAt(2, 5));
        CHECK_FALSE(rig.noteAt(4, 9));
        rig.workspace.undo();
        CHECK(rig.noteAt(1, 4));
        CHECK(rig.noteAt(4, 9));
    }
    SUBCASE("Select all with the cursor on an empty slot")
    {
        rig.workspace.tapSlot({0, 3});
        rig.workspace.selectAll();
        deliverMessages();
        REQUIRE(find(rig.page, "Offset").isShowing());
        rig.clickButton("Offset");
        rig.clickButton("Offset up");
        CHECK(rig.noteAt(2, 5)->offset == NoteOffset{3});
    }
}

TEST_CASE("disjoint edits and Select all share Offset when the cursor is empty")
{
    Rig rig;
    rig.put(0, 0, noteWith(60));
    auto& w = rig.app.workspace;
    w.tapSlot({0, 3});
    rig.app.toggles.set(Toggle::velocityChangesSelection, true);
    w.selectAll();
    w.setOffset(NoteOffset{3}, nullptr);
    CHECK(rig.noteAt(0, 0)->offset == NoteOffset{3});
}

TEST_CASE("the context bar separates the Pattern Grid from the editable grid")
{
    const DoubleClickTime distinctClicks{0};
    RowsPage rig;
    rig.workspace.select(SlotRect::spanning(RowsPage::start, {1, 5}));
    rig.clickButton("Edit");
    rig.clickButton("Copy");
    for (const auto size : sizes) {
        CAPTURE(size.x);
        rig.setPageSize(size);
        const auto button = [&rig](const char* title) { return rig.placeOfButton(title); };
        const auto number = [&rig](const char* name) { return rig.placeOfNumber(name); };
        const auto row = button("Delete notes");
        const auto patterns = rig.placeOf(find<juce::Component>(rig.page, "Song"));
        const auto grid = rig.placeOf(rig.grid);
        CHECK(patterns.getBottom() < row.getY());
        CHECK(row.getBottom() < grid.getY());
        CHECK(grid.getBottom() < button("Piano").getY());
        for (const char* name : {"Cut", "Edit", "Copy", "Paste", "Select all", "Rotate", "Glide",
                                 "Automation", "RACK", "Mixer"}) {
            CAPTURE(juce::String{name});
            CHECK(button(name).getCentreY() == doctest::Approx(row.getCentreY()));
            CHECK(rig.page.getComponentAt(button(name).getCentre()) == &find(rig.page, name));
        }
        CHECK(isInOrder({button("Switch grid focus"), button("Back to start"), row, button("Edit"),
                         button("Cut"), button("Copy"), button("Paste"), button("Wrap"), button("Select all"),
                         button("Select between two slots"), button("Rotate"), button("Dragging moves notes and patterns"),
                         button("Glide"), number("Velocity"), number("Tempo"), number("Shuffle %"),
                         button("Half speed"), button("Reverse"),
                         button("Automation"), button("RACK"), button("Mixer")}));
        const float scale = size.toFloat().x / 1280;
        CHECK(row.getHeight() == doctest::Approx(44 * scale));
        CHECK(button("Options").getBottom() < row.getY());
        CHECK(row.getY() == doctest::Approx(120 * scale));
        for (const auto* name : {"Tempo", "Shuffle %", "Half speed", "Reverse"}) {
            CAPTURE(juce::String{name});
            const auto box = button(name);
            CHECK(box.getY() == doctest::Approx(116 * scale));
            CHECK(box.getBottom() == row.getBottom());
            CHECK(box.getWidth() == doctest::Approx(48 * scale));
            CHECK(rig.page.getComponentAt(box.getCentre()) == &find(rig.page, name));
        }
        CHECK(number("Tempo").getX() == doctest::Approx(884 * scale));
        CHECK(button("Automation").getX() - button("Reverse").getRight() < 25 * scale);
        CHECK(std::abs(number("Shuffle %").getWidth() - button("Reverse").getWidth()) <= 1);
        for (const char* name : {"Automation", "RACK", "Mixer", "Piano", "Instrument Edit", "FX Shelf"}) {
            CAPTURE(juce::String{name});
            auto& part = find(rig.page, name);
            CHECK(part.getWidth() >= look::size::touchTarget);
            CHECK(part.getHeight() >= look::size::touchTarget);
            const auto inside = button(name).reduced(2);
            for (const auto point : {inside.getTopLeft(), inside.getTopRight(), inside.getCentre(),
                                     inside.getBottomLeft(), inside.getBottomRight()})
                CHECK(rig.page.getComponentAt(point) == &part);
        }
        CHECK(isSameColumn(button("Automation"), button("Piano")));
        CHECK(isSameColumn(button("RACK"), button("Instrument Edit")));
        CHECK(isSameColumn(button("Mixer"), button("FX Shelf")));
        CHECK(number("Shuffle %").getBottom() <= button("Stop note").getY());
        CHECK(number("Tempo").getRight() <= static_cast<float>(size.x) * 0.9f);
        for (const auto* name : {"Previous instrument", "Octave down", "Octave up"}) {
            CHECK(button(name).getY() >= row.getBottom());
            CHECK(button(name).getBottom() <= button("Pattern break").getY());
            CHECK(button(name).getRight() <= static_cast<float>(size.x) * 0.9f);
        }
        CHECK(isInOrder({button("Previous instrument"), button("Octave down"), button("Octave up")}));
        CHECK(std::abs(number("Velocity").getWidth() - row.getWidth()) <= 1);
    }
}

TEST_CASE("the playing bank has four equal columns of four reachable buttons")
{
    RowsPage rig;
    const char* rows[][4] = {
        {"Transpose down a semitone", "Transpose up a semitone", "Stop note", "Set Notes"},
        {"Transpose down 3 semitones", "Transpose up 3 semitones", "Pattern break", "Pads"},
        {"Transpose down 5 semitones", "Transpose up 5 semitones", "Auto Step", "Computer keys"},
        {"Transpose down an octave", "Transpose up an octave", "Metronome", "Keytar"},
    };
    for (const auto size : sizes) {
        rig.setPageSize(size);
        const auto buttons = rig.all<juce::Button>();
        const auto first = rig.placeOfButton(rows[0][0]);
        float bottom = first.getY();
        for (const auto& row : rows) {
            const auto left = rig.placeOfButton(row[0]);
            CHECK(left.getY() >= bottom);
            bottom = left.getBottom();
            float x = first.getX();
            for (const auto* title : row) {
                CAPTURE(juce::String{title});
                CHECK(std::ranges::count(buttons, juce::String{title}, &juce::Button::getTitle) == 1);
                const auto box = rig.placeOfButton(title);
                CHECK(box.getX() == doctest::Approx(x));
                CHECK(box.getWidth() == doctest::Approx(first.getWidth()));
                CHECK(box.getY() == left.getY());
                CHECK(box.getBottom() == bottom);
                CHECK(rig.page.getComponentAt(box.getCentre()) == &find(rig.page, title));
                x += first.getWidth();
            }
        }
    }
}

TEST_CASE("Set Notes belongs to the playing bank and Instrument Edit keeps its own Set")
{
    RowsPage rig;
    auto& action = find(rig.page, "Set Notes");
    CHECK(action.getButtonText() == "Notes");
    CHECK(action.isEnabled());
    REQUIRE(rig.workspace.change(addInstrument(rig.app.editor.song().instruments.front())));
    rig.workspace.setInstrument(InstrumentNumber{2});
    rig.deliverChanges();
    const auto before = rig.app.editor.song();
    rig.clickButton("Set Notes");
    CHECK(rig.noteAt(rig.start.track, rig.start.step)->instrument == InstrumentNumber{2});
    CHECK(rig.noteAt(4, 9)->instrument == InstrumentNumber{1});
    rig.clickButton("Undo");
    CHECK(rig.app.editor.song() == before);
    rig.clickButton("Instrument Edit");
    REQUIRE(rig.isPanelOpen());
    const auto buttons = rig.all<juce::Button>();
    CHECK(std::ranges::count(buttons, juce::String{"Set Notes"}, &juce::Button::getTitle) == 1);
    CHECK(std::ranges::count(buttons, juce::String{"Set Instrument"}, &juce::Button::getTitle) == 0);
    CHECK(std::ranges::count_if(buttons, [](auto* button) {
        return button->isShowing() && button->getButtonText() == "Set";
    }) == 1);
}

TEST_CASE("RACK keeps its green and red icon and announces its toggle state")
{
    RowsPage rig;
    auto& rack = find(rig.page, "RACK");
    const auto reader = static_cast<juce::Component&>(rack).createAccessibilityHandler();
    const juce::Colour green{0xff42eb96}, red{0xffff607d};
    for (const bool active : {false, true}) {
        CHECK(reader->getTitle() == "RACK");
        CHECK(reader->getCurrentState().isCheckable());
        CHECK(reader->getCurrentState().isChecked() == active);
        CHECK((edgeOf(rack) == red) == active);
        const auto icon = pictureOf(rack);
        const auto inside = icon.getBounds().reduced(4);
        int upper = 0, lower = 0;
        for (int x = inside.getX(); x < inside.getRight(); ++x) {
            for (int y = inside.getY(); y < inside.getCentreY(); ++y)
                upper += icon.getPixelAt(x, y) == green ? 1 : 0;
            for (int y = inside.getCentreY(); y < inside.getBottom(); ++y)
                lower += icon.getPixelAt(x, y) == red ? 1 : 0;
        }
        CHECK(upper > 30);
        CHECK(lower > 30);
        rig.clickButton("RACK");
    }
    CHECK_FALSE(reader->getCurrentState().isChecked());
}

TEST_CASE("the three view buttons work from the keyboard and show the selected grid even under RACK")
{
    RowsPage rig;
    const auto lit = [&](const char* name) { return find(rig.page, name).getToggleState(); };
    REQUIRE_FALSE(lit("RACK"));
    rig.pressWithReturn("Automation");
    rig.pressWithReturn("Mixer");
    rig.pressWithReturn("RACK");
    CHECK(lit("Automation"));
    CHECK(lit("RACK"));
    CHECK(lit("Mixer"));
    rig.pressWithReturn("RACK");
    CHECK_FALSE(lit("RACK"));
    CHECK(lit("Automation"));
    CHECK(lit("Mixer"));
}

TEST_CASE("no two controls overlap, and all of them stay in their places when the mixer opens and closes")
{
    RowsPage rig;
    for (const auto size : sizes)
        for (const auto side : {PatternSide::notes, PatternSide::automation}) {
            CAPTURE(size.x);
            CAPTURE((side == PatternSide::automation));
            rig.setPageSize(size);
            rig.workspace.showSide(side);
            const auto parts = rig.visibleParts();
            const auto before = rig.places();
            for (std::size_t i = 0; i < parts.size(); ++i) {
                INFO(parts[i]->getTitle(), parts[i]->getName());
                CHECK(rig.page.getLocalBounds().toFloat().contains(before[i]));
                for (std::size_t j = i + 1; j < parts.size(); ++j)
                    CHECK_FALSE(before[i].reduced(0.01f).intersects(before[j].reduced(0.01f)));
            }
            for (const bool isOpen : {true, false}) {
                rig.clickButton("Mixer");
                REQUIRE(rig.isPanelOpen() == isOpen);
                CHECK(rig.workspace.side() == side);
                CHECK(rig.visibleParts() == parts);
                CHECK(rig.places() == before);
            }
        }
}

TEST_CASE("one Write sits in the transport with its own red outline and distinct states")
{
    const juce::Colour green{0xff42eb96}, red{0xffff607d};
    for (const auto size : sizes) {
        CAPTURE(size.x);
        RowsPage rig;
        rig.setPageSize(size);
        auto& write = find(rig.page, "Write notes");
        auto& automation = find(rig.page, "Automation");
        CHECK(write.getParentComponent() == find(rig.page, "Follow").getParentComponent());
        auto& cluster = *automation.getParentComponent();
        const auto clusterImage = cluster.createComponentSnapshot(cluster.getLocalBounds());
        CHECK(clusterImage.getPixelAt(clusterImage.getWidth() / 2, 1) == green);

        const auto onPixels = pointsIn(write, red);
        rig.clickButton("Write notes");
        REQUIRE_FALSE(rig.workspace.isWriting());
        const auto offPixels = pointsIn(write, red);
        CHECK(onPixels > write.getWidth() * write.getHeight() / 2);
        CHECK(offPixels < onPixels / 4);
        CHECK(edgeOf(write) == red);

        rig.clickButton("Automation");
        rig.clickButton("FX Shelf");
        REQUIRE(find(rig.page, "FX 1 Delay Ping-pong").isShowing());
        REQUIRE(&find(rig.page, "Write automation controls") == &write);
        CHECK(isInOrder({rig.placeOfButton("Follow"), rig.placeOf(write), rig.placeOfButton("Step back")}));
        CHECK(rig.page.getComponentAt(rig.placeOf(write).getCentre()) == &write);
        CHECK_FALSE(rig.workspace.isWriting());
        rig.clickButton("Write automation controls");
        CHECK(rig.workspace.isWriting());
        CHECK(rig.workspace.isArmed());
        rig.pressWithReturn("Write automation controls");
        CHECK_FALSE(rig.workspace.isWriting());
        CHECK_FALSE(rig.workspace.isArmed());
        CHECK(find(rig.page, "FX 1 Delay Ping-pong").isShowing());
    }
}

TEST_CASE("what is grey only because the mixer covers the notes says that it has to be closed first")
{
    RowsPage rig;
    rig.put(2, 4, noteWith(60));
    rig.workspace.select(SlotRect::single({2, 4}));
    rig.workspace.copy();
    rig.deliverChanges();
    const auto saysIt = [](ToolButton& button) { return button.getTooltip().contains("Close the Mixer first"); };
    const auto buttons = rig.all<ToolButton>();
    std::map<const ToolButton*, bool> wasEnabled;
    for (auto* button : buttons) {
        wasEnabled[button] = button->isEnabled();
        CHECK_FALSE(saysIt(*button));
    }
    auto& velocity = find<juce::Slider>(rig.controls, "Velocity");
    auto& number = find<juce::Label>(rig.controls, "Velocity number");
    const auto ofVelocity = velocity.getTooltip(), ofNumber = number.getTooltip();

    rig.clickButton("Mixer");
    rig.clickButton("RACK");
    REQUIRE(rig.isPanelOpen());
    juce::StringArray waiting;
    for (auto* button : buttons) {
        CAPTURE(button->getTitle());
        const bool isGreyForMixer = wasEnabled[button] && !button->isEnabled();
        if (isGreyForMixer)
            waiting.add(button->getTitle());
        CHECK((saysIt(*button) || !isGreyForMixer));
        CHECK_FALSE((saysIt(*button) && button->isEnabled()));
    }
    for (const char* title : {"Glide", "Select all", "Cut", "Copy", "Paste", "Delete notes",
                              "Clone notes", "Clone notes to the right", "Step back", "Step forward"}) {
        CAPTURE(juce::String{title});
        CHECK(waiting.contains(title));
    }
    CHECK_FALSE(find(rig.page, "Automation").getTooltip().contains("Close the Mixer first"));
    CHECK_FALSE(find(rig.page, "Redo").isEnabled());
    CHECK_FALSE(find(rig.page, "Redo").getTooltip().contains("Mixer")); // There is nothing to redo, also without it.
    CHECK(velocity.getTooltip() == ofVelocity + ". Close the Mixer first");
    CHECK(number.getTooltip().endsWith(". Close the Mixer first"));

    rig.clickButton("Mixer");
    REQUIRE_FALSE(rig.workspace.isGridCovered());
    for (auto* button : buttons)
        CHECK_FALSE(saysIt(*button));
    CHECK(velocity.getTooltip() == ofVelocity);
    CHECK(number.getTooltip() == ofNumber);
}

TEST_CASE("while the mixer covers the notes, an armed note stays armed, Write works, and closing RACK returns to the armed note")
{
    RowsPage rig;
    const auto button = [&rig](const char* title) -> juce::Button& { return find(rig.page, title); };
    rig.clickButton("Automation");
    rig.workspace.putAutomationNote({2, 3});
    REQUIRE(rig.workspace.isArmed());

    rig.clickButton("Mixer");
    rig.clickButton("RACK");
    REQUIRE(rig.isPanelOpen());
    CHECK(rig.workspace.isArmed());
    CHECK(button("Automation").isEnabled());
    rig.clickButton("Track 4 mute");
    CHECK(rig.workspace.shownAutomation().at({2, 3}).changes.contains("track.4.mute"));
    CHECK_FALSE(rig.app.editor.song().tracks[3].mute);
    rig.clickButton("Write automation controls");
    CHECK_FALSE(rig.workspace.isArmed());
    rig.clickButton("Write automation controls");
    CHECK(rig.workspace.isArmed());

    rig.clickButton("RACK");
    REQUIRE(button("Mixer").getToggleState());
    CHECK_FALSE(rig.workspace.isGridCovered());
    CHECK(rig.workspace.isArmed());
    CHECK(button("Automation").isEnabled());
}

TEST_CASE("a message can be seen beside every panel, on both sides of a pattern")
{
    for (const char* panel : {"Mixer", "Edit"})
        for (const auto side : {PatternSide::notes, PatternSide::automation}) {
            CAPTURE(panel);
            CAPTURE((side == PatternSide::automation));
            RowsPage rig;
            rig.workspace.showSide(side);
            rig.openPanel(panel);
            rig.workspace.say("An automation note cannot change this. Switch Write off first.");
            REQUIRE(rig.message.isVisible());
            const auto place = rig.placeOf(rig.message);
            const auto inside = place.reduced(2);
            for (const auto point : {inside.getTopLeft(), inside.getCentre(), inside.getBottomRight()})
                CHECK(rig.page.getComponentAt(point) == &rig.message);
            CHECK_FALSE(place.intersects(rig.placeOfButton("Follow")));
            CHECK_FALSE(place.intersects(rig.placeOfNumber("Playback Volume")));
        }
}

TEST_CASE("over the open mixer, a message leaves Write free, and the first click there already works")
{
    for (const auto size : sizes) {
        CAPTURE(size.x);
        RowsPage rig;
        rig.setPageSize(size);
        rig.clickButton("Automation");
        rig.workspace.putAutomationNote({2, 3});
        rig.clickButton("Mixer");
        REQUIRE(rig.isPanelOpen());
        REQUIRE(rig.workspace.isArmed());
        rig.workspace.say("An automation note cannot change this. Switch Write off first.");
        REQUIRE(rig.message.isVisible());
        CHECK_FALSE(rig.placeOf(rig.message).intersects(rig.placeOfButton("Write automation controls")));
        rig.clickButton("Write automation controls");
        CHECK_FALSE(rig.workspace.isArmed());
    }
}

TEST_CASE("a message covers no control, and nothing moves because of it, whatever is open")
{
    const auto mayBeBehind = [](const juce::Component& part) {
        const auto& title = part.getTitle();
        return title == "Files" || title == "RibBit";
    };
    for (const auto size : sizes)
        for (const auto side : {PatternSide::notes, PatternSide::automation})
            for (const juce::String open : {"", "Mixer", "Edit", "Song", "Settings"}) {
                CAPTURE(size.x);
                CAPTURE((side == PatternSide::automation));
                CAPTURE(open);
                RowsPage rig;
                rig.setPageSize(size);
                rig.workspace.showSide(side);
                if (open == "Settings")
                    rig.clickButton("Options"); // Which has the button for them.
                if (open.isNotEmpty())
                    rig.openPanel(open);
                const auto before = rig.places();
                rig.workspace.say("An automation note cannot change this. Switch Write off first.");
                REQUIRE(rig.message.isVisible());
                CHECK(rig.places() == before);
                const auto place = rig.placeOf(rig.message).reduced(0.01f);
                const auto inside = place.reduced(2);
                for (const auto point : {inside.getTopLeft(), inside.getCentre(), inside.getBottomRight()})
                    CHECK(rig.page.getComponentAt(point) == &rig.message);
                const auto& areas = *rig.message.getParentComponent();
                for (const auto* part : rig.all<juce::Component>())
                    if (part != &rig.message && areas.isParentOf(part) && part->isShowing() &&
                        rig.placeOf(*part).intersects(place))
                        CHECK_MESSAGE(mayBeBehind(*part), part->getTitle() << " " << part->getName());
            }
}

TEST_CASE("the wheel changes Velocity at once after a song or a sound is saved, while the message says so")
{
    for (const auto size : sizes) {
        CAPTURE(size.x);
        RowsPage rig;
        rig.setPageSize(size);
        auto& velocity = find<juce::Slider>(rig.controls, "Velocity");
        const auto before = velocity.getValue();
        rig.workspace.say("Saved Night bus.rib.");
        REQUIRE(rig.message.isVisible());
        constexpr float oneNotch = 60.0f / 256.0f;
        auto& button = find(rig.page, "Velocity");
        rig.window.turnWheelAt(button, button.getLocalBounds().toFloat().getCentre(),
                               {0.0f, -oneNotch, false, false, false}, rig.time += 1000);
        deliverMessages();
        rig.deliverChanges();
        CHECK(velocity.getValue() == before - 1);
        CHECK(rig.message.isVisible());
    }
}

TEST_CASE("on the back, a message leaves the row of the mixer free and stays while the mixer closes and opens")
{
    for (const auto size : sizes)
        for (const char* text : {"The tempo stays.", "An automation note cannot change this. Switch Write off first.",
                                 "This sound was made with a newer version. Some of it will be missing or sound "
                                 "different."}) {
            CAPTURE(size.x);
            CAPTURE(text);
            RowsPage rig;
            rig.setPageSize(size);
            rig.workspace.showSide(PatternSide::automation);
            rig.clickButton("Mixer");
            rig.clickButton("FX Shelf");
            rig.workspace.say(text);
            const auto isInFront = [&rig] {
                return rig.message.isVisible() &&
                       rig.page.getComponentAt(rig.placeOf(rig.message).getCentre()) == &rig.message;
            };
            CHECK(isInFront());
            for (const char* free : {"Write automation controls", "Next effect", "Slower", "Faster"}) {
                CAPTURE(free);
                CHECK_FALSE(rig.placeOf(rig.message).intersects(rig.placeOfButton(free)));
            }

            rig.type(juce::KeyPress::escapeKey);
            REQUIRE_FALSE(rig.isPanelOpen());
            CHECK(isInFront());
            rig.clickButton("Mixer");
            CHECK(isInFront());
        }
}

TEST_CASE("the transport stays at the top right with a square direction pad")
{
    RowsPage rig;
    for (const auto size : sizes) {
        CAPTURE(size.x);
        rig.setPageSize(size);
        const auto play = rig.placeOfButton("Play");
        REQUIRE(play.getX() > size.toFloat().x * 0.7f);
        REQUIRE(play.getY() < size.toFloat().y * 0.05f);
        const auto loop = rig.placeOfButton("Loop");
        const auto follow = rig.placeOfButton("Follow");
        const auto back = rig.placeOfButton("Step back");
        const auto forward = rig.placeOfButton("Step forward");
        const auto group = rig.placeOfButton("Group");
        const auto pad = back.getUnion(forward);
        const auto write = rig.placeOfButton("Write notes");
        CHECK(isInOrder({group, play, loop, follow, write, pad}));
        for (const auto button : {play, loop, follow, write})
            CHECK(button.withX(group.getX()) == group);
        CHECK(pad.getX() - write.getRight() <= 8);
        CHECK(pad.getWidth() == doctest::Approx(pad.getHeight()));
        CHECK(pad.getWidth() == doctest::Approx(94 * size.toFloat().x / 1280));
        CHECK(group.getHeight() == doctest::Approx(44 * size.toFloat().x / 1280));
        CHECK(pad == rig.placeOfButton("Step up").getUnion(rig.placeOfButton("Step down")));
        CHECK(isSameColumn(follow, rig.placeOfButton("Undo")));
        CHECK(isSameColumn(write, rig.placeOfButton("Redo")));
        CHECK(isSameColumn(group.getUnion(loop), rig.placeOfNumber("Playback Volume")));
        for (const auto* name : {"Scroll back", "Scroll forward", "Lower pattern number", "Higher pattern number"})
            CHECK_FALSE(find(rig.page, name).isShowing());
    }
}

TEST_CASE("the direction pad shows the panel along both diagonals and accepts presses across the gaps")
{
    RowsPage rig;
    auto& left = find(rig.page, "Step back");
    auto& right = find(rig.page, "Step forward");
    auto& up = find(rig.page, "Step up");
    auto& down = find(rig.page, "Step down");
    const auto pad = left.getBounds().getUnion(right.getBounds());
    const auto image = left.getParentComponent()->createComponentSnapshot(pad);
    for (int y = 0; y < pad.getHeight(); ++y) {
        REQUIRE(image.getPixelAt(y, y) == look::colour::panel);
        REQUIRE(image.getPixelAt(pad.getWidth() - 1 - y, y) == look::colour::panel);
        for (int x = 0; x < pad.getWidth(); ++x) {
            const auto point = pad.getPosition() + juce::Point{x, y};
            int hits = 0;
            for (auto* button : {&left, &right, &up, &down}) {
                const auto local = point - button->getPosition();
                if (button->getBounds().contains(point) && button->hitTest(local.x, local.y))
                    ++hits;
            }
            REQUIRE(hits == 1);
        }
    }
}

TEST_CASE("Follow uses the Loop colours and has no red record dot")
{
    RowsPage rig;
    auto& follow = find(rig.page, "Follow");
    CHECK(pointsIn(follow, look::colour::ribbitRed) == 0);
    CHECK(edgeOf(follow) == look::colour::outline);

    rig.clickButton("Follow");
    CHECK(rig.workspace.isRecordOn());
    CHECK(follow.getToggleState());
    follow.setState(juce::Button::buttonNormal);
    CHECK(pointsIn(follow, look::colour::ribbitRed) == 0);
    CHECK(pointsIn(follow, look::colour::active) > follow.getWidth() * follow.getHeight() / 2);

    rig.workspace.togglePlay();
    CHECK(rig.workspace.isRecording());
    rig.workspace.togglePlay();
    CHECK(follow.getToggleState()); // For the next try.
    rig.clickButton("Follow");
    CHECK_FALSE(rig.workspace.isRecordOn());
    CHECK_FALSE(follow.getToggleState());
}

TEST_CASE("Follow toggles live recording without changing Write or Loop")
{
    RowsPage rig;
    rig.workspace.setWriting(false);
    rig.clickButton("Follow");
    CHECK(rig.workspace.isRecordOn());
    CHECK_FALSE(rig.workspace.isWriting());
    rig.clickButton("Loop");
    CHECK(rig.workspace.isLooping());
    CHECK(rig.workspace.isRecordOn());
    rig.workspace.setWriting(true);
    rig.clickButton("Follow");
    CHECK_FALSE(rig.workspace.isRecordOn());
    CHECK(rig.workspace.isWriting());
    CHECK(rig.workspace.isLooping());
}

TEST_CASE("the playback volume readout follows the fader")
{
    RowsPage rig;
    auto& slider = find<juce::Slider>(rig.page, "Playback Volume");
    for (const int value : {43, 0, 100}) {
        slider.setValue(value, juce::sendNotificationSync);
        CHECK(find<juce::Label>(rig.page, "Playback volume value").getText() == juce::String(value) + "%");
    }
}

TEST_CASE("shared edits keep their order when the target changes between grids")
{
    const DoubleClickTime distinctClicks{0};
    for (const auto size : sizes) {
        RowsPage rig;
        rig.setPageSize(size);
        auto& strip = find<juce::Component>(rig.page, "Song");
        juce::Component* viewport = nullptr;
        for (auto* child : strip.getChildren())
            if (dynamic_cast<juce::Viewport*>(child))
                viewport = child;
        REQUIRE(viewport != nullptr);
        CHECK(viewport->getWidth() >= 16 * look::size::slotWidth + 8);
        CHECK(viewport->getWidth() <= 16 * look::size::slotWidth + 12);
        const auto& target = find<juce::Component>(rig.page, "Edit target");
        CHECK(target.getDescription() == "Notes");
        rig.clickButton("Edit");
        rig.clickButton("Copy");
        const auto row = rig.placeOfButton("Automation");
        const auto checkRow = [&](const char* name) {
            auto& button = find(rig.page, name);
            CHECK(button.isShowing());
            const auto place = rig.placeOf(button);
            CHECK(place.getCentreY() == doctest::Approx(row.getCentreY()));
            CAPTURE(juce::String{name});
            CHECK(rig.page.getComponentAt(place.getCentre()) == &button);
        };
        for (const auto* name : {"Edit", "Cut", "Delete notes", "Copy", "Paste"})
            checkRow(name);
        rig.clickButton("Edit");
        const auto before = rig.workspace.selection();
        rig.clickAt(strip, {42.0f, 22.0f});
        for (const auto* name : {"New", "Clone", "Repeat", "Edit", "Delete"})
            checkRow(name);
        for (const auto* name : {"Copy pattern notes", "Paste group as clones", "Paste group as repeats"})
            CHECK_FALSE(find(rig.page, name).isShowing());
        CHECK(target.getDescription() == "Patterns");
        CHECK_FALSE(find(rig.page, "Velocity").isShowing());
        CHECK_FALSE(find(rig.page, "Clone notes").isShowing());
        CHECK(rig.workspace.selection() == before);
        CHECK(isInOrder({rig.placeOfButton("New"), rig.placeOfButton("Clone"), rig.placeOfButton("Repeat"),
                         rig.placeOfButton("Edit"), rig.placeOfButton("Delete")}));
        rig.clickAt(strip, {42.0f, 68.0f});
        rig.clickButton("Delete");
        REQUIRE_FALSE(rig.workspace.shownColumn().at(2));
        rig.clickButton("New");
        CHECK(rig.workspace.shownColumn().at(2).has_value());
        rig.clickSlot({2, 3});
        CHECK(target.getDescription() == "Notes");
        CHECK_FALSE(find(rig.page, "New").isShowing());
        CHECK_FALSE(find(rig.page, "Copy").isShowing());
        rig.clickButton("Edit");
        checkRow("Paste");
        rig.clickButton("Automation");
        CHECK_FALSE(find(rig.page, "Clone notes").isShowing());
        CHECK(target.getDescription() == "Automation");
        CHECK(find(rig.page, "Write automation controls").isShowing());
    }
}

TEST_CASE("Tab reaches pattern edits and Return adds a column without touching the mouse")
{
    RowsPage rig;
    rig.grid.grabKeyboardFocus();
    auto& add = find(rig.page, "New");
    for (int i = 0; i < 300 && !add.hasKeyboardFocus(false); ++i)
        rig.type(juce::KeyPress::tabKey);
    REQUIRE(add.hasKeyboardFocus(false));
    CHECK(find<juce::Component>(rig.page, "Edit target").getDescription() == "Patterns");
    const auto columns = rig.app.editor.song().order.size();
    rig.type(juce::KeyPress::returnKey);
    CHECK(rig.app.editor.song().order.size() == columns + 1);
}

TEST_CASE("both grids scroll and edit above Mixer faders")
{
    for (const auto size : sizes) {
        RowsPage rig;
        rig.workspace.setWriting(false);
        rig.setPageSize(size);
        rig.clickButton("Mixer");
        REQUIRE_FALSE(rig.workspace.isGridCovered());
        for (const auto side : {PatternSide::notes, PatternSide::automation}) {
            REQUIRE(rig.workspace.side() == side);
            REQUIRE(find(rig.page, "Mixer").getToggleState());
            rig.clickButton("Track 4 mute");
            CHECK(rig.app.editor.song().tracks[3].mute);
            rig.clickButton("Track 4 mute");
            rig.clickButton("Track 5 solo");
            CHECK(rig.app.editor.song().tracks[4].solo);
            rig.clickButton("Track 5 solo");
            const SlotPosition last{15, 7};
            if (side == PatternSide::notes)
                rig.put(last.track, last.step, noteWith(64));
            else
                rig.workspace.putAutomationNote(last);
            rig.workspace.tapSlot(rig.start);
            rig.window.turnWheelAt(rig.grid, rig.centreOf({2, 2}), {.deltaY = -10.0f}, rig.time += 1000);
            rig.clickSlot(last);
            REQUIRE(rig.workspace.cursor() == last);
            rig.clickButton("Delete notes");
            CHECK(std::holds_alternative<Empty>(rig.workspace.shownSlot(last)));
            CHECK_FALSE(rig.workspace.shownAutomation().contains(last));
            rig.clickButton("Mixer");
            CHECK(rig.workspace.side() == side);
            CHECK(rig.workspace.cursor() == last);
            rig.clickSlot(rig.start);
            REQUIRE(rig.workspace.cursor() == rig.start);
            rig.clickButton("Mixer");
            rig.clickButton("Automation");
        }
    }
}

TEST_CASE("Automation and Mixer toggle independently of the last playing surface")
{
    RowsPage rig;
    const auto lit = [&rig](const char* name) { return find(rig.page, name).getToggleState(); };
    CHECK_FALSE(lit("Automation"));
    CHECK_FALSE(lit("Mixer"));
    rig.app.toggles.set(Toggle::twoRowKeyboard, true);
    rig.pressWithReturn("FX Shelf");
    REQUIRE(lit("FX Shelf"));
    CHECK_FALSE(rig.workspace.isGridCovered());
    rig.clickButton("Automation");
    CHECK(lit("Automation"));
    CHECK(lit("FX Shelf"));
    rig.clickButton("FX Shelf");
    CHECK_FALSE(rig.isPanelOpen());
    CHECK(rig.app.toggles.isOn(Toggle::twoRowKeyboard));
    rig.pressWithReturn("Instrument Edit");
    CHECK(lit("Instrument Edit"));
    rig.clickButton("Instrument Edit");
    CHECK_FALSE(rig.isPanelOpen());
    CHECK(rig.app.toggles.isOn(Toggle::twoRowKeyboard));
    rig.clickButton("Mixer");
    CHECK(lit("Automation"));
    CHECK(lit("Mixer"));
    CHECK_FALSE(lit("FX Shelf"));
    CHECK(rig.app.toggles.isOn(Toggle::twoRowKeyboard));
    CHECK_FALSE(rig.workspace.isGridCovered());
    rig.clickButton("FX Shelf");
    CHECK(lit("FX Shelf"));
    CHECK_FALSE(rig.workspace.isGridCovered());
    rig.clickButton("Automation");
    CHECK(lit("Mixer"));
    CHECK_FALSE(lit("Automation"));
    rig.clickButton("Automation");
    rig.clickButton("Mixer");
    CHECK(rig.workspace.side() == PatternSide::automation);
    CHECK(lit("Automation"));
    CHECK_FALSE(lit("Mixer"));
    CHECK(lit("FX Shelf"));
    CHECK(rig.workspace.cursor().track == rig.start.track);
}

TEST_CASE("the rack alone leaves the footer and track sends available")
{
    for (const auto size : sizes) {
        RowsPage rig;
        rig.setPageSize(size);
        rig.clickButton("Edit");
        rig.clickButton("Copy");
        rig.clickButton("Mixer");
        rig.clickButton("RACK");
        rig.clickButton("Mixer");
        REQUIRE_FALSE(rig.workspace.isGridCovered());
        REQUIRE(rig.isPanelOpen());
        auto& send = find<juce::Slider>(rig.page, "Track 3 send to FX 8");
        CHECK(send.isShowing());
        CHECK(rig.placeOf(send).getBottom() <= rig.placeOf(rig.grid).getY());
        CHECK_FALSE(find(rig.page, "Track 4 mute").isShowing());
        rig.clickSlot({4, 9});
        rig.clickButton("Delete notes");
        CHECK(std::holds_alternative<Empty>(rig.workspace.shownSlot({4, 9})));
        rig.clickButton("RACK");
        CHECK_FALSE(rig.isPanelOpen());
    }
}

TEST_CASE("RACK and Mixer leave the selected grid editable in either free half")
{
    for (const auto size : sizes) {
        for (const bool rackFirst : {false, true}) {
            CAPTURE(size.x);
            CAPTURE(rackFirst);
            RowsPage rig;
            rig.setPageSize(size);
            const SlotPosition last{15, 7};
            rig.put(last.track, last.step, noteWith(64));
            rig.workspace.showSide(PatternSide::automation);
            rig.workspace.putAutomationNote(last);
            rig.workspace.tapSlot(rig.start);
            if (rackFirst)
                rig.clickButton("Automation");
            rig.app.toggles.set(Toggle::twoRowKeyboard, true);
            const auto selection = rig.workspace.selection();
            const auto full = rig.placeOf(rig.grid);
            const auto lit = [&](const char* name) { return find(rig.page, name).getToggleState(); };
            const auto* first = rackFirst ? "RACK" : "Mixer";
            const auto* second = rackFirst ? "Mixer" : "RACK";
            rig.clickButton(first);
            REQUIRE_FALSE(rig.workspace.isGridCovered());
            REQUIRE_FALSE(lit(second));
            const auto half = rig.placeOf(rig.grid);
            rig.window.turnWheelAt(rig.grid, rig.centreOf({2, 2}), {.deltaY = -10.0f}, rig.time += 1000);
            deliverMessages();
            const auto offset = half.getY() - rig.placeOf(rig.grid).getY();
            REQUIRE(offset > 0);
            rig.clickButton(second);
            REQUIRE(rig.workspace.isGridCovered());
            for (int tap = 0; tap < 3; ++tap) {
                const bool toAutomation = rig.workspace.side() == PatternSide::notes;
                rig.clickButton("Automation");
                CHECK(lit("Automation") == toAutomation);
                CHECK((rig.workspace.side() == PatternSide::automation) == toAutomation);
                CHECK(lit("Mixer"));
                CHECK(lit("RACK"));
                CHECK(rig.app.toggles.isOn(Toggle::twoRowKeyboard));
                CHECK(rig.workspace.isGridCovered());
            }
            rig.clickButton(second);
            REQUIRE_FALSE(rig.workspace.isGridCovered());
            CHECK(rig.placeOf(rig.grid).getY() == doctest::Approx(half.getY() - offset));
            CHECK(rig.workspace.selection() == selection);
            CHECK(rig.workspace.cursor() == rig.start);
            CHECK(lit(first));
            CHECK_FALSE(lit(second));
            CHECK(rig.app.toggles.isOn(Toggle::twoRowKeyboard));
            rig.clickSlot(last);
            REQUIRE(rig.workspace.cursor() == last);
            rig.clickButton("Delete notes");
            CHECK(std::holds_alternative<Empty>(rig.workspace.shownSlot(last)) == !rackFirst);
            CHECK(rig.workspace.shownAutomation().contains(last) == !rackFirst);
            rig.clickButton(first);
            CHECK(rig.placeOf(rig.grid) == full);
            CHECK(rig.workspace.cursor() == last);
            CHECK(rig.app.toggles.isOn(Toggle::twoRowKeyboard));
        }
    }
}

TEST_CASE("Mixer returns to the grid under RACK and the delay before switching sides")
{
    for (const auto size : sizes) {
        for (const auto side : {PatternSide::notes, PatternSide::automation}) {
            CAPTURE(size.x);
            CAPTURE(side);
            RowsPage rig;
            rig.setPageSize(size);
            if (side == PatternSide::notes)
                rig.clickButton("Write notes");
            rig.workspace.setDragAction(DragAction::copy);
            rig.workspace.showSide(side);
            rig.clickButton("Mixer");
            rig.clickButton("FX Shelf");
            CHECK(find(rig.page, "RACK").getButtonText() == "RACK");
            CHECK(find(rig.page, "FX 1-8 rack").getButtonText() == "SENDS");
            const auto writing = rig.workspace.isWriting();
            const auto checkGrid = [&] {
                CHECK_FALSE(rig.workspace.isGridCovered());
                CHECK(rig.workspace.side() == side);
                CHECK(rig.workspace.cursor() == rig.start);
                CHECK(rig.workspace.isWriting() == writing);
                CHECK(rig.workspace.dragAction() == DragAction::copy);
                CHECK(find(rig.page, "Mixer").getToggleState());
                CHECK(find(rig.page, "FX Shelf").getToggleState());
            };
            rig.clickButton("RACK");
            REQUIRE(rig.workspace.isGridCovered());
            rig.clickButton("RACK");
            checkGrid();
            rig.clickButton("Edit FX 1");
            REQUIRE(rig.workspace.isGridCovered());
            rig.clickButton("RACK");
            rig.clickButton("RACK");
            CHECK_FALSE(find(rig.page, "Back to all effects").isShowing());
            checkGrid();
            rig.clickButton("RACK");
            rig.clickButton("Edit FX 1");
            rig.clickButton("Edit FX 1");
            REQUIRE(find(rig.page, "RACK").getToggleState());
            rig.clickButton("RACK");
            checkGrid();
            rig.clickButton("Edit FX 1");
            rig.clickButton("Automation");
            checkGrid();
            rig.clickButton("Automation");
            CHECK(rig.workspace.side() != side);
        }
    }
}

namespace {
void checkRadarReturn(juce::Point<int> size, PatternSide side, bool mixerOn, bool rackOn)
{
    CAPTURE(size.x);
    CAPTURE(side);
    CAPTURE(mixerOn);
    CAPTURE(rackOn);
    RowsPage rig;
    rig.setPageSize(size);
    REQUIRE(rig.workspace.change(setEffect(0, Compressor{})));
    rig.workspace.showSide(side);
    rig.workspace.select({1, 4, 2, 4});
    const auto selection = rig.workspace.selection();
    const auto cursor = rig.workspace.cursor();
    const auto writing = rig.workspace.isWriting();
    const auto full = rig.placeOf(rig.grid);
    rig.clickButton("FX Shelf");
    if (mixerOn)
        rig.clickButton("Mixer");
    const auto scroll = [&] {
        const auto before = rig.placeOf(rig.grid);
        rig.window.turnWheelAt(rig.grid, rig.centreOf({2, 2}), {.deltaY = -10.0f}, rig.time += 1000);
        deliverMessages();
        const auto after = rig.placeOf(rig.grid);
        REQUIRE(after.getY() < before.getY());
        return after;
    };
    const auto expected = mixerOn ? scroll() : full;
    if (rackOn)
        rig.clickButton("RACK");
    const auto check = [&](bool active, bool radar) {
        CHECK(find(rig.page, "RACK").getToggleState() == active);
        CHECK(find<juce::Component>(rig.page, "Track 1 send to FX 2").isShowing() == (active && !radar));
        CHECK(find(rig.page, "Glass of FX 1").getToggleState() == radar);
        CHECK(find(rig.page, "Mixer").getToggleState() == mixerOn);
        CHECK(find(rig.page, "FX Shelf").getToggleState());
        CHECK(rig.workspace.isGridCovered() == (mixerOn && (active || radar)));
    };
    rig.clickButton("Glass of FX 1");
    check(rackOn, true);
    rig.clickButton("Glass of FX 1");
    check(rackOn, false);
    rig.clickButton("Glass of FX 1");
    const auto scrolled = mixerOn ? expected : scroll();
    rig.clickButton("RACK");
    check(true, false);
    CHECK(rig.placeOf(rig.grid) == scrolled);
    rig.clickButton("RACK");
    check(false, false);
    CHECK(rig.placeOf(rig.grid) == expected);
    CHECK(rig.workspace.side() == side);
    CHECK(rig.workspace.selection() == selection);
    CHECK(rig.workspace.cursor() == cursor);
    CHECK(rig.workspace.isWriting() == writing);
}
} // namespace

TEST_CASE("Shark Bite covers RACK and a second RACK press restores the selected grid")
{
    for (const auto size : sizes)
        for (const auto side : {PatternSide::notes, PatternSide::automation})
            for (const bool mixerOn : {true, false})
                for (const bool rackOn : {true, false})
                    checkRadarReturn(size, side, mixerOn, rackOn);
}

TEST_CASE("Automation switches hidden grids beneath visible RACK but reveals the grid beneath radar")
{
    RowsPage rig;
    REQUIRE(rig.workspace.change(setEffect(0, Compressor{})));
    rig.clickButton("Mixer");
    rig.clickButton("FX Shelf");
    rig.clickButton("RACK");
    rig.clickButton("Automation");
    REQUIRE(rig.workspace.side() == PatternSide::automation);
    REQUIRE(rig.workspace.isGridCovered());
    rig.clickButton("Glass of FX 1");
    REQUIRE(find(rig.page, "RACK").getToggleState());
    rig.clickButton("Automation");
    CHECK_FALSE(rig.workspace.isGridCovered());
    CHECK(rig.workspace.side() == PatternSide::automation);
    CHECK(find(rig.page, "Mixer").getToggleState());
    CHECK(find(rig.page, "FX Shelf").getToggleState());
}

TEST_CASE("bringing an earlier pedal forward keeps RACK under the pedal stack")
{
    RowsPage rig;
    REQUIRE(rig.workspace.change(setEffect(1, Compressor{})));
    rig.clickButton("Mixer");
    rig.clickButton("FX Shelf");
    rig.clickButton("RACK");
    rig.clickButton("Edit FX 1");
    rig.clickButton("Glass of FX 2");
    rig.clickButton("Edit FX 1");
    rig.clickButton("Edit FX 1");
    REQUIRE(find(rig.page, "Glass of FX 2").getToggleState());
    CHECK(find(rig.page, "RACK").getToggleState());
    rig.clickButton("Glass of FX 2");
    CHECK(find(rig.page, "RACK").getToggleState());
    rig.clickButton("RACK");
    CHECK_FALSE(rig.workspace.isGridCovered());
}

TEST_CASE("Escape closes Mixer without popping the delay behind Automation")
{
    RowsPage rig;
    rig.clickButton("Automation");
    rig.clickButton("Mixer");
    rig.clickButton("FX Shelf");
    rig.clickButton("Edit FX 1");
    rig.clickButton("Automation");
    REQUIRE(rig.workspace.side() == PatternSide::automation);
    REQUIRE_FALSE(rig.workspace.isGridCovered());
    rig.type(juce::KeyPress::escapeKey);
    CHECK_FALSE(rig.isPanelOpen());
    rig.clickButton("FX Shelf");
    CHECK(find(rig.page, "Edit FX 1").getToggleState());
}

TEST_CASE("the open delay stays at the same shelf position through an automation edit and back to notes")
{
    RowsPage rig;
    REQUIRE(rig.workspace.change(setEffect(1, Eq{})));
    REQUIRE(rig.workspace.change(setEffect(2, Reverb{})));
    rig.clickButton("Mixer");
    rig.clickButton("FX Shelf");
    rig.clickButton("Edit FX 1");
    auto* shelf = rig.all<mixer::EffectShelf>().front();
    shelf->slideTo(48);
    const auto checkPedal = [&] {
        REQUIRE(find(rig.page, "FX Shelf").getToggleState());
        REQUIRE(rig.all<mixer::EffectShelf>().size() == 1);
        CHECK(rig.all<mixer::EffectShelf>().front()->position() == 48);
        CHECK(find(rig.page, "Edit FX 1").getToggleState());
    };
    checkPedal();
    rig.clickButton("Automation");
    CHECK(rig.workspace.side() == PatternSide::notes);
    rig.clickButton("RACK");
    rig.clickButton("RACK");
    checkPedal();
    rig.clickButton("Automation");
    checkPedal();
    REQUIRE(find(rig.page, "Mixer").getToggleState());
    rig.clickButton("Mixer");
    checkPedal();
    rig.clickButton("Mixer");
    checkPedal();
    rig.workspace.putAutomationNote(rig.start);
    rig.clickButton("FX 1 Delay Ping-pong");
    REQUIRE(rig.workspace.shownAutomation().at(rig.start).changes.contains("effect.1.delay.ping_pong"));
    checkPedal();
    rig.clickButton("Automation");
    CHECK(rig.workspace.side() == PatternSide::notes);
    CHECK(rig.workspace.cursor() == rig.start);
    checkPedal();
}

TEST_CASE("Piano restores Keytar or Pads after Instrument Edit and selects piano keys during play")
{
    for (const auto size : sizes) {
        RowsPage rig;
        rig.setPageSize(size);
        const auto lit = [&](const char* name) { return find(rig.page, name).getToggleState(); };
        const auto writing = rig.workspace.isWriting();
        for (const bool mixerOpen : {false, true}) {
            if (mixerOpen)
                rig.clickButton("Mixer");
            for (const auto* surface : {"Keytar", "Pads"}) {
                CAPTURE(size.x);
                CAPTURE(mixerOpen);
                CAPTURE(juce::String(surface).toStdString());
                REQUIRE(lit("Piano"));
                rig.clickButton(surface);
                CHECK_FALSE(lit("Piano"));
                rig.clickButton("Instrument Edit");
                REQUIRE(lit("Instrument Edit"));
                CHECK(isInReach(find(rig.page, "Close")));
                rig.pressWithReturn("Piano");
                REQUIRE_FALSE(lit("Instrument Edit"));
                CHECK(lit(surface));
                CHECK_FALSE(lit("Piano"));
                rig.clickButton("Piano");
                CHECK_FALSE(lit(surface));
                REQUIRE(lit("Piano"));
                rig.clickButton("FX Shelf");
                REQUIRE(lit("FX Shelf"));
                CHECK_FALSE(lit("Piano"));
                rig.clickButton("Piano");
                CHECK_FALSE(lit("FX Shelf"));
                CHECK(lit("Piano"));
                auto& keys = find<juce::Component>(rig.page, "Piano keys");
                CHECK(rig.page.getComponentAt(rig.placeOf(keys).getCentre()) == &keys);
                CHECK(lit("Mixer") == mixerOpen);
                CHECK(rig.workspace.cursor() == rig.start);
                CHECK(rig.workspace.isWriting() == writing);
            }
        }
    }
}

TEST_CASE("the FX Shelf frog shows the logo tongue and red edge only while selected")
{
    const juce::Colour tongue{0xffff4b7d}, edge{0xffff607d};
    for (const auto size : sizes) {
        CAPTURE(size.x);
        RowsPage rig;
        rig.setPageSize(size);
        auto& frog = find(rig.page, "FX Shelf");
        CHECK(pointsIn(frog, tongue) == 0);
        rig.clickButton("FX Shelf");
        CHECK(pointsIn(frog, tongue) == 16 * 6);
        CHECK(edgeOf(frog) == edge);
        rig.clickButton("FX Shelf");
        CHECK(pointsIn(frog, tongue) == 0);
    }
}

TEST_CASE("Instrument Edit and FX Shelf light only for the visible panel with or without Mixer")
{
    for (const auto size : sizes) {
        RowsPage rig;
        rig.setPageSize(size);
        const auto& target = find<juce::Component>(rig.page, "Edit target");
        const auto writing = rig.workspace.isWriting();
        const auto lit = [&](const char* name) { return find(rig.page, name).getToggleState(); };
        for (const bool mixerOpen : {true, false}) {
            rig.clickButton("Mixer");
            for (const juce::String panel : {"Instrument Edit", "FX Shelf", "Instrument Edit", "FX Shelf"}) {
                CAPTURE(size.x);
                CAPTURE(mixerOpen);
                CAPTURE(panel.toStdString());
                rig.clickButton(panel);
                CHECK(lit("Instrument Edit") == (panel == "Instrument Edit"));
                CHECK(lit("FX Shelf") == (panel == "FX Shelf"));
                rig.clickButton(panel);
                auto& keys = find<juce::Component>(rig.page, "Piano keys");
                CHECK(rig.page.getComponentAt(rig.placeOf(keys).getCentre()) == &keys);
                CHECK_FALSE(lit("Instrument Edit"));
                CHECK_FALSE(lit("FX Shelf"));
                CHECK(lit("Mixer") == mixerOpen);
                CHECK(rig.workspace.isWriting() == writing);
                CHECK(target.getDescription() == "Notes");
            }
        }
    }
}

TEST_CASE("Tab stays on the Mixer board beside Instrument Edit")
{
    RowsPage rig;
    rig.clickButton("Mixer");
    auto* mixer = rig.all<LargePanel>().front();
    rig.clickButton("Instrument Edit");
    REQUIRE(rig.all<LargePanel>().size() == 2);
    auto& fader = find<juce::Slider>(rig.page, "Track 1 volume");
    fader.grabKeyboardFocus();
    REQUIRE(fader.hasKeyboardFocus(false));
    rig.type(juce::KeyPress::tabKey);
    CHECK_FALSE(fader.hasKeyboardFocus(false));
    CHECK(mixer->hasKeyboardFocus(true));
}

TEST_CASE("Mixer keeps the instrument editor until a rack opens its shelf")
{
    RowsPage rig;
    rig.clickButton("Instrument Edit");
    juce::Component::SafePointer<LargePanel> editor = rig.all<LargePanel>().front();
    rig.clickButton("Mixer");
    REQUIRE(editor != nullptr);
    CHECK(editor->isShowing());
    CHECK_FALSE(rig.workspace.isGridCovered());
    rig.clickButton("Automation");
    REQUIRE(editor != nullptr);
    CHECK(editor->isShowing());
    rig.clickButton("Show Master rack");
    REQUIRE(find(rig.page, "FX Shelf").getToggleState());
    CHECK(rig.all<mixer::EffectShelf>().front()->rack() == Rack::master);
    rig.clickButton("Mixer");
    rig.clickButton("FX Shelf");
    rig.clickButton("FX Shelf");
    CHECK(rig.all<mixer::EffectShelf>().front()->rack() == Rack::master);
}

TEST_CASE("closing the last display without Mixer gives the grid its full height")
{
    RowsPage rig;
    const auto full = rig.placeOf(rig.grid);
    rig.clickButton("FX Shelf");
    rig.clickButton("Edit FX 1");
    REQUIRE_FALSE(rig.workspace.isGridCovered());
    SUBCASE("Edit") { rig.clickButton("Edit FX 1"); }
    SUBCASE("removing the pedal") { rig.clickButton("Remove FX 1"); }
    SUBCASE("Escape with the playing footer") {
        rig.clickButton("FX Shelf");
        rig.type(juce::KeyPress::escapeKey);
        CHECK_FALSE(rig.isPanelOpen());
    }
    CHECK_FALSE(find(rig.page, "Mixer").getToggleState());
    CHECK(rig.placeOf(rig.grid) == full);
}

TEST_CASE("the radar and Mixer leave either grid editable in the free half")
{
    for (const auto size : sizes) {
        for (const auto side : {PatternSide::notes, PatternSide::automation}) {
            CAPTURE(size.x);
            CAPTURE(side);
            RowsPage rig;
            rig.setPageSize(size);
            REQUIRE(rig.workspace.change(setEffect(0, Compressor{})));
            rig.workspace.showSide(side);
            const SlotPosition last{15, 7};
            if (side == PatternSide::notes)
                rig.put(last.track, last.step, noteWith(64));
            else
                rig.workspace.putAutomationNote(last);
            rig.workspace.tapSlot(rig.start);
            const auto full = rig.placeOf(rig.grid);
            rig.clickButton("FX Shelf");
            rig.clickButton("Glass of FX 1");
            REQUIRE_FALSE(rig.workspace.isGridCovered());
            REQUIRE_FALSE(find(rig.page, "Mixer").getToggleState());
            const auto half = rig.placeOf(rig.grid);
            CHECK(half.getHeight() == full.getHeight());
            const auto eighth = rig.page.getLocalArea(&rig.grid, rig.grid.slotPlaces().slot({7, 0}));
            CHECK(eighth.getBottom() == doctest::Approx(full.getBottom()));
            rig.clickButton("Automation");
            CHECK(rig.workspace.side() != side);
            rig.clickButton("Automation");
            CHECK(rig.workspace.side() == side);
            const auto selection = rig.workspace.selection();
            rig.window.turnWheelAt(rig.grid, rig.centreOf({2, 2}), {.deltaY = -10.0f}, rig.time += 1000);
            deliverMessages();
            const auto scrolled = rig.placeOf(rig.grid);
            REQUIRE(scrolled.getY() < half.getY());
            rig.clickButton("Mixer");
            REQUIRE(rig.workspace.isGridCovered());
            rig.clickButton("FX Shelf");
            rig.clickButton("Mixer");
            REQUIRE_FALSE(rig.workspace.isGridCovered());
            CHECK(rig.placeOf(rig.grid) == scrolled);
            CHECK(rig.workspace.selection() == selection);
            CHECK(rig.workspace.cursor() == rig.start);
            rig.clickSlot(last);
            REQUIRE(rig.workspace.cursor() == last);
            rig.clickButton("Delete notes");
            CHECK(std::holds_alternative<Empty>(rig.workspace.shownSlot(last)));
            CHECK_FALSE(rig.workspace.shownAutomation().contains(last));
            rig.clickButton("FX Shelf");
            rig.clickButton("Mixer");
            REQUIRE(rig.workspace.isGridCovered());
            rig.clickButton("Glass of FX 1");
            REQUIRE_FALSE(rig.workspace.isGridCovered());
            CHECK(rig.workspace.side() == side);
            CHECK(rig.workspace.cursor() == last);
            CHECK(rig.placeOf(rig.grid).getY() - full.getY() == doctest::Approx(scrolled.getY() - half.getY()));
            rig.clickSlot({14, 5});
            CHECK(rig.workspace.cursor() == SlotPosition{14, 5});
            const auto above = rig.placeOf(rig.grid);
            rig.clickButton("Glass of FX 1");
            REQUIRE(rig.workspace.isGridCovered());
            rig.clickButton("Automation");
            CHECK_FALSE(rig.workspace.isGridCovered());
            CHECK(rig.workspace.side() == side);
            CHECK(rig.placeOf(rig.grid) == above);
            rig.clickButton("Automation");
            CHECK(rig.workspace.side() != side);
            rig.clickButton("Mixer");
            CHECK(rig.placeOf(rig.grid) == full);
        }
    }
}

TEST_CASE("a row label takes the target from Patterns and selects the track without a Track button")
{
    for (const auto size : sizes) {
        CAPTURE(size.x);
        RowsPage rig;
        rig.setPageSize(size);
        auto& cut = find(rig.page, "Cut");
        rig.clickButton("Edit");
        CHECK(cut.getX() > find(rig.page, "Edit").getRight());
        for (const auto* button : rig.all<juce::Button>())
            CHECK(button->getTitle() != "Select track");
        for (const auto* label : rig.all<juce::Label>())
            CHECK(label->getTitle() != "Edit target");

        rig.clickAt(find<juce::Component>(rig.page, "Song"), {42.0f, 22.0f});
        REQUIRE(find(rig.page, "New").isShowing());
        REQUIRE_FALSE(find(rig.page, "Select all").isShowing());
        rig.clickAt(rig.grid, rig.grid.slotPlaces().trackLabel(4).getCentre());
        CHECK(rig.workspace.selection() == SlotRect::wholeTrack(4));
        CHECK(cut.isShowing());
        CHECK_FALSE(find(rig.page, "New").isShowing());
        rig.clickButton("Select all");
        CHECK(rig.workspace.selection() == SlotRect::wholeGrid());
        rig.clickButton("Dragging moves notes and patterns");
        CHECK(rig.workspace.dragAction() == DragAction::copy);
        CHECK(rig.app.editor.song() == rig.song);
    }
}

TEST_CASE("a click on an empty or filled cell keeps the edit bar on the clicked grid")
{
    for (const auto size : sizes) {
        RowsPage rig;
        rig.setPageSize(size);
        auto& strip = find<juce::Component>(rig.page, "Song");
        const auto& target = find<juce::Component>(rig.page, "Edit target");
        rig.clickAt(strip, {42.0f, 68.0f});
        rig.clickButton("Delete");
        REQUIRE_FALSE(rig.workspace.shownColumn().at(2));
        rig.clickSlot({1, 3});
        const auto before = rig.app.editor.snapshot();

        rig.clickAt(strip, {42.0f, 68.0f});
        CHECK(target.getDescription() == "Patterns");
        CHECK(rig.workspace.selectedSlot() == OrderSlot{0, 2});
        CHECK(rig.workspace.cursor() == SlotPosition{1, 3});
        CHECK(rig.app.editor.snapshot() == before);

        rig.clickSlot({8, 7});
        CHECK(target.getDescription() == "Notes");
        CHECK(rig.workspace.selection() == SlotRect::single({8, 7}));
        CHECK(rig.app.editor.snapshot() == before);

        rig.clickAt(strip, {42.0f, 22.0f});
        CHECK(target.getDescription() == "Patterns");
        CHECK(rig.workspace.selectedSlot() == OrderSlot{0, 0});
        CHECK(rig.workspace.cursor() == SlotPosition{8, 7});
        CHECK(rig.app.editor.snapshot() == before);

        rig.clickSlot({4, 9});
        CHECK(target.getDescription() == "Notes");
        CHECK(rig.workspace.selection() == SlotRect::single({4, 9}));
        CHECK(rig.noteAt(4, 9) != nullptr);
        CHECK(rig.app.editor.snapshot() == before);
    }
}

TEST_CASE("Copy follows the selection and Paste follows the clipboard independently")
{
    for (const auto size : sizes) {
        CAPTURE(size.x);
        RowsPage rig;
        rig.setPageSize(size);
        rig.clickButton("Edit");
        const auto check = [&](bool copy, bool paste) {
            CHECK(find(rig.page, "Copy").isEnabled() == copy);
            CHECK(find(rig.page, "Paste").isEnabled() == paste);
            CHECK(find(rig.page, "Wrap").isEnabled() == paste);
            auto* bar = find(rig.page, "Cut").getParentComponent();
            const auto order = juce::KeyboardFocusTraverser{}.getAllComponents(bar);
            const auto copyAt = std::ranges::find(order, &find(rig.page, "Copy"));
            const auto pasteAt = std::ranges::find(order, &find(rig.page, "Paste"));
            CHECK((copyAt != order.end()) == copy);
            CHECK((pasteAt != order.end()) == paste);
            if (copy && paste)
                CHECK(copyAt < pasteAt);
        };

        rig.clickSlot({2, 7});
        check(false, false);
        rig.clickSlot(rig.start);
        check(true, false);
        rig.clickButton("Copy");
        check(true, true);
        rig.clickSlot({2, 7});
        check(false, true);
        rig.clickButton("Paste");
        CHECK(rig.at(2, 7) == rig.at(rig.start.track, rig.start.step));
        rig.clickButton("Automation");
        check(false, false);
        rig.workspace.putAutomationNote(rig.workspace.cursor());
        rig.deliverChanges();
        rig.clickButton("Copy");
        CHECK(find(rig.page, "Paste").isShowing());
        CHECK_FALSE(find(rig.page, "Wrap").isShowing());
        rig.clickButton("Automation");
        check(false, true);
    }
}

TEST_CASE("Pattern Copy pastes into one row of the Note Grid")
{
    RowsPage rig;
    for (int step = 0; step < stepCount; ++step)
        rig.put(0, step, noteWith(40 + step));
    rig.put(3, 1, Stop{});
    rig.put(5, 2, Stop{});
    rig.put(8, 1, noteWith(90));
    rig.app.toggles.set(Toggle::pastedGapsErase, false);
    rig.clickAt(find<juce::Component>(rig.page, "Song"), {42.0f, 22.0f});
    REQUIRE(rig.workspace.selectedRow() == 0);
    rig.clickButton("Edit");
    auto& copy = find(rig.page, "Copy pattern notes");
    REQUIRE(copy.isShowing());
    REQUIRE(copy.isEnabled());
    REQUIRE(rig.page.getComponentAt(rig.placeOf(copy).getCentre()) == &copy);
    rig.clickButton("Copy pattern notes");
    REQUIRE(rig.workspace.canPaste());
    const auto before = rig.app.editor.snapshot();
    int start = 0;
    bool wrap = false;
    SUBCASE("top left replaces gaps too") {}
    SUBCASE("step nine clips") { start = 8; }
    SUBCASE("step nine wraps")
    {
        start = 8;
        wrap = true;
    }
    rig.clickSlot({4, start});
    if (wrap)
        rig.clickButton("Wrap");
    REQUIRE(find(rig.page, "Paste").isEnabled());
    rig.clickButton("Paste");
    for (int step = 0; step < stepCount; ++step) {
        if (step < start) {
            const Slot expected = wrap ? Slot{noteWith(64 + step)} : Slot{Empty{}};
            CHECK(rig.at(4, step) == expected);
        } else
            CHECK(rig.at(4, step) == Slot{noteWith(40 + step - start)});
    }
    CHECK(rig.at(5, 2) == (start == 0 ? Slot{Empty{}} : Slot{Stop{}}));
    CHECK(rig.at(7, start + 1) == Slot{Stop{}});
    CHECK(rig.at(8, 1) == Slot{noteWith(90)});
    CHECK(rig.at(0, 0) == Slot{noteWith(40)});
    rig.clickButton("Undo");
    CHECK(rig.app.editor.song() == *before);
}

TEST_CASE("Wrap beside Paste works in an empty row and Auto step always wraps")
{
    RowsPage rig;
    rig.clickAt(find<juce::Component>(rig.page, "Song"), {42.0f, 68.0f});
    rig.clickButton("Delete");
    REQUIRE_FALSE(rig.workspace.shownColumn().at(2));
    rig.clickSlot({0, 0});
    rig.put(0, 0, noteWith(55));
    rig.put(0, 1, Stop{});
    SUBCASE("notes")
    {
        rig.workspace.select({0, 0, 1, 2});
        rig.clickButton("Edit");
        rig.clickButton("Copy");
    }
    SUBCASE("a pattern")
    {
        rig.clickButton("Edit");
        rig.clickAt(find<juce::Component>(rig.page, "Song"), {42.0f, 22.0f});
        rig.clickButton("Copy pattern notes");
    }
    rig.clickSlot({8, 31});
    auto& wrap = find(rig.page, "Wrap");
    REQUIRE(wrap.isShowing());
    REQUIRE_FALSE(wrap.getToggleState());
    rig.clickButton("Wrap");
    rig.clickButton("Paste");
    CHECK(rig.at(8, 31) == Slot{noteWith(55)});
    CHECK(rig.at(8, 0) == Slot{Stop{}});
    rig.clickButton("Undo");
    CHECK_FALSE(rig.workspace.shownColumn().at(2));
    rig.clickButton("Wrap");
    REQUIRE_FALSE(wrap.getToggleState());
    rig.app.toggles.set(Toggle::moveCursorAfterNote, true);
    rig.workspace.tapSlot({8, 31});
    rig.workspace.enterNote(Pitch(60));
    CHECK(rig.workspace.cursor() == SlotPosition{8, 0});
}

TEST_CASE("browsing pattern rows keeps the note and instrument on track 11")
{
    for (const auto size : sizes) {
        RowsPage rig;
        rig.setPageSize(size);
        auto song = songWithFourPatterns();
        const auto patterns = song.order.front().patterns;
        song.order.clear();
        for (int column = 0; column < 18; ++column)
            song.order.push_back(Column::with(patternWithNumber(0)));
        song.order[16].patterns = patterns;
        REQUIRE(rig.workspace.openSong(song).ok());
        rig.workspace.goToSlot({16, 2});
        rig.deliverChanges();
        constexpr SlotPosition note{10, 7};
        rig.put(note.track, note.step, noteWith(60));
        REQUIRE(rig.workspace.change(switchTrackLockOn(makeNewSong().instruments.front())));
        rig.clickSlot(note);
        REQUIRE(rig.workspace.instrument() == InstrumentNumber{11});
        const auto before = rig.app.editor.song();
        const auto check = [&](int column, int row) {
            CHECK(rig.workspace.selectedSlot() == OrderSlot{column, row});
            CHECK(rig.workspace.cursor() == note);
            CHECK(rig.workspace.selection() == SlotRect::single(note));
            CHECK(rig.workspace.instrument() == InstrumentNumber{11});
            CHECK(rig.app.editor.song() == before);
        };

        auto& strip = find<juce::Component>(rig.page, "Song");
        const auto clickRow = [&](int row) {
            auto& number = find<juce::Component>(strip, "Column 17");
            const auto bounds = strip.getLocalArea(&number, number.getLocalBounds().toFloat());
            const auto y = bounds.getBottom() + (static_cast<float>(row) + 0.5f) * look::size::slotHeight;
            rig.clickAt(strip, {bounds.getCentreX(), y});
            check(16, row);
        };
        clickRow(2);
        clickRow(0);
        clickRow(1);
        clickRow(3);
        for (int row = 2; row >= 0; --row) {
            rig.clickButton("Step up");
            check(16, row);
        }
        rig.clickButton("Step forward");
        check(17, 0);
        CHECK(std::holds_alternative<Empty>(rig.workspace.shownSlot(note)));
        rig.clickButton("Step back");
        check(16, 0);
        CHECK(rig.noteAt(note.track, note.step));
        rig.clickSlot(note);
        rig.clickButton("Step down");
        CHECK(rig.workspace.cursor() == SlotPosition{11, 7});
        CHECK(rig.workspace.selectedSlot() == OrderSlot{16, 0});
        CHECK(rig.app.editor.song() == before);
    }
}

TEST_CASE("Switch grid focus keeps the left edge as the middle commands expand")
{
    for (const auto size : sizes) {
        RowsPage rig;
        rig.setPageSize(size);
        const auto initial = rig.placeOfButton("Switch grid focus");
        const auto check = [&] {
            const auto focus = rig.placeOfButton("Switch grid focus");
            const auto automation = rig.placeOfButton("Automation");
            CHECK(focus == initial);
            CHECK(focus.withX(automation.getX()) == automation);
            CHECK(focus.getRight() < rig.placeOfButton("Back to start").getX());
            const auto first = rig.placeOfButton("Back to start").getWidth();
            CHECK(std::abs(first - rig.placeOfButton("Glide").getWidth()) <= 1);
            return first;
        };
        const auto sparse = check();
        rig.workspace.select(SlotRect::spanning(RowsPage::start, {1, 5}));
        rig.workspace.copy();
        CHECK(check() == sparse);
        rig.clickButton("Automation");
        check();
        rig.clickButton("Switch grid focus");
        check();
    }
}

TEST_CASE("Switch grid focus leaves both selections in place and redirects the pad")
{
    for (const auto size : sizes) {
        RowsPage rig;
        rig.setPageSize(size);
        rig.openTwoColumns();
        const auto checkFocusIcon = [&](bool patterns) {
            auto& button = find(rig.page, "Switch grid focus");
            const auto green = look::colour::ribbitGreen, red = look::colour::ribbitRed;
            CHECK(pointsIn(button, patterns ? red : green) == 0);
            const auto image = pictureOf(button);
            const auto active = patterns ? green : red;
            auto& frame = *button.getParentComponent();
            const auto border = frame.createComponentSnapshot(frame.getLocalBounds());
            CHECK(border.getPixelAt(frame.getWidth() / 2, 1) == active);
            auto lower = image.getBounds();
            auto bottom = lower.removeFromRight(image.getWidth() / 2 - 3);
            const auto count = [&](juce::Rectangle<int> area, juce::Colour colour) {
                int pixels = 0;
                for (int y = area.getY(); y < area.getBottom(); ++y)
                    for (int x = area.getX(); x < area.getRight(); ++x)
                        pixels += image.getPixelAt(x, y) == colour ? 1 : 0;
                return pixels;
            };
            const auto upper = lower.removeFromTop(image.getHeight() / 2);
            const auto focused = patterns ? upper : lower;
            const auto inactive = patterns ? lower : upper;
            CHECK(count(focused, active) > 0);
            CHECK(count(focused, look::colour::text) == 0);
            CHECK(count(inactive, look::colour::text) > 0);
            CHECK(count(inactive, active) == 0);
            // The arrowhead adds more colour to the half it points to.
            const auto top = bottom.removeFromTop(image.getHeight() / 2);
            CHECK(count(patterns ? top : bottom, active) > count(patterns ? bottom : top, active));
        };
        rig.clickAt(find<juce::Component>(rig.page, "Song"), {42, 22});
        checkFocusIcon(true);
        rig.clickSlot({2, 4});
        checkFocusIcon(false);
        REQUIRE(rig.workspace.isWriting());
        const auto changeTarget = [&](bool keyboard, bool patterns) {
            const auto notes = rig.workspace.selection();
            const auto cursor = rig.workspace.cursor();
            const auto pattern = rig.workspace.selectedSlot();
            if (keyboard)
                rig.pressWithReturn("Switch grid focus");
            else
                rig.touchButton("Switch grid focus");
            checkFocusIcon(patterns);
            CHECK(rig.workspace.selection() == notes);
            CHECK(rig.workspace.cursor() == cursor);
            CHECK(rig.workspace.selectedSlot() == pattern);
            CHECK(rig.workspace.isWriting());
        };
        changeTarget(true, true);
        rig.clickButton("Step down");
        CHECK(rig.workspace.selectedRow() == 1);
        rig.clickButton("Step up");
        CHECK(rig.workspace.selectedRow() == 0);
        rig.clickButton("Step forward");
        REQUIRE(rig.workspace.selectedSlot());
        CHECK(rig.workspace.selectedSlot()->place == 1);
        changeTarget(false, false);
        rig.clickButton("Step down");
        CHECK(rig.workspace.cursor() == SlotPosition{3, 4});
        rig.clickButton("Step up");
        rig.clickButton("Step forward");
        CHECK(rig.workspace.cursor() == SlotPosition{2, 5});
        changeTarget(false, true);
        rig.clickButton("Step back");
        REQUIRE(rig.workspace.selectedSlot());
        CHECK(rig.workspace.selectedSlot()->place == 0);
        changeTarget(true, false);
        rig.clickButton("Step back");
        CHECK(rig.workspace.cursor() == SlotPosition{2, 4});
    }
}

TEST_CASE("Switch grid focus respects Track Lock and the covered Note Grid")
{
    RowsPage rig;
    REQUIRE(rig.workspace.change(switchTrackLockOn(makeNewSong().instruments.front())));
    rig.clickButton("Mixer");
    rig.clickSlot({3, 4});
    const auto instrument = rig.workspace.instrument();
    rig.touchButton("Switch grid focus");
    CHECK(rig.workspace.cursor().track == 3);
    CHECK(rig.workspace.instrument() == instrument);
    rig.window.turnWheelAt(rig.grid, rig.centreOf({2, 2}), {.deltaY = -10.0f}, rig.time += 1000);
    CHECK(find<juce::Component>(rig.page, "Edit target").getDescription() == "Patterns");
    rig.clickButton("RACK");
    REQUIRE(rig.workspace.isGridCovered());
    auto& focus = find(rig.page, "Switch grid focus");
    CHECK_FALSE(focus.isEnabled());
    CHECK(pointsIn(focus, look::colour::ribbitGreen) > 0);
    rig.clickButton("Automation");
    CHECK(find<juce::Component>(rig.page, "Edit target").getDescription() == "Patterns");
    rig.clickButton("RACK");
    CHECK(find(rig.page, "Switch grid focus").isEnabled());
}

TEST_CASE("the direction pad moves only the targeted grid selector")
{
    for (const auto size : sizes) {
        RowsPage rig;
        rig.setPageSize(size);
        auto& strip = find<juce::Component>(rig.page, "Song");
        rig.openTwoColumns();
        rig.clickAt(strip, {42, 22});
        const auto before = rig.app.editor.song();
        rig.clickButton("Step forward");
        CHECK(rig.workspace.selectedSlot() == OrderSlot{1, 0});
        rig.clickButton("Step down");
        CHECK(rig.workspace.selectedSlot() == OrderSlot{1, 1});
        rig.clickButton("Step back");
        CHECK(rig.workspace.selectedSlot() == OrderSlot{0, 1});
        rig.clickButton("Step up");
        CHECK(rig.workspace.selectedSlot() == OrderSlot{0, 0});

        rig.clickSlot({2, 4});
        rig.clickButton("Step forward");
        CHECK(rig.workspace.cursor() == SlotPosition{2, 5});
        rig.clickButton("Step down");
        CHECK(rig.workspace.cursor() == SlotPosition{3, 5});
        rig.clickButton("Step back");
        CHECK(rig.workspace.cursor() == SlotPosition{3, 4});
        rig.clickButton("Step up");
        CHECK(rig.workspace.cursor() == SlotPosition{2, 4});
        CHECK(rig.app.editor.song() == before);
    }
}

TEST_CASE("Group beside Play still selects the columns that Loop repeats")
{
    RowsPage rig;
    rig.openTwoColumns();
    rig.clickButton("Group");
    CHECK(find<juce::Component>(rig.page, "Edit target").getDescription() == "Patterns");
    auto& strip = find<juce::Component>(rig.page, "Song");
    rig.clickAt(strip, {42, 6});
    rig.clickAt(strip, {81, 6});
    REQUIRE(rig.workspace.group() == PlaceRange{0, 1});
    if (!rig.workspace.isLooping())
        rig.clickButton("Loop");
    CHECK(rig.workspace.loopedPlaces() == PlaceRange{0, 1});
}

TEST_CASE("Rotate needs width in the active box, not the gap between selected cells")
{
    RowsPage rig;
    rig.openTwoColumns();
    rig.addPlace(2, patternWithNumber(0));
    auto& rotate = find(rig.page, "Rotate");
    auto& strip = find<juce::Component>(rig.page, "Song");
    rig.clickAt(strip, {42, 22});
    rig.window.changeKeys(juce::ModifierKeys::commandModifier);
    rig.clickAt(strip, {120, 22});
    rig.window.changeKeys(0);
    CHECK_FALSE(rotate.isEnabled());

    rig.clickSlot({1, 4});
    rig.window.changeKeys(juce::ModifierKeys::commandModifier);
    rig.clickSlot({1, 6});
    REQUIRE(rig.workspace.selectedCells().hasGaps());
    CHECK_FALSE(rotate.isEnabled());
}

TEST_CASE("Rotate on a pattern box leaves both step arrows free to navigate with one note step")
{
    for (const int start : {0, 1}) {
        RowsPage rig;
        rig.openTwoColumns();
        rig.put(1, 4, noteWith(60));
        auto& strip = find<juce::Component>(rig.page, "Song");
        rig.clickAt(strip, {start == 0 ? 42.0f : 81.0f, 22});
        rig.window.changeKeys(juce::ModifierKeys::shiftModifier);
        rig.window.pressAt(strip, {38, 22}, rig.time += 1000);
        rig.window.dragTo(strip, {86, 22}, rig.time += 100);
        rig.window.releaseAt(strip, {86, 22}, rig.time += 100);
        rig.window.changeKeys(0);
        deliverMessages();
        REQUIRE(rig.workspace.shownPlace() == start);
        REQUIRE(rig.workspace.selection().steps == 1);
        rig.clickButton("Rotate");
        REQUIRE(find(rig.page, "Rotate").getToggleState());
        const auto before = rig.app.editor.snapshot();
        rig.clickButton(start == 0 ? "Step forward" : "Step back");
        CHECK(rig.workspace.shownPlace() == 1 - start);
        CHECK(rig.app.editor.snapshot() == before);
    }
}

TEST_CASE("Rotate waits for a modified click before changing cluster membership")
{
    for (const auto key : {juce::ModifierKeys::ctrlModifier, juce::ModifierKeys::commandModifier})
        for (const auto side : {PatternSide::notes, PatternSide::automation}) {
            RowsPage rig;
            rig.workspace.showSide(side);
            rig.workspace.select(SlotRect::spanning(rig.start, {1, 7}));
            rig.clickButton("Rotate");
            const auto before = rig.app.editor.song();
            rig.window.changeKeys(key);
            rig.pressSlot(rig.start);
            CHECK(rig.workspace.selectedCells().contains(4, 1));
            rig.releaseSlot(rig.start);
            CHECK_FALSE(rig.workspace.selectedCells().contains(4, 1));
            rig.clickSlot({4, 9});
            CHECK(rig.workspace.selectedCells().contains(9, 4));
            CHECK(rig.workspace.selectedCells().contains(5, 1));
            rig.clickSlot({4, 9});
            CHECK_FALSE(rig.workspace.selectedCells().contains(9, 4));
            CHECK(rig.app.editor.song() == before);
        }
}

TEST_CASE("Rotate moves pattern references within a box and plain drags redraw it")
{
    for (const auto key : {juce::ModifierKeys::ctrlModifier, juce::ModifierKeys::commandModifier}) {
        RowsPage rig;
        rig.openTwoColumns();
        auto& strip = find<juce::Component>(rig.page, "Song");
        const juce::Point<float> first{38, 22}, last{86, 22};
        const auto drag = [&](auto from, auto to, bool cancel = false) {
            rig.window.pressAt(strip, from, rig.time += 1000);
            rig.window.dragTo(strip, to, rig.time += 100);
            if (cancel) {
                const auto slots = rig.all<songs::SlotBox>();
                const auto target = std::ranges::find_if(slots, [](auto* slot) {
                    return slot->isShowing() && slot->face().slot == OrderSlot{1, 0};
                });
                REQUIRE(target != slots.end());
                CHECK((*target)->face().number == 0);
                CHECK(rig.app.editor.song().order[1].at(0) == patternWithNumber(rowCount));
                rig.type(juce::KeyPress::escapeKey);
            }
            rig.window.releaseAt(strip, to, rig.time += 100);
            deliverMessages();
        };
        rig.window.changeKeys(juce::ModifierKeys::shiftModifier);
        drag(first, last);
        rig.window.changeKeys(0);
        rig.clickButton("Rotate");
        REQUIRE(find(rig.page, "Rotate").getToggleState());
        const auto before = rig.app.editor.song();
        drag(last, first);
        REQUIRE(rig.app.editor.song() == before);
        REQUIRE(find(rig.page, "Rotate").getToggleState());
        rig.window.changeKeys(key);
        drag(first, last, true);
        CHECK(rig.app.editor.song() == before);
        drag(first, last);
        auto after = before;
        std::swap(after.order[0].at(0), after.order[1].at(0));
        CHECK(rig.app.editor.song() == after);
        drag(last, first);
        CHECK(rig.app.editor.song() == before);
        rig.workspace.undo();
        CHECK(rig.app.editor.song() == after);
        rig.workspace.undo();
        CHECK(rig.app.editor.song() == before);
        rig.clickAt(strip, {42, 45});
        const auto frames = rig.all<songs::BlockFrame>();
        const auto frame = std::ranges::find_if(frames, [](auto* item) { return item->isShowing(); });
        REQUIRE(frame != frames.end());
        CHECK((*frame)->block().contains({0, 1}));
        CHECK((*frame)->block().contains({1, 0}));
        rig.clickAt(strip, {42, 45});
        CHECK_FALSE((*frame)->block().contains({0, 1}));
        CHECK((*frame)->block().contains({1, 0}));
        CHECK(rig.app.editor.song() == before);
    }
}

TEST_CASE("Rotate previews a horizontal drag inside the box and commits one edit on release")
{
    using Keys = juce::ModifierKeys;
    int button = Keys::rightButtonModifier;
    SUBCASE("right") {}
    SUBCASE("Ctrl-left") { button = Keys::leftButtonModifier | Keys::ctrlModifier; }
    SUBCASE("Command-left") { button = Keys::leftButtonModifier | Keys::commandModifier; }
    for (const auto size : sizes)
        for (const auto side : {PatternSide::notes, PatternSide::automation}) {
            CAPTURE(size.x);
            CAPTURE((side == PatternSide::automation));
            RowsPage rig;
            rig.setPageSize(size);
            rig.workspace.showSide(side);
            if (side == PatternSide::automation)
                rig.workspace.putAutomationNote(rig.start);
            const SlotPosition last{2, 7};
            const auto box = SlotRect::spanning(rig.start, last);
            rig.workspace.select(box);
            rig.clickButton("Rotate");
            const auto before = rig.app.editor.song();
            rig.clickButton("Step back");
            const auto wrapped = rig.app.editor.song();
            REQUIRE(wrapped != before);
            rig.workspace.undo();

            rig.window.button = button;
            rig.pressSlot(rig.start);
            rig.window.dragTo(rig.grid, rig.centreOf({1, 6}), rig.time += 100);
            rig.window.dragTo(rig.grid, rig.centreOf({1, 3}), rig.time += 100);
            CHECK(rig.app.editor.song() == before);
            if (side == PatternSide::notes)
                CHECK(rig.grid.shownPicture().slots.at({1, 7}) == Slot{noteWith(60)});
            else {
                REQUIRE(rig.grid.shownPicture().back);
                CHECK(rig.grid.shownPicture().back->contains({1, 7}));
            }
            rig.releaseSlot({1, 3});
            CHECK(rig.app.editor.song() == wrapped);
            CHECK(rig.workspace.selection() == box);

            rig.pressSlot(last);
            rig.releaseSlot({2, 8});
            CHECK(rig.app.editor.song() == before);
            rig.workspace.undo();
            CHECK(rig.app.editor.song() == wrapped);
            rig.workspace.undo();
            CHECK(rig.app.editor.song() == before);

            rig.pressSlot(rig.start);
            rig.window.dragTo(rig.grid, rig.centreOf({1, 6}), rig.time += 100);
            rig.type(juce::KeyPress::escapeKey);
            rig.releaseSlot({1, 6});
            CHECK(rig.app.editor.song() == before);
        }
}

TEST_CASE("Rotate keeps stationary right clicks and right drags outside the box")
{
    for (const auto size : sizes) {
        RowsPage rig;
        rig.setPageSize(size);
        rig.workspace.select(SlotRect::spanning(rig.start, {1, 6}));
        rig.clickButton("Rotate");
        rig.window.button = juce::ModifierKeys::rightButtonModifier;
        rig.pressSlot({4, 8});
        rig.releaseSlot({4, 10});
        CHECK_FALSE(rig.noteAt(4, 9));
        CHECK(rig.noteAt(1, 4));
        rig.workspace.undo();
        rig.pressSlot(rig.start);
        rig.releaseSlot(rig.start);
        CHECK_FALSE(rig.noteAt(1, 4));
        CHECK(rig.noteAt(4, 9));
        rig.workspace.undo();

        rig.window.button = juce::ModifierKeys::leftButtonModifier;
        rig.clickButton("Rotate");
        REQUIRE_FALSE(find(rig.page, "Rotate").getToggleState());
        rig.window.button = juce::ModifierKeys::rightButtonModifier;
        rig.pressSlot(rig.start);
        rig.releaseSlot({1, 7});
        CHECK(rig.noteAt(1, 4));
        CHECK(rig.noteAt(1, 7));
    }
}

TEST_CASE("Rotate stays on while left drags from filled slots draw successive boxes")
{
    for (const auto size : sizes)
        for (const auto side : {PatternSide::notes, PatternSide::automation}) {
            CAPTURE(size.x);
            CAPTURE((side == PatternSide::automation));
            RowsPage rig;
            rig.setPageSize(size);
            rig.workspace.showSide(side);
            const SlotPosition second{4, 9};
            if (side == PatternSide::automation) {
                rig.workspace.putAutomationNote(rig.start);
                rig.workspace.putAutomationNote(second);
            }
            const auto initial = SlotRect::spanning(rig.start, {2, 5});
            rig.workspace.select(initial);
            rig.clickButton("Rotate");
            const auto before = rig.app.editor.song();
            rig.pressSlot(rig.start);
            rig.window.dragTo(rig.grid, rig.centreOf({2, 7}), rig.time += 100);
            rig.type(juce::KeyPress::escapeKey);
            rig.releaseSlot({2, 7});
            CHECK(rig.workspace.selection() == initial);
            CHECK(rig.app.editor.song() == before);

            const auto drawAndRotate = [&](SlotPosition first) {
                const SlotPosition last{first.track, first.step + 3};
                const auto prior = rig.app.editor.song();
                rig.pressSlot(first);
                const auto end = rig.grid.slotPlaces().slot(last).getRelativePoint(0.8f, 0.5f);
                rig.window.dragTo(rig.grid, end, rig.time += 100);
                rig.window.releaseAt(rig.grid, end, rig.time += 100);
                deliverMessages();
                REQUIRE(rig.workspace.selection() == SlotRect::spanning(first, last));
                REQUIRE(rig.app.editor.song() == prior);
                REQUIRE(find(rig.page, "Rotate").getToggleState());

                rig.window.button = juce::ModifierKeys::rightButtonModifier;
                rig.pressSlot(first);
                rig.releaseSlot({first.track, first.step - 1});
                rig.window.button = juce::ModifierKeys::leftButtonModifier;
                if (side == PatternSide::notes)
                    CHECK(rig.noteAt(last.track, last.step));
                else
                    CHECK(rig.workspace.shownAutomation().contains(last));
            };
            drawAndRotate(rig.start);
            const auto once = rig.app.editor.song();
            drawAndRotate(second);
            rig.workspace.undo();
            CHECK(rig.app.editor.song() == once);
            rig.workspace.undo();
            CHECK(rig.app.editor.song() == before);

            rig.clickButton("Rotate");
            REQUIRE_FALSE(find(rig.page, "Rotate").getToggleState());
            rig.pressSlot(rig.start);
            rig.releaseSlot({1, 7});
            CHECK(rig.app.editor.song() != before);
        }
}

TEST_CASE("Rotate borrows the horizontal pad until tapped again")
{
    for (const bool patterns : {false, true}) {
        CAPTURE(patterns);
        RowsPage rig;
        rig.openTwoColumns();
        rig.put(2, 4, noteWith(60));
        rig.clickSlot({2, 4});
        auto& rotate = find(rig.page, "Rotate");
        CHECK_FALSE(rotate.isEnabled());
        const SlotRect box{2, 4, 1, 4};
        rig.workspace.select(box);
        rig.workspace.setDragAction(DragAction::copy);
        const auto before = rig.app.editor.song();
        const auto& target = find<juce::Component>(rig.page, "Edit target");
        if (patterns)
            rig.clickAt(find<juce::Component>(rig.page, "Song"), {42, 22});
        const juce::String grid = patterns ? "Patterns" : "Notes";
        REQUIRE(target.getDescription() == grid);
        rig.clickButton("Rotate");
        rig.touchButton("Switch grid focus");
        rig.touchButton("Switch grid focus");
        REQUIRE(rotate.getToggleState());
        CHECK(rig.app.editor.song() == before);
        for (const auto& [arrow, step] : {std::pair{"Step back", 7}, {"Step forward", 4}}) {
            rig.clickButton(arrow);
            CHECK(rig.noteAt(2, step));
            CHECK(rig.workspace.selection() == box);
            CHECK(rig.workspace.dragAction() == DragAction::copy);
            CHECK(target.getDescription() == grid);
        }
        const auto afterRotation = rig.app.editor.snapshot();
        rig.clickButton("Rotate");
        CHECK_FALSE(rotate.getToggleState());
        CHECK(rig.app.editor.snapshot() == afterRotation);
        CHECK(rig.workspace.dragAction() == DragAction::copy);
        CHECK(target.getDescription() == grid);
        CHECK(rig.workspace.selection() == box);
        rig.clickButton("Step forward");
        if (patterns)
            CHECK(rig.workspace.selectedSlot() == OrderSlot{1, 0});
        else
            CHECK(rig.workspace.cursor() == SlotPosition{2, 5});
        CHECK(rig.app.editor.song() == before);
    }
}

TEST_CASE("footer switches value buttons and anchors drags without moving navigation")
{
    const DoubleClickTime distinctClicks{0};
    for (const auto size : sizes)
        for (const bool full : {false, true}) {
            CAPTURE(size.x);
            CAPTURE(full);
            RowsPage rig;
            rig.setPageSize(size);
            rig.clickSlot({2, 7});
            auto& velocity = find<juce::Slider>(rig.page, "Velocity");
            CHECK_FALSE(find(rig.page, "Velocity").isEnabled());
            if (full) {
                rig.clickSlot(rig.start);
                rig.clickButton("Edit");
                rig.clickButton("Copy");
                rig.workspace.select({1, 4, 1, 4});
                CHECK(find(rig.page, "Velocity").isShowing());
                CHECK_FALSE(velocity.isShowing());
                rig.clickButton("Rotate");
                CHECK(find(rig.page, "Rotate").getToggleState());
                rig.clickButton("Rotate");
            }
            rig.clickButton("Dragging moves notes and patterns");
            CHECK(rig.workspace.dragAction() == DragAction::copy);
            auto& tempo = find(rig.page, "Tempo");
            auto& shuffle = find(rig.page, "Shuffle %");
            auto& track = find<juce::Slider>(rig.page, "Tempo");
            const auto navigation = rig.placeOfButton("Automation");
            const auto closed = rig.places();
            rig.clickButton("Dragging copies notes and patterns");
            rig.clickButton("Mixer");
            REQUIRE(find(rig.page, "Mixer").getToggleState());
            CHECK_FALSE(rig.workspace.isGridCovered());
            CHECK(rig.placeOfButton("Automation") == navigation);
            rig.clickButton("Mixer");
            CHECK(rig.places() == closed);
            rig.pressWithReturn("Tempo");
            REQUIRE(track.isShowing());
            CHECK(track.getPositionOfValue(40) - track.getPositionOfValue(280) >= 160);
            const auto before = rig.app.editor.song().tempo.value();
            rig.clickButton("Tempo up");
            CHECK(rig.app.editor.song().tempo.value() == before + 1);
            rig.clickButton("Tempo down");
            CHECK(rig.app.editor.song().tempo.value() == before);
            CHECK(rig.placeOfButton("Automation") == navigation);
            rig.window.press(track, rig.time += 1000);
            rig.touchButton("Shuffle %");
            CHECK(track.isShowing());
            rig.window.release(track, rig.time += 20);
            {
                const DoubleClickTime doubleClick{500};
                rig.window.clickAt(track, {10, 10}, rig.time += 1000);
                rig.window.clickAt(track, {10, 10}, rig.time += 100);
                deliverMessages();
                CHECK(rig.app.editor.song().tempo.value() == 120);
            }
            rig.clickButton("Shuffle %");
            CHECK_FALSE(track.isShowing());
            CHECK(rig.places() == closed);
            rig.clickAt(shuffle, {30, 10});
            CHECK(rig.places() == closed);
            const auto press = rig.placeOf(tempo).getCentre();
            const auto start = rig.app.editor.song().tempo.value();
            rig.window.pressAt(rig.page, press, rig.time += 1000);
            CHECK(rig.app.editor.song().tempo.value() == start);
            const auto move = press.translated(0.01f * static_cast<float>(size.x), 0);
            rig.window.dragTo(rig.page, move, rig.time += 20);
            REQUIRE(rig.places() == closed);
            CHECK_FALSE(find(rig.page, "Tempo up").isShowing());
            CHECK(std::abs(rig.app.editor.song().tempo.value() - start - 23) <= 2);
            CHECK(rig.placeOfButton("Automation") == navigation);
            CHECK(rig.placeOfButton("Options").getRight() < navigation.getX());
            rig.window.releaseAt(rig.page, move, rig.time += 20);
            CHECK(rig.places() == closed);

            const auto right = rig.placeOf(shuffle).getCentre();
            rig.window.pressAt(rig.page, right, rig.time += 1000);
            rig.window.dragTo(rig.page, right.translated(8, 0), rig.time += 20);
            CHECK(rig.places() == closed);
            CHECK(rig.controls.getLocalBounds().contains(shuffle.getParentComponent()->getBounds()));
            CHECK(rig.placeOfButton("Half speed").getWidth() > 0);
            CHECK(rig.placeOfButton("Reverse").getWidth() > 0);
            CHECK(rig.placeOfButton("Options").getRight() < navigation.getX());
            CHECK(rig.placeOfButton("Automation") == navigation);
            rig.type(juce::KeyPress::escapeKey);
            rig.window.releaseAt(rig.page, right.translated(8, 0), rig.time += 20);
            CHECK(rig.app.editor.song().shuffle.value() == 0);
            CHECK(rig.places() == closed);
        }
}

TEST_CASE("each value opens below its button without moving the row and dismisses on Escape or another click")
{
    for (const auto size : sizes) {
        RowsPage rig;
        rig.setPageSize(size);
        const auto closed = rig.places();
        for (const auto* name : {"Tempo", "Shuffle %", "Velocity", "Offset"}) {
            CAPTURE(juce::String(name));
            const auto button = rig.placeOfButton(name);
            auto& slider = find<juce::Slider>(rig.page, name);
            rig.clickButton(name);
            REQUIRE(slider.isShowing());
            CHECK(rig.places() == closed);
            const auto popup = rig.placeOf(*slider.getParentComponent());
            CHECK(rig.page.getLocalBounds().toFloat().contains(popup));
            CHECK(std::abs(popup.getCentreX() - button.getCentreX()) <= 1);
            CHECK(popup.getY() >= button.getBottom());
            CHECK(popup.getY() <= button.getBottom() + 6);
            CHECK(slider.isVertical());
            const auto start = slider.getValue();
            const bool lower = start == slider.getMaximum();
            rig.clickButton(juce::String(name) + (lower ? " down" : " up"));
            CHECK(slider.getValue() == start + (lower ? -1 : 1));
            rig.clickButton(juce::String(name) + (lower ? " up" : " down"));
            CHECK(slider.getValue() == start);
            const auto centre = slider.getLocalBounds().toFloat().getCentre();
            rig.window.pressAt(slider, centre, rig.time += 1000);
            const auto above = centre.translated(0, -40);
            rig.window.dragTo(slider, above, rig.time += 20);
            rig.window.releaseAt(slider, above, rig.time += 20);
            rig.deliverChanges();
            CHECK(slider.getValue() > (slider.getMaximum() + slider.getMinimum()) / 2);
            const auto image = slider.createComponentSnapshot(slider.getLocalBounds());
            CHECK(image.getPixelAt(slider.getWidth() / 2, 20) == juce::Colour{0xff08090b});
            rig.workspace.undo();
            rig.deliverChanges();
            CHECK(slider.getValue() == start);
            CHECK(rig.places() == closed);
            rig.type(juce::KeyPress::escapeKey);
            CHECK_FALSE(slider.isShowing());
            rig.clickButton(name);
            REQUIRE(slider.isShowing());
            rig.clickButton(name);
            CHECK_FALSE(slider.isShowing());
            CHECK(rig.places() == closed);
        }
    }
}

TEST_CASE("Offset opens beside Velocity and steps through fractions of the selected note")
{
    for (const auto size : sizes) {
        RowsPage rig;
        rig.setPageSize(size);
        CHECK(isInOrder({rig.placeOfButton("Velocity"), rig.placeOfButton("Offset"), rig.placeOfButton("Tempo")}));
        rig.clickButton("Offset");
        auto& track = find<juce::Slider>(rig.page, "Offset");
        REQUIRE(track.isShowing());
        CHECK(track.getPositionOfValue(0) - track.getPositionOfValue(9) >= 160);
        auto& value = find<juce::Label>(rig.page, "Offset number");
        CHECK(value.getText() == "0");
        for (const auto* text : {"1/8", "1/4", "1/3", "3/8", "1/2", "5/8", "2/3", "3/4", "7/8"}) {
            rig.clickButton("Offset up");
            CHECK(value.getText() == text);
        }
        rig.clickButton("Offset down");
        CHECK(value.getText() == "3/4");
        rig.clickSlot({2, 7});
        CHECK_FALSE(track.isShowing());
        CHECK_FALSE(track.isEnabled());
        rig.clickSlot(rig.start);
        CHECK(track.isEnabled());
        CHECK(value.getText() == "3/4");
    }
}

TEST_CASE("Offset cannot delay a note into its occupied neighbour")
{
    RowsPage rig;
    rig.put(rig.start.track, rig.start.step + 1, noteWith(64));
    rig.clickButton("Offset");
    rig.clickButton("Offset up");
    CHECK(rig.noteAt(rig.start.track, rig.start.step)->offset == NoteOffset{});
    CHECK(find<juce::Label>(rig.page, "Offset number").getText() == "0");
}

TEST_CASE("dragging Offset previews one edit and restores the footer on release or Escape")
{
    for (const auto size : sizes) {
        RowsPage rig;
        rig.setPageSize(size);
        rig.clickButton("Edit");
        rig.clickButton("Copy");
        const auto closed = rig.places();
        const auto press = rig.placeOfButton("Offset").getCentre();
        const auto end = press.translated(134.0f * static_cast<float>(size.x) / 1280.0f, 0);
        const auto offset = [&] { return rig.noteAt(rig.start.track, rig.start.step)->offset; };
        rig.window.pressAt(rig.page, press, rig.time += 1000);
        rig.window.dragTo(rig.page, (press + end) * 0.5f, rig.time += 20);
        CHECK(offset().parts() > 0);
        rig.window.dragTo(rig.page, end, rig.time += 20);
        CHECK(offset() == NoteOffset(21));
        CHECK(rig.places() == closed);
        rig.window.releaseAt(rig.page, end, rig.time += 20);
        CHECK(rig.places() == closed);
        CHECK(rig.workspace.cursor() == rig.start);
        rig.workspace.undo();
        CHECK(offset() == NoteOffset{});
        deliverMessages();
        rig.window.pressAt(rig.page, press, rig.time += 1000);
        rig.window.dragTo(rig.page, end, rig.time += 20);
        CHECK(offset() == NoteOffset(21));
        rig.type(juce::KeyPress::escapeKey);
        rig.window.releaseAt(rig.page, end, rig.time += 20);
        CHECK(offset() == NoteOffset{});
        CHECK(rig.places() == closed);
        rig.workspace.redo();
        CHECK(offset() == NoteOffset(21));
    }
}

TEST_CASE("vertical footer drags keep the thumb at the press and leave the row in place")
{
    for (const auto size : sizes) {
        RowsPage rig;
        rig.setPageSize(size);
        for (const int start : {40, 160, 280}) {
            CAPTURE(size.x);
            CAPTURE(start);
            REQUIRE(rig.workspace.change(setTempo(Tempo{start})));
            rig.deliverChanges();
            const auto closed = rig.places();
            const auto box = rig.placeOfButton("Tempo").reduced(3);
            const auto press = start == 40 ? box.getTopLeft() : start == 280 ? box.getBottomRight() : box.getCentre();
            const auto before = rig.page.createComponentSnapshot(rig.page.getLocalBounds());
            const auto tempo = [&] { return rig.app.editor.song().tempo.value(); };
            rig.window.pressAt(rig.page, press, rig.time += 1000);
            CHECK(tempo() == start);
            const float dy = start == 280 ? 12.0f : -12.0f;
            const auto move = press.translated(1, dy);
            rig.window.dragTo(rig.page, move, rig.time += 20);
            const int edited = tempo();
            REQUIRE((start == 280 ? edited < start : edited > start));
            rig.window.dragTo(rig.page, move.translated(-100, 0), rig.time += 20);
            CHECK(tempo() == edited);
            CHECK(rig.places() == closed);
            rig.window.dragTo(rig.page, press, rig.time += 20);
            CHECK(tempo() == start);
            const auto image = rig.page.createComponentSnapshot(rig.page.getLocalBounds());
            const auto point = press.roundToInt();
            if (start == 160)
                CHECK(image.getPixelAt(point.x, point.y - 20) == juce::Colour{0xff08090b});
            for (const int dx : {-5, 0, 5})
                CHECK(image.getPixelAt(point.x + dx, point.y) == look::colour::text);
            rig.window.dragTo(rig.page, move, rig.time += 20);
            rig.window.releaseAt(rig.page, move, rig.time += 20);
            CHECK(tempo() == edited);
            CHECK(rig.places() == closed);
            const auto after = rig.page.createComponentSnapshot(rig.page.getLocalBounds());
            const auto outside = point.translated(0, start == 280 ? 45 : -45);
            CHECK(image.getPixelAt(outside.x, outside.y) != before.getPixelAt(outside.x, outside.y));
            CHECK(after.getPixelAt(outside.x, outside.y) == before.getPixelAt(outside.x, outside.y));
        }
    }
}

TEST_CASE("footer drag direction and owner stay fixed until release or Escape")
{
    for (const auto size : sizes) {
        RowsPage rig;
        rig.setPageSize(size);
        rig.workspace.setVelocity(Velocity{70});
        rig.deliverChanges();
        for (const auto* name : {"Tempo", "Shuffle %", "Velocity", "Offset"}) {
            CAPTURE(juce::String(name).toStdString());
            const auto closed = rig.places();
            auto& slider = find<juce::Slider>(rig.page, name);
            const auto start = slider.getValue();
            const auto press = rig.placeOfButton(name).getCentre();
            const auto move = press.translated(0, -18);
            rig.window.pressAt(rig.page, press, rig.time += 1000);
            rig.window.dragTo(rig.page, move, rig.time += 20);
            CHECK(slider.getValue() > start);
            rig.touchButton(juce::String(name) == "Tempo" ? "Shuffle %" : "Tempo");
            CHECK(rig.places() == closed);
            rig.type(juce::KeyPress::escapeKey);
            rig.window.releaseAt(rig.page, move, rig.time += 20);
            CHECK(slider.getValue() == start);
            CHECK(rig.places() == closed);

            rig.window.pressAt(rig.page, press, rig.time += 1000);
            const auto right = press.translated(12, 1);
            rig.window.dragTo(rig.page, right, rig.time += 20);
            const auto edited = slider.getValue();
            CHECK(edited > start);
            rig.window.dragTo(rig.page, right.translated(0, 90), rig.time += 20);
            CHECK(slider.getValue() == edited);
            rig.window.releaseAt(rig.page, right, rig.time += 20);
            CHECK(rig.places() == closed);
        }
    }
}

TEST_CASE("both grid targets show a red Delete action")
{
    RowsPage rig;
    const auto checkDelete = [&](const char* name) {
        auto& button = find(rig.page, name);
        REQUIRE(button.isShowing());
        CHECK(button.getButtonText().equalsIgnoreCase("Delete"));
        CHECK(edgeOf(button) == look::colour::ribbitRed);
    };
    checkDelete("Delete notes");
    rig.clickAt(find<juce::Component>(rig.page, "Song"), {42, 22});
    checkDelete("Delete");
}

TEST_CASE("visible context commands share the row as the selection changes")
{
    const DoubleClickTime distinctClicks{0};
    for (const auto size : sizes) {
        RowsPage rig;
        rig.setPageSize(size);
        const auto navigation = rig.placeOfButton("Automation");
        const auto checkRow = [&] {
            auto parts = rig.visibleParts();
            for (auto* part : find<juce::Component>(rig.page, "Edit target").getChildren())
                if (part->isShowing())
                    parts.push_back(part);
            std::ranges::sort(parts, {}, &juce::Component::getExplicitFocusOrder);
            REQUIRE(parts.size() > 4);
            int next = 0;
            auto* tempo = parts[parts.size() - 4];
            for (auto* part : parts) {
                CAPTURE(part->getTitle());
                if (part == tempo) {
                    CHECK(next - 4 == 800);
                    next += 7; // The gap across the panel edge is 11 instead of 4.
                }
                CHECK(part->getX() == next);
                const auto width = part->getY() == tempo->getY() ? 48 : parts.front()->getWidth();
                CHECK(std::abs(part->getWidth() - width) <= 1);
                auto* hit = rig.page.getComponentAt(rig.placeOf(*part).getCentre());
                CHECK((hit == part || part->isParentOf(hit)));
                next = part->getRight() + 4;
            }
            CHECK(parts.back()->getRight() == rig.controls.getWidth());
            CHECK(rig.placeOfButton("Automation") == navigation);
        };
        const auto checkDisabled = [&](const char* name) {
            CAPTURE(juce::String{name});
            auto& button = find(rig.page, name);
            CHECK(button.isShowing());
            CHECK_FALSE(button.isEnabled());
            CHECK_FALSE(button.hasKeyboardFocus(false));
        };
        auto& notes = find(rig.page, "Delete notes");
        const auto select = rig.placeOfButton("Select all");
        checkDisabled("Rotate");
        checkRow();
        rig.workspace.select(SlotRect::spanning(RowsPage::start, {1, 5}));
        auto& rotate = find(rig.page, "Rotate");
        REQUIRE(rotate.isShowing());
        checkRow();
        rotate.grabKeyboardFocus();
        REQUIRE(rotate.hasKeyboardFocus(false));
        rig.workspace.tapSlot({1, 5});
        for (auto* name : {"Delete notes", "Clone notes", "Clone notes to the right", "Rotate"})
            checkDisabled(name);
        checkRow();
        CHECK(rig.placeOfButton("Select all") == select);
        rig.clickSlot(RowsPage::start);
        CHECK(notes.isShowing());
        CHECK(find(rig.page, "Clone notes").isShowing());
        CHECK(find(rig.page, "Clone notes to the right").isShowing());

        auto& strip = find<juce::Component>(rig.page, "Song");
        rig.clickAt(strip, {42, 22});
        const auto move = rig.placeOfButton("Dragging moves notes and patterns");
        checkRow();
        rig.pressWithReturn("Delete");
        for (auto* name : {"Delete", "Clone", "Repeat"})
            checkDisabled(name);
        checkRow();
        CHECK(rig.placeOfButton("Dragging moves notes and patterns") == move);
        rig.clickButton("Undo");
        for (auto* name : {"Delete", "Clone", "Repeat"}) {
            auto& restored = find(rig.page, name);
            CHECK(restored.isShowing());
            CHECK(rig.page.getComponentAt(rig.placeOf(restored).getCentre()) == &restored);
        }
        checkRow();
        rig.clickSlot(RowsPage::start);
        rig.clickButton("Edit");
        CHECK(find(rig.page, "Copy").isShowing());
        checkDisabled("Paste");
        rig.clickButton("Copy");
        checkRow();
        rig.clickSlot({1, 5});
        checkDisabled("Copy");
        CHECK(find(rig.page, "Paste").isShowing());
        checkRow();
        rig.clickButton("Automation");
        checkRow();
        rig.clickButton("New automation note");
        checkRow();
        rig.clickButton("Mixer");
        rig.clickButton("RACK");
        checkDisabled("Delete notes");
        checkRow();
        rig.clickButton("Mixer");
        CHECK(find(rig.page, "Delete notes").isShowing());
        checkRow();
    }
}

TEST_CASE("Rotate with the wheel wraps like the pad at both corners of the selection")
{
    for (const auto size : sizes)
        for (const auto side : {PatternSide::notes, PatternSide::automation}) {
            CAPTURE(size.x);
            CAPTURE((side == PatternSide::automation));
            RowsPage rig;
            rig.setPageSize(size);
            rig.workspace.showSide(side);
            if (side == PatternSide::automation)
                rig.workspace.putAutomationNote(rig.start);
            const SlotPosition last{2, 7};
            const auto box = SlotRect::spanning(rig.start, last);
            rig.workspace.select(box);
            rig.clickButton("Rotate");
            REQUIRE(find(rig.page, "Rotate").getToggleState());
            const auto before = rig.app.editor.song();
            rig.clickButton("Step back");
            const auto wrapped = rig.app.editor.song();
            REQUIRE(wrapped != before);
            rig.workspace.undo();
            REQUIRE(rig.app.editor.song() == before);

            const auto turn = [&](SlotPosition slot, float delta) {
                rig.window.turnWheelAt(rig.grid, rig.centreOf(slot), {.deltaY = delta}, rig.time += 1000);
                deliverMessages();
                CHECK(rig.workspace.selection() == box);
            };
            turn(rig.start, -60.0f / 256.0f);
            CHECK(rig.app.editor.song() == wrapped);
            turn(last, 60.0f / 256.0f);
            CHECK(rig.app.editor.song() == before);
            rig.workspace.undo();
            CHECK(rig.app.editor.song() == wrapped);
            rig.workspace.undo();
            CHECK(rig.app.editor.song() == before);
        }
}

TEST_CASE("The wheel scrolls outside Rotate and over a selection with Rotate off")
{
    for (const auto size : sizes)
        for (const SlotPosition slot : {SlotPosition{1, 3}, {1, 8}, {0, 4}, {3, 7}, RowsPage::start}) {
            CAPTURE(size.x);
            CAPTURE(slot.track);
            CAPTURE(slot.step);
            RowsPage rig;
            rig.setPageSize(size);
            rig.clickButton("Mixer");
            rig.workspace.select(SlotRect::spanning(rig.start, {2, 7}));
            rig.clickButton("Rotate");
            if (slot == rig.start)
                rig.clickButton("Rotate");
            REQUIRE(find(rig.page, "Rotate").getToggleState() == (slot != rig.start));
            const auto before = rig.app.editor.song();
            const auto top = rig.placeOf(rig.grid).getY();
            rig.window.turnWheelAt(rig.grid, rig.centreOf(slot), {.deltaY = -60.0f / 256.0f}, rig.time += 1000);
            deliverMessages();
            CHECK(rig.placeOf(rig.grid).getY() < top);
            CHECK(rig.app.editor.song() == before);
        }
}

TEST_CASE_FIXTURE(RowsPage, "Automation graph opens only on request and closes from either grid")
{
    CHECK_FALSE(find(page, "Automation graph").isShowing());
    clickButton("Automation");
    CHECK_FALSE(isPanelOpen());
    clickButton("Automation graph");
    REQUIRE(isPanelOpen());
    clickButton("Automation graph");
    CHECK_FALSE(isPanelOpen());
    clickButton("Automation graph");
    clickButton("Automation");
    CHECK_FALSE(find(page, "Automation graph").isShowing());
    clickButton("Close automation graph");
    CHECK_FALSE(isPanelOpen());
    CHECK(workspace.cursor() == start);
}

TEST_CASE_FIXTURE(RowsPage, "Automation graph swaps with a pedal and keeps the split grid and Mixer")
{
    clickButton("Automation");
    clickButton("FX Shelf");
    clickButton("Edit FX 1");
    const auto selected = workspace.selection();
    const auto top = placeOf(grid).getY();
    window.turnWheelAt(grid, centreOf({2, 2}), {.deltaY = -10.0f}, time += 1000);
    deliverMessages();
    const auto scrolled = placeOf(grid);
    REQUIRE(scrolled.getY() < top);
    clickButton("Automation graph");
    REQUIRE(all<AutomationGraph>().size() == 1);
    CHECK_FALSE(find(page, "Edit FX 1").getToggleState());
    CHECK(placeOf(grid) == scrolled);
    clickButton("Close automation graph");
    clickButton("Automation graph");
    CHECK(placeOf(grid) == scrolled);
    clickButton("Edit FX 1");
    CHECK(all<AutomationGraph>().empty());
    CHECK(find(page, "Edit FX 1").getToggleState());
    CHECK(placeOf(grid) == scrolled);
    clickButton("Automation graph");
    clickButton("Mixer");
    REQUIRE(workspace.isGridCovered());
    clickButton("Mixer");
    CHECK(placeOf(grid) == scrolled);
    clickButton("Mixer");
    clickButton("Close automation graph");
    CHECK_FALSE(workspace.isGridCovered());
    CHECK(find(page, "Mixer").getToggleState());
    CHECK(workspace.selection() == selected);
    CHECK(placeOf(grid).getY() < top);
}

TEST_CASE_FIXTURE(RowsPage, "Automation graph follows recording at the heard step")
{
    clickButton("Automation");
    clickButton("Automation graph");
    auto& graph = find<AutomationGraph>(page, "Automation curves");
    app.toggles.setPlayheadStyle(PlayheadStyle::box);
    const auto checkPlayhead = [&] {
        const auto image = graph.createComponentSnapshot(graph.getLocalBounds());
        const auto at = graph.position(static_cast<float>(workspace.playhead().step), 0.8f).roundToInt();
        CHECK(image.getPixelAt(at.x, at.y) == look::colour::playhead);
    };
    workspace.setRecordOn(true);
    workspace.setWriting(true);
    clickButton("Play");
    runSteps(3);
    deliverMessages();
    const auto control = ControlName::from("track.1.volume").value();
    REQUIRE(workspace.moveControl(control, 35.0));
    deliverChanges();
    REQUIRE(graph.curves().size() == 1);
    const auto& points = graph.curves().front().points;
    REQUIRE(points.size() == 1);
    const auto step = workspace.playhead().step;
    CHECK(points.front().slot.step == step);
    checkPlayhead();
    runSteps(2);
    deliverMessages();
    REQUIRE(workspace.playhead().step != step);
    checkPlayhead();
    REQUIRE(workspace.moveControl(control, 65.0));
    deliverChanges();
    REQUIRE(graph.curves().front().points.size() == 2);
    CHECK(graph.curves().front().points.back().slot.step == workspace.playhead().step);
}

TEST_CASE("Shift+Tab returns to the last Pattern Grid edit after Tab leaves the row")
{
    RowsPage rig;
    find(rig.page, "Group").grabKeyboardFocus();
    rig.type(juce::KeyPress::tabKey);
    auto& add = find(rig.page, "New");
    REQUIRE(add.hasKeyboardFocus(false));
    auto* last = juce::Component::getCurrentlyFocusedComponent();
    for (int i = 0; i < 20 && add.isShowing(); ++i) {
        last = juce::Component::getCurrentlyFocusedComponent();
        rig.type(juce::KeyPress::tabKey);
    }
    REQUIRE_FALSE(add.isShowing());
    rig.type(juce::KeyPress{juce::KeyPress::tabKey, juce::ModifierKeys::shiftModifier, 0});
    CHECK(last->hasKeyboardFocus(false));
}

TEST_CASE("Edit keeps the same commands in place through selection, Follow and automation recording")
{
    for (const auto size : sizes) {
        RowsPage rig;
        rig.setPageSize(size);
        auto& edit = find(rig.page, "Edit");
        CHECK_FALSE(edit.getToggleState());
        for (const bool clipboard : {false, true}) {
            if (clipboard)
                rig.clickButton("Edit");
            for (const bool automation : {false, true}) {
                if (automation)
                    rig.clickButton("Automation");
                CHECK(edit.getToggleState() == clipboard);
                for (auto* name : {"Cut", "Copy", "Paste"})
                    CHECK(find(rig.page, name).isShowing() == clipboard);
                for (auto* name : {"Clone notes", "Clone notes to the right"})
                    CHECK(find(rig.page, name).isShowing() != clipboard);
                const auto positions = rig.places();
                rig.clickSlot({2, 7});
                auto& remove = find(rig.page, "Delete notes");
                CHECK(remove.isShowing());
                CHECK_FALSE(remove.isEnabled());
                const auto before = rig.app.editor.snapshot();
                rig.clickButton("Delete notes");
                CHECK(rig.app.editor.snapshot() == before);
                CHECK(rig.places() == positions);
                rig.workspace.setWriting(true);
                rig.workspace.setRecordOn(true);
                rig.clickButton("Play");
                rig.runSteps(3);
                if (automation)
                    REQUIRE(rig.workspace.moveControl(ControlName::from("track.1.volume").value(),
                                                      clipboard ? 42.0 : 35.0));
                rig.deliverChanges();
                CHECK(rig.places() == positions);
                rig.clickButton("Stop");
                rig.workspace.setRecordOn(false);
                if (automation)
                    rig.clickButton("Automation");
            }
        }
    }
}

TEST_CASE("Repeat keeps Delete away from the pointer and Edit follows the grid")
{
    for (const auto size : sizes) {
        RowsPage rig;
        rig.setPageSize(size);
        rig.clickButton("Switch grid focus");
        const auto repeat = rig.placeOfButton("Repeat");
        const auto remove = rig.placeOfButton("Delete");
        const auto count = rig.app.editor.song().order.size();
        rig.clickButton("Repeat");
        REQUIRE(rig.app.editor.song().order.size() == count + 1);
        CHECK(rig.placeOfButton("Delete") == remove);
        CHECK(rig.page.getComponentAt(repeat.getCentre()) == &find(rig.page, "Repeat"));
        rig.clickButton("Edit");
        for (auto* name : {"Paste group as clones", "Paste group as repeats", "Delete"})
            CHECK(find(rig.page, name).isShowing());
        for (auto* name : {"Clone", "Repeat", "Cut"})
            CHECK_FALSE(find(rig.page, name).isShowing());
        const auto paste = rig.placeOfButton("Paste group as repeats");
        REQUIRE_FALSE(find(rig.page, "Paste group as repeats").isEnabled());
        rig.clickButton("Paste group as repeats");
        CHECK(rig.app.editor.song().order.size() == count + 1);
        rig.workspace.setGroup(PlaceRange{0, 0});
        REQUIRE(find(rig.page, "Copy group").isShowing());
        rig.clickButton("Copy group");
        rig.workspace.setGroup(std::nullopt);
        rig.deliverChanges();
        CHECK(rig.placeOfButton("Paste group as repeats") == paste);
        CHECK(find(rig.page, "Paste group as repeats").isEnabled());
        rig.clickButton("Switch grid focus");
        CHECK(find(rig.page, "Cut").isShowing());
        rig.clickButton("Edit");
        CHECK(find(rig.page, "Clone notes").isShowing());
    }
}

TEST_CASE("command shortcuts copy cut and paste with Edit off and on")
{
    for (const bool clipboard : {false, true}) {
        RowsPage rig;
        if (clipboard)
            rig.clickButton("Edit");
        const auto key = [&](char letter) { rig.type(juce::KeyPress{letter, juce::ModifierKeys::commandModifier, 0}); };
        const auto note = rig.at(rig.start.track, rig.start.step);
        key('c');
        rig.clickSlot({2, 7});
        key('v');
        CHECK(rig.at(2, 7) == note);
        rig.clickSlot({2, 7});
        key('x');
        CHECK(std::holds_alternative<Empty>(rig.at(2, 7)));
        rig.clickSlot({2, 8});
        key('v');
        CHECK(rig.at(2, 8) == note);
        CHECK(find(rig.page, "Edit").getToggleState() == clipboard);
    }
}
