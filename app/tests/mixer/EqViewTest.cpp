#include "../HiddenWindow.h"
#include "EqRig.h"
#include "FaderMouse.h"
#include "mixer/EqSettings.h"
#include "synth/mix/EqDesign.h"

using namespace iconsequence;
using test::EqRig;
using test::FaderMouse;
using test::Hand;
using test::slip;

namespace {
juce::Rectangle<int> placeIn(const juce::Component& parent, const juce::Component& child)
{
    return parent.getLocalArea(&child, child.getLocalBounds());
}
} // namespace

TEST_CASE("an EQ from the list of the plus changes nothing yet, and Edit opens its large view over the sends")
{
    EqRig rig;
    CHECK(rig.eq() == Eq{});
    CHECK_FALSE(rig.isOpen());
    const auto faderBefore = placeIn(rig.board(), rig.fader("Track 7"));

    rig.open();
    REQUIRE(rig.isOpen());
    const auto picture = placeIn(rig.board(), *rig.curve());
    CHECK(picture.getWidth() == rig.board().getWidth());
    for (int place = 1; place <= effectPlaceCount; ++place) {
        CAPTURE(place);
        CHECK(rig.send(7, place).isVisible() == (place == 4));
        CHECK(test::find(*rig.panel, "FX " + juce::String(place) + " on").getParentComponent()->isVisible());
    }
    CHECK(placeIn(rig.board(), rig.send(7, 4)).getY() >= picture.getBottom());
    CHECK(placeIn(rig.board(), rig.send(7, 4)).getBottom() <= faderBefore.getY());
    CHECK(placeIn(rig.board(), rig.fader("Track 7")) == faderBefore);

    FaderMouse{rig.send(7, 4)}.drag(-105.0f);
    CHECK(rig.settings(6).sends[3] == Volume{50});
}

TEST_CASE("another press, All FX and Escape each lead back from the large view, and the pedals never move")
{
    EqRig rig;
    const auto isAsBefore = [&] {
        for (int place = 1; place <= effectPlaceCount; ++place)
            if (!rig.send(7, place).isVisible())
                return false;
        return !rig.isOpen() &&
               placeIn(rig.board(), rig.send(7, 5)).getY() > placeIn(rig.board(), rig.send(7, 4)).getBottom();
    };
    auto& wayBack = test::find<juce::TextButton>(rig.board(), "Back to all effects");
    auto& edit = test::find<juce::Button>(*rig.panel, "Edit FX 4");
    const auto& card = *edit.getParentComponent();
    const auto pedal = placeIn(*rig.panel, card);
    REQUIRE(isAsBefore());
    const std::vector<std::pair<const char*, std::function<void()>>> ways{
        {"Edit", [&] { rig.press("Edit FX 4"); }},
        {"the frog", [&] { rig.press("Frog of FX 4"); }},
        {"All FX", [&] { wayBack.onClick(); }},
        {"Escape", [&] { CHECK(rig.panel->goBack()); }},
    };
    for (const auto& [name, goBack] : ways)
        for (const auto* opens : {"Edit FX 4", "Frog of FX 4"}) {
            CAPTURE(juce::String{name});
            CAPTURE(juce::String{opens});
            rig.press(opens);
            CHECK_FALSE(isAsBefore());
            CHECK(rig.isOpen());
            CHECK(edit.getToggleState());
            CHECK(wayBack.isVisible());
            CHECK(wayBack.getButtonText() == juce::String::charToString(0x2039) + "  All FX");
            CHECK(placeIn(*rig.panel, card) == pedal);
            goBack();
            CHECK(isAsBefore());
            CHECK_FALSE(edit.getToggleState());
            CHECK_FALSE(wayBack.isVisible());
            CHECK(placeIn(*rig.panel, card) == pedal);
        }
    CHECK_FALSE(rig.panel->goBack()); // The next Escape closes the mixer.
}

TEST_CASE("the keyboard stays with its slider while the large view opens and closes, and goes from the view to Edit")
{
    EqRig rig;
    const test::HiddenWindow window{*rig.panel}, windowOfBoard{rig.board()};
    auto& gain = rig.inHand(3, "Gain");
    gain.grabKeyboardFocus();
    REQUIRE(gain.hasKeyboardFocus(true));
    rig.press("Frog of FX 4");
    CHECK(gain.hasKeyboardFocus(true));
    rig.press("Frog of FX 4");
    CHECK(gain.hasKeyboardFocus(true));

    rig.open();
    rig.curve()->grabKeyboardFocus();
    REQUIRE(rig.curve()->hasKeyboardFocus(true));
    CHECK(rig.panel->goBack());
    CHECK(test::find(*rig.panel, "Edit FX 4").hasKeyboardFocus(true));
}

