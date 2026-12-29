// The pedal of the pumper: a car stereo, on which nine keys choose a setting and one dial changes it.

#include "../HiddenWindow.h"
#include "FaderMouse.h"
#include "InMadeUpTime.h"
#include "MixerRig.h"
#include "PurpleEdge.h"
#include "WantsDrawing.h"
#include "mixer/MixerButton.h"
#include "mixer/pedals/StepPictures.h"
#include "mixer/pedals/StereoControls.h"
#include "mixer/pedals/StereoPumper.h"
#include "tests/support/Songs.h"

#include <cmath>
#include <functional>
#include <map>
#include <vector>

using namespace iconsequence;

namespace {
constexpr float oneNotch = test::FaderMouse::oneNotch;
const juce::Point<float> padRight{481, 48.33f}, padDown{461.5f, 64.87f}, padLeft{442, 48.33f}, padUp{461.5f, 31.8f};
constexpr auto nameOfSwitch = "FX 1 Dolphin Jumper (Pumper)"; // For the keyboard and screen readers.
const juce::StringArray keyNames{"Depth", "Speed", "Attack",    "Hold",     "Release",
                                 "Shape", "Shift", "Sidechain", "Bass only"};
constexpr std::array middlesOfKeys{121.2f, 155.8f, 190.4f, 225.0f, 259.6f, 294.2f, 328.8f, 368.8f, 408.8f};
const juce::Rectangle<int> rowOfKeys{98, 74, 334, 27};

float middleOfKey(int number)
{
    return middlesOfKeys[static_cast<size_t>(number)];
}

// The last key has no room for its whole name.
juce::String wordOnKey(int number)
{
    return keyNames[number] == "Bass only" ? juce::String{"Bass"} : keyNames[number];
}

// On the edge of the dial, in degrees from straight up. It is lower than wide, because the pedal leans back.
juce::Point<float> onDial(float degrees)
{
    constexpr float radius = 30, lean = 0.848f;
    const auto angle = juce::degreesToRadians(degrees);
    return {68.5f + radius * std::sin(angle), 38.11f - radius * lean * std::cos(angle)};
}

// With a hand that goes the whole way through JUCE. All places are those on the pedal.
struct StereoRig : test::MixerRig {
    explicit StereoRig(const Pumper& pumper = {}) { set(pumper); }

    mixer::EffectCard& card() { return test::find<mixer::EffectCard>(*panel, "FX 1"); }
    mixer::StereoControls& stereo() { return test::find<mixer::StereoControls>(card(), {}); }
    mixer::StereoKey& key(const juce::String& name) // There are two for Speed, and one of them is shown.
    {
        for (auto* child : stereo().getParentComponent()->getChildren())
            if (auto* found = dynamic_cast<mixer::StereoKey*>(child))
                if (found->isVisible() && found->name == name)
                    return *found;
        FAIL("No key says ", name);
        std::abort();
    }
    Pumper pumper() const { return std::get<Pumper>(app.editor.song().effects[0]); }
    int depth() const { return pumper().depth.value(); }
    juce::String value() { return stereo().value.text(); } // What the pedal says at the right.

    void set(const Effect& effect)
    {
        REQUIRE(app.workspace.change(setEffect(0, effect)));
        settle();
    }
    void settle()
    {
        test::deliverMessages();
        deliverChanges();
    }
    void undo()
    {
        app.workspace.undo();
        settle();
    }

    void click(juce::Point<float> place, int pause = 1000)
    {
        window.clickAt(card(), place, time += pause);
        settle();
    }
    void click(const juce::Component& control)
    {
        window.click(control, time += 1000);
        settle();
    }
    void takeHandAway() // From what is lit below it.
    {
        window.releaseAt(card(), {225, 135}, time += 10);
        settle();
    }
    void pressDial(juce::Point<float> place = onDial(0))
    {
        pressed = hand = place;
        window.pressAt(card(), hand, time += 1000);
        settle();
    }
    // So far from the press in all, in small moves, as a hand does. The first five units of it could be a tap.
    void dragTo(juce::Point<float> way)
    {
        const auto left = pressed + way - hand;
        const int moves = juce::roundToInt(std::ceil(left.getDistanceFromOrigin() / 5));
        for (int move = 0; move < moves; ++move)
            window.dragTo(card(), hand += left / static_cast<float>(moves), time += 10);
        settle();
    }
    void dragUp(float way) { dragTo({0, -way}); }
    void release()
    {
        window.releaseAt(card(), hand, time += 10);
        settle();
    }
    void turnWheel(juce::Point<float> place, int notches)
    {
        time += 1000;
        for (int notch = 0; notch < std::abs(notches); ++notch)
            window.turnWheelAt(card(), place, {0, notches < 0 ? -oneNotch : oneNotch, false, false, false}, time += 10);
        settle();
    }
    juce::Image picture(juce::Rectangle<int> part) { return card().createComponentSnapshot(part, true, 2.0f); }

    juce::int64 time = 1000;
    juce::Point<float> pressed, hand; // On the pedal.
    test::HiddenWindow window{*panel};
};

int brightnessAt(const juce::Image& screen, juce::Point<float> placeOnPedal)
{
    const auto inScreen = (placeOnPedal - mixer::stereoPumper()->screen.getPosition().toFloat()) * 2;
    return screen.getPixelAt(juce::roundToInt(inScreen.x), juce::roundToInt(inScreen.y)).getGreen();
}

// How many steps of the bars are lit. Both show the same, without a gap.
int litSteps(const juce::Image& screen)
{
    int lit = 0;
    for (int step = 0; step < 10; ++step) {
        const auto y = 73.6f - 4.6f * static_cast<float>(step);
        const bool isLit = brightnessAt(screen, {121.2f, y}) > 200;
        CHECK((brightnessAt(screen, {328.9f, y}) > 200) == isLit);
        CHECK((!isLit || lit == step));
        lit += isLit ? 1 : 0;
    }
    return lit;
}

bool areAlike(const juce::Image& one, const juce::Image& other)
{
    REQUIRE(one.getBounds() == other.getBounds());
    for (int y = 0; y < one.getHeight(); ++y)
        for (int x = 0; x < one.getWidth(); ++x)
            if (one.getPixelAt(x, y) != other.getPixelAt(x, y))
                return false;
    return true;
}

// Around all that is brighter, in pixels.
juce::Rectangle<int> brightPart(const juce::Image& picture, int brightness)
{
    juce::Rectangle<int> seen;
    for (int y = 0; y < picture.getHeight(); ++y)
        for (int x = 0; x < picture.getWidth(); ++x)
            if (picture.getPixelAt(x, y).getGreen() > brightness)
                seen = seen.getUnion({x, y, 1, 1});
    return seen;
}

// For FX 1 and FX 3, wherever the pointer is on a control.
void checkThatTooltipsLieBesideTheGlass(juce::Component& page, Tooltips& tooltips)
{
    const auto onPage = [&](const juce::Component& part) { return page.getLocalArea(&part, part.getLocalBounds()); };
    for (const auto* name : {"FX 1", "FX 3"}) {
        CAPTURE(name);
        auto& card = test::find<mixer::EffectCard>(page, name);
        auto& stereo = test::find<mixer::StereoControls>(card, {});
        const auto& pad = stereo.pad;
        for (const auto& place : {onDial(0), onDial(90), onDial(180), onDial(270), padRight, padDown, padLeft, padUp}) {
            CAPTURE(place.toString());
            auto* control = card.getComponentAt(place);
            REQUIRE((control == &stereo.dial || pad.isParentOf(control)));
            const auto tooltip = dynamic_cast<juce::TooltipClient&>(*control).getTooltip();
            tooltips.getTipFor(*control); // JUCE asks for it like that before it shows it.
            tooltips.displayTip(card.localPointToGlobal(place).roundToInt(), tooltip);
            REQUIRE(tooltips.isVisible());
            CHECK(page.getLocalBounds().contains(tooltips.getBounds()));
            CHECK_FALSE(tooltips.getBounds().intersects(onPage(stereo.value)));
            for (auto* child : stereo.getParentComponent()->getChildren())
                if (const auto* key = dynamic_cast<const mixer::StereoKey*>(child); key != nullptr && key->isVisible())
                    CHECK_FALSE(tooltips.getBounds().intersects(onPage(*key).reduced(5, 3))); // Without the frame.
            tooltips.hideTip();
        }
    }
}
} // namespace

TEST_CASE("each key of the stereo chooses its setting, and nothing in the song changes")
{
    StereoRig rig;
    const auto song = rig.app.editor.song();
    CHECK(rig.value() == "Depth 70%");
    for (const auto& [name, amount] :
         {std::pair{"Speed", "4 steps"}, {"Attack", "2%"}, {"Hold", "0%"}, {"Release", "60%"}, {"Shape", "50%"},
          {"Shift", "0%"}, {"Sidechain", "Off"}, {"Bass only", "Off"}, {"Depth", "70%"}}) {
        CAPTURE(name);
        auto& key = rig.key(name);
        rig.window.press(key, rig.time += 1000);
        for (int move = 1; move <= 5; ++move)
            rig.window.dragTo(key, {10.0f, -20.0f * static_cast<float>(move)}, rig.time += 10); // It is no slider.
        rig.window.release(key, rig.time += 10);
        rig.settle();
        CHECK(rig.value() == juce::String(name) + " " + amount);
        CHECK(&rig.stereo().chosen() == &key);
    }
    CHECK(rig.app.editor.song() == song);
    rig.undo();
    CHECK(std::holds_alternative<Delay>(rig.app.editor.song().effects[0])); // From before the pumper came.
}

TEST_CASE("two units of a straight drag are one percent, up or right for more, wherever on the dial it begins")
{
    constexpr float couldBeTap = 5;
    const juce::Point<float> middle{68.5f, 38.11f};
    for (const auto place : {onDial(0), onDial(90), onDial(180), onDial(270), middle})
        for (const auto& [way, percent] :
             {std::pair{juce::Point<float>{0, -1}, 1}, {{1, 0}, 1}, {{0, 1}, -1}, {{-1, 0}, -1}}) {
            CAPTURE(place.toString());
            CAPTURE(way.toString());
            StereoRig rig{{.depth = PumperDepth{50}}};
            const auto mark = rig.stereo().dial.mark();
            const auto isMarkTurnedBy = [&](int degrees) { // After half a turn, its number is a negative one.
                const auto by = rig.stereo().dial.mark() - mark - static_cast<float>(degrees);
                return std::abs(std::remainder(by, 360.0f)) < 0.5f;
            };
            rig.pressDial(place);
            rig.dragTo(way * (couldBeTap + 20));
            CHECK(rig.depth() == 50 + 10 * percent);
            CHECK(isMarkTurnedBy(60 * percent));
            rig.dragTo(way * (couldBeTap + 50));
            CHECK(rig.depth() == 50 + 25 * percent);
            CHECK(rig.value() == "Depth " + juce::String(rig.depth()) + "%");
            rig.dragTo(way * couldBeTap); // Back again.
            CHECK(rig.depth() == 50);
            CHECK(isMarkTurnedBy(0));
            rig.dragTo(way * (couldBeTap + 20));
            rig.release();
            CHECK(rig.depth() == 50 + 10 * percent);
            const auto afterwards = rig.stereo().dial.mark();
            rig.click(rig.key("Shift"));
            CHECK(rig.stereo().dial.mark() == afterwards); // Another key does not move it.
        }
}

