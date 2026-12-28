#include "FaderMouse.h"
#include "MixerRig.h"
#include "mixer/EqCurve.h"
#include "mixer/EqSettings.h"
#include "synth/mix/EqDesign.h"

using namespace iconsequence;
using test::FaderMouse;
using test::MixerRig;

namespace {
struct EqRig : MixerRig {
    EqRig() { add("EQ", 4); }

    Eq eq() const { return std::get<Eq>(app.editor.song().effects[3]); }
    void change(const Effect& effect)
    {
        REQUIRE(app.workspace.change(setEffect(3, effect)));
        deliverChanges();
    }

    void press(const juce::String& name)
    {
        test::find(*panel, name).onClick();
        deliverChanges();
    }
    void open() { press("Edit FX 4"); }

    mixer::EqCurve* curve()
    {
        for (auto* child : board().getChildren())
            if (auto* found = dynamic_cast<mixer::EqCurve*>(child))
                return found;
        return nullptr;
    }
    bool isOpen() { return curve() != nullptr; }

    // The number counts from 1, as on screen.
    mixer::SliderBox& box(int band, const char* name)
    {
        return test::find<mixer::SliderBox>(*panel, "Band " + juce::String(band) + " " + name);
    }
};

// A mouse or a finger on the curve.
class Hand {
public:
    explicit Hand(juce::Component& curveToTouch,
                  juce::ModifierKeys buttonToUse = juce::ModifierKeys::leftButtonModifier)
        : curve(curveToTouch), button(buttonToUse)
    {
    }

    void press(juce::Point<float> place)
    {
        now = pressedAt = place;
        curve.mouseDown(event(button));
    }
    void moveBy(float x, float y)
    {
        now += {x, y};
        curve.mouseDrag(event(button));
    }
    void release() { curve.mouseUp(event(button)); }
    void doubleClick(juce::Point<float> place)
    {
        for (int click = 0; click < 2; ++click) {
            press(place);
            release();
        }
        curve.mouseDoubleClick(event(button));
    }
    void turnWheel(juce::Point<float> place, int notches)
    {
        now = place;
        curve.mouseMove(event({}));
        const float up = notches < 0 ? -WheelNotches::oneNotch : WheelNotches::oneNotch;
        for (int notch = 0; notch < std::abs(notches); ++notch)
            curve.mouseWheelMove(event({}), {0.0f, up, false, false, false});
    }

private:
    juce::MouseEvent event(juce::ModifierKeys mods) const
    {
        using Source = juce::MouseInputSource;
        return {juce::Desktop::getInstance().getMainMouseSource(),
                now,
                mods,
                Source::defaultPressure,
                Source::defaultOrientation,
                Source::defaultRotation,
                Source::defaultTiltX,
                Source::defaultTiltY,
                &curve,
                &curve,
                juce::Time{},
                pressedAt,
                juce::Time{},
                1,
                now != pressedAt};
    }

    juce::Component& curve;
    const juce::ModifierKeys button;
    juce::Point<float> now, pressedAt;
};

constexpr float slip = 5.0f; // The first part of a movement can still be a tap.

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
        const auto& card = *test::find(*rig.panel, "FX " + juce::String(place) + " on").getParentComponent();
        CHECK(card.isVisible() == (place == 4));
    }
    CHECK(placeIn(rig.board(), rig.send(7, 4)).getY() >= picture.getBottom());
    CHECK(placeIn(rig.board(), rig.send(7, 4)).getBottom() <= faderBefore.getY());
    CHECK(placeIn(rig.board(), rig.fader("Track 7")) == faderBefore);

    FaderMouse{rig.send(7, 4)}.drag(-105.0f);
    CHECK(rig.settings(6).sends[3] == Volume{50});
}