TEST_CASE("each setting of a band changes only what it is called")
{
    EqRig rig;
    for (int band = 1; band <= Eq::bandCount; ++band) {
        CAPTURE(band);
        Eq expected = rig.eq();
        auto& changed = expected.bands[static_cast<std::size_t>(band - 1)];
        rig.inHand(band, "Freq").setValue(60, juce::sendNotificationSync);
        changed.frequency = EqFrequency{630};
        CHECK(rig.eq() == expected);
        rig.inHand(band, "Gain").setValue(-13, juce::sendNotificationSync);
        changed.gain = EqGain{-13};
        CHECK(rig.eq() == expected);
        rig.inHand(band, "Q").setValue(0, juce::sendNotificationSync);
        changed.q = EqQ{EqQ::lowest};
        CHECK(rig.eq() == expected);
        changed.type = EqBand::Type::lowPass;
        rig.change(expected);
        rig.inHand(band, "Slope").setValue(3, juce::sendNotificationSync);
        changed.slope = EqBand::Slope::of48;
        CHECK(rig.eq() == expected);
        changed.type = EqBand::Type::highShelf;
        rig.change(expected);
        rig.inHand(band, "Shift").setValue(-40, juce::sendNotificationSync);
        changed.shift = EqShift{-40};
        CHECK(rig.eq() == expected);
    }
}

TEST_CASE("every band can have every type, and Type says what the band does to which tones")
{
    using Type = EqBand::Type;
    struct Choice {
        const char* name;
        Type type;
        const char* does;
        const char* tones; // Empty for a band that is off.
    };
    const std::vector<Choice> types{{"Off", Type::off, "Changes nothing. The band keeps its settings.", ""},
                                    {"Bell", Type::bell, "Changes the tones ", "around "},
                                    {"Low pass", Type::lowPass, "Takes away the tones ", "above "},
                                    {"High pass", Type::highPass, "Takes away the tones ", "below "},
                                    {"Band pass", Type::bandPass, "Leaves only the tones ", "around "},
                                    {"Low shelf", Type::lowShelf, "Changes the tones ", "below "},
                                    {"High shelf", Type::highShelf, "Changes the tones ", "above "}};
    const std::array usual{"80 Hz", "250 Hz", "1 kHz", "4 kHz", "10 kHz"};
    EqRig rig;
    for (int band = 1; band <= Eq::bandCount; ++band) {
        CAPTURE(band);
        const auto index = static_cast<std::size_t>(band - 1);
        auto expected = rig.eq();
        for (std::size_t place = 0; place < types.size(); ++place) {
            const auto& [name, type, does, tones] = types[place];
            CAPTURE(name);
            rig.chooseType(band, name);
            expected.bands[index].type = type;
            CHECK(rig.eq() == expected); // Nothing else has changed.
            CHECK(rig.box(band, "Type").amount() == static_cast<int>(place));
            const auto range = type == Type::off ? juce::String{} : juce::String{tones} + usual[index] + ".";
            CHECK(rig.box(band, "Type").getTooltip().upToFirstOccurrenceOf("\n", false, false) == does + range);
            CHECK(rig.box(band, "Gain").isEnabled() == hasGain(type));
            CHECK((rig.wordsOf(band, "Gain") == "off") == !hasGain(type));
            for (const auto* setting : {"Freq", "Q"}) {
                CAPTURE(juce::String{setting});
                CHECK(rig.box(band, setting).isEnabled() == (type != Type::off));
                CHECK((rig.wordsOf(band, setting) == "off") == (type == Type::off));
            }
        }
    }
}

TEST_CASE("every setting of a band shows again what it has set")
{
    for (const auto& [type, frequency, gain, q, slope, shift, threshold] : mixer::eqBandSettings())
        for (const auto* setting : {&type, &frequency, &gain, &q, &slope, &shift, &threshold}) {
            CAPTURE(setting->id);
            Effect changed = Eq{};
            setting->write(changed, setting->read(changed));
            CHECK(changed == Effect{Eq{}}); // The slider shows the usual amount as it is.
            for (int amount = setting->lowest; amount <= setting->highest; ++amount) {
                setting->write(changed, amount);
                CHECK(setting->read(changed) == amount);
            }
        }
}

