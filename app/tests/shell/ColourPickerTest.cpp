// The picker for the colour of an instrument, on the whole page. Presses, movements and keys go the whole way through
// JUCE.

#include "../ListsInside.h"
#include "PageWithButtons.h"
#include "files/SynthRules.h"
#include "shell/Drawer.h"
#include "songfile/format/SongText.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {
constexpr OwnColour green{55, 201, 113};
enum class Place { strip, panel }; // Each has the number of the instrument.

struct PickerPage : PageWithButtons {
    explicit PickerPage(Place place = Place::strip)
    {
        if (place == Place::panel)
            clickText("Edit");
        REQUIRE(isPanelOpen() == (place == Place::panel));
        before = app.editor.snapshot();
    }

    juce::Button& number()
    {
        juce::Button* found = nullptr;
        for (auto* button : all<juce::Button>())
            if (button->getTitle().startsWith("Instrument 1, "))
                found = button; // The one in the panel comes after the one in the strip.
        REQUIRE(found);
        return *found;
    }
    void rightClickNumber()
    {
        window.button = juce::ModifierKeys::rightButtonModifier;
        clickAt(number(), number().getLocalBounds().toFloat().getCentre());
        window.button = juce::ModifierKeys::leftButtonModifier;
    }
    bool isPickerOpen() { return !all<Drawer>().empty(); }
    juce::Component& picker() { return find<juce::Component>(page, "Colour"); }
    void openPicker()
    {
        rightClickNumber();
        REQUIRE(isPickerOpen());
    }
    juce::Button& buttonThatSays(const juce::String& text)
    {
        const auto buttons = all<juce::Button>();
        const auto found = std::ranges::find(buttons, text, &juce::Button::getButtonText);
        REQUIRE_MESSAGE(found != buttons.end(), "No button says ", text);
        return **found;
    }
    void clickText(const juce::String& text)
    {
        auto& button = buttonThatSays(text);
        clickAt(button, button.getLocalBounds().toFloat().getCentre());
    }

    // Distances are from the middle of the slider.
    void press(const juce::String& title)
    {
        held = &find<juce::Slider>(page, title);
        window.press(*held, time += 1000);
        deliver();
    }
    void moveTo(int distance)
    {
        window.dragTo(*held, held->getLocalBounds().toFloat().getCentre().translated(static_cast<float>(distance), 0),
                      time += 20);
        deliver();
    }
    void release(int distance)
    {
        window.release(*held, time += 20, {distance, 0});
        deliver();
    }
    void deliver()
    {
        deliverMessages();
        deliverChanges();
    }

    std::optional<OwnColour> chosen(int instrument = 1) const
    {
        return app.editor.song().findInstrument(InstrumentNumber{instrument})->colour;
    }
    juce::Colour colour() const { return look::instrumentColour(app.editor.song(), workspace.instrument()); }
    // On the border of the note under the cursor, left of its face.
    juce::Colour borderOfNote()
    {
        const auto image = grid.createComponentSnapshot(grid.getLocalBounds());
        const auto corner = grid.slotPlaces().slot(start).getBottomLeft();
        return image.getPixelAt(static_cast<int>(corner.x) + 2, static_cast<int>(corner.y) - 14);
    }

    std::shared_ptr<const Song> before;
    juce::Slider* held = nullptr;
};

int difference(juce::Colour a, juce::Colour b)
{
    return std::max({std::abs(a.getRed() - b.getRed()), std::abs(a.getGreen() - b.getGreen()),
                     std::abs(a.getBlue() - b.getBlue())});
}
} // namespace