TEST_CASE("a press beside the keys never chooses another setting, wherever the keyboard is")
{
    StereoRig rig;
    for (int click = 0; click < 5; ++click)
        rig.click(padRight); // The pad leaves the keyboard where it is.
    REQUIRE(rig.value() == "Shape 50%");
    rig.window.setSize(1248, 165 + 381); // As in the app, the sends are in the same window.
    rig.window.addAndMakeVisible(rig.board());
    rig.board().setTopLeftPosition(0, 165);
    auto& send = rig.send(3, 1);
    send.grabKeyboardFocus();
    REQUIRE(send.hasKeyboardFocus(false));
    const juce::Point<float> value{300, 23}, screen{225, 50}, besideGrip{32, 80};

    SUBCASE("on the dial")
    {
        rig.pressDial();
        CHECK(rig.value() == "Shape 50%");
        rig.dragUp(45);
        rig.release();
        CHECK(rig.pumper().shape.value() > 60);
        CHECK(rig.pumper() == Pumper{.shape = rig.pumper().shape});
        CHECK(send.hasKeyboardFocus(false));
        rig.undo();
        CHECK(rig.pumper() == Pumper{});
    }
    SUBCASE("on the value")
    {
        rig.click(value);
        CHECK(send.hasKeyboardFocus(false));
    }
    SUBCASE("on the screen and on the empty parts")
    {
        for (const auto place : {screen, besideGrip}) {
            send.grabKeyboardFocus();
            rig.click(place);
            CHECK(rig.value() == "Shape 50%");
            CHECK(rig.key("Shape").hasKeyboardFocus(false)); // JUCE brings it to the first key.
        }
        rig.window.getPeer()->handleKeyPress(juce::KeyPress{juce::KeyPress::upKey});
        rig.settle();
        CHECK(rig.pumper() == Pumper{.shape = PumperShape{51}});
        rig.undo();
    }
    SUBCASE("on a key, which is the one that chooses")
    {
        rig.click(rig.key("Hold"));
        CHECK(rig.value() == "Hold 0%");
        CHECK(rig.key("Hold").hasKeyboardFocus(false));
        return;
    }
    CHECK(rig.value() == "Shape 50%");
    CHECK(rig.stereo().chosen().name == "Shape");
}

TEST_CASE("the value and the mark stop at an end of the range, and a way back counts at once")
{
    StereoRig rig{{.depth = PumperDepth{95}}};
    const auto mark = [&] { return rig.stereo().dial.mark(); };
    rig.pressDial();
    rig.dragUp(15);
    CHECK(rig.depth() == 100);
    const auto atHighest = mark();
    rig.dragUp(100);
    CHECK(rig.depth() == 100);
    CHECK(mark() == doctest::Approx(atHighest));
    rig.dragUp(96);
    CHECK(rig.depth() == 98);
    CHECK(mark() - atHighest == doctest::Approx(-12).epsilon(0.01));
    rig.dragUp(-300);
    CHECK(rig.depth() == 0);
    rig.dragUp(-294);
    CHECK(rig.depth() == 3);
    rig.release();
}

TEST_CASE("all of Speed takes as long a drag as 0 to 100%")
{
    for (const bool sync : {true, false}) {
        CAPTURE(sync);
        StereoRig rig{{.sync = sync, .steps = PumperSteps::shortest(), .speed = PumperSpeed{5}}};
        rig.click(rig.key("Speed"));
        rig.pressDial();
        rig.dragUp(5 + 187);
        CHECK(rig.pumper().steps < PumperSteps{16});
        CHECK(rig.pumper().speed.value() < 100);
        rig.dragUp(5 + 201);
        CHECK(rig.value() == (sync ? "Speed 16 steps" : "Speed 10 Hz"));
        CHECK(rig.pumper().steps == (sync ? PumperSteps::longest() : PumperSteps::shortest())); // The other one stays.
        CHECK(rig.pumper().speed.value() == (sync ? 5 : 100));
        rig.release();
    }
}

TEST_CASE("each track and each frequency has the same way, and the whole way is as long as 0 to 100%")
{
    StereoRig rig;
    rig.click(rig.key("Sidechain"));
    rig.pressDial();
    for (int track = 1; track <= 16; ++track) {
        rig.dragUp(5 + 12.5f * static_cast<float>(track));
        CHECK(rig.pumper().sidechain.value() == track);
        CHECK(rig.value() == "Sidechain Track " + juce::String(track));
    }
    rig.release();
    rig.undo();
    CHECK(rig.pumper() == Pumper{});

    rig.click(rig.key("Bass only"));
    rig.pressDial();
    int before = 0;
    for (int way = 6; way <= 198; way += 6) {
        rig.dragUp(5 + static_cast<float>(way));
        REQUIRE(rig.pumper().bassOnly.has_value());
        const int hertz = rig.pumper().bassOnly->value();
        CHECK(hertz > before);
        CHECK(rig.value() == "Bass only below " + juce::String(hertz) + " Hz");
        before = hertz;
    }
    CHECK(before == 500);
    rig.dragUp(0);
    CHECK(rig.pumper() == Pumper{});
    CHECK(rig.value() == "Bass only Off");
    rig.release();
}

TEST_CASE("a frequency from an automation note stands on the glass as it is, and a step goes on from there")
{
    StereoRig rig{{.bassOnly = PumperBass{123}}};
    rig.click(rig.key("Bass only"));
    CHECK(rig.value() == "Bass only below 123 Hz");
    CHECK(rig.stereo().curve.text() == "123 Hz");
    rig.click(padUp);
    CHECK(rig.pumper().bassOnly == PumperBass{130});
}

TEST_CASE("each key and the dial change only one setting, and one drag is one step to undo")
{
    const std::vector<std::pair<juce::String, Pumper>> changed{
        {"Depth", {.depth = PumperDepth{100}}},       {"Speed", {.steps = PumperSteps{16}}},
        {"Attack", {.attack = PumperAttack{50}}},     {"Hold", {.hold = PumperHold{50}}},
        {"Release", {.release = PumperRelease{100}}}, {"Shape", {.shape = PumperShape{100}}},
        {"Shift", {.shift = PumperShift{50}}},        {"Sidechain", {.sidechain = Sidechain{16}}},
        {"Bass only", {.bassOnly = PumperBass{500}}}};
    for (const auto& [name, expected] : changed) {
        CAPTURE(name);
        StereoRig rig;
        rig.click(rig.key(name));
        rig.pressDial();
        rig.dragUp(250);
        rig.release();
        CHECK(rig.pumper() == expected);
        rig.undo();
        CHECK(rig.pumper() == Pumper{});
    }
}

TEST_CASE("Escape brings back the value from before the turn, and the rest of the turn counts for nothing")
{
    StereoRig rig;
    rig.pressDial();
    rig.dragUp(-45);
    REQUIRE(rig.depth() < 65);
    rig.window.getPeer()->handleKeyPress(juce::KeyPress{juce::KeyPress::escapeKey});
    rig.settle();
    CHECK(rig.depth() == 70);
    rig.dragUp(-100);
    rig.release();
    CHECK(rig.depth() == 70);
    CHECK(rig.value() == "Depth 70%");
}

TEST_CASE("the mark of the dial goes back with the value, whatever brings it back")
{
    const std::vector<std::pair<const char*, std::function<void(StereoRig&)>>> waysBack{
        {"Escape",
         [](StereoRig& rig) {
             rig.window.getPeer()->handleKeyPress(juce::KeyPress{juce::KeyPress::escapeKey});
             rig.settle();
             rig.release();
         }},
        {"Undo",
         [](StereoRig& rig) {
             rig.release();
             rig.undo();
         }},
        {"a change from elsewhere, while a hand is on the dial", [](StereoRig& rig) {
             rig.set(Pumper{});
             rig.release();
         }}};
    for (const auto* setting : {"Depth", "Speed"})
        for (const auto& [name, goBack] : waysBack) {
            CAPTURE(setting);
            CAPTURE(name);
            StereoRig rig;
            rig.click(rig.key(setting));
            const auto mark = [&] { return rig.stereo().dial.mark(); };
            const auto before = mark();
            rig.pressDial();
            rig.dragUp(46);
            REQUIRE(rig.pumper() != Pumper{});
            REQUIRE(mark() != before);
            goBack(rig);
            CHECK(rig.pumper() == Pumper{});
            CHECK(mark() == doctest::Approx(before));
        }
}

TEST_CASE("a double-click on a key or on its amount brings back its start value, and on the dial it changes nothing")
{
    const Pumper before{.depth = PumperDepth{30}, .hold = PumperHold{25}};
    StereoRig rig{before};
    const auto hold = rig.key("Hold").getBounds().getCentre().toFloat();
    const juce::Point<float> amount{320, 23};
    rig.click(hold);
    rig.click(rig.key("Shape")); // Ends whatever a hand could do to Hold until its next press.
    for (const auto place : {hold, amount}) {
        CAPTURE(place.toString());
        rig.click(hold);
        rig.click(place);
        rig.click(place, 100);
        CHECK(rig.pumper() == Pumper{.depth = PumperDepth{30}});
        rig.undo();
        CHECK(rig.pumper() == before);
    }
    rig.click(onDial(0));
    rig.click(onDial(0), 100);
    CHECK(rig.pumper() == before);
}

TEST_CASE("a click on the dial switches the effect off and on again, and each is one step to undo")
{
    StereoRig rig;
    for (const auto place : {onDial(0), onDial(90), onDial(180), onDial(270)}) {
        CAPTURE(place.toString());
        rig.click(place);
        CHECK(rig.pumper() == Pumper{.isOn = false});
        CHECK_FALSE(rig.effectButton(nameOfSwitch).getToggleState());
        rig.click(place);
        CHECK(rig.pumper() == Pumper{});
    }
    rig.undo();
    CHECK_FALSE(rig.pumper().isOn);
    rig.undo();
    CHECK(rig.pumper().isOn);

    rig.pressDial();
    rig.dragTo({3, 3}); // A hand is never quite still.
    CHECK(rig.pumper().isOn);
    rig.release();
    CHECK(rig.pumper() == Pumper{.isOn = false});
}

TEST_CASE("a turn of the dial switches nothing, and while the effect is off it does nothing at all")
{
    StereoRig rig;
    rig.pressDial();
    rig.dragUp(45);
    rig.dragUp(5); // Back to where the turn began, which is so near to the press that it could be a tap.
    rig.release();
    CHECK(rig.pumper() == Pumper{});

    const Pumper off{.isOn = false};
    rig.set(off);
    const auto mark = rig.stereo().dial.mark();
    rig.pressDial(onDial(180));
    rig.dragUp(45);
    CHECK(rig.pumper() == off);
    CHECK(rig.stereo().dial.mark() == mark);
    rig.release();
    CHECK(rig.pumper() == off);
    rig.turnWheel(onDial(180), 1);
    CHECK(rig.pumper() == Pumper{.depth = PumperDepth{71}, .isOn = false});
    rig.click(padDown);
    CHECK(rig.pumper() == off);
}