TEST_CASE("a frequency and a Q between two steps of the slider are shown as they are, until somebody turns it")
{
    EqRig rig;
    Eq eq;
    eq.bands[1] = {.frequency = EqFrequency{441}, .gain = EqGain{-1}, .q = EqQ{17}};
    rig.change(eq);
    auto& frequency = rig.inHand(2, "Freq");
    CHECK(rig.wordsOf(2, "Freq") == "441 Hz");
    CHECK(rig.wordsOf(2, "Q") == "1.7");
    CHECK(rig.wordsOf(2, "Gain") == juce::String::charToString(0x2212) + "0.5 dB");
    CHECK(rig.eq() == eq);
    frequency.setValue(frequency.getValue() + 1, juce::sendNotificationSync);
    CHECK(rig.wordsOf(2, "Freq") == "475 Hz");
    CHECK(rig.eq().bands[1].frequency == EqFrequency{475});
}

TEST_CASE("a double-click on a slider returns to the usual value, also from one that is too near for a step of it")
{
    EqRig rig;
    Eq eq;
    eq.bands[1].frequency = EqFrequency{251};
    rig.change(eq);
    FaderMouse{rig.inHand(2, "Freq")}.doubleClick();
    CHECK(rig.eq() == Eq{});
    rig.deliverChanges();
    CHECK(rig.wordsOf(2, "Freq") == "250 Hz");
    rig.app.workspace.undo();
    CHECK(rig.eq() == eq);
}

TEST_CASE("the large view closes when its EQ goes away, also while one of its settings is held")
{
    EqRig rig;
    rig.open();
    SUBCASE("Undo")
    {
        rig.app.workspace.undo();
    }
    SUBCASE("another effect")
    {
        rig.change(Delay{});
    }
    SUBCASE("the button")
    {
        rig.press("Remove FX 4");
    }
    SUBCASE("another song, with an EQ in the same place")
    {
        Song other = makeNewSong();
        other.effects[3] = Eq{};
        REQUIRE(rig.app.workspace.openSong(other).ok());
    }
    SUBCASE("held")
    {
        FaderMouse hand{rig.inHand(2, "Gain")};
        hand.press(100.0f);
        hand.moveTo(60.0f);
        REQUIRE(rig.eq().bands[1].gain != EqGain{0});
        rig.change(NoEffect{});
        const auto before = rig.app.editor.song();
        hand.moveTo(20.0f);
        hand.release();
        CHECK(rig.app.editor.song() == before);
    }
    rig.deliverChanges();
    CHECK_FALSE(rig.isOpen());
    CHECK(rig.send(1, 1).isVisible());
}

TEST_CASE("the curve goes where the sound does")
{
    EqRig rig;
    Eq eq;
    eq.bands[0].type = EqBand::Type::highPass;
    eq.bands[1] = {.frequency = EqFrequency{300}, .gain = EqGain{-16}, .q = EqQ{15}};
    eq.bands[3] = {.frequency = EqFrequency{5000}, .gain = EqGain{20}, .q = EqQ{8}};
    rig.change(eq);
    rig.open();
    const auto& curve = *rig.curve();
    const auto image = rig.curve()->createComponentSnapshot(curve.getLocalBounds());
    for (const int hertz : {60, 200, 500, 900, 3000, 7000, 15000}) {
        CAPTURE(hertz);
        const auto place = curve.placeOf(hertz, EqResponse(asHeard(eq), 48000).gainAt(hertz)).toInt();
        const auto isOnCurve = [&](int y) { return image.getPixelAt(place.x, y) == look::colour::active; };
        CHECK((isOnCurve(place.y - 1) || isOnCurve(place.y) || isOnCurve(place.y + 1)));
        CHECK_FALSE(isOnCurve(place.y - 6));
        CHECK_FALSE(isOnCurve(place.y + 6));
    }
}