TEST_CASE("a right click on the number opens the picker below it, and another click there closes it")
{
    for (const auto place : {Place::strip, Place::panel}) {
        CAPTURE((place == Place::panel));
        PickerPage rig{place};
        for (const juce::Point size : {juce::Point{960, 600}, {1280, 800}}) {
            CAPTURE(size.x);
            rig.page.setSize(size.x, size.y);
            rig.openPicker();
            const auto onPage = [&](juce::Component& part) {
                return rig.page.getLocalArea(&part, part.getLocalBounds());
            };
            const auto picker = onPage(rig.picker());
            CHECK(rig.page.getLocalBounds().contains(picker));
            CHECK_FALSE(picker.intersects(onPage(rig.number())));
            if (place == Place::strip)
                CHECK_FALSE(picker.intersects(onPage(rig.grid))); // So that all notes stay in sight.
            for (auto* part : rig.picker().getChildren())
                CHECK(rig.picker().getLocalBounds().contains(part->getBounds()));
            rig.rightClickNumber();
            CHECK_FALSE(rig.isPickerOpen());
        }
        CHECK(rig.app.editor.snapshot() == rig.before);
    }
}

TEST_CASE("a click on the number opens the list, and its first line opens the picker")
{
    PickerPage rig;
    ListsInside lists{rig.page};
    rig.number().onClick();
    lists.choose("Change colour...");
    rig.deliver();
    CHECK(rig.isPickerOpen());
    CHECK(rig.workspace.instrument() == InstrumentNumber{1});
}

TEST_CASE("the notes and the number have the new colour during the drag, and one drag is one step to undo")
{
    for (const juce::String slider : {"Hue", "Saturation", "Brightness"}) {
        CAPTURE(slider);
        PickerPage rig;
        rig.openPicker();
        const auto undoStep = rig.app.editor.undoStepNumber();
        rig.press(slider);
        auto last = rig.colour();
        for (const int distance : {-60, -30, 40}) {
            rig.moveTo(distance);
            CHECK(rig.colour() != last);
            last = rig.colour();
            CHECK(difference(rig.borderOfNote(), last) <= 2);
        }
        rig.release(40);
        CHECK(rig.colour() == last);
        rig.workspace.undo();
        rig.deliver();
        CHECK(rig.app.editor.snapshot() == rig.before);
        CHECK(rig.app.editor.undoStepNumber() == undoStep);
        CHECK(rig.isPickerOpen());
    }
}

TEST_CASE("Escape during a drag brings back what was there and leaves the picker open, and the next one closes it")
{
    for (const std::optional<OwnColour> old : {std::optional<OwnColour>{}, std::optional{green}}) {
        CAPTURE(old.has_value());
        PickerPage rig;
        REQUIRE(rig.workspace.change(setInstrumentColour(InstrumentNumber{1}, old)));
        rig.deliver();
        const auto undoStep = rig.app.editor.undoStepNumber();
        rig.openPicker();
        const auto hue = find<juce::Slider>(rig.page, "Hue").getValue();
        rig.press("Hue");
        rig.moveTo(50);
        REQUIRE(rig.chosen() != old);
        rig.type(juce::KeyPress::escapeKey);
        rig.moveTo(-50);
        rig.release(-50);
        CHECK(rig.chosen() == old);
        CHECK(rig.app.editor.undoStepNumber() == undoStep);
        CHECK(find<juce::Slider>(rig.page, "Hue").getValue() == hue);
        CHECK(rig.isPickerOpen());
        rig.type(juce::KeyPress::escapeKey);
        CHECK_FALSE(rig.isPickerOpen());
        CHECK(rig.chosen() == old);
    }
}

TEST_CASE("Randomize and Reset to default change only this instrument, one step to undo each")
{
    PickerPage rig;
    REQUIRE(rig.workspace.change(addInstrument(rig.app.editor.song().instruments.front())));
    REQUIRE(rig.workspace.change(setInstrumentColour(InstrumentNumber{2}, green)));
    rig.deliver();
    const auto undoStep = rig.app.editor.undoStepNumber();
    rig.openPicker();
    auto& reset = rig.buttonThatSays("Reset to default");
    CHECK_FALSE(reset.isEnabled());

    rig.clickText("Randomize");
    rig.deliver();
    const auto random = rig.chosen();
    REQUIRE(random);
    CHECK(reset.isEnabled());
    rig.clickText("Reset to default");
    rig.deliver();
    CHECK_FALSE(rig.chosen());
    CHECK_FALSE(reset.isEnabled());
    CHECK(rig.chosen(2) == green);

    rig.workspace.undo();
    CHECK(rig.chosen() == random);
    rig.workspace.undo();
    CHECK_FALSE(rig.chosen());
    CHECK(rig.app.editor.undoStepNumber() == undoStep);
}

