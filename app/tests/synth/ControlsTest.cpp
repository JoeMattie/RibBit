#include "HiddenWindow.h"
#include "SynthRig.h"

using namespace iconsequence;
using test::Pointer;
using test::SynthRig;

namespace {
const juce::KeyPress up{juce::KeyPress::upKey};
const juce::KeyPress down{juce::KeyPress::downKey};
const juce::KeyPress returnKey{juce::KeyPress::returnKey};

int undoStepsIn(Editor& editor)
{
    int steps = 0;
    while (editor.undo())
        ++steps;
    for (int step = 0; step < steps; ++step)
        editor.redo();
    return steps;
}

// The settings that differ between two sounds.
std::vector<std::string> changedSettings(const Instrument& before, const Instrument& after)
{
    std::vector<std::string> changed;
    for (const auto& [id, value] : after.controls)
        if (const auto old = before.controls.find(id); old == before.controls.end() || old->second != value)
            changed.push_back(id);
    return changed;
}

// Changes a control the way a person would: a tap on another button, or a drag to where there is room.
void changeByHand(SynthRig& rig, const ControlInfo& info)
{
    const auto value = rig.instrument.value(info);
    if (auto* choices = rig.choices(info.id)) {
        const auto other = static_cast<size_t>(value == 0 ? 1 : 0);
        const auto name =
            juce::String::fromUTF8(info.choices[other].name.data(), static_cast<int>(info.choices[other].name.size()));
        for (auto* child : choices->getChildren())
            if (auto* button = dynamic_cast<juce::Button*>(child); button->getButtonText() == name)
                button->onClick();
        return;
    }
    auto* tile = rig.tile(info.id);
    REQUIRE(tile != nullptr);
    Pointer pointer{*tile};
    pointer.press();
    pointer.moveBy(0, value == info.highest ? 60.0f : -60.0f);
    pointer.release();
}
} // namespace

TEST_CASE("every control in the real table is on the page and changes its own setting only")
{
    SynthRig rig{controlTable(), builtInPresets()};
    rig.openPage();
    for (const auto& info : controlTable()) {
        if (!info.hasKnob)
            continue;
        CAPTURE(info.id);
        if (info.shownWhen) {
            rig.instrument.set(controlInfo(info.shownWhen->control), info.shownWhen->value);
            rig.settle();
        }
        const auto before = rig.sound();
        changeByHand(rig, info);
        CHECK(changedSettings(before, rig.sound()) == std::vector{std::string{info.id}});
        const auto value = rig.instrument.value(info);
        CHECK(value >= info.lowest);
        CHECK(value <= info.highest);
    }
}

TEST_CASE("a control that does nothing yet has no knob on the page")
{
    SynthRig rig{controlTable(), builtInPresets()};
    rig.openPage();
    for (const auto sync : {0, 1}) { // Each of the two lengths depends on it.
        rig.instrument.set(controlInfo(Control::lengthSync), sync);
        rig.settle();
        for (const std::string id : {"length_sync", "length_ms", "length_steps"}) {
            CAPTURE(id);
            CHECK(rig.tile(id) == nullptr);
            CHECK(rig.choices(id) == nullptr);
        }
    }
}

TEST_CASE("a setting without a knob stays in a sound that is chosen, changed and saved")
{
    const std::map<std::string, ControlValue> length{
        {"length_sync", "on"}, {"length_ms", 250.0}, {"length_steps", "4_steps"}};
    SynthRig rig{controlTable(), builtInPresets()};
    REQUIRE(rig.own.save({{.name = "Short", .isDrum = false, .controls = length}}).ok());
    rig.openPage(SynthPage::Shows::sounds);
    const auto choose = [&](const char* name) {
        test::press(*rig.page, name);
        rig.settle();
    };
    const auto checkLength = [&](const Instrument& sound) {
        for (const auto& [id, value] : length) {
            CAPTURE(id);
            REQUIRE(sound.controls.contains(id));
            CHECK(sound.controls.at(id) == value);
        }
    };
    choose("Short");
    checkLength(rig.sound());

    rig.instrument.set(controlInfo(Control::release), 200);
    checkLength(rig.sound());
    REQUIRE(rig.instrument.saveAs("Shorter").ok());
    rig.settle();
    REQUIRE(rig.own.all().size() == 2);
    for (const auto& own : rig.own.all())
        checkLength(own.sound);

    choose("Short");
    choose("Shorter");
    checkLength(rig.sound());
    CHECK(rig.valueOf("release") == doctest::Approx(200));
}