TEST_CASE("a point goes with the hand to another frequency and gain, and one drag is one step to undo")
{
    EqRig rig;
    rig.open();
    auto& curve = *rig.curve();
    const auto from = curve.placeOf(1000, 0), to = curve.placeOf(2000, 9);
    Hand hand{curve};
    hand.press(from + juce::Point{12.0f, -12.0f}); // Not right on it.
    CHECK(rig.eq() == Eq{});
    hand.moveBy(3.0f, 0.0f); // Still a tap.
    CHECK(rig.eq() == Eq{});
    hand.moveBy(slip - 3.0f, -slip);
    CHECK(rig.eq() == Eq{});
    hand.moveBy((to.x - from.x) / 2, 0.0f);
    hand.moveBy((to.x - from.x) / 2, to.y - from.y);
    hand.release();
    Eq expected;
    expected.bands[2].gain = EqGain{18};
    expected.bands[2].frequency = rig.eq().bands[2].frequency;
    CHECK(rig.eq() == expected);
    CHECK(std::abs(expected.bands[2].frequency.value() - 2000) <= 10);
    rig.deliverChanges();
    CHECK(rig.box(3, "Gain").amount() == 18);

    hand.moveBy(50.0f, 50.0f); // Nobody holds it any more.
    CHECK(rig.eq() == expected);
    rig.app.workspace.undo();
    CHECK(rig.eq() == Eq{});
}

TEST_CASE("after a press on a point of an EQ, the arrow keys move it by the steps of its sliders, and nothing else")
{
    EqRig rig;
    Eq eq;
    eq.bands[4].type = EqBand::Type::lowPass;
    rig.change(eq);
    rig.open();
    test::HiddenWindow window{rig.board()};
    auto& curve = *rig.curve();
    auto expected = rig.app.editor.song();
    const auto isNow = [&](const Eq& wanted) {
        rig.deliverChanges();
        expected.effects[3] = wanted;
        return rig.app.editor.song() == expected;
    };
    const auto press = [&](std::initializer_list<int> keys) {
        for (const int key : keys)
            CHECK(window.getPeer()->handleKeyPress(juce::KeyPress{key}));
    };
    using Key = juce::KeyPress;

    window.clickAt(curve, curve.placeOf(1000, 0), 1000);
    CHECK(isNow(eq));
    press({Key::rightKey, Key::upKey, Key::upKey});
    auto withThird = eq;
    withThird.bands[2].frequency = EqFrequency{1060};
    withThird.bands[2].gain = EqGain{2};
    CHECK(isNow(withThird));

    window.clickAt(curve, curve.placeOf(10000, -3), 2000); // A Pass has no gain, so its Q goes up and down.
    press({Key::leftKey, Key::upKey});
    auto withBoth = withThird;
    withBoth.bands[4].frequency = EqFrequency{9500};
    withBoth.bands[4].q = mixer::narrower(eq.bands[4].q, 1);
    CHECK(isNow(withBoth));
    press({Key::downKey});
    withBoth.bands[4].q = eq.bands[4].q;
    CHECK(isNow(withBoth));

    rig.app.workspace.undo(); // Each point is a step of its own.
    CHECK(isNow(withThird));
    rig.app.workspace.undo();
    CHECK(isNow(eq));
}

TEST_CASE("a drag with the right button changes Q, up is narrower, and a click with it changes nothing")
{
    EqRig rig;
    rig.open();
    auto& curve = *rig.curve();
    Hand hand{curve, juce::ModifierKeys::rightButtonModifier};
    hand.press(curve.placeOf(1000, 0));
    hand.release();
    CHECK(rig.eq() == Eq{});

    hand.press(curve.placeOf(1000, 0));
    hand.moveBy(0.0f, -slip - 30.0f);
    Eq expected;
    CHECK(rig.eq().bands[2].q > EqQ{10});
    expected.bands[2].q = rig.eq().bands[2].q;
    CHECK(rig.eq() == expected);
    hand.moveBy(0.0f, slip + 60.0f);
    CHECK(rig.eq().bands[2].q < EqQ{10});
    expected.bands[2].q = rig.eq().bands[2].q;
    CHECK(rig.eq() == expected);
    hand.moveBy(0.0f, 1000.0f);
    CHECK(rig.eq().bands[2].q == EqQ{EqQ::lowest});
    hand.release();
    rig.app.workspace.undo();
    CHECK(rig.eq() == Eq{});
}