TEST_CASE("grey keeps its hue, and black its hue and its saturation, for when they are wanted again")
{
    PickerPage rig;
    rig.openPicker();
    auto& hue = find<juce::Slider>(rig.page, "Hue");
    auto& saturation = find<juce::Slider>(rig.page, "Saturation");
    auto& brightness = find<juce::Slider>(rig.page, "Brightness");
    const auto set = [&](juce::Slider& slider, double value) {
        slider.setValue(value, juce::sendNotificationSync);
        rig.deliver();
    };
    set(hue, 200);
    set(saturation, 80);
    set(brightness, 0);
    CHECK(rig.chosen() == OwnColour{0, 0, 0});
    CHECK(hue.getValue() == 200);
    CHECK(saturation.getValue() == 80);
    set(brightness, 90);
    set(saturation, 0);
    CHECK(hue.getValue() == 200);
    set(saturation, 80);
    CHECK(rig.colour() == juce::Colour::fromHSV(200.0f / 360, 0.8f, 0.9f, 1.0f));
}

TEST_CASE("a wheel turned over a slider is one step to undo, and so is the next turn after a moment")
{
    PickerPage rig;
    rig.openPicker();
    auto& hue = find<juce::Slider>(rig.page, "Hue");
    const auto undoStep = rig.app.editor.undoStepNumber();
    const juce::MouseWheelDetails oneNotch{
        .deltaX = 0, .deltaY = 0.234f, .isReversed = false, .isSmooth = false, .isInertial = false};
    const auto turn = [&] {
        for (int notch = 0; notch < 3; ++notch) {
            rig.window.turnWheelAt(hue, hue.getLocalBounds().toFloat().getCentre(), oneNotch, rig.time += 50);
            rig.deliver();
        }
    };
    turn();
    const auto first = rig.chosen();
    REQUIRE(first);
    Rig::waitForTimers(400);
    turn();
    CHECK(rig.chosen() != first);
    rig.workspace.undo();
    CHECK(rig.chosen() == first);
    rig.workspace.undo();
    CHECK_FALSE(rig.chosen());
    CHECK(rig.app.editor.undoStepNumber() == undoStep);
}

TEST_CASE("Undo during a drag counts, and the hand that still holds the slider changes nothing after it")
{
    PickerPage rig;
    rig.openPicker();
    rig.clickText("Randomize");
    rig.press("Hue");
    rig.moveTo(50);
    rig.workspace.undo();
    rig.deliver();
    const auto after = rig.app.editor.snapshot();
    rig.moveTo(80);
    rig.release(80);
    CHECK(rig.app.editor.snapshot() == after);
}

TEST_CASE("the Synth panel can close while the picker of its number is open")
{
    PickerPage rig{Place::panel};
    rig.openPicker();
    rig.buttonThatSays("Close").onClick(); // As a screen reader presses it. The mouse cannot get there.
    rig.deliver();
    CHECK_FALSE(rig.isPickerOpen());
    CHECK_FALSE(rig.isPanelOpen());
}

TEST_CASE("a chosen colour is there again after the song was saved and opened in a new start of the app")
{
    PickerPage rig;
    rig.openPicker();
    rig.press("Hue");
    rig.moveTo(50);
    rig.release(50);
    REQUIRE(rig.chosen());
    const auto rules = soundRulesOf(controlTable());
    const auto text = songToText(rig.app.editor.song(), rules);
    REQUIRE(text.ok());

    PickerPage next;
    const auto opened = songFromText(text.value(), rules);
    REQUIRE(opened.ok());
    REQUIRE(next.workspace.openSong(opened.value().song).ok());
    next.deliver();
    CHECK(next.colour() == rig.colour());
    CHECK(next.borderOfNote() == rig.borderOfNote());
}