TEST_CASE("the dial stands out while the effect is on, and a click on it brings it in")
{
    using enum mixer::DialHeight;
    constexpr int wholeWay = 160; // From one end to the other, with a little more.
    StereoRig rig;
    rig.panel->showsLessMovement = [] { return false; };
    const auto& dial = rig.stereo().dial;
    CHECK(dial.height() == out); // At once, because the pedal has just come.

    SUBCASE("while the effect is off, it goes in deeper under the finger")
    {
        rig.click(onDial(180));
        CHECK(dial.height() != in); // It takes a moment.
        test::letTimeGoBy(wholeWay);
        CHECK_FALSE(rig.pumper().isOn);
        CHECK(dial.height() == in);
        rig.pressDial(onDial(180));
        test::letTimeGoBy(wholeWay);
        CHECK(dial.height() == deep);
        rig.release();
        CHECK(dial.height() == in);
        test::letTimeGoBy(wholeWay);
        CHECK(rig.pumper().isOn);
        CHECK(dial.height() == out);
    }
    SUBCASE("a press leaves it out and its ring lit, because a turn can follow")
    {
        const juce::Rectangle ring{60, 62, 16, 6};
        rig.pressDial(onDial(180));
        const auto lit = rig.picture(ring);
        test::letTimeGoBy(wholeWay);
        CHECK(dial.height() == out);
        CHECK(areAlike(rig.picture(ring), lit));
        rig.dragUp(20);
        test::letTimeGoBy(wholeWay);
        CHECK(dial.height() == out);
        rig.release();
        test::letTimeGoBy(wholeWay);
        CHECK(dial.height() == out);
    }
    SUBCASE("it goes with whatever else switches the effect")
    {
        rig.click(onDial(180));
        test::letTimeGoBy(wholeWay);
        rig.undo();
        CHECK(dial.height() != out);
        test::letTimeGoBy(wholeWay);
        CHECK(dial.height() == out);
    }
    SUBCASE("with less movement, it is there at once")
    {
        rig.panel->showsLessMovement = [] { return true; };
        rig.click(onDial(180));
        CHECK(dial.height() == in);
        rig.pressDial(onDial(180));
        CHECK(dial.height() == deep);
        rig.release();
        CHECK(dial.height() == out);
    }
    SUBCASE("in another song, it is there at once")
    {
        Song song = makeNewSong();
        song.effects[0] = Pumper{.isOn = false};
        REQUIRE(rig.app.workspace.openSong(song).ok());
        rig.settle();
        CHECK(dial.height() == in);
    }
}

TEST_CASE("the dial has the press from its highest top to its grip, and its ring is lit only while it stands out")
{
    StereoRig rig;
    const auto isOnDial = [&](float y) { return rig.card().getComponentAt(juce::Point{68.5f, y}) == &rig.stereo().dial; };
    const juce::Rectangle ring{60, 62, 16, 6}; // Below the top while the dial is out.
    const auto lit = rig.picture(ring);
    CHECK(isOnDial(8));
    CHECK(isOnDial(82));
    rig.set(Pumper{.isOn = false});
    test::letTimeGoBy(160);
    CHECK(isOnDial(8)); // A second click there switches it on again.
    CHECK(isOnDial(82));
    CHECK_FALSE(isOnDial(87)); // There is the key View.
    CHECK_FALSE(areAlike(rig.picture(ring), lit));
    rig.set(Pumper{});
    test::letTimeGoBy(160);
    CHECK(areAlike(rig.picture(ring), lit));
}

TEST_CASE("a press on the dial that was meant for something else switches nothing")
{
    StereoRig rig;
    rig.pressDial();
    SUBCASE("another song has come")
    {
        Song song = makeNewSong();
        song.effects[0] = Pumper{.depth = PumperDepth{20}};
        REQUIRE(rig.app.workspace.openSong(song).ok());
        rig.release();
        CHECK(rig.pumper() == Pumper{.depth = PumperDepth{20}});
    }
    SUBCASE("something else has switched the effect")
    {
        rig.set(Pumper{.isOn = false});
        rig.release();
        CHECK(rig.pumper() == Pumper{.isOn = false});
    }
}

TEST_CASE("the wheel over the dial and over the value goes by one small step, and over a key by none")
{
    StereoRig rig;
    const juce::Point<float> value{300, 23};
    const auto mark = rig.stereo().dial.mark();
    rig.turnWheel(onDial(0), 1);
    CHECK(rig.depth() == 71);
    CHECK(rig.stereo().dial.mark() - mark == doctest::Approx(6).epsilon(0.01));
    rig.turnWheel(value, -3);
    CHECK(rig.depth() == 68);
    CHECK(rig.value() == "Depth 68%");
    rig.click(rig.key("Speed"));
    rig.turnWheel(value, 1);
    CHECK(rig.value() == "Speed 5 steps");
    const auto before = rig.pumper();
    rig.turnWheel(rig.key("Hold").getBounds().getCentre().toFloat(), 2);
    CHECK(rig.pumper() == before);
}

TEST_CASE("the wheel takes Speed from a beat down to a quarter of a step, and the glass says each part")
{
    StereoRig rig;
    rig.click(rig.key("Speed"));
    juce::StringArray said;
    for (int notch = 0; notch < PumperSteps{4}.place(); ++notch) {
        rig.turnWheel(onDial(0), -1);
        said.add(rig.value().fromFirstOccurrenceOf("Speed ", false, false));
    }
    CHECK(said.joinIntoString(", ") ==
          juce::String::fromUTF8("3 steps, 2⅔ steps, 2 steps, 1½ steps, 1⅓ steps, 1 step, ¾ step, ⅔ step, ½ step, "
                                 "⅓ step, ¼ step"));
    CHECK(rig.pumper() == Pumper{.steps = PumperSteps{1, 4}});
}

TEST_CASE("left and right on the pad go through all settings, and from the last one to the first")
{
    StereoRig rig;
    for (int click = 1; click <= 2 * keyNames.size(); ++click) {
        rig.click(padRight);
        CHECK(rig.stereo().chosen().name == keyNames[click % keyNames.size()]);
    }
    REQUIRE(rig.stereo().chosen().name == "Depth");
    for (int click = keyNames.size() - 1; click >= 0; --click) {
        rig.click(padLeft);
        CHECK(rig.stereo().chosen().name == keyNames[click]);
    }
    CHECK(rig.pumper() == Pumper{});
}

TEST_CASE("up and down on the pad change the value by one small step")
{
    StereoRig rig;
    const auto changed = [&](const juce::String& name, juce::Point<float> side) {
        rig.click(rig.key(name));
        rig.click(side);
        return rig.value();
    };
    CHECK(changed("Depth", padUp) == "Depth 71%");
    CHECK(changed("Depth", padDown) == "Depth 70%");
    CHECK(changed("Speed", padUp) == "Speed 5 steps");
    CHECK(changed("Shift", padDown) == "Shift " + juce::String::charToString(0x2212) + "1%");
    CHECK(changed("Hold", padDown) == "Hold 0%"); // There is nothing below.
    rig.set(Pumper{.sync = false});
    CHECK(changed("Speed", padDown) == "Speed 1.9 Hz");
    CHECK(changed("Speed", padUp) == "Speed 2 Hz");
    CHECK(rig.pumper() == Pumper{.sync = false});
}

TEST_CASE("up on the pad goes on while it is held, and all of that is one step to undo")
{
    StereoRig rig;
    rig.window.pressAt(rig.card(), padUp, rig.time += 1000);
    test::letTimeGoBy(1000);
    rig.window.releaseAt(rig.card(), padUp, rig.time += 1000);
    rig.settle();
    CHECK(rig.depth() > 75);
    rig.undo();
    CHECK(rig.depth() == 70);
}

TEST_CASE("the value that a held pad shows is the one that stays when it is let go")
{
    for (const auto side : {padUp, padDown}) {
        CAPTURE(side.y);
        StereoRig rig;
        rig.window.pressAt(rig.card(), side, rig.time += 1000);
        test::letTimeGoBy(1000);
        rig.settle();
        const int shown = rig.depth();
        REQUIRE(std::abs(shown - 70) > 5);
        rig.window.releaseAt(rig.card(), side, rig.time += 1000);
        rig.settle();
        CHECK(rig.depth() == shown);
        rig.click(side);
        CHECK(rig.depth() == (shown > 70 ? shown + 1 : shown - 1)); // A tap is a step, as ever.
    }
}

TEST_CASE("a held pad changes nothing any more once something else stands in the place of its pumper")
{
    constexpr int longEnough = 600; // For some steps.
    const Pumper other{.depth = PumperDepth{20}};
    StereoRig rig{other};
    rig.set(Delay{});
    rig.set(Pumper{});
    rig.window.pressAt(rig.card(), padUp, rig.time += 1000);
    test::letTimeGoBy(longEnough);
    rig.settle();
    REQUIRE(rig.depth() > 70);

    SUBCASE("Undo takes it out, and then brings back the one before")
    {
        rig.undo();
        REQUIRE(rig.pumper() == Pumper{});
        rig.undo();
        REQUIRE(std::holds_alternative<Delay>(rig.app.editor.song().effects[0]));
        test::letTimeGoBy(longEnough);
        rig.settle();
        REQUIRE(std::holds_alternative<Delay>(rig.app.editor.song().effects[0]));
        rig.undo();
    }
    SUBCASE("another song comes, and the mixer does not know it yet")
    {
        Song song = makeNewSong();
        song.effects[0] = other;
        REQUIRE(rig.app.workspace.openSong(song).ok());
    }
    REQUIRE(rig.pumper() == other);
    test::letTimeGoBy(longEnough);
    rig.settle();
    test::letTimeGoBy(longEnough);
    rig.window.releaseAt(rig.card(), padUp, rig.time += 1000);
    rig.settle();
    CHECK(rig.pumper() == other);
    CHECK(rig.value() == "Depth 20%");

    rig.click(padUp);
    CHECK(rig.depth() == 21);
}

TEST_CASE("Sync changes the number of Speed, also under the keyboard, and Speed stays chosen")
{
    StereoRig rig;
    auto& sync = test::find(*rig.panel, "FX 1 Pumper Speed sync");
    SUBCASE("after a click")
    {
        rig.click(rig.key("Speed"));
    }
    SUBCASE("with the keyboard")
    {
        rig.key("Speed").grabKeyboardFocus();
    }
    CHECK(rig.value() == "Speed 4 steps");
    rig.click(sync);
    CHECK_FALSE(rig.pumper().sync);
    CHECK(rig.value() == "Speed 2 Hz");
    CHECK(rig.key("Speed").hasKeyboardFocus(false));
    rig.click(sync);
    CHECK(rig.value() == "Speed 4 steps");
    CHECK(rig.key("Speed").hasKeyboardFocus(false));
}

TEST_CASE("the keyboard and screen readers reach all nine settings, each with its name and its amount")
{
    StereoRig rig;
    auto& parent = *rig.stereo().getParentComponent();
    juce::StringArray order;
    for (auto* control : parent.createKeyboardFocusTraverser()->getAllComponents(&parent))
        order.add(control->getTitle().replace("FX 1 Pumper ", "").replace("FX 1 ", ""));
    CHECK(order.joinIntoString(", ") == "Depth, Speed, Speed sync, Attack, Hold, Release, Shape, Shift, Sidechain, "
                                     "Bass only, View");
    for (const auto* part : std::initializer_list<juce::Component*>{&rig.stereo().dial, &rig.stereo().pad})
        CHECK_FALSE(part->isAccessible()); // They would only say all of it once more.
    for (const auto& name : keyNames) {
        CAPTURE(name);
        auto& key = rig.key(name);
        CHECK(key.isAccessible());
        key.grabKeyboardFocus();
        CHECK(rig.stereo().chosen().name == name);
        const int before = key.amount();
        rig.window.getPeer()->handleKeyPress(juce::KeyPress{juce::KeyPress::upKey});
        rig.settle();
        CHECK(key.amount() == before + 1);
        CHECK(rig.value() == name + " " + key.getTextFromValue(key.getValue()));
    }

    // A screen reader can also change one that the keyboard is not on.
    rig.key("Hold").setValue(20, juce::sendNotificationSync);
    rig.settle();
    CHECK(rig.value() == "Hold 20%");
    CHECK(rig.key("Hold").hasKeyboardFocus(false));
    rig.click(padRight);
    CHECK(rig.key("Release").hasKeyboardFocus(false)); // Or the arrow keys would go on with Hold.
}