TEST_CASE("a drag with the right button to the side changes Q as well, right is narrower, and both ways add up")
{
    const auto qAfter = [](float right, float down) {
        EqRig rig;
        rig.open();
        Hand hand{*rig.curve(), juce::ModifierKeys::rightButtonModifier};
        hand.press(rig.curve()->placeOf(1000, 0));
        hand.moveBy(right, down);
        hand.release();
        Eq expected;
        expected.bands[2].q = rig.eq().bands[2].q;
        CHECK(rig.eq() == expected);
        return expected.bands[2].q;
    };
    constexpr float way = slip + 30.0f;
    CHECK(qAfter(way, 0) > EqQ{10});
    CHECK(qAfter(way, 0) == qAfter(0, -way));
    CHECK(qAfter(-way, 0) < EqQ{10});
    CHECK(qAfter(-way, 0) == qAfter(0, way));
    CHECK(qAfter(way, -way) == qAfter(0, -way - 30));
    CHECK(qAfter(way, way) == EqQ{10});
}

TEST_CASE("the wheel over a point changes its Q, and elsewhere it changes nothing")
{
    EqRig rig;
    rig.open();
    auto& curve = *rig.curve();
    Hand hand{curve};
    hand.turnWheel(curve.placeOf(500, 10), 3);
    CHECK(rig.eq() == Eq{});
    hand.turnWheel(curve.placeOf(1000, 0), 2);
    Eq expected;
    expected.bands[2].q = EqQ{12};
    CHECK(rig.eq() == expected);
    hand.turnWheel(curve.placeOf(1000, 0), -3);
    expected.bands[2].q = EqQ{9};
    CHECK(rig.eq() == expected);
}

TEST_CASE("the point of a pass goes up and down with its Q, and the wheel does not lose it")
{
    Eq eq;
    eq.bands[0] = {.frequency = EqFrequency{100}, .gain = EqGain{7}, .q = EqQ{10}};
    SUBCASE("High pass")
    {
        eq.bands[0].type = EqBand::Type::highPass;
    }
    SUBCASE("Low pass")
    {
        eq.bands[0].type = EqBand::Type::lowPass;
    }
    SUBCASE("Band pass")
    {
        eq.bands[0].type = EqBand::Type::bandPass;
    }
    EqRig rig;
    rig.change(eq);
    rig.open();
    auto& curve = *rig.curve();
    Hand hand{curve};
    hand.press(curve.placeOf(100, 0));
    hand.moveBy(0.0f, -slip);
    hand.moveBy(0.0f, curve.placeOf(100, 6).y - curve.placeOf(100, 0).y);
    hand.release();
    eq.bands[0].q = EqQ{20};
    CHECK(rig.eq() == eq);

    hand.press(curve.placeOf(100, 6));
    hand.moveBy(0.0f, -20000.0f); // Far beyond the window.
    hand.release();
    CHECK(rig.eq().bands[0].q == EqQ{EqQ::highest});
    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK(rig.eq() == eq);

    hand.turnWheel(curve.placeOf(100, 6), 30);
    eq.bands[0].q = EqQ{EqQ::highest};
    CHECK(rig.eq() == eq);
}

TEST_CASE("the wheel goes on with the point of a pass while the pointer stands still, however far the point goes")
{
    EqRig rig;
    Eq eq;
    eq.bands[0] = {.type = EqBand::Type::highPass, .frequency = EqFrequency{100}, .gain = EqGain{0}, .q = EqQ{7}};
    rig.change(eq);
    rig.open();
    auto& curve = *rig.curve();
    Hand hand{curve};
    const auto place = curve.placeOf(100, -3);
    for (int notch = 0; notch < 12; ++notch)
        hand.turnWheel(place, 1); // JUCE also says after each turn that the mouse has moved.
    eq.bands[0].q = EqQ{22};
    CHECK(rig.eq() == eq);
    hand.turnWheel(place.translated(60.0f, 0.0f), 1);
    CHECK(rig.eq() == eq);
}

