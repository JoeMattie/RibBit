// One notch of the mouse wheel changes a value by exactly 1, with the pointer over its slider or over its number. Every
// event goes the whole way through JUCE, on the whole page.

#include "../DoubleClickTime.h"
#include "../TimeGoesBy.h"
#include "PageWithButtons.h"
#include "controls/NumberControl.h"
#include "mixer/VolumeControl.h"

#include <vector>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

struct Value {
    const char* name;
    int lowest, highest;
    std::function<int(const Rig&)> amount;
    bool isInMixer = false, hasNumber = true;
};

int velocityOf(const Rig& rig)
{
    constexpr auto note = PageWithButtons::start;
    return rig.noteAt(note.track, note.step)->velocity.value();
}
int tempoOf(const Rig& rig)
{
    return rig.app.editor.song().tempo.value();
}
int shuffleOf(const Rig& rig)
{
    return rig.app.editor.song().shuffle.value();
}
int masterOf(const Rig& rig)
{
    return rig.app.editor.song().masterVolume.value();
}
int volumeOf(const Rig& rig)
{
    return rig.app.listeningVolume.now().value();
}
int thirdTrackOf(const Rig& rig)
{
    return rig.app.editor.song().tracks[2].volume.value();
}

const Value velocity{"Velocity", 1, 127, velocityOf}, tempo{"Tempo", 40, 280, tempoOf},
    shuffle{"Shuffle %", 0, 100, shuffleOf};
const std::vector<Value> besideSliders{velocity, tempo, shuffle};
const std::vector<Value> valuesOfSong{velocity,
                                      tempo,
                                      shuffle,
                                      {"Master volume", 0, 100, masterOf, true},
                                      {"Track 3 volume", 0, 100, thirdTrackOf, true}};
const std::vector<Value> allValues = [] { // Playback Volume is only for listening, so Undo does not know it.
    auto values = valuesOfSong;
    values.push_back({.name = "Playback Volume", .lowest = 0, .highest = 100, .amount = volumeOf, .hasNumber = false});
    return values;
}();

constexpr float oneNotch = 60.0f / 256.0f; // As JUCE reports it on Windows.
constexpr float onePoint = 0.5f / 256.0f;  // Of a trackpad.
constexpr int atFirst = 50, longerThanPause = 750;

struct WheelPage : PageWithButtons {
    explicit WheelPage(Value valueToTurn) : value(std::move(valueToTurn))
    {
        if (value.isInMixer)
            clickButton("Mixer");
        if (value.hasNumber && !value.isInMixer)
            clickButton(value.name);
        set(atFirst);
        checkThatItIs(atFirst);
    }

    juce::Slider& slider() { return find<juce::Slider>(page, value.name); }
    juce::Label& number() { return find<juce::Label>(page, juce::String(value.name) + " number"); }
    std::vector<juce::Component*> places()
    {
        std::vector<juce::Component*> all{&slider()};
        if (value.hasNumber)
            all.push_back(&number());
        return all;
    }

    void set(int amount)
    {
        if (value.hasNumber)
            number().setText(juce::String(amount), juce::sendNotificationSync);
        else
            slider().setValue(amount, juce::sendNotificationSync);
        settle();
    }
    void turn(const juce::Component& over, const juce::MouseWheelDetails& wheel)
    {
        window.turnWheelAt(over, over.getLocalBounds().toFloat().getCentre(), wheel, time += 10);
        settle();
    }
    void turnByOne(const juce::Component& over, int upOrDown) // 1 or -1.
    {
        turn(over, {0.0f, oneNotch * static_cast<float>(upOrDown), false, false, false});
    }
    void undo()
    {
        workspace.undo();
        settle();
    }
    void settle()
    {
        deliverMessages();
        deliverChanges();
    }

    void checkThatItIs(int amount)
    {
        CHECK(value.amount(*this) == amount);
        CHECK(juce::roundToInt(slider().getValue()) == amount);
        if (value.hasNumber)
            CHECK(number().getText().getIntValue() == amount);
    }

    const Value value;
    const DoubleClickTime doubleClickTime{500};
};

struct Behind : juce::Component { // Such as a list that scrolls.
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override { ++turns; }
    int turns = 0;
};

} // namespace

TEST_CASE("one notch of the wheel over a slider or over its number changes the value by exactly 1")
{
    for (const auto& value : allValues) {
        CAPTURE(value.name);
        WheelPage rig{value};
        for (auto* over : rig.places()) {
            rig.turnByOne(*over, 1);
            rig.checkThatItIs(atFirst + 1);
            rig.turnByOne(*over, -1);
            rig.checkThatItIs(atFirst);
            rig.turnByOne(*over, -1);
            rig.checkThatItIs(atFirst - 1);
            rig.turn(*over, {0.0f, -oneNotch, true, false, false}); // Where the pages scroll the other way round.
            rig.checkThatItIs(atFirst);
        }
    }
}