TEST_CASE("the mixer can go away while a key of the stereo has the keyboard")
{
    StereoRig rig;
    rig.key("Shift").grabKeyboardFocus();
    REQUIRE(rig.key("Shift").hasKeyboardFocus(false));
    rig.panel.reset(); // Any key that was told afterwards would be found by the memory check.
    CHECK(juce::Component::getCurrentlyFocusedComponent() == nullptr);
}

TEST_CASE("another key ends the turn of a hand that still holds the dial")
{
    StereoRig rig;
    rig.pressDial();
    rig.dragUp(45);
    const int depth = rig.depth();
    REQUIRE(depth > 70);
    rig.key("Hold").grabKeyboardFocus(); // As a second finger would do.
    rig.dragUp(100);
    rig.release();
    CHECK(rig.pumper() == Pumper{.depth = PumperDepth{depth}});
    CHECK(rig.value() == "Hold 0%");

    rig.pressDial();
    rig.dragUp(45);
    rig.release();
    CHECK(rig.pumper().hold.value() > 0);
    rig.undo();
    CHECK(rig.pumper() == Pumper{.depth = PumperDepth{depth}}); // A step of its own, so nothing is still held.
}

TEST_CASE("each control of the stereo is where one sees it, and the pad has the corner that it shares with the cross")
{
    StereoRig rig;
    auto& card = rig.card();
    const auto at = [&](float x, float y) { return card.getComponentAt(juce::Point{x, y}); };
    const auto pad = [&](int side) { return &rig.stereo().pad.side(side); };
    for (int key = 0; key < keyNames.size(); ++key)
        for (const float y : {79.0f, 94.0f}) // The word and the light.
            CHECK(at(middleOfKey(key), y) == &rig.key(keyNames[key]));
    CHECK(at(68.5f, 38) == &rig.stereo().dial);
    CHECK(at(68.5f, 82) == &rig.stereo().dial); // The grip below it.
    CHECK(at(32, 80) == &card);                 // Beside the grip.
    CHECK(at(59, 92) == &rig.stereo().view);
    CHECK(at(471, 92) == &test::find(card, "FX 1 Pumper Speed sync"));
    CHECK(at(padRight.x, padRight.y) == pad(0));
    CHECK(at(padDown.x, padDown.y) == pad(1));
    CHECK(at(padLeft.x, padLeft.y) == pad(2));
    CHECK(at(padUp.x, padUp.y) == pad(3));
    CHECK(at(465, 49) == pad(0)); // The middle belongs to the nearest side.
    CHECK(at(480, 22) == pad(3));
    for (const float y : {35.0f, 44.0f, 66.0f, 75.0f}) { // The picture and the value under it.
        CHECK(at(middleOfKey(7), y) == &rig.stereo().drum);
        CHECK(at(406, y) == &rig.stereo().curve);
    }
    CHECK(at(491, 18) == &test::find(card, "Remove FX 1"));
    CHECK(at(225, 50) == &card); // The screen is no control, and has the hint of the effect.
    // The pedal does not show the first part.
    CHECK(card.getTooltip() == look::withHeader("FX 1 - Dolphin Jumper (Pumper)", "Tracks go through this effect"));
    CHECK(rig.key("Hold").getTooltip().endsWith(".\nDrag the dial to change. Double-click to return to 0%."));
    CHECK(rig.stereo().dial.getTooltip().startsWith("Switches the effect on or off."));
}

TEST_CASE("the tooltips of the newer keys and of those that go with them have two lines, or they cover too much")
{
    StereoRig rig;
    look::AppLookAndFeel drawing;
    const auto heightOf = [&](const juce::String& text) {
        return drawing.getTooltipBounds(text, {}, {0, 0, 1280, 800}).getHeight();
    };
    for (const auto* name : {"Attack", "Shift", "Sidechain", "Bass only"}) {
        const auto tooltip = rig.key(name).getTooltip();
        CAPTURE(tooltip);
        CHECK(heightOf(tooltip) == heightOf("one\ntwo"));
    }
}

TEST_CASE("the tooltips of the stereo speak of dips, Depth says what a dip is, and the pad speaks of settings")
{
    StereoRig rig;
    for (const bool sync : {true, false}) {
        CAPTURE(sync);
        rig.set(Pumper{.sync = sync});
        for (const auto& name : keyNames) {
            CAPTURE(name);
            const auto tooltip = rig.key(name).getTooltip();
            CHECK_FALSE(tooltip.containsIgnoreCase("duck"));
            CHECK(tooltip.contains(" dip") == (name != "Shape"));
        }
    }
    CHECK(rig.key("Depth").getTooltip().contains("A dip is when it gets quieter for a moment"));
    CHECK(rig.stereo().pad.side(0).getTooltip() == "Goes to the next setting.");
    CHECK(rig.stereo().pad.side(2).getTooltip() == "Goes to the setting before.");
}

TEST_CASE("the tooltips of the dial and of the pad lie beside the glass, and so over none of its words and numbers")
{
    test::Rig rig;
    PageView page{rig.model};
    for (const int place : {0, 1, 2}) // At the left and at the right of the page, a tooltip has another side.
        REQUIRE(rig.app.workspace.change(setEffect(place, Pumper{})));
    test::find<MixerButton>(page, "Mixer").onClick();
    checkThatTooltipsLieBesideTheGlass(page, test::find<Tooltips>(page, {}));
}

TEST_CASE("where there is no room below the glass, the tooltips of the dial and of the pad lie above it")
{
    test::MixerRig rig;
    for (const int place : {0, 1, 2})
        REQUIRE(rig.app.workspace.change(setEffect(place, Pumper{})));
    rig.deliverChanges();
    juce::Component page;
    page.setSize(rig.panel->getWidth(), 210);
    page.addAndMakeVisible(*rig.panel);
    rig.panel->setTopLeftPosition(0, 100);
    Tooltips tooltips{&page};
    checkThatTooltipsLieBesideTheGlass(page, tooltips);
}

TEST_CASE("all words and all values have room on the glass of the stereo")
{
    StereoRig rig;
    const auto widthOf = [](const juce::Font& font, const juce::String& text) {
        return juce::GlyphArrangement::getStringWidth(font, text);
    };
    const auto onKeys = look::font::label().withHeight(11).boldened();
    float end = 0;
    for (int key = 0; key < keyNames.size(); ++key) {
        CAPTURE(keyNames[key]);
        const auto width = widthOf(onKeys, wordOnKey(key));
        CHECK(middleOfKey(key) - width / 2 > end);
        CHECK(width <= static_cast<float>(rig.key(keyNames[key]).getWidth()));
        end = middleOfKey(key) + width / 2;
    }
    CHECK(widthOf(onKeys, "Track 16") <= 40);
    CHECK(widthOf(onKeys, "500 Hz") <= 34);
    for (const auto& row : mixer::kindOf(Pumper{})->rows)
        for (const auto& setting : row.settings)
            for (int amount = setting.lowest; amount <= setting.highest; ++amount) {
                const auto text = setting.text(amount);
                CAPTURE(text);
                CHECK(widthOf(look::font::label(), setting.name) + 5 + widthOf(look::font::heading(), text) <=
                      static_cast<float>(rig.stereo().value.getWidth()));
            }
    const auto& design = *mixer::stereoPumper();
    CHECK(widthOf(design.fontOfButtons(), "View") <= static_cast<float>(rig.stereo().view.getWidth()));
    CHECK(widthOf(design.fontOfButtons(), "Sync") <= design.buttons.front().face.getWidth());
}

TEST_CASE("after a press on a key of the stereo, all words can be read, and the frame goes round the whole key")
{
    StereoRig rig;
    constexpr float topOfWords = 79.5f, endOfWords = 90;
    const auto brightness = [&](const juce::Image& picture, juce::Point<int> pixel) {
        return picture.getPixelAt(pixel.x, pixel.y).getPerceivedBrightness();
    };
    const auto onPicture = [&](juce::Rectangle<float> part) {
        return ((part - rowOfKeys.getPosition().toFloat()) * 2.0f).getLargestIntegerWithin();
    };
    for (int pressed = 0; pressed < keyNames.size(); ++pressed) {
        CAPTURE(keyNames[pressed]);
        rig.click(rig.key(keyNames[pressed]));
        REQUIRE(rig.key(keyNames[pressed]).hasKeyboardFocus(false));
        const auto framed = rig.picture(rowOfKeys);
        juce::Component::unfocusAllComponents();
        const auto plain = rig.picture(rowOfKeys);
        for (int key = 0; key < keyNames.size(); ++key) {
            CAPTURE(keyNames[key]);
            const auto font = look::font::label().withHeight(11);
            const auto width =
                juce::GlyphArrangement::getStringWidth(key == pressed ? font.boldened() : font, wordOnKey(key));
            const auto middle = middleOfKey(key);
            const juce::Rectangle word{middle - width / 2, topOfWords, width, endOfWords - topOfWords};
            int covered = 0;
            const auto part = onPicture(word);
            for (int y = part.getY(); y < part.getBottom(); ++y)
                for (int x = part.getX(); x < part.getRight(); ++x)
                    covered += std::abs(brightness(framed, {x, y}) - brightness(plain, {x, y})) > 0.15f ? 1 : 0;
            CHECK(covered == 0);
        }
        const auto middle = middleOfKey(pressed);
        for (const float y : {93.0f, 94.0f, 95.0f}) { // The lowest of the light.
            const auto pixel = ((juce::Point{middle, y} - rowOfKeys.getPosition().toFloat()) * 2).roundToInt();
            CHECK(std::abs(brightness(framed, pixel) - brightness(plain, pixel)) < 0.05f);
        }
        for (const float y : {78.25f, 97.0f}) // Above the word and below the light.
            CHECK(brightness(framed, ((juce::Point{middle, y} - rowOfKeys.getPosition().toFloat()) * 2).roundToInt()) >
                  0.9f);
    }
}

TEST_CASE("the lights of the stereo go out while it is off, and its values can still be set")
{
    StereoRig rig;
    const juce::Rectangle ring{27, 10, 70, 60}, pad{430, 25, 60, 50};
    const juce::Rectangle key{125, 82, 14, 15}; // Of Depth, as much as is not in the shadow of the dial.
    const auto screen = mixer::stereoPumper()->screen;
    const std::vector lights{ring, pad, screen};
    std::vector<juce::Image> lit;
    for (const auto& light : lights)
        lit.push_back(rig.picture(light));
    const auto chosenKey = rig.picture(key);

    rig.click(onDial(0));
    test::letTimeGoBy(160); // The dial goes in.
    REQUIRE_FALSE(rig.pumper().isOn);
    for (size_t light = 0; light < lights.size(); ++light)
        CHECK_FALSE(areAlike(rig.picture(lights[light]), lit[light]));
    CHECK(areAlike(rig.picture(key), chosenKey));
    CHECK(rig.value() == "Depth 70%");
    rig.click(padUp);
    CHECK(rig.depth() == 71);
}