TEST_CASE("the wheel does not lose the point of a pass when the mouse slips by a pixel")
{
    EqRig rig;
    Eq eq;
    eq.bands[0] = {.type = EqBand::Type::highPass, .frequency = EqFrequency{100}, .gain = EqGain{0}, .q = EqQ{10}};
    rig.change(eq);
    rig.open();
    auto& curve = *rig.curve();
    Hand hand{curve};
    const auto place = curve.placeOf(100, 0);
    for (int notch = 0; notch < 10; ++notch)
        hand.turnWheel(place.translated(static_cast<float>(notch % 2), 0.0f), 1);
    auto expected = eq;
    expected.bands[0].q = EqQ{24};
    CHECK(rig.eq() == expected);
    hand.turnWheel(place.translated(slip + 1, 0.0f), 1); // The point is no longer there.
    CHECK(rig.eq() == expected);
    rig.app.workspace.undo();
    CHECK(rig.eq() == eq);
}

TEST_CASE("a double-click on a point sets its gain to 0 dB")
{
    EqRig rig;
    Eq eq;
    eq.bands[3].gain = EqGain{20};
    rig.change(eq);
    rig.open();
    auto& curve = *rig.curve();
    Hand{curve}.doubleClick(curve.placeOf(4000, 10));
    CHECK(rig.eq() == Eq{});
}

TEST_CASE("a double-click on the point of a pass leaves its gain, which counts again for another type")
{
    EqRig rig;
    Eq eq;
    eq.bands[0] = {.type = EqBand::Type::highPass, .frequency = EqFrequency{100}, .gain = EqGain{7}, .q = EqQ{10}};
    rig.change(eq);
    rig.open();
    const auto step = rig.app.editor.undoStepNumber();
    Hand{*rig.curve()}.doubleClick(rig.curve()->placeOf(100, 0));
    CHECK(rig.eq() == eq);
    CHECK(rig.app.editor.undoStepNumber() == step);
}

TEST_CASE("the wheel over one point is a step to undo of its own, right after another point or a double-click")
{
    EqRig rig;
    Eq eq;
    eq.bands[3].gain = EqGain{20};
    rig.change(eq);
    rig.open();
    auto& curve = *rig.curve();
    Hand hand{curve};
    Eq between;
    SUBCASE("another point")
    {
        hand.turnWheel(curve.placeOf(1000, 0), 2);
        between = rig.eq();
        hand.turnWheel(curve.placeOf(4000, 10), 2);
    }
    SUBCASE("a double-click")
    {
        hand.turnWheel(curve.placeOf(4000, 10), 1);
        eq = rig.eq();
        hand.doubleClick(curve.placeOf(4000, 10));
        between = rig.eq();
        hand.turnWheel(curve.placeOf(4000, 0), 1);
    }
    REQUIRE(between != eq);
    REQUIRE(rig.eq().bands[3].q == EqQ{12});
    rig.app.workspace.undo();
    CHECK(rig.eq() == between);
    rig.app.workspace.undo();
    CHECK(rig.eq() == eq);
}

TEST_CASE("a point that is held lets go when something else changes the EQ, and Escape takes a drag back")
{
    EqRig rig;
    rig.open();
    auto& curve = *rig.curve();
    Hand hand{curve};
    hand.press(curve.placeOf(1000, 0));
    hand.moveBy(0.0f, -40.0f);
    REQUIRE(rig.eq() != Eq{});
    SUBCASE("Undo")
    {
        rig.app.workspace.undo();
        rig.deliverChanges();
        hand.moveBy(0.0f, -20.0f);
        CHECK(rig.eq() == Eq{});
    }
    SUBCASE("the EQ goes away")
    {
        rig.change(NoEffect{});
        const auto before = rig.app.editor.song();
        hand.moveBy(0.0f, -20.0f);
        CHECK(rig.app.editor.song() == before);
    }
    hand.release();
    CHECK_FALSE(rig.app.workspace.isGridHeld());
}

TEST_CASE("every tone and every gain can be reached with a hand, and a point at the edge can be taken again")
{
    EqRig rig;
    rig.open();
    auto& curve = *rig.curve();
    for (const float way : {-3000.0f, 6000.0f}) {
        CAPTURE(way);
        const auto band = rig.eq().bands[2];
        const auto place = curve.placeOf(band.frequency.value(), band.gain.value() / 2.0);
        const auto inside = curve.getLocalBounds().toFloat().reduced(20.0f).getConstrainedPoint(place);
        Hand hand{curve};
        hand.press(inside);
        hand.moveBy(way, way);
        hand.release();
        const bool isLow = way < 0;
        CHECK(rig.eq().bands[2].frequency == EqFrequency{isLow ? EqFrequency::lowest : EqFrequency::highest});
        CHECK(rig.eq().bands[2].gain == EqGain{isLow ? EqGain::highest : EqGain::lowest});
        CHECK(rig.eq().bands[0] == Eq{}.bands[0]);
    }
}