TEST_CASE("with Shift, one notch does the same, and a wheel that goes to the right turns every value up")
{
    struct Way {
        const char* name;
        int keys;
        float x, y; // As JUCE reports one notch. To the right is negative.
    };
    const std::vector<Way> ways{{"Shift on Windows", juce::ModifierKeys::shiftModifier, 0.0f, oneNotch},
                                {"Shift on a Mac", juce::ModifierKeys::shiftModifier, oneNotch, 0.0f},
                                {"to the right", juce::ModifierKeys::noModifiers, -oneNotch, 0.0f}};
    for (const auto& value : allValues) {
        WheelPage rig{value};
        for (const auto& way : ways) {
            CAPTURE(value.name);
            CAPTURE(way.name);
            rig.window.changeKeys(way.keys);
            for (auto* over : rig.places()) {
                rig.turn(*over, {way.x, way.y, false, false, false});
                rig.checkThatItIs(atFirst + 1);
                rig.turn(*over, {-way.x, -way.y, false, false, false});
                rig.checkThatItIs(atFirst);
                rig.turn(*over, {way.x, way.y, true, false, false}); // Where the pages scroll the other way round.
                rig.checkThatItIs(atFirst - 1);
                rig.turn(*over, {-way.x, -way.y, true, false, false});
                rig.checkThatItIs(atFirst);
            }
        }
    }
}

TEST_CASE("48 points of a trackpad change a value by 1, and what runs on after them does not count")
{
    for (const auto& value : allValues) {
        CAPTURE(value.name);
        WheelPage rig{value};
        for (auto* over : rig.places()) {
            for (const float points : {1.0f, 16.0f, 30.0f}) {
                rig.turn(*over, {0.0f, -points * onePoint, false, true, false});
                rig.checkThatItIs(atFirst);
            }
            rig.turn(*over, {0.0f, -onePoint, false, true, false});
            rig.checkThatItIs(atFirst - 1);
            rig.turn(*over, {0.0f, -100 * onePoint, false, true, true});
            rig.checkThatItIs(atFirst - 1);
            rig.turn(*over, {0.0f, 48 * onePoint, false, true, false});
            rig.checkThatItIs(atFirst);
        }
    }
}

TEST_CASE("one run of the wheel is one step to undo, and a pause ends it")
{
    for (const auto& value : valuesOfSong) {
        CAPTURE(value.name);
        WheelPage rig{value};
        rig.turnByOne(rig.slider(), 1);
        rig.turnByOne(rig.number(), 1);
        rig.turnByOne(rig.slider(), 1);
        rig.checkThatItIs(atFirst + 3);
        letTimeGoBy(longerThanPause);
        rig.turnByOne(rig.number(), 1);
        rig.checkThatItIs(atFirst + 4);

        rig.undo();
        rig.checkThatItIs(atFirst + 3);
        rig.undo();
        rig.checkThatItIs(atFirst);
        rig.workspace.redo();
        rig.settle();
        rig.checkThatItIs(atFirst + 3);
    }
}

namespace {
/// A press on the slider at 60 and a drag from there to 90.
void drag(WheelPage& rig, const std::function<void()>& onTheWay, const std::function<void()>& atItsEnd)
{
    auto& slider = rig.slider();
    const auto placeOf = [&slider](int amount) {
        if (slider.isVertical())
            return juce::Point{static_cast<float>(slider.getWidth()) / 2, slider.getPositionOfValue(amount)};
        return juce::Point{static_cast<float>(slider.getPositionOfValue(amount)),
                           static_cast<float>(slider.getHeight()) / 2};
    };
    rig.window.pressAt(slider, placeOf(60), rig.time += 1000);
    rig.window.dragTo(slider, placeOf(70), rig.time += 10);
    onTheWay();
    rig.window.dragTo(slider, placeOf(90), rig.time += 10);
    atItsEnd();
    rig.window.releaseAt(slider, placeOf(90), rig.time += 10);
    rig.settle();
}
constexpr auto nothing = [] {};
} // namespace

TEST_CASE("what a hand does right after the wheel is a step of its own")
{
    struct Way {
        const char* name;
        std::function<void(WheelPage&)> change;
    };
    const std::vector<Way> ways{
        {"a typed number", [](auto& rig) { rig.set(77); }},
        {"an arrow key", [](auto& rig) { rig.slider().keyPressed(juce::KeyPress{juce::KeyPress::upKey}); }},
        {"a drag", [](auto& rig) { drag(rig, nothing, nothing); }},
        {"a drag that rests for a while",
         [](auto& rig) { drag(rig, [] { letTimeGoBy(longerThanPause); }, nothing); }}};
    for (const auto& value : besideSliders)
        for (const auto& way : ways) {
            CAPTURE(value.name);
            CAPTURE(way.name);
            WheelPage rig{value};
            rig.turnByOne(rig.slider(), 1);
            way.change(rig);
            CHECK(value.amount(rig) > atFirst + 1);
            rig.undo();
            rig.checkThatItIs(atFirst + 1);
            rig.undo();
            rig.checkThatItIs(atFirst);
        }
}