TEST_CASE("a control that is added to the table appears without new code")
{
    std::vector<ControlInfo> table{test::smallTable().begin(), test::smallTable().end()};
    table.push_back({.control = static_cast<Control>(250),
                     .id = "sparkle",
                     .name = "Sparkle",
                     .group = "New",
                     .explanation = "Nobody knows yet.",
                     .unit = "sparks",
                     .highest = 100,
                     .defaultValue = 10});
    SynthRig rig{table};
    rig.openPage();
    auto* tile = rig.tile("sparkle");
    REQUIRE(tile != nullptr);
    CHECK(tile->getTitle() == "New Sparkle");
    CHECK(tile->getTooltip().contains("Nobody knows yet."));
    changeByHand(rig, table.back());
    CHECK(rig.valueOf("sparkle") > 10);
}

TEST_CASE("every control has a name for screen readers and a tooltip")
{
    SynthRig rig{controlTable(), builtInPresets()};
    REQUIRE(rig.instrument.saveAs("Mine").ok()); // Also shows the buttons for own sounds.
    rig.openPage();
    test::press(rig.page->titleRow(), "Save as");
    int checked = 0;
    const std::function<void(juce::Component&)> check = [&](juce::Component& parent) {
        for (auto* child : parent.getChildren()) {
            const auto isControl = dynamic_cast<ControlTile*>(child) || dynamic_cast<juce::Button*>(child);
            if (isControl && child->isVisible()) {
                CHECK(test::nameOf(*child).isNotEmpty());
                CAPTURE(test::nameOf(*child));
                CHECK(dynamic_cast<juce::TooltipClient&>(*child).getTooltip().isNotEmpty());
                ++checked;
            }
            check(*child);
        }
    };
    check(*rig.page);
    check(rig.page->titleRow());
    CHECK(checked > 50);
}

TEST_CASE("one drag is one undo step, and the page follows undo and redo")
{
    SynthRig rig;
    rig.openPage();
    auto* tile = rig.tile("tune");
    Pointer pointer{*tile};
    pointer.press();
    for (int movement = 0; movement < 20; ++movement) {
        pointer.moveBy(0, -5);
        rig.settle();
    }
    pointer.release();
    const auto reached = rig.valueOf("tune");
    CHECK(reached > 5);
    CHECK(undoStepsIn(rig.app.editor) == 1);

    rig.app.workspace.undo();
    rig.settle();
    CHECK(rig.valueOf("tune") == 0);
    CHECK(rig.sound() == test::smallPresets()[0].sound);
    rig.app.workspace.redo();
    rig.settle();
    CHECK(rig.valueOf("tune") == reached);
}

TEST_CASE("undo in the middle of a drag sticks, and the rest of the drag is a step of its own")
{
    SynthRig rig;
    rig.openPage();
    Pointer pointer{*rig.tile("tune")};
    pointer.press();
    pointer.moveBy(0, -60);
    rig.app.workspace.undo();
    CHECK(rig.valueOf("tune") == 0);
    pointer.moveBy(0, 40);
    pointer.release();
    CHECK(rig.valueOf("tune") < 0);
    CHECK(undoStepsIn(rig.app.editor) == 1);
}

TEST_CASE("two fingers on two controls make one undo step between them")
{
    SynthRig rig;
    rig.openPage();
    Pointer first{*rig.tile("tune")};
    Pointer second{*rig.tile("fade")};
    first.press();
    second.press();
    first.moveBy(0, -60);
    second.moveBy(0, -60);
    first.release();
    second.moveBy(0, -10);
    second.release();
    CHECK(undoStepsIn(rig.app.editor) == 1);
}