TEST_CASE("the name of the stereo shines on the glass in place of the number, and is darker while it is off")
{
    StereoRig rig;
    const juce::Rectangle glass{105, 18, 115, 11}; // Above the frogs, from the dial to the value.
    const auto lit = brightPart(rig.picture(glass), 180);
    CAPTURE(lit.toString());
    CHECK(lit.getWidth() > 2 * 98);
    CHECK(lit.getWidth() < 2 * 105);
    CHECK(lit.getHeight() > 2 * 7);
    const auto& dial = rig.stereo().dial;
    const auto dialField = rig.card().getLocalArea(&dial, dial.getLocalBounds());
    CHECK(2 * glass.getX() + lit.getX() > 2 * dialField.getRight()); // Or its light would cut off the first letter.
    CHECK(rig.value() == "Depth 70%");

    rig.set(Pumper{.isOn = false});
    const auto off = rig.picture(glass);
    CHECK(brightPart(off, 100).expanded(1).contains(lit)); // It can still be read.
    CHECK(brightPart(off, 180).isEmpty());                 // The number and the kind would be white here.
    CHECK(rig.value() == "Depth 70%");
    rig.set(Pumper{});
    CHECK(brightPart(rig.picture(glass), 180) == lit);
}

TEST_CASE("the name of the stereo ends well before the words at its right, also when each setting is at its highest")
{
    StereoRig rig{{.steps = PumperSteps::longest(),
                   .depth = PumperDepth{PumperDepth::highest},
                   .attack = PumperAttack{PumperAttack::highest},
                   .hold = PumperHold{PumperHold::highest},
                   .release = PumperRelease{PumperRelease::highest},
                   .shape = PumperShape{PumperShape::highest},
                   .shift = PumperShift{PumperShift::highest},
                   .sidechain = Sidechain{Sidechain::highest},
                   .bassOnly = PumperBass{PumperBass::highest}}};
    const juce::Rectangle beforeWords{105, 18, 177, 11}, ofWords{282, 18, 140, 11};
    constexpr int leastBetween = 12;
    for (const auto& name : keyNames) {
        rig.click(rig.key(name));
        CAPTURE(rig.value());
        const auto shining = brightPart(rig.picture(beforeWords), 180), words = brightPart(rig.picture(ofWords), 180);
        CHECK(words.getWidth() > 2 * 40);
        CHECK(2 * beforeWords.getWidth() - shining.getRight() + words.getX() > 2 * leastBetween);
    }
}

TEST_CASE("the screen of the stereo shows the frogs and two full bars, and is dark while it is off")
{
    StereoRig rig;
    rig.card().showView(mixer::ViewOfPumper::frogs);
    const auto screen = mixer::stereoPumper()->screen;
    const juce::Point<float> backOfFrog{166.4f, 49.4f}, skyAbove{135, 32};

    const auto on = rig.picture(screen);
    CHECK(litSteps(on) == 10);
    CHECK(brightnessAt(on, backOfFrog) > 120);
    CHECK(brightnessAt(on, skyAbove) < 60);

    rig.set(Pumper{.isOn = false});
    const auto off = rig.picture(screen);
    CHECK(litSteps(off) == 0);
    CHECK(brightnessAt(off, {121.2f, 73.6f}) < 40);
    CHECK(brightnessAt(off, backOfFrog) < 40);
}

namespace {
constexpr SlotPosition slotOfNote{0, 2};

struct NoteRig : StereoRig {
    explicit NoteRig(const Pumper& pumper = {}) : StereoRig(pumper) { workspace.showSide(PatternSide::automation); }

    void putNote(const ControlChanges& changes)
    {
        REQUIRE(workspace.change(setAutomationNote(workspace.shownPlace(), slotOfNote, {.changes = changes})));
        settle();
    }
    ControlChanges changes() const { return workspace.shownAutomation().at(slotOfNote).changes; }
    void playOn(int steps)
    {
        for (int part = 0; part < 4 * steps; ++part)
            run(framesPerStep / 4);
        settle();
    }

    Workspace& workspace = app.workspace;
};
} // namespace

TEST_CASE("a turn of the dial goes into an armed note for each setting, and Undo takes it out again")
{
    for (const bool sync : {true, false})
        for (const auto& name : keyNames) {
            CAPTURE(sync);
            CAPTURE(name);
            NoteRig rig{Pumper{.sync = sync}};
            rig.workspace.putAutomationNote(slotOfNote);
            rig.workspace.setArmed(true);
            REQUIRE(rig.workspace.isArmed());
            rig.settle();
            auto& key = rig.key(name);
            rig.click(key);
            const int usual = key.amount();
            rig.pressDial();
            rig.dragUp(45);
            rig.release();
            CHECK(key.amount() > usual);
            CHECK(key.isInNote());
            CHECK(rig.pumper() == Pumper{.sync = sync});
            const bool isInHertz = name == "Speed" && !sync, isBass = name == "Bass only";
            const auto setting = name == "Speed" ? juce::String{sync ? "speed_steps" : "speed_hz"}
                                                 : name.toLowerCase().replaceCharacter(' ', '_');
            const auto control = ("effect.1.pumper." + setting).toStdString();
            const double stored = isBass            ? 90
                                  : isInHertz       ? key.amount() / 10.0
                                  : name == "Speed" ? PumperSteps::at(key.amount()).inSteps()
                                                    : key.amount();
            CHECK(rig.changes() == ControlChanges{{control, stored}});
            CHECK((!isBass || rig.value() == "Bass only below 90 Hz"));

            rig.undo();
            CHECK(rig.changes().empty());
            CHECK(key.amount() == usual);
            CHECK_FALSE(key.isInNote());
        }
}

TEST_CASE("a click on the dial goes into an armed note, and a right click takes it out")
{
    NoteRig rig;
    rig.workspace.putAutomationNote(slotOfNote);
    rig.workspace.setArmed(true);
    REQUIRE(rig.workspace.isArmed());
    rig.settle();
    rig.click(onDial(0));
    CHECK(rig.changes() == ControlChanges{{"effect.1.pumper.on", std::string{"off"}}});
    CHECK(rig.pumper() == Pumper{});
    CHECK(dynamic_cast<mixer::RackButton&>(rig.effectButton(nameOfSwitch)).isInNote());

    rig.window.button = juce::ModifierKeys::rightButtonModifier;
    rig.click(onDial(0));
    CHECK(rig.changes().empty());
}

TEST_CASE("a key of the stereo has the purple edge while a selected note changes it, and a right click takes it out")
{
    NoteRig rig;
    const juce::Rectangle depth{104, 82, 35, 15}, hold{208, 82, 34, 15};
    const auto depthBefore = rig.picture(depth), holdBefore = rig.picture(hold);
    rig.putNote({{"effect.1.pumper.hold", 30.0}});
    CHECK(areAlike(rig.picture(hold), holdBefore)); // It is not selected yet.
    rig.workspace.tapSlot(slotOfNote);
    rig.settle();
    CHECK_FALSE(areAlike(rig.picture(hold), holdBefore));
    CHECK(areAlike(rig.picture(depth), depthBefore));
    CHECK(rig.key("Hold").getTooltip().contains("right click"));

    rig.window.button = juce::ModifierKeys::rightButtonModifier;
    rig.click(rig.key("Hold"));
    CHECK(rig.changes().empty());
    CHECK_FALSE(rig.key("Hold").isInNote());
    CHECK(rig.pumper() == Pumper{});
    CHECK(rig.value() == "Hold 0%");
}

TEST_CASE("the purple edge goes round a whole key of the stereo, and covers neither its word nor its light")
{
    StereoRig rig;
    for (int place = 0; place < keyNames.size(); ++place) {
        CAPTURE(keyNames[place]);
        auto& key = rig.key(keyNames[place]);
        rig.click(key);
        juce::Component::unfocusAllComponents();
        const auto plain = rig.picture(rowOfKeys);
        key.showInNote(true, std::nullopt);
        const auto marked = rig.picture(rowOfKeys);
        key.showInNote(false, std::nullopt);

        const auto middle = middleOfKey(place);
        const auto onPicture = [&](juce::Rectangle<float> part) {
            return ((part - rowOfKeys.getPosition().toFloat()) * 2.0f).getSmallestIntegerContainer();
        };
        const auto countIn = [](juce::Rectangle<int> part, const auto& isWrong) {
            int wrong = 0;
            for (int y = part.getY(); y < part.getBottom(); ++y)
                for (int x = part.getX(); x < part.getRight(); ++x)
                    wrong += isWrong(x, y) ? 1 : 0;
            return wrong;
        };
        const auto brightness = [](const juce::Image& picture, int x, int y) {
            return picture.getPixelAt(x, y).getPerceivedBrightness();
        };
        const auto width = juce::GlyphArrangement::getStringWidth(look::font::label().withHeight(11).boldened(),
                                                                  wordOnKey(place));
        const juce::Rectangle word{middle - width / 2, 79.0f, width, 9.0f}, light{middle - 13, 89.0f, 26.0f, 7.0f};
        CHECK(countIn(onPicture(word), [&](int x, int y) {
                  return brightness(plain, x, y) > 0.5f && brightness(marked, x, y) < brightness(plain, x, y) - 0.05f;
              }) == 0);
        CHECK(countIn(onPicture(light), [&](int x, int y) {
                  return plain.getPixelAt(x, y) != marked.getPixelAt(x, y);
              }) == 0);
        for (const float y : {78.0f, 97.0f}) { // Above the word and below the light.
            const auto pixel = ((juce::Point{middle, y} - rowOfKeys.getPosition().toFloat()) * 2).roundToInt();
            CHECK(test::isNearPurple(marked.getPixelAt(pixel.x, pixel.y)));
        }
    }
}

TEST_CASE("the dial and Sync of the stereo have the purple edge as well, and a right click takes them out")
{
    for (const auto& [name, control] :
         {std::pair{nameOfSwitch, "effect.1.pumper.on"}, {"FX 1 Pumper Speed sync", "effect.1.pumper.sync"}}) {
        CAPTURE(name);
        NoteRig rig;
        auto& button = rig.effectButton(name);
        const auto place = rig.card().getLocalArea(&button, button.getLocalBounds());
        const auto before = rig.picture(place);
        rig.putNote({{control, std::string{"on"}}}); // As it is in the song.
        CHECK(areAlike(rig.picture(place), before));
        rig.workspace.tapSlot(slotOfNote);
        rig.settle();
        CHECK_FALSE(areAlike(rig.picture(place), before));

        rig.window.button = juce::ModifierKeys::rightButtonModifier;
        rig.click(button);
        CHECK(rig.changes().empty());
        CHECK(rig.pumper() == Pumper{});
    }
}

TEST_CASE("while the song plays, a note on Sync changes which Speed the glass shows, and Speed stays chosen")
{
    NoteRig rig;
    rig.putNote({{"effect.1.pumper.sync", std::string{"off"}}});
    rig.click(rig.key("Speed"));
    CHECK(rig.value() == "Speed 4 steps");
    rig.workspace.togglePlay();
    rig.playOn(3);
    CHECK(rig.value() == "Speed 2 Hz");
    CHECK_FALSE(rig.effectButton("FX 1 Pumper Speed sync").getToggleState());
    rig.workspace.togglePlay();
    rig.playOn(1);
    CHECK(rig.value() == "Speed 4 steps");
    CHECK(rig.pumper() == Pumper{});
}