TEST_CASE("the way back from the large view is a button, and also Escape")
{
    EqRig rig;
    const auto isAsBefore = [&] {
        for (int place = 1; place <= effectPlaceCount; ++place)
            if (!rig.send(7, place).isVisible())
                return false;
        return !rig.isOpen() && test::find(*rig.panel, "FX 1 on").getParentComponent()->isVisible() &&
               placeIn(rig.board(), rig.send(7, 5)).getY() > placeIn(rig.board(), rig.send(7, 4)).getBottom();
    };
    REQUIRE(isAsBefore());
    rig.open();
    CHECK_FALSE(isAsBefore());
    const auto arrow = juce::String::charToString(0x2039);
    CHECK(test::find<juce::TextButton>(*rig.panel, "Back to all effects").getButtonText() == arrow + "  All FX");
    rig.press("Back to all effects");
    CHECK(isAsBefore());
    rig.open();
    CHECK(rig.panel->goBack());
    CHECK(isAsBefore());
    CHECK_FALSE(rig.panel->goBack()); // The next Escape closes the mixer.
}

TEST_CASE("each setting of a band changes only what it is called")
{
    EqRig rig;
    rig.open();
    for (int band = 1; band <= Eq::bandCount; ++band) {
        CAPTURE(band);
        Eq expected = rig.eq();
        auto& changed = expected.bands[static_cast<std::size_t>(band - 1)];
        rig.box(band, "Frequency").setValue(60, juce::sendNotificationSync);
        changed.frequency = EqFrequency{630};
        CHECK(rig.eq() == expected);
        rig.box(band, "Gain").setValue(-13, juce::sendNotificationSync);
        changed.gain = EqGain{-13};
        CHECK(rig.eq() == expected);
        rig.box(band, "Q").setValue(0, juce::sendNotificationSync);
        changed.q = EqQ{EqQ::lowest};
        CHECK(rig.eq() == expected);
    }
}

TEST_CASE("the first and the last band can be a shelf, a pass or a bell, and a pass has no gain")
{
    using Type = EqBand::Type;
    EqRig rig;
    rig.open();
    for (const int band : {1, 5}) {
        CAPTURE(band);
        for (const auto& [name, type] : {std::pair{"Pass", Type::pass}, {"Bell", Type::bell}, {"Shelf", Type::shelf}}) {
            CAPTURE(name);
            rig.press("Band " + juce::String(band) + " " + name);
            CHECK(rig.eq().bands[static_cast<std::size_t>(band - 1)].type == type);
            CHECK(rig.box(band, "Gain").isEnabled() == (type != Type::pass));
            CHECK(rig.box(band, "Q").isEnabled());
        }
    }
    CHECK(rig.eq() == Eq{});
}

TEST_CASE("every setting of a band has room for its name and any amount, and shows again what it has set")
{
    EqRig rig;
    rig.open();
    for (int band = 1; band <= Eq::bandCount; ++band)
        for (const auto& row : mixer::eqBandSettings()[static_cast<std::size_t>(band - 1)].amounts.rows)
            for (const auto& setting : row.settings) {
                CAPTURE(band);
                CAPTURE(setting.name);
                Effect changed = Eq{};
                setting.write(changed, setting.read(changed));
                CHECK(changed == Effect{Eq{}}); // The box shows the usual amount as it is.
                int widest = 0;
                for (int amount = setting.lowest; amount <= setting.highest; ++amount) {
                    setting.write(changed, amount);
                    CHECK(setting.read(changed) == amount);
                    widest = std::max(
                        widest, juce::GlyphArrangement::getStringWidthInt(look::font::heading(), setting.text(amount)));
                }
                const int name = juce::GlyphArrangement::getStringWidthInt(look::font::label(), setting.name);
                constexpr int edges = 12, space = 4;
                CHECK(name + space + widest + edges <= rig.box(band, setting.name).getWidth());
            }
}

TEST_CASE("a frequency and a Q between two steps of the box are shown as they are, until somebody turns it")
{
    EqRig rig;
    Eq eq;
    eq.bands[1] = {.frequency = EqFrequency{441}, .gain = EqGain{-1}, .q = EqQ{17}};
    rig.change(eq);
    rig.open();
    const auto textOf = [](juce::Slider& box) { return box.getTextFromValue(box.getValue()); };
    CHECK(textOf(rig.box(2, "Frequency")) == "441 Hz");
    CHECK(textOf(rig.box(2, "Q")) == "1.7");
    CHECK(textOf(rig.box(2, "Gain")) == juce::String::charToString(0x2212) + "0.5 dB");
    CHECK(rig.eq() == eq);
    auto& frequency = rig.box(2, "Frequency");
    frequency.setValue(frequency.getValue() + 1, juce::sendNotificationSync);
    CHECK(textOf(frequency) == "475 Hz");
    CHECK(rig.eq().bands[1].frequency == EqFrequency{475});
}