TEST_CASE("limits hold however far a control is dragged, turned or stepped")
{
    SynthRig rig;
    rig.openPage();
    for (const auto* id : {"tune", "brightness", "fade", "speed"}) {
        CAPTURE(id);
        const auto& info = test::smallTableControl(id);
        Pointer pointer{*rig.tile(id)};
        pointer.press();
        pointer.moveBy(0, -5000);
        CHECK(rig.valueOf(id) == doctest::Approx(info.highest));
        pointer.moveBy(0, 9000);
        CHECK(rig.valueOf(id) == doctest::Approx(info.lowest));
        pointer.release();
        for (int press = 0; press < 5; ++press)
            CHECK(rig.tile(id)->keyPressed(down));
        pointer.turnWheel(-5);
        CHECK(rig.valueOf(id) == doctest::Approx(info.lowest));
    }
}

TEST_CASE("the wheel and the arrow keys move a control by a step, and a short burst is one undo step")
{
    SynthRig rig;
    rig.openPage();
    auto* tile = rig.tile("tune");
    for (int press = 0; press < 3; ++press)
        CHECK(tile->keyPressed(up));
    CHECK(rig.valueOf("tune") == 3);
    test::wait(400);
    CHECK(undoStepsIn(rig.app.editor) == 1);

    Pointer{*tile}.turnWheel(2);
    CHECK(rig.valueOf("tune") == 5);
    test::wait(400);
    CHECK(undoStepsIn(rig.app.editor) == 2);
}

TEST_CASE("a value can be typed")
{
    SynthRig rig;
    rig.openPage();
    auto* tile = rig.tile("fade");
    CHECK(tile->keyPressed(juce::KeyPress{'2', {}, '2'}));
    REQUIRE(tile->isTyping());
    auto& editor = test::find<juce::TextEditor>(*tile, tile->getTitle());

    SUBCASE("and Return takes it")
    {
        editor.setText("2 s");
        editor.keyPressed(returnKey);
        rig.settle();
        CHECK(rig.valueOf("fade") == 2000);
        CHECK(undoStepsIn(rig.app.editor) == 1);
    }
    SUBCASE("and Escape leaves it as it was")
    {
        editor.setText("2 s");
        CHECK(test::typeKey(editor, juce::KeyPress{juce::KeyPress::escapeKey}));
        rig.settle();
        CHECK(rig.valueOf("fade") == 50);
    }
    SUBCASE("and nonsense changes nothing")
    {
        editor.setText("loud");
        editor.keyPressed(returnKey);
        rig.settle();
        CHECK(rig.valueOf("fade") == 50);
    }
    CHECK_FALSE(tile->isTyping());
}

TEST_CASE("looking at a value without typing does not round it")
{
    SynthRig rig;
    rig.openPage();
    auto* tile = rig.tile("fade");
    rig.instrument.set(tile->control(), 1234.5);
    tile->startTyping();
    test::find<juce::TextEditor>(*tile, tile->getTitle()).keyPressed(returnKey);
    rig.settle();
    CHECK_FALSE(tile->isTyping());
    CHECK(rig.valueOf("fade") == 1234.5);
}

TEST_CASE("a tap types, but the first half of a double tap does not")
{
    SynthRig rig;
    rig.instrument.load(test::smallPresets()[1].sound); // Tune is -12.
    rig.openPage();
    auto* tile = rig.tile("tune");
    rig.instrument.set(tile->control(), 7);

    Pointer pointer{*tile};
    pointer.doubleTap();
    CHECK(rig.valueOf("tune") == -12);
    test::wait(400);
    CHECK_FALSE(tile->isTyping());

    pointer.waitAfterPress(1000);
    pointer.tap();
    CHECK_FALSE(tile->isTyping());
    test::wait(400);
    CHECK(tile->isTyping());
}

namespace {
constexpr int millisecondsUntilFieldOpens = 280;

// A page on which Tune is 7 and would go back to -12.
struct TurnedTune : SynthRig {
    TurnedTune()
    {
        instrument.load(test::smallPresets()[1].sound);
        openPage();
        tune = tile("tune");
        instrument.set(tune->control(), 7);
        settle();
    }
    ~TurnedTune() { juce::MouseEvent::setDoubleClickTimeout(timeBefore); }

    const int timeBefore = juce::MouseEvent::getDoubleClickTimeout();
    ControlTile* tune = nullptr;
};
} // namespace