TEST_CASE("while the song plays, the value on the glass follows the notes, and after Stop it is the one of the song")
{
    NoteRig rig;
    rig.putNote({{"effect.1.pumper.depth", 20.0}, {"effect.1.pumper.shape", 90.0}});
    rig.workspace.togglePlay();
    rig.playOn(1);
    CHECK(rig.value() == "Depth 70%");
    rig.playOn(2);
    CHECK(rig.value() == "Depth 20%"); // And no other setting gets chosen by itself.
    CHECK(rig.pumper() == Pumper{});
    rig.workspace.togglePlay();
    rig.playOn(1);
    CHECK(rig.value() == "Depth 70%");
}

namespace {
struct DancingRig : test::InMadeUpTime<StereoRig> {
    explicit DancingRig(Tempo tempo = Tempo{60}, const Pumper& pumper = {}, Song song = songWithFourPatterns())
    {
        song.tempo = tempo;
        song.effects[0] = pumper;
        card().showView(mixer::ViewOfPumper::frogs);
        play(song);
    }

    juce::Image frogs() { return picture(noBars); }

    // As the pedal draws this picture by itself.
    static juce::Image frogsAt(std::optional<int> halfSteps)
    {
        mixer::EffectCard card{1};
        card.setSize(mixer::stereoPumperWidth, 150);
        card.show(Pumper{});
        card.showView(mixer::ViewOfPumper::frogs);
        card.danceTo(halfSteps);
        return card.createComponentSnapshot(noBars, true, 2.0f);
    }
    // Which of its 64 pictures the pedal shows.
    int number()
    {
        while (all.size() < 64)
            all.push_back(frogsAt(static_cast<int>(all.size())));
        const auto isShown = [now = frogs()](const juce::Image& each) { return areAlike(each, now); };
        const auto found = std::ranges::find_if(all, isShown);
        REQUIRE(found != all.end());
        return static_cast<int>(found - all.begin());
    }

    static inline const juce::Rectangle<int> noBars{145, 32, 160, 42}; // Nor their light.
    std::vector<juce::Image> all;
};
} // namespace

namespace {
const juce::Point<float> keyView{59, 92};
const juce::Rectangle<int> fieldOfView{36, 86, 46, 12};

// As the pedal draws the pump view by itself, before anything has played.
juce::Image pumpViewOf(const Pumper& pumper, mixer::ViewOfPumper view = mixer::ViewOfPumper::pump)
{
    mixer::EffectCard card{1};
    card.setSize(mixer::stereoPumperWidth, 150);
    card.show(pumper);
    card.showView(view);
    return card.createComponentSnapshot(DancingRig::noBars, true, 2.0f);
}

// The same for the spectrum, which has no bars then.
juce::Image emptySpectrum()
{
    return pumpViewOf(Pumper{}, mixer::ViewOfPumper::spectrum);
}

// A note on each step goes through a pumper that is down from the beat on for a fifth of a second. Then the sound comes
// back within a third.
constexpr Pumper withWideDip{.depth = PumperDepth{100}, .hold = PumperHold{20}, .release = PumperRelease{30}};

struct PumpRig : DancingRig {
    explicit PumpRig(const Pumper& pumper = withWideDip, const Song& song = songWithSound())
        : DancingRig(Tempo{60}, pumper, song)
    {
        card().showView(mixer::ViewOfPumper::pump);
    }

    static Song songWithSound()
    {
        Song song = songWithFourPatterns();
        for (int step = 0; step < stepCount; ++step)
            slotIn(song, 0, {0, step}) = Note{};
        song.tracks[0].sends[0] = Volume{100};
        return song;
    }

    int lightAt(int column, int row)
    {
        const juce::Point<float> point{126.9f + 196.2f / 72 * (static_cast<float>(column) + 0.5f),
                                       29.8f + 46.22f / 20 * (static_cast<float>(row) + 0.5f)};
        return brightnessAt(picture(mixer::stereoPumper()->screen), point);
    }
    // The line never goes up into this row. Only the box does, where the pumper lets all through.
    int pointsOfBox()
    {
        int lit = 0;
        for (int column = 0; column < 72; ++column)
            lit += lightAt(column, 2) > 200 ? 1 : 0;
        return lit;
    }
    // Low in the screen, 5 and 30 points after the beat.
    bool isHeardAfterBeat() { return lightAt(17, 17) > 135; }
    bool isHeardLater() { return lightAt(42, 17) > 135; }
};
} // namespace

TEST_CASE("View goes from the pump to the spectrum, the frogs and the pump again, and that is no part of the song")
{
    StereoRig rig;
    REQUIRE(rig.app.workspace.change(setEffect(1, Pumper{})));
    rig.settle();
    auto& other = test::find<mixer::EffectCard>(*rig.panel, "FX 2");
    const auto ofOther = [&] { return other.createComponentSnapshot(DancingRig::noBars, true, 2.0f); };
    const auto song = rig.app.editor.song();
    const auto pump = pumpViewOf(Pumper{}), frogs = DancingRig::frogsAt({});
    const auto key = rig.picture(fieldOfView);
    REQUIRE_FALSE(areAlike(frogs, pump));
    CHECK(areAlike(rig.picture(DancingRig::noBars), pump));
    CHECK(areAlike(ofOther(), pump));
    CHECK(rig.stereo().view.getTooltip() == "Shows on the screen how loud the low and high tones are.");

    rig.click(keyView);
    CHECK(areAlike(rig.picture(DancingRig::noBars), emptySpectrum()));
    CHECK(areAlike(ofOther(), emptySpectrum()));
    CHECK(rig.stereo().view.getTooltip() == "Shows the frogs on the screen.");

    rig.click(keyView);
    CHECK(areAlike(rig.picture(DancingRig::noBars), frogs));
    CHECK(areAlike(ofOther(), frogs));
    CHECK(rig.stereo().view.getTooltip() == "Shows on the screen what the pumping does to the sound.");
    rig.takeHandAway();
    CHECK(areAlike(rig.picture(fieldOfView), key)); // It goes on shining.
    CHECK(rig.app.editor.song() == song);

    rig.undo(); // The second pumper. The view is no step.
    CHECK(std::holds_alternative<NoEffect>(rig.app.editor.song().effects[1]));
    CHECK(areAlike(rig.picture(DancingRig::noBars), frogs));

    rig.click(keyView);
    CHECK(areAlike(rig.picture(DancingRig::noBars), pump));
}

TEST_CASE("a view that somebody has chosen is there again when the mixer opens, also one from an older RibBit")
{
    StereoRig rig;
    const auto isShownNext = [&](const juce::Image& view) { // As when the mixer opens again.
        MixerPanel next{rig.app, rig.positions};
        next.setSize(1248, 165);
        auto& card = test::find<mixer::EffectCard>(next, "FX 1");
        return areAlike(card.createComponentSnapshot(DancingRig::noBars, true, 2.0f), view);
    };
    const auto pump = pumpViewOf(Pumper{}), frogs = DancingRig::frogsAt({});
    CHECK(isShownNext(pump));
    SUBCASE("in this one")
    {
        for (const auto& view : {emptySpectrum(), frogs, pump}) {
            rig.click(keyView);
            CHECK(isShownNext(view));
        }
    }
    SUBCASE("in an older one, where the frogs came first")
    {
        constexpr auto older = "mixer.pumpersShowTheSound";
        rig.app.settings.setValue(older, false);
        CHECK(isShownNext(frogs));
        rig.app.settings.setValue(older, true);
        CHECK(isShownNext(pump));
        rig.click(keyView); // From now on, that one has nothing to say.
        CHECK(isShownNext(emptySpectrum()));
    }
}

TEST_CASE("while a pumper is off, its screen and View are dark, and a click on View counts for later")
{
    StereoRig rig{Pumper{.isOn = false}};
    test::letTimeGoBy(160); // The dial goes in.
    const auto screen = rig.picture(mixer::stereoPumper()->screen), key = rig.picture(fieldOfView);
    rig.click(keyView);
    rig.takeHandAway();
    CHECK(rig.pumper() == Pumper{.isOn = false});
    CHECK(areAlike(rig.picture(mixer::stereoPumper()->screen), screen));
    CHECK(areAlike(rig.picture(fieldOfView), key));
    rig.set(Pumper{});
    test::letTimeGoBy(160);
    CHECK(areAlike(rig.picture(DancingRig::noBars), emptySpectrum()));
    CHECK_FALSE(areAlike(rig.picture(fieldOfView), key));
}

TEST_CASE("the pump view shows the sound of the song, a box where the song is, and each change of a setting at once")
{
    PumpRig rig;
    CHECK(areAlike(rig.frogs(), pumpViewOf(withWideDip)));
    rig.hear(1755); // Three quarters of the second round.
    CHECK(rig.pointsOfBox() == 3);
    CHECK(rig.lightAt(48, 2) > 200);
    CHECK_FALSE(rig.isHeardAfterBeat());
    CHECK(rig.isHeardLater());

    rig.app.workspace.togglePlay();
    rig.hear(400);
    CHECK(rig.pointsOfBox() == 0);
    CHECK(rig.isHeardLater());
    const auto still = rig.frogs();
    rig.hear(1000);
    CHECK(areAlike(rig.frogs(), still));

    juce::Rectangle<int> drawn;
    rig.card().setCachedComponentImage(new test::WantsDrawing{drawn}); // The card owns it.
    drawn = {};
    auto shifted = withWideDip;
    shifted.shift = PumperShift{50};
    rig.set(shifted);
    CHECK(drawn.contains(mixer::stereoPumper()->screen));
    rig.card().setCachedComponentImage(nullptr);
    CHECK(rig.isHeardAfterBeat()); // It was buried before.
    CHECK_FALSE(rig.isHeardLater());

    SUBCASE("another song begins without a sound")
    {
        Song song = PumpRig::songWithSound();
        song.effects[0] = withWideDip;
        REQUIRE(rig.app.workspace.openSong(song).ok());
        rig.hear(100);
        CHECK(areAlike(rig.frogs(), pumpViewOf(withWideDip)));
    }
}

TEST_CASE("with a Sidechain, the box of the pump view goes with each dip, and there is none between two dips")
{
    Song song = PumpRig::songWithSound();
    slotIn(song, 0, {1, 2}) = Note{}; // Half a second after the start.
    Pumper listening = withWideDip;
    listening.sidechain = Sidechain{2};
    PumpRig rig{listening, song};
    const auto isBoxInDip = [&] { return rig.lightAt(16, 17) > 200; }; // Above the line there, and higher than a bar.
    rig.hear(305);
    CHECK_FALSE(isBoxInDip()); // Though the beat began long ago.
    rig.hear(300);
    CHECK(isBoxInDip());
    rig.hear(700);
    CHECK_FALSE(isBoxInDip());
    CHECK(rig.pointsOfBox() == 0);
}

TEST_CASE("with less movement, the pump view has no box, and goes on showing the sound")
{
    PumpRig rig;
    rig.panel->showsLessMovement = [] { return true; };
    rig.hear(1755);
    CHECK(rig.pointsOfBox() == 0);
    CHECK(rig.isHeardLater());
}