TEST_CASE("a double-click on a box returns to the usual value, also from one that is too near for a step of the box")
{
    EqRig rig;
    Eq eq;
    eq.bands[1].frequency = EqFrequency{251};
    rig.change(eq);
    rig.open();
    FaderMouse{rig.box(2, "Frequency")}.doubleClick();
    CHECK(rig.eq() == Eq{});
    rig.deliverChanges();
    CHECK(rig.box(2, "Frequency").getTextFromValue(rig.box(2, "Frequency").getValue()) == "250 Hz");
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
        FaderMouse hand{rig.box(2, "Gain")};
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
    eq.bands[0].type = EqBand::Type::pass;
    eq.bands[1] = {.frequency = EqFrequency{300}, .gain = EqGain{-16}, .q = EqQ{15}};
    eq.bands[3] = {.frequency = EqFrequency{5000}, .gain = EqGain{20}, .q = EqQ{8}};
    rig.change(eq);
    rig.open();
    const auto& curve = *rig.curve();
    const auto image = rig.curve()->createComponentSnapshot(curve.getLocalBounds());
    for (const int hertz : {60, 200, 500, 900, 3000, 7000, 15000}) {
        CAPTURE(hertz);
        const auto place = curve.placeOf(hertz, eqGainAt(asHeard(eq), hertz, 48000)).toInt();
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
    hand.moveBy(slip - 3.0f, 0.0f);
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
    hand.moveBy(40.0f, slip + 60.0f);
    CHECK(rig.eq().bands[2].q < EqQ{10});
    expected.bands[2].q = rig.eq().bands[2].q;
    CHECK(rig.eq() == expected);
    hand.moveBy(0.0f, 1000.0f);
    CHECK(rig.eq().bands[2].q == EqQ{EqQ::lowest});
    hand.release();
    rig.app.workspace.undo();
    CHECK(rig.eq() == Eq{});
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
    EqRig rig;
    Eq eq;
    eq.bands[0] = {.type = EqBand::Type::pass, .frequency = EqFrequency{100}, .gain = EqGain{7}, .q = EqQ{10}};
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
    eq.bands[0] = {.type = EqBand::Type::pass, .frequency = EqFrequency{100}, .gain = EqGain{0}, .q = EqQ{7}};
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
    eq.bands[0] = {.type = EqBand::Type::pass, .frequency = EqFrequency{100}, .gain = EqGain{0}, .q = EqQ{10}};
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
    eq.bands[0] = {.type = EqBand::Type::pass, .frequency = EqFrequency{100}, .gain = EqGain{7}, .q = EqQ{10}};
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
    const auto& watched = rig.app.engine.watchedEq();
    constexpr double ofTheNote = 262, low = -14; // Near the bottom, between the lines of the scale.

    rig.app.workspace.togglePlay();
    letItPlay(1);
    CHECK(watched.framesHeard() == 0);
    rig.open();
    CHECK(isGround(ofTheNote, low));
    letItPlay(2);
    CHECK_FALSE(isGround(ofTheNote, low));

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
        letItPlay(30);
        CHECK(isGround(ofTheNote, low));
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
            std::vector<float> left(WatchedEq::mostFrames), right(left);
            watched.copyNewest({left, right});
            return std::ranges::all_of(left, [](float sample) { return juce::exactlyEqual(sample, 0.0f); });
        };
        REQUIRE_FALSE(isSilent());
        rig.app.sound.sendChangeMessage();
        test::deliverMessages();
        CHECK(isSilent());
        CHECK(isGround(ofTheNote, low));
        CHECK(watched.place() == 3);
        letItPlay(2);
        CHECK_FALSE(isSilent());
        CHECK_FALSE(isGround(ofTheNote, low));
    }
    SUBCASE("the way back ends it")
    {
        rig.press("Back to all effects");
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