TEST_CASE("a second press in the double-click time of the system goes back to the preset, also when the field is open")
{
    struct Case {
        double (*systemTime)();
        int waited; // From press to press, in milliseconds.
        bool goesBack;
    };
    constexpr auto usual = [] { return 500.0; };
    constexpr auto quick = [] { return 250.0; };
    for (const auto& [systemTime, waited, goesBack] :
         {Case{usual, 200, true}, Case{usual, 350, true}, Case{usual, 600, false}, Case{quick, 200, true},
          Case{quick, 350, false}, Case{quick, 600, false}}) {
        CAPTURE(systemTime());
        CAPTURE(waited);
        TurnedTune rig;
        useSystemDoubleClickTime(systemTime);
        Pointer pointer{*rig.tune};
        pointer.tap();
        if (waited > millisecondsUntilFieldOpens) {
            test::wait(400);
            REQUIRE(rig.tune->isTyping());
        }

        pointer.waitAfterPress(waited);
        pointer.tap();
        CHECK(rig.valueOf("tune") == (goesBack ? -12 : 7));
        CHECK(rig.tune->isTyping() == !goesBack);
        test::wait(400);
        CHECK(rig.tune->isTyping() == !goesBack); // The second press opens no field of its own.
        CHECK(undoStepsIn(rig.app.editor) == (goesBack ? 3 : 2));
    }
}

TEST_CASE("a second press beside the open field goes back to the preset too")
{
    TurnedTune rig;
    useSystemDoubleClickTime([] { return 500.0; });
    Pointer pointer{*rig.tune};
    pointer.tap();
    test::wait(400);
    REQUIRE(rig.tune->isTyping());
    pointer.waitAfterPress(350);
    pointer.press({10, 8}); // On the name of the control.
    pointer.release();
    CHECK(rig.valueOf("tune") == -12);
    test::wait(400);
    CHECK_FALSE(rig.tune->isTyping());
}

TEST_CASE("a press in the field after typing is for the field, however slow a double click may be")
{
    TurnedTune rig;
    useSystemDoubleClickTime([] { return 2000.0; });
    Pointer pointer{*rig.tune};
    pointer.tap();
    test::wait(400);
    REQUIRE(rig.tune->isTyping());
    test::find<juce::TextEditor>(*rig.tune, rig.tune->getTitle()).insertTextAtCaret("5");
    rig.settle();
    pointer.waitAfterPress(1500);
    pointer.tap();
    CHECK(rig.tune->isTyping());
    CHECK(rig.valueOf("tune") == 7);
}

TEST_CASE("a slow double click with the mouse closes the field and goes back to the preset")
{
    TurnedTune rig;
    test::HiddenWindow window{*rig.page};
    useSystemDoubleClickTime([] { return 500.0; });
    constexpr juce::int64 start = 1'000'000;
    window.click(*rig.tune, start);
    test::wait(400);
    REQUIRE(rig.tune->isTyping());
    CHECK(rig.tune->hasKeyboardFocus(true));

    SUBCASE("after 350 ms")
    {
        window.click(*rig.tune, start + 350);
        test::wait(400);
        CHECK(rig.valueOf("tune") == -12);
        CHECK_FALSE(rig.tune->isTyping());
        CHECK(rig.tune->hasKeyboardFocus(false));

        window.click(*rig.tune, start + 2000); // The mouse still works as before.
        test::wait(400);
        CHECK(rig.tune->isTyping());
    }
    SUBCASE("after 600 ms it is a click into the field")
    {
        window.click(*rig.tune, start + 600);
        test::wait(400);
        CHECK(rig.valueOf("tune") == 7);
        CHECK(rig.tune->isTyping());
        auto& field = test::find<juce::TextEditor>(*rig.tune, rig.tune->getTitle());
        CHECK(field.getHighlightedRegion().isEmpty()); // All of it was selected before.
    }
}

TEST_CASE("a second press that moves turns the control from where it is")
{
    TurnedTune rig;
    Pointer pointer{*rig.tune};
    pointer.tap();
    pointer.waitAfterPress(100);
    pointer.press();
    pointer.moveBy(0, -60);
    pointer.release();
    CHECK(rig.valueOf("tune") > 7);
}