TEST_CASE("the curve ends where the sound device has no more tones")
{
    EqRig rig;
    rig.open();
    auto& curve = *rig.curve();
    const auto hasCurveAt = [&](int hertz) {
        const auto image = curve.createComponentSnapshot(curve.getLocalBounds());
        const auto x = curve.placeOf(hertz, 0).toInt().x;
        for (int y = 0; y < image.getHeight(); ++y)
            if (image.getPixelAt(x, y) == look::colour::active)
                return true;
        return false;
    };
    curve.setSampleRate(48000);
    CHECK(hasCurveAt(7000));
    CHECK(hasCurveAt(15000));
    curve.setSampleRate(16000); // As with a headset that also has its microphone on.
    CHECK(hasCurveAt(7000));
    CHECK_FALSE(hasCurveAt(15000));
}

TEST_CASE("the tones that go through the EQ move behind its curve, and only while the large view is open")
{
    EqRig rig;
    rig.put(0, 0, test::noteWith(60));
    REQUIRE(rig.app.workspace.change(setSend(0, 3, Volume{100})));
    rig.deliverChanges();
    const auto letItPlay = [&](int times) {
        for (int time = 0; time < times; ++time) {
            rig.run(4800);
            test::letTimeGoBy(100);
        }
    };
    const auto isGround = [&](double hertz, double decibels) {
        const auto place = rig.curve()->placeOf(hertz, decibels).toInt();
        const auto image = rig.curve()->createComponentSnapshot(rig.curve()->getLocalBounds());
        return image.getPixelAt(place.x, place.y) == look::colour::page;
    };
    const auto& watched = rig.app.engine.watchedSound();
    constexpr double ofTheNote = 262, low = -14; // Near the bottom, between the lines of the scale.

    rig.app.workspace.togglePlay();
    letItPlay(1);
    CHECK(watched.framesHeard() == 0);
    rig.open();
    CHECK(isGround(ofTheNote, low));
    CHECK(rig.playUntil([&] { return !isGround(ofTheNote, low); }));

    SUBCASE("they go down to the bottom")
    {
        SUBCASE("after a stop")
        {
            rig.app.workspace.togglePlay();
        }
        SUBCASE("when the EQ is switched off")
        {
            rig.press("FX 4 on");
            REQUIRE_FALSE(rig.eq().isOn);
        }
        SUBCASE("when no track goes through any more")
        {
            REQUIRE(rig.app.workspace.change(setSend(0, 3, Volume{0})));
            rig.deliverChanges();
        }
        REQUIRE(rig.isOpen());
        CHECK(rig.playUntil([&] { return isGround(ofTheNote, low); }));
    }
    SUBCASE("another effect in its place ends it")
    {
        rig.change(Delay{});
        REQUIRE_FALSE(rig.isOpen());
        const auto before = watched.framesHeard();
        letItPlay(2);
        CHECK(watched.framesHeard() == before);
        rig.change(Eq{});
        rig.open();
        CHECK(isGround(ofTheNote, low));
    }
    SUBCASE("they begin anew with the sound device")
    {
        const auto isSilent = [&] {
            std::vector<float> left(WatchedSound::mostFrames), right(left);
            watched.copyNewest({left, right});
            return std::ranges::all_of(left, [](float sample) { return juce::exactlyEqual(sample, 0.0f); });
        };
        REQUIRE_FALSE(isSilent());
        rig.app.sound.sendChangeMessage();
        test::deliverMessages();
        CHECK(isSilent());
        CHECK(isGround(ofTheNote, low));
        CHECK(watched.place() == 3);
        CHECK(rig.playUntil([&] { return !isGround(ofTheNote, low); }));
        CHECK_FALSE(isSilent());
    }
    SUBCASE("the way back ends it")
    {
        rig.close();
        const auto before = watched.framesHeard();
        letItPlay(2);
        CHECK(watched.framesHeard() == before);
        rig.open();
        CHECK(isGround(ofTheNote, low));
    }
    SUBCASE("so does a Mixer that closes")
    {
        rig.panel.reset();
        const auto before = watched.framesHeard();
        rig.run(4800);
        CHECK(watched.framesHeard() == before);
    }
}