TEST_CASE("the keyboard and screen readers have the dial as the switch, by the name of the pedal")
{
    StereoRig rig;
    auto& stereo = rig.stereo();
    auto& on = rig.effectButton(nameOfSwitch);
    CHECK(on.isAccessible());
    CHECK_FALSE(stereo.dial.isAccessible());
    CHECK(stereo.view.isAccessible());
    CHECK(stereo.view.getTitle() == "FX 1 View");
    const juce::Rectangle dial{27, 5, 81, 80};
    const auto before = rig.picture(dial);
    on.grabKeyboardFocus();
    REQUIRE(on.hasKeyboardFocus(false));
    CHECK_FALSE(areAlike(rig.picture(dial), before));
    rig.window.getPeer()->handleKeyPress(juce::KeyPress{juce::KeyPress::returnKey});
    test::letTimeGoBy(200); // JUCE makes the click a moment later.
    rig.settle();
    CHECK(rig.pumper() == Pumper{.isOn = false});
    CHECK(stereo.dial.height() != mixer::DialHeight::out);
}

TEST_CASE("the bars of the stereo show how much of the sound the pumper lets through")
{
    for (const auto& [decibels, steps] :
         {std::pair{0.0f, 10}, {0.3f, 10}, {0.9f, 9}, {6.0f, 5}, {14.0f, 2}, {20.0f, 1}, {30.0f, 0}, {100.0f, 0}}) {
        CAPTURE(decibels);
        CHECK(mixer::stereoLevel(decibels) == steps);
    }
    StereoRig rig;
    const auto screen = mixer::stereoPumper()->screen;
    for (const float decibels : {100.0f, 6.0f, 0.0f}) {
        rig.card().showSquashed(decibels);
        CHECK(litSteps(rig.picture(screen)) == mixer::stereoLevel(decibels));
    }
}

TEST_CASE("the bars of the stereo go down on the beat of a song that plays, and are full again after Stop")
{
    DancingRig rig{Tempo{60}, {.depth = PumperDepth{100}, .release = PumperRelease{50}}};
    const auto screen = mixer::stereoPumper()->screen;
    rig.hear(5);
    CHECK(litSteps(rig.picture(screen)) == 0);
    rig.hear(950); // Just before the next beat, which is after a second.
    CHECK(litSteps(rig.picture(screen)) == 10);
    rig.hear(50);
    CHECK(litSteps(rig.picture(screen)) == 0);

    rig.app.workspace.togglePlay();
    rig.hear(400);
    CHECK(litSteps(rig.picture(screen)) == 10);
}

TEST_CASE("the frogs jump with the song, and stay where they are while nothing is heard")
{
    const auto resting = DancingRig::frogsAt({});
    CHECK(areAlike(DancingRig::frogsAt(11), resting));
    CHECK_FALSE(areAlike(DancingRig::frogsAt(10), resting));
    CHECK(areAlike(DancingRig::frogsAt(64), DancingRig::frogsAt(0))); // They begin again.
    StereoRig beforePlay;
    beforePlay.card().showView(mixer::ViewOfPumper::frogs);
    CHECK(areAlike(beforePlay.picture(DancingRig::noBars), resting));

    DancingRig rig; // A step has 250 ms.
    rig.hear(555);
    CHECK(areAlike(rig.frogs(), DancingRig::frogsAt(4)));
    rig.app.engine.jumpTo({0, 20});
    rig.hear(250);
    CHECK(rig.number() == 40);

    SUBCASE("with less movement, they rest")
    {
        rig.panel->showsLessMovement = [] { return true; };
        rig.hear(100);
        CHECK(areAlike(rig.frogs(), resting));
    }
    SUBCASE("without a sound device, until there is one again")
    {
        rig.hasDevice = false;
        rig.hear(150); // The mixer takes the sound as going on for the first 100 ms of it.
        CHECK(rig.number() == 41);
        rig.hear(1000);
        CHECK(rig.number() == 41);
        CHECK(litSteps(rig.picture(mixer::stereoPumper()->screen)) == 10);
        rig.hasDevice = true;
        rig.hear(500); // Two steps later.
        CHECK(rig.number() == 44);
    }
}

TEST_CASE("after Stop the pumper keeps the picture that was seen last, and Play goes on from it without a jump")
{
    DancingRig rig{Tempo{60}, {.depth = PumperDepth{100}, .release = PumperRelease{50}}}; // A step has 250 ms.
    rig.app.toggles.set(Toggle::playFromPatternStart, false);
    const auto screen = mixer::stereoPumper()->screen;
    rig.hear(1055); // In the middle of a dip.
    CHECK(litSteps(rig.picture(screen)) < 10);
    for (int stop = 0; stop < 6; ++stop) { // Early and late in a step.
        CAPTURE(rig.time);
        const int last = rig.number();
        rig.app.workspace.togglePlay();
        rig.hear(400);
        CHECK(rig.number() == last);
        CHECK(litSteps(rig.picture(screen)) == 10);

        rig.app.workspace.togglePlay();
        int before = last;
        for (int look = 0; look < 12; ++look) {
            rig.hear(50);
            const int now = rig.number();
            CHECK(now >= before);
            CHECK(now <= before + 1);
            before = now;
        }
        CHECK(before >= last + 3);
        rig.hear(35);
    }
}

TEST_CASE("while the song stands still, the picture of a pumper moves only with the playhead")
{
    DancingRig rig;
    rig.hear(680); // The second half of the third step.
    rig.app.workspace.togglePlay();
    rig.hear(100);
    CHECK(rig.number() == 5);

    SUBCASE("To start")
    {
        rig.app.workspace.backToStart();
        rig.hear(50);
        CHECK(rig.number() == 0);
    }
    SUBCASE("Play from the start of the pattern")
    {
        REQUIRE(rig.app.toggles.isOn(Toggle::playFromPatternStart));
        rig.app.workspace.togglePlay();
        rig.hear(50);
        CHECK(rig.number() == 0);
    }
    SUBCASE("the other song, which takes over the step, and this one again")
    {
        SongAside other;
        for (int change = 0; change < 2; ++change) {
            rig.app.workspace.swapSong(other);
            rig.settle();
            if (change == 0)
                rig.set(Pumper{});
            rig.hear(100);
            CHECK(rig.number() == 5);
        }
    }
    SUBCASE("a song that is opened begins at its start")
    {
        Song song = songWithFourPatterns();
        song.effects[0] = Pumper{};
        REQUIRE(rig.app.workspace.openSong(song).ok());
        rig.hear(50);
        CHECK(rig.number() == 0);
    }
    SUBCASE("less movement, and then as much as before")
    {
        rig.panel->showsLessMovement = [] { return true; };
        rig.hear(50);
        CHECK(areAlike(rig.frogs(), DancingRig::frogsAt({})));
        rig.panel->showsLessMovement = [] { return false; };
        rig.hear(50);
        CHECK(rig.number() == 5);
    }
}

TEST_CASE("a picture waits for the step that Play begins anew, but not for a jump back while the song plays")
{
    mixer::StepPictures pictures;
    pictures.stand(0);
    CHECK_FALSE(pictures.seen());
    const auto play = [&](int step, int halfSteps) {
        pictures.play(step, halfSteps);
        return pictures.seen();
    };
    CHECK(play(5, 11) == 11);
    pictures.stand(6); // The song has gone on a little before Stop.
    CHECK(pictures.seen() == 11);
    pictures.stand(6);
    CHECK(pictures.seen() == 11);
    CHECK(play(6, 12) == 12);
    CHECK(play(6, 13) == 13);
    pictures.stand(6);
    CHECK(play(6, 12) == 13);
    CHECK(play(6, 13) == 13);
    CHECK(play(7, 14) == 14);
    CHECK(play(6, 13) == 13);
    pictures.stand(6);
    pictures.stand(20);
    CHECK(pictures.seen() == 40);
    CHECK(play(3, 6) == 6);
}

TEST_CASE("backwards, a picture waits in the same way")
{
    mixer::StepPictures pictures;
    const auto play = [&](int step, int halfSteps) {
        pictures.play(step, halfSteps, PlayDirection::backwards);
        return pictures.seen();
    };
    const auto stand = [&](int step) {
        pictures.stand(step, PlayDirection::backwards);
        return pictures.seen();
    };
    CHECK(play(6, 13) == 13);
    CHECK(stand(5) == 13); // The song has gone on a little before Stop.
    CHECK(play(5, 11) == 11);
    CHECK(play(5, 10) == 10);
    CHECK(stand(5) == 10);
    CHECK(play(5, 11) == 10);
    CHECK(play(5, 10) == 10);
    CHECK(play(4, 9) == 9);
    CHECK(play(5, 10) == 10);
    CHECK(stand(5) == 10);
    CHECK(stand(20) == 41); // Play begins at the right edge of the step.
}

TEST_CASE("backwards, the frogs dance backwards")
{
    DancingRig rig; // A step has 250 ms.
    rig.app.toggles.set(Toggle::playFromPatternStart, false);
    rig.hear(1055);
    CHECK(rig.number() == 8);
    rig.app.workspace.setReverse(Reverse::notes);
    rig.hear(150); // Step 5 had gone on for 55 ms, and it goes back to its left edge first.
    CHECK(rig.number() == 7);
    rig.hear(125);
    CHECK(rig.number() == 6);
    rig.hear(125);
    CHECK(rig.number() == 5);
    rig.app.workspace.togglePlay();
    rig.hear(100);
    CHECK(rig.number() == 5);
    rig.app.workspace.togglePlay();
    rig.hear(50);
    CHECK(rig.number() == 5);
    rig.hear(250);
    CHECK(rig.number() == 3);
}

TEST_CASE("each step has two pictures of the same length whenever the mixer looks, and a very short step has one")
{
    struct Speed {
        int tempo;
        int shuffle = 0;
        bool isHalf = false;
    };
    constexpr double shortestWithTwo = 114; // In milliseconds, like all here.
    std::map<int, juce::Image> drawn;
    for (const auto& [tempo, shuffle, isHalf] :
         {Speed{60}, {100}, {120}, {131}, {132}, {140}, {200}, {120, 40}, {90, 100}, {140, 0, true}})
        for (const int firstLook : {5, 30}) {
            CAPTURE(tempo);
            CAPTURE(shuffle);
            CAPTURE(isHalf);
            CAPTURE(firstLook);
            Song song = songWithFourPatterns();
            song.shuffle = Shuffle{shuffle};
            DancingRig rig{Tempo{tempo}, {}, song};
            rig.firstLook = firstLook;
            rig.app.workspace.setHalfSpeed(isHalf);
            const auto startOf = [&, tempoToPlay = tempo, shuffleToPlay = shuffle, factor = isHalf ? 2 : 1](int step) {
                const auto ticks = static_cast<double>(stepStartTick(step, Shuffle{shuffleToPlay}));
                return factor * 1000 * framesPerStep(Tempo{tempoToPlay}, 1) * ticks / ticksPerStep;
            };
            rig.hear(firstLook);
            for (int step = 0; rig.time < 700; rig.hear(50)) {
                while (startOf(step + 1) <= rig.time)
                    ++step;
                const double length = startOf(step + 1) - startOf(step), over = rig.time - startOf(step);
                const double toChange = std::min({over, std::abs(over - length / 2), length - over});
                if (toChange < 1)
                    continue; // The picture changes at this moment, to a sample.
                CAPTURE(rig.time);
                const bool isSecond = length >= shortestWithTwo && over >= length / 2;
                const int number = 2 * step + (isSecond ? 1 : 0);
                CAPTURE(number);
                auto& image = drawn[number];
                if (image.isNull())
                    image = DancingRig::frogsAt(number);
                CHECK(areAlike(rig.frogs(), image));
            }
        }
}

