// The picker for the colour of an instrument, on the whole page. Presses, movements and keys go the whole way through
// JUCE.

#include "../ListsInside.h"
#include "../TimeGoesBy.h"
#include "PageWithButtons.h"
#include "core/edit/TrackLockCommands.h"
#include "files/SynthRules.h"
#include "shell/Drawer.h"
#include "shell/Picture.h"
#include "synth/ColourPicker.h"
#include "synth/SynthPage.h"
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
    void rightClickNumber() { rightClickNumber(number().getLocalBounds().toFloat().getCentre()); }
    void rightClickNumber(juce::Point<float> place)
    {
        window.button = juce::ModifierKeys::rightButtonModifier;
        clickAt(number(), place);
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
    // On the border of a note, left of its face.
    juce::Colour borderOfNote(SlotPosition slot = start)
    {
        const auto image = grid.createComponentSnapshot(grid.getLocalBounds());
        const auto corner = grid.slotPlaces().slot(slot).getBottomLeft();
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

TEST_CASE("a click on the pencil in the corner of the number is a click on the number")
{
    PickerPage rig{Place::panel};
    const auto pencil = rig.number().getLocalBounds().toFloat().getBottomRight().translated(-9, -9);
    rig.rightClickNumber(pencil);
    CHECK(rig.isPickerOpen());
    rig.rightClickNumber(pencil);
    CHECK_FALSE(rig.isPickerOpen());

    int clicks = 0; // JUCE can close a list at once when the program is not the one in front.
    rig.number().onClick = [&clicks] { ++clicks; };
    rig.clickAt(rig.number(), pencil);
    CHECK(clicks == 1);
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

TEST_CASE("while the mouse holds a slider of the picker, a pen does nothing to it, and the drag is one step to undo")
{
    PickerPage rig;
    rig.openPicker();
    rig.press("Hue");
    rig.moveTo(30);
    rig.release(30);
    const auto alone = rig.chosen();
    rig.workspace.undo();
    REQUIRE(rig.chosen() != alone);

    rig.press("Hue");
    rig.moveTo(20);
    const auto before = rig.chosen();
    rig.window.press(*rig.held, rig.time += 20, {-30, 0}, PageWithButtons::pen);
    rig.window.release(*rig.held, rig.time += 20, {-40, 0}, PageWithButtons::pen);
    rig.deliver();
    CHECK(rig.chosen() == before);
    rig.moveTo(30);
    rig.release(30);
    CHECK(rig.chosen() == alone);
    rig.workspace.undo();
    CHECK(rig.app.editor.song() == *rig.before);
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
    test::letTimeGoBy(400);
    turn();
    CHECK(rig.chosen() != first);
    rig.workspace.undo();
    CHECK(rig.chosen() == first);
    rig.workspace.undo();
    CHECK_FALSE(rig.chosen());
    CHECK(rig.app.editor.undoStepNumber() == undoStep);
}

TEST_CASE("a swipe over a slider ends when the fingers leave the trackpad")
{
    PickerPage rig;
    rig.openPicker();
    auto& hue = find<juce::Slider>(rig.page, "Hue");
    juce::MouseWheelDetails swipe{
        .deltaX = 0, .deltaY = 0.02f, .isReversed = false, .isSmooth = true, .isInertial = false};
    const auto move = [&] {
        rig.window.turnWheelAt(hue, hue.getLocalBounds().toFloat().getCentre(), swipe, rig.time += 20);
        rig.deliver();
    };
    move();
    const auto atTheEnd = rig.chosen();
    REQUIRE(atTheEnd);
    swipe.isInertial = true;
    move();
    move();
    CHECK(rig.chosen() == atTheEnd);
}

TEST_CASE("Tab goes through the picker, and all that a held arrow key changes is one step to undo")
{
    static int heldKey = 0;
    const juce::ScopedValueSetter keys{ColourPicker::isKeyDown, +[](int keyCode) { return keyCode == heldKey; }};
    PickerPage rig;
    rig.openPicker();
    for (const juce::String slider : {"Hue", "Saturation", "Brightness"}) {
        CAPTURE(slider);
        rig.type(juce::KeyPress::tabKey);
        auto& focused = find<juce::Slider>(rig.page, slider);
        REQUIRE(focused.hasKeyboardFocus(false));
        const auto before = rig.app.editor.snapshot();
        const auto value = focused.getValue();
        const auto away = value > focused.getMaximum() / 2 ? juce::KeyPress::leftKey : juce::KeyPress::rightKey;
        heldKey = away;
        rig.type(away);
        test::letTimeGoBy(500); // Some systems wait that long before they repeat a key.
        for (int repeat = 0; repeat < 5; ++repeat)
            rig.type(away);
        CHECK(std::abs(focused.getValue() - value) == 6);
        heldKey = 0;
        test::letTimeGoBy(700);
        CHECK_FALSE(rig.workspace.hasOpenUndoGroup());
        rig.workspace.undo();
        rig.deliver();
        CHECK(rig.app.editor.snapshot() == before);
        CHECK(focused.getValue() == value);
    }
    rig.type(juce::KeyPress::tabKey);
    CHECK(rig.buttonThatSays("Randomize").hasKeyboardFocus(false));
}

TEST_CASE("a drag while the song plays is one step to undo, and the song plays on")
{
    PickerPage rig;
    rig.openPicker();
    rig.workspace.togglePlay();
    rig.run(1);
    rig.press("Hue");
    for (const int distance : {-60, 0, 60}) {
        rig.moveTo(distance);
        rig.runSteps(3);
        rig.deliver();
    }
    rig.release(60);
    CHECK(rig.workspace.isPlaying());
    CHECK(rig.chosen());
    rig.workspace.undo();
    CHECK(rig.app.editor.snapshot() == rig.before);
}

TEST_CASE("a drag during a recording belongs to the recording, and one Undo takes back both")
{
    PickerPage rig;
    rig.openPicker();
    rig.workspace.setRecordOn(true);
    rig.workspace.togglePlay();
    rig.run(1);
    REQUIRE(rig.workspace.isRecording());
    const auto key = rig.workspace.pressKey(Pitch{72});
    rig.press("Hue");
    rig.moveTo(-60);
    rig.runSteps(2);
    rig.moveTo(60);
    rig.workspace.letGo(key);
    rig.release(60);
    CHECK(rig.workspace.isRecording());
    CHECK(rig.chosen());
    rig.workspace.undo();
    rig.deliver();
    CHECK(rig.app.editor.snapshot() == rig.before);
}

TEST_CASE("a drag while a chord is held goes on, and the next key still joins the chord")
{
    PickerPage rig;
    rig.workspace.setWriting(true);
    rig.workspace.tapSlot({4, 0});
    rig.deliver();
    rig.openPicker();
    const auto first = rig.workspace.pressKey(Pitch{48});
    rig.clock += std::chrono::milliseconds{300};
    SUBCASE("with a key that still waits")
    {
        rig.workspace.setVelocity(Velocity{40});
        const auto second = rig.workspace.pressKey(Pitch{52});
        REQUIRE(rig.workspace.hasWaitingKeys());
        rig.press("Hue");
        rig.moveTo(-60);
        CHECK(rig.workspace.hasWaitingKeys());
        rig.moveTo(60);
        rig.clock += std::chrono::milliseconds{200};
        rig.workspace.letGo(second);
    }
    SUBCASE("with a key that comes later")
    {
        rig.press("Hue");
        rig.moveTo(-60);
        rig.moveTo(60);
        rig.workspace.letGo(rig.workspace.pressKey(Pitch{52}));
    }
    const auto last = rig.colour();
    rig.moveTo(30);
    CHECK(rig.colour() != last);
    rig.release(30);
    rig.workspace.letGo(first);
    REQUIRE(rig.noteAt(4, 0));
    REQUIRE(rig.noteAt(5, 0));
    CHECK(rig.noteAt(4, 0)->pitch == Pitch{48});
    CHECK(rig.noteAt(5, 0)->pitch == Pitch{52});
}

TEST_CASE("another song that opens during a drag keeps its own colour")
{
    PickerPage rig;
    rig.openPicker();
    rig.press("Hue");
    rig.moveTo(50);
    auto song = makeNewSong();
    song.instruments.front().colour = green;
    REQUIRE(rig.workspace.openSong(song).ok());
    SUBCASE("before the picker has heard of it") {}
    SUBCASE("and the picker has heard of it")
    {
        rig.deliver();
        CHECK(find<juce::Slider>(rig.page, "Hue").getValue() == std::round(360 * juce::Colour{55, 201, 113}.getHue()));
    }
    rig.moveTo(-50);
    rig.release(-50);
    CHECK(rig.chosen() == green);
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("with Track Lock, the notes on the track have the colour of its instrument, and no others")
{
    PickerPage rig;
    REQUIRE(rig.workspace.change(switchTrackLockOn(makeNewSong().instruments.front())));
    constexpr SlotPosition onAnotherTrack{4, 9};
    rig.workspace.tapSlot(PickerPage::start);
    rig.deliver();
    const auto number = rig.workspace.instrument();
    REQUIRE(number == InstrumentNumber{PickerPage::start.track + 1});
    REQUIRE(rig.workspace.change(setInstrumentColour(number, green)));
    rig.deliver();
    CHECK(difference(rig.borderOfNote(), juce::Colour{55, 201, 113}) <= 2);
    CHECK(difference(rig.borderOfNote(onAnotherTrack), look::instrumentColour(onAnotherTrack.track + 1)) <= 2);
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
    find(rig.page, "Instrument Edit").onClick(); // As a screen reader presses it. The mouse cannot get there.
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

// Draws the page with a bright and a dark instrument colour, with and without the Edit panel, when this names a folder:
//   ICONSEQUENCE_PICTURES=/tmp/pictures app_shell_tests -tc="pictures of the pencil on the number"
TEST_CASE("pictures of the pencil on the number")
{
    const auto folder = juce::SystemStats::getEnvironmentVariable("ICONSEQUENCE_PICTURES", {});
    if (folder.isEmpty())
        return;
    look::AppLookAndFeel style;
    juce::LookAndFeel::setDefaultLookAndFeel(&style);
    const juce::ScopeGuard usualStyle{[] { juce::LookAndFeel::setDefaultLookAndFeel(nullptr); }};
    for (const auto size : {juce::Point{960, 600}, juce::Point{1280, 800}})
        for (const auto& [name, colour] : {std::pair{"bright", green}, std::pair{"dark", OwnColour{40, 20, 90}}}) {
            PickerPage rig;
            rig.page.setSize(size.x, size.y);
            REQUIRE(rig.workspace.change(setInstrumentColour(InstrumentNumber{1}, colour)));
            rig.deliver();
            const auto start = "pencil-" + juce::String{name} + "-", end = "-" + juce::String{size.x} + ".png";
            const auto save = [&](const juce::String& shown) {
                CHECK(savePicture(rig.page, juce::File{folder}.getChildFile(start + shown + end)).wasOk());
            };
            save("closed");
            rig.clickButton("Instrument Edit");
            rig.clickPickerEdit();
            save("open");
            find<SynthPage>(rig.page, "Edit instrument").show(SynthPage::Shows::sounds);
            rig.deliver();
            save("list");
        }
}

TEST_CASE("a slider that is held changes nothing in another song, also when the colour there is the same")
{
    PickerPage rig;
    rig.openPicker();
    rig.press("Hue");
    SongAside other(rig.app.editor.song());
    rig.workspace.swapSong(other);
    rig.deliver();
    REQUIRE(rig.isPickerOpen());
    const auto untouched = rig.app.editor.snapshot();
    rig.moveTo(40);
    rig.release(40);
    CHECK(rig.app.editor.snapshot() == untouched);
    rig.press("Hue");
    rig.moveTo(60);
    rig.release(60);
    CHECK_FALSE(rig.app.editor.snapshot() == untouched);
}