TEST_CASE("Escape during a drag right after the wheel takes back only the drag")
{
    for (const auto& value : besideSliders) {
        CAPTURE(value.name);
        WheelPage rig{value};
        rig.turnByOne(rig.slider(), 1);
        drag(rig, nothing, [&rig, &value] {
            CHECK(value.amount(rig) > atFirst + 1);
            rig.type(juce::KeyPress::escapeKey);
        });
        rig.checkThatItIs(atFirst + 1);
    }
}

TEST_CASE("the wheel over Velocity makes a step for each note")
{
    WheelPage rig{velocity};
    constexpr SlotPosition other{4, 9};
    rig.put(other.track, other.step, noteWith(67, 80));
    rig.turnByOne(rig.slider(), 1);
    rig.workspace.tapSlot(other);
    rig.turnByOne(rig.slider(), 1);
    CHECK(velocity.amount(rig) == atFirst + 1);
    CHECK(rig.noteAt(other.track, other.step)->velocity == Velocity{81});

    rig.undo();
    CHECK(velocity.amount(rig) == atFirst + 1);
    CHECK(rig.noteAt(other.track, other.step)->velocity == Velocity{80});
    rig.undo();
    CHECK(velocity.amount(rig) == atFirst);
}

TEST_CASE("the wheel leaves a number alone while somebody types there")
{
    for (const auto& value : valuesOfSong) {
        CAPTURE(value.name);
        WheelPage rig{value};
        auto& number = rig.number();
        rig.clickAt(number, number.getLocalBounds().toFloat().getCentre());
        REQUIRE(number.isBeingEdited());
        const auto typeSeven = [&rig] { rig.type(juce::KeyPress{'7', {}, '7'}); };
        typeSeven();
        for (auto* over : rig.places())
            for (const int upOrDown : {1, 1, -1}) {
                rig.turnByOne(*over, upOrDown);
                REQUIRE(number.isBeingEdited());
                CHECK(number.getCurrentTextEditor()->getText() == "7");
                CHECK(value.amount(rig) == atFirst);
            }
        typeSeven();
        rig.type(juce::KeyPress::returnKey);
        rig.settle();
        rig.checkThatItIs(77);
    }
}

TEST_CASE("at the end of its range a value stays, and one notch back changes it at once")
{
    for (const auto& value : allValues) {
        CAPTURE(value.name);
        WheelPage rig{value};
        for (const int outward : {1, -1}) {
            const int end = outward > 0 ? value.highest : value.lowest;
            for (auto* over : rig.places()) {
                rig.set(end);
                const auto step = rig.app.editor.undoStepNumber();
                for (int notch = 0; notch < 3; ++notch)
                    rig.turnByOne(*over, outward);
                rig.checkThatItIs(end);
                CHECK(rig.app.editor.undoStepNumber() == step);
                rig.turnByOne(*over, -outward);
                rig.checkThatItIs(end - outward);
            }
        }
    }
}

TEST_CASE("nothing behind a value scrolls, also at the end of its range, but over its name it does")
{
    Behind behind;
    NumberControl number{"Tempo", "Tempo", {Tempo::lowest, Tempo::highest, Tempo::lowest}};
    mixer::VolumeControl volume{"Master", "Master volume", Volume{Volume::lowest}};
    volume.onChange = volume.onType = [](Volume) {};
    volume.beforeMove = [] {};
    behind.setSize(400, 300);
    number.setBounds(0, 0, 200, look::size::touchTarget);
    volume.setBounds(250, 0, mixer::VolumeControl::width, 300);
    behind.addAndMakeVisible(number);
    behind.addAndMakeVisible(volume);
    HiddenWindow window{behind};
    juce::int64 time = 1000;
    const juce::MouseWheelDetails down{0.0f, -oneNotch, false, false, false};
    const auto turnOver = [&](const juce::Component& part) {
        window.turnWheelAt(part, part.getLocalBounds().toFloat().getCentre(), down, time += 10);
    };

    turnOver(find<juce::Slider>(behind, "Tempo"));
    turnOver(find<juce::Label>(behind, "Tempo number"));
    turnOver(find<juce::Slider>(behind, "Master volume"));
    turnOver(find<juce::Label>(behind, "Master volume number"));
    CHECK(behind.turns == 0);
    CHECK(number.value() == Tempo::lowest);

    const juce::Point inName{20.0f, 6.0f};
    window.turnWheelAt(number, inName, down, time += 10);
    window.turnWheelAt(volume, inName, down, time += 10);
    CHECK(behind.turns == 2);
}