TEST_CASE("in a pattern of one step, the frogs go back to its first picture each time")
{
    Song song = songWithFourPatterns();
    song.patterns.at(0).at({0, 1}) = PatternBreak{};
    DancingRig rig{Tempo{120}, {}, song}; // A step has 125 ms.
    for (int look = 0; look < 12; ++look) {
        rig.hear(look == 0 ? 5 : 50);
        CAPTURE(rig.time);
        const bool isSecond = 2 * (rig.time % 125) >= 125;
        CHECK(areAlike(rig.frogs(), DancingRig::frogsAt(isSecond ? 1 : 0)));
    }
}

TEST_CASE("the frogs keep the time of their song while the other one is in view")
{
    DancingRig rig;
    SongAside other;
    rig.hear(555);
    rig.app.workspace.swapSong(other);
    rig.settle();
    rig.hear(700);
    rig.app.workspace.swapSong(other);
    rig.settle();
    rig.hear(50); // To 1305 ms, which is early in the sixth step.
    CHECK(areAlike(rig.frogs(), DancingRig::frogsAt(10)));
    rig.hear(100);
    CHECK(areAlike(rig.frogs(), DancingRig::frogsAt(11)));
}

namespace {
struct GlowingRig : DancingRig {
    using DancingRig::DancingRig;

    static double blueIn(const juce::Image& picture)
    {
        double all = 0;
        for (int y = 0; y < picture.getHeight(); ++y)
            for (int x = 0; x < picture.getWidth(); ++x)
                all += picture.getPixelAt(x, y).getBlue();
        return all;
    }
    // How strongly it shines, from 0 to 1.
    double lightOf(juce::Rectangle<int> ring)
    {
        const auto alone = [&](float strength) {
            mixer::EffectCard card{1};
            card.setSize(mixer::stereoPumperWidth, 150);
            card.show(pumper());
            card.glow(strength);
            return blueIn(card.createComponentSnapshot(ring, true, 2.0f));
        };
        const auto dark = alone(0);
        return (blueIn(picture(ring)) - dark) / (alone(1) - dark);
    }
    bool shines(double wanted)
    {
        const auto isNear = [&](juce::Rectangle<int> ring) { return std::abs(lightOf(ring) - wanted) < 0.03; };
        return isNear(ringOfDial) && isNear(ringOfPad);
    }

    static inline const juce::Rectangle<int> ringOfDial{60, 62, 16, 6}, ringOfPad{430, 32, 45, 45};
};
} // namespace

TEST_CASE("the rings of the stereo glow with the beat of the song, whatever its Speed is")
{
    GlowingRig rig{Tempo{60}, Pumper{.steps = PumperSteps{16}}};
    rig.hear(5);
    CHECK(rig.shines(1));
    juce::Rectangle<int> drawn;
    rig.card().setCachedComponentImage(new test::WantsDrawing{drawn}); // The card owns it, and wants all drawn at once.
    drawn = {};
    rig.hear(500);
    CHECK(drawn.contains(GlowingRig::ringOfDial));
    CHECK(drawn.contains(GlowingRig::ringOfPad));
    rig.card().setCachedComponentImage(nullptr);
    CHECK(rig.shines(0.7));

    SUBCASE("they are never dark, and have all their light on the next beat")
    {
        rig.hear(450);
        CHECK(rig.shines(0.4));
        rig.hear(50);
        CHECK(rig.shines(1));
    }
    SUBCASE("after Stop, they shine evenly")
    {
        rig.app.workspace.togglePlay();
        rig.hear(100);
        CHECK(rig.shines(1));
    }
    SUBCASE("with less movement, they shine evenly")
    {
        rig.panel->showsLessMovement = [] { return true; };
        rig.hear(100);
        CHECK(rig.shines(1));
    }
    SUBCASE("while the effect is off, they are dark")
    {
        rig.panel->showsLessMovement = [] { return true; }; // The dial is in at once.
        rig.set(Pumper{.isOn = false});
        const auto off = rig.picture(GlowingRig::ringOfPad);
        rig.panel->showsLessMovement = [] { return false; };
        rig.hear(450);
        CHECK(areAlike(rig.picture(GlowingRig::ringOfPad), off));
    }
}

TEST_CASE("the rings of the stereo shine evenly in a song with more than three beats in a second")
{
    GlowingRig rig{Tempo{200}};
    for (int look = 0; look < 8; ++look) {
        rig.hear(50);
        CAPTURE(rig.time);
        CHECK(rig.shines(1));
    }
}

namespace {
const juce::Rectangle<int> drumOnGlass{354, 34, 26, 20}, curveOnGlass{393, 34, 26, 20};
const juce::Rectangle<int> trackOnGlass{346, 60, 42, 12}, hertzOnGlass{388, 60, 36, 12};

struct FlashingRig : DancingRig {
    using DancingRig::DancingRig;

    int lightOfDrum() // In its middle.
    {
        const auto drum = picture(drumOnGlass);
        return drum.getPixelAt(drum.getWidth() / 2, drum.getHeight() / 2).getGreen();
    }
    bool isLit() { return lightOfDrum() > 170; }
    bool isDim() { return lightOfDrum() < 110; }
};

// A second is a beat, and the muted second track has a note on every so many steps.
Song songWithHits(int stepsBetween)
{
    Song song = songWithFourPatterns();
    for (int step = 0; step < stepCount; step += stepsBetween)
        slotIn(song, 0, {1, step}) = Note{};
    song.tracks[1].mute = true;
    return song;
}
} // namespace

TEST_CASE("the track and the frequency always stand at the right of the screen, and are dim while they are off")
{
    StereoRig rig;
    const auto isLit = [&](juce::Rectangle<int> part, int brightness) {
        return !brightPart(rig.picture(part), brightness).isEmpty();
    };
    CHECK(rig.stereo().drum.text() == "Off");
    CHECK(rig.stereo().curve.text() == "Off");
    for (const auto& picture : {drumOnGlass, curveOnGlass}) {
        CHECK(isLit(picture, 25));
        CHECK_FALSE(isLit(picture, 60));
    }
    for (const auto& value : {trackOnGlass, hertzOnGlass}) {
        CHECK(isLit(value, 90));
        CHECK_FALSE(isLit(value, 160));
    }

    rig.set(Pumper{.sidechain = Sidechain{16}, .bassOnly = PumperBass{500}});
    CHECK(rig.stereo().drum.text() == "Track 16");
    CHECK(rig.stereo().curve.text() == "500 Hz");
    CHECK(rig.value() == "Depth 70%"); // The key stays the one that somebody has chosen.
    CHECK(isLit(drumOnGlass, 60));
    CHECK_FALSE(isLit(drumOnGlass, 130)); // It waits for a hit.
    CHECK(isLit(curveOnGlass, 200));
    CHECK(isLit(trackOnGlass, 220));
    CHECK(isLit(hertzOnGlass, 220));

    rig.set(Pumper{.sidechain = Sidechain{16}, .bassOnly = PumperBass{500}, .isOn = false});
    CHECK_FALSE(isLit(drumOnGlass, 25));
    CHECK_FALSE(isLit(curveOnGlass, 25));
    CHECK(isLit(trackOnGlass, 220));
    CHECK(isLit(hertzOnGlass, 220));
}

TEST_CASE("a press on the picture of a key or on the value under it is one on the key")
{
    const Pumper before{.sidechain = Sidechain{3}, .bassOnly = PumperBass{200}};
    StereoRig rig{before};
    const auto check = [&](const char* name, const char* value, mixer::StereoReadout& readout, const Pumper& off) {
        CAPTURE(name);
        const auto across = static_cast<float>(readout.getBounds().getCentreX());
        for (const float y : {44.0f, 66.0f}) {
            rig.click(rig.key("Depth"));
            rig.click({across, y});
            CHECK(rig.value() == value);
            CHECK(rig.key(name).hasKeyboardFocus(false));
            CHECK(rig.pumper() == before);
            rig.click({across, y});
            rig.click({across, y}, 100); // A double-click, as on the key.
            CHECK(rig.pumper() == off);
            rig.undo();
            CHECK(rig.pumper() == before);
        }
        CHECK(readout.getTooltip() == rig.key(name).getTooltip());
        CHECK_FALSE(readout.isAccessible()); // It would only say all of the key once more.
    };
    check("Sidechain", "Sidechain Track 3", rig.stereo().drum, Pumper{.bassOnly = PumperBass{200}});
    check("Bass only", "Bass only below 200 Hz", rig.stereo().curve, Pumper{.sidechain = Sidechain{3}});
}

TEST_CASE("the values at the right of the screen show a selected note, and a right click takes them out of it")
{
    NoteRig rig;
    rig.putNote({{"effect.1.pumper.sidechain", 5.0}, {"effect.1.pumper.bass_only", 180.0}});
    rig.workspace.tapSlot(slotOfNote);
    rig.settle();
    CHECK(rig.stereo().drum.text() == "Track 5");
    CHECK(rig.stereo().curve.text() == "180 Hz");
    rig.window.button = juce::ModifierKeys::rightButtonModifier;
    rig.click({368, 44});
    CHECK(rig.changes() == ControlChanges{{"effect.1.pumper.bass_only", 180.0}});
    CHECK(rig.stereo().drum.text() == "Off");
    rig.click({406, 66});
    CHECK(rig.changes().empty());
    CHECK(rig.pumper() == Pumper{});
}

TEST_CASE("the drum flashes with each note of the track that the pumper listens to, also while that track is muted")
{
    FlashingRig rig{Tempo{60}, Pumper{.sidechain = Sidechain{2}}, songWithHits(4)};
    SUBCASE("as on every computer") {}
    SUBCASE("with less movement, because it shows what the effect does")
    {
        rig.panel->showsLessMovement = [] { return true; };
    }
    rig.hear(55);
    CHECK(rig.isLit());
    juce::Rectangle<int> drawn;
    rig.card().setCachedComponentImage(new test::WantsDrawing{drawn}); // The card owns it, and wants all drawn at once.
    drawn = {};
    rig.hear(500);
    CHECK(drawn.contains(drumOnGlass));
    rig.card().setCachedComponentImage(nullptr);
    CHECK(rig.isDim());
    rig.hear(400);
    CHECK(rig.isDim());
    rig.hear(100); // The next beat.
    CHECK(rig.isLit());
}

TEST_CASE("notes that come faster than three times a second keep the drum lit, or it would flicker")
{
    FlashingRig rig{Tempo{60}, Pumper{.sidechain = Sidechain{2}}, songWithHits(1)};
    rig.hear(305);
    for (int look = 0; look < 20; ++look) {
        rig.hear(50);
        CAPTURE(rig.time);
        CHECK(rig.isLit());
    }
}

TEST_CASE("the drum stays dim while the pumper listens to a track without notes, or to none")
{
    for (const int track : {0, 3}) {
        CAPTURE(track);
        FlashingRig rig{Tempo{60}, Pumper{.sidechain = Sidechain{track}}, songWithHits(4)};
        rig.hear(55);
        CHECK(rig.isDim());
    }
}