TEST_CASE("two quick taps on two controls are no double tap")
{
    TurnedTune rig;
    rig.page->setVisible(true);
    const auto centreOf = [&](ControlTile& tile) {
        return rig.page->getLocalPoint(&tile, tile.getLocalBounds().getCentre()).toFloat();
    };
    Pointer pointer{*rig.page};
    for (auto* tile : {rig.tile("fade"), rig.tune}) {
        pointer.waitAfterPress(100);
        pointer.press(centreOf(*tile));
        pointer.release();
    }
    CHECK(rig.valueOf("tune") == 7);
    test::wait(400);
    CHECK(rig.tune->isTyping());
}

TEST_CASE("movement that only arrives with the release still counts")
{
    SynthRig rig;
    rig.openPage();
    auto* tile = rig.tile("tune");

    SUBCASE("after a drag")
    {
        Pointer pointer{*tile};
        pointer.press();
        pointer.moveBy(0, -60);
        const auto before = rig.valueOf("tune");
        pointer.releaseAfter(0, -60);
        CHECK(rig.valueOf("tune") > before);
        rig.app.workspace.undo();
        CHECK(rig.valueOf("tune") == 0); // Still one step.
    }
    SUBCASE("without any movement before it")
    {
        Pointer pointer{*tile};
        pointer.press();
        pointer.releaseAfter(0, -60);
        CHECK(rig.valueOf("tune") > 0);
        test::wait(400);
        CHECK_FALSE(tile->isTyping()); // It was no tap.
    }
    SUBCASE("on a control that a tap would switch")
    {
        Pointer pointer{*rig.tile("sync")};
        pointer.press();
        pointer.releaseAfter(0, 60); // It is off, and down is further off.
        CHECK(rig.valueOf("sync") == 0);
    }
}

TEST_CASE("a tap switches a control with two choices, and the controls that hang on it change places")
{
    SynthRig rig;
    rig.openPage();
    CHECK(rig.tile("speed") != nullptr);
    CHECK(rig.tile("length") == nullptr);

    Pointer{*rig.tile("sync")}.tap();
    rig.settle();
    CHECK(rig.valueOf("sync") == 1);
    CHECK(rig.tile("speed") == nullptr);
    CHECK(rig.tile("length") != nullptr);

    rig.app.workspace.undo();
    rig.settle();
    CHECK(rig.tile("speed") != nullptr);
    CHECK(rig.tile("length") == nullptr);
}

TEST_CASE("choices are stored by name, and the buttons show the one that is chosen")
{
    SynthRig rig;
    rig.openPage();
    test::press(*rig.page, "Tone Saw");
    rig.settle();
    CHECK(std::get<std::string>(rig.sound().controls.at("tone")) == "saw");
    CHECK(test::buttonNamed(*rig.page, "Tone Saw").getToggleState());
    CHECK_FALSE(test::buttonNamed(*rig.page, "Tone Square").getToggleState());

    CHECK(rig.choices("tone")->keyPressed(juce::KeyPress{juce::KeyPress::rightKey}));
    CHECK(std::get<std::string>(rig.sound().controls.at("tone")) == "a");
}

TEST_CASE("a setting from a newer app shows nothing and is kept until it is changed")
{
    SynthRig rig;
    auto newer = test::smallPresets()[0].sound;
    newer.name = "From the future";
    newer.controls = {{"tone", "crystal"}, {"fade", UnknownValue{"[1, 2]"}}, {"unheard_of", 3.0}};
    rig.instrument.load(newer);
    rig.openPage();
    rig.settle();
    CHECK(rig.sound() == newer);
    CHECK_FALSE(rig.instrument.isReadable(test::smallTableControl("fade")));
    for (const auto& choice : test::smallTableControl("tone").choices)
        CHECK_FALSE(test::buttonNamed(*rig.page, "Tone " + juce::String{std::string{choice.name}}).getToggleState());

    changeByHand(rig, test::smallTableControl("tune"));
    REQUIRE(rig.instrument.saveAs("Mine").ok());
    CHECK(rig.own.all()[0].sound.controls.at("fade") == newer.controls.at("fade"));
    CHECK(rig.own.all()[0].sound.controls.at("tone") == newer.controls.at("tone"));
    CHECK(rig.own.all()[0].sound.controls.at("unheard_of") == newer.controls.at("unheard_of"));

    changeByHand(rig, test::smallTableControl("fade"));
    CHECK(rig.instrument.isReadable(test::smallTableControl("fade")));
}
