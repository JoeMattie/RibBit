// The small screen on the pedal of an EQ: a point for each band, which the mouse can take as in the large view. All
// presses go the whole way through JUCE.

#include "../HiddenWindow.h"
#include "EqRig.h"
#include "PurpleEdge.h"
#include "controls/DragOnto.h"
#include "core/edit/AutomationCommands.h"
#include "mixer/EqSettings.h"
#include "mixer/pedals/BoardEq.h"

using namespace iconsequence;
using test::EqRig;

namespace {
using Keys = juce::ModifierKeys;

struct ScreenRig : EqRig {
    mixer::EffectCard& card() { return test::find<mixer::EffectCard>(*panel, "FX 4"); }
    mixer::EffectShelf& shelf() { return *card().findParentComponentOfClass<mixer::EffectShelf>(); }
    EqBand band(int number) const { return eq().bands[static_cast<std::size_t>(number - 1)]; }

    // On the card, as all places here.
    juce::Point<float> point(int number)
    {
        return placeOnPedal(number) + mixer::boardEq()->screen.getPosition().toFloat();
    }
    void press(juce::Point<float> place, Keys button = Keys::leftButtonModifier)
    {
        window.button = button;
        window.pressAt(card(), place, time += 1000);
        settle();
    }
    void dragTo(juce::Point<float> place)
    {
        window.dragTo(card(), place, time += 20);
        settle();
    }
    void release(juce::Point<float> place)
    {
        window.releaseAt(card(), place, time += 20);
        settle();
    }
    void click(juce::Point<float> place, Keys button = Keys::leftButtonModifier)
    {
        press(place, button);
        release(place);
    }
    void drag(int number, juce::Point<float> way, Keys button = Keys::leftButtonModifier)
    {
        const auto from = point(number);
        press(from, button);
        dragTo(from + way);
        release(from + way);
    }
    void turnWheel(juce::Point<float> place, float notches)
    {
        window.turnWheelAt(card(), place, {0, notches * WheelNotches::oneNotch, false, false, false}, time += 10);
        settle();
    }
    void pause() { time += 1000; }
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

    // The middle of a dot in the picture of the screen. Each dot has 3 x 3 pixels there.
    juce::Colour colourOf(juce::Point<int> dot)
    {
        const auto picture = card().createComponentSnapshot(mixer::boardEq()->screen, true, 2);
        return picture.getPixelAt(3 * dot.x + 1, 3 * dot.y + 1);
    }

    test::HiddenWindow window{*panel};
    juce::int64 time = 1000;
};

const juce::Point<float> besidePoints{64, 55}; // The points of a new EQ lie in the middle of the height.
const auto rightButton = Keys::rightButtonModifier;

// The dot in the middle of the point of this band, which lies on a flat curve.
juce::Point<int> dotOnFlatCurve(int hertz)
{
    const mixer::DotsOnBoard dots{0.5f};
    REQUIRE(juce::roundToInt(dots.size * 2) == 3);
    const double share = std::log10(hertz / 20.0) / 3;
    return {static_cast<int>(share * dots.columns), dots.rowOf(0.5f)};
}
} // namespace

TEST_CASE("a click on a point of the small screen chooses its band, and a click beside the points does nothing")
{
    ScreenRig rig;
    rig.choiceOfBand().grabKeyboardFocus();
    const auto song = rig.app.editor.song();
    for (const int band : {4, 1, 5, 3, 2}) {
        CAPTURE(band);
        rig.click(rig.point(band));
        CHECK(rig.choiceOfBand().amount() == band);
        CHECK(EqRig::isShown(rig.box(band, "Gain")));
        rig.click(besidePoints);
        CHECK(rig.choiceOfBand().amount() == band);
    }
    CHECK_FALSE(rig.isOpen());
    CHECK(rig.app.editor.song() == song);
    CHECK(rig.choiceOfBand().hasKeyboardFocus(false)); // It stays where it was.
}

TEST_CASE("the mouse sets all five bands on the small screen, and each drag is one step to undo")
{
    ScreenRig rig;
    const int position = rig.shelf().position();
    Eq expected;
    for (int band = 1; band <= Eq::bandCount; ++band) {
        CAPTURE(band);
        const auto before = rig.eq();
        rig.drag(band, {-14, -12}); // The first 5 in each direction do not count.
        const auto moved = rig.band(band);
        CHECK(moved.gain.value() == doctest::Approx(10).epsilon(0.05)); // 5 dB.
        const auto usual = Eq{}.bands[static_cast<std::size_t>(band - 1)].frequency.value();
        CHECK(moved.frequency.value() == doctest::Approx(usual / 1.89).epsilon(0.05));
        rig.undo();
        CHECK(rig.eq() == before);
        rig.app.workspace.redo();
        rig.settle();

        rig.drag(band, {0, -17}, rightButton);
        auto& changed = expected.bands[static_cast<std::size_t>(band - 1)];
        changed.q = mixer::narrower(changed.q, 2);
        changed.frequency = moved.frequency;
        changed.gain = moved.gain;
        CHECK(rig.eq() == expected);
        CHECK(rig.choiceOfBand().amount() == band);
    }
    CHECK_FALSE(rig.isOpen());
    CHECK(rig.shelf().position() == position);
}

TEST_CASE("on the small screen, a drag with the right button makes Q higher to the right and up, and both add up")
{
    ScreenRig rig;
    const auto usual = Eq{}.bands[2];
    for (const auto& [way, steps] : {std::pair{juce::Point{0.0f, -17.0f}, 2},
                                     {juce::Point{17.0f, 0.0f}, 2},
                                     {juce::Point{17.0f, -17.0f}, 4},
                                     {juce::Point{0.0f, 17.0f}, -2},
                                     {juce::Point{-17.0f, 0.0f}, -2},
                                     {juce::Point{17.0f, 17.0f}, 0}}) {
        CAPTURE(way.toString());
        rig.drag(3, way, rightButton);
        auto expected = usual;
        expected.q = mixer::narrower(usual.q, steps);
        CHECK(rig.band(3) == expected);
        if (steps != 0)
            rig.undo();
    }
}

TEST_CASE("the wheel over a point changes Q and beside the points slides the shelf, until it rests")
{
    ScreenRig rig;
    REQUIRE(rig.app.workspace.change(setEffect(4, Compressor{})));
    REQUIRE(rig.app.workspace.change(setEffect(5, Compressor{})));
    rig.settle();
    rig.shelf().slideTo(0);
    REQUIRE(rig.shelf().canSlide());

    rig.turnWheel(besidePoints, -1);
    const int position = rig.shelf().position();
    CHECK(position > 0);
    rig.turnWheel(rig.point(3), -1); // A point has come below the pointer.
    CHECK(rig.shelf().position() > position);
    CHECK(rig.eq() == Eq{});

    rig.pause();
    const int rested = rig.shelf().position();
    rig.turnWheel(rig.point(3), 1);
    Eq expected;
    expected.bands[2].q = mixer::narrower(expected.bands[2].q, 1);
    CHECK(rig.eq() == expected);
    CHECK(rig.choiceOfBand().amount() == 3);
    CHECK(rig.shelf().position() == rested);
}

TEST_CASE("a double-click on a point of the small screen sets its gain to 0 dB")
{
    ScreenRig rig;
    Eq eq;
    eq.bands[1].gain = EqGain{12};
    eq.bands[3].gain = EqGain{-12};
    rig.change(eq);
    const auto place = rig.point(2);
    rig.press(place);
    rig.release(place);
    rig.time -= 900; // Soon after the first.
    rig.press(place);
    rig.release(place);
    eq.bands[1].gain = EqGain{0};
    CHECK(rig.eq() == eq);
}

TEST_CASE("the points of the small screen go into an armed note, and a right click on a purple one takes it out")
{
    constexpr SlotPosition slot{5, 0};
    ScreenRig rig;
    auto& workspace = rig.app.workspace;
    workspace.showSide(PatternSide::automation);
    REQUIRE(workspace.change(setAutomationNote(workspace.shownPlace(), slot, {})));
    rig.settle();
    workspace.tapSlot(slot);
    workspace.setArmed(true);
    rig.settle();
    const auto changes = [&] { return workspace.shownAutomation().at(slot).changes; };
    const auto leftOfRing = dotOnFlatCurve(1000).translated(-2, 0);
    CHECK_FALSE(test::isNearPurple(rig.colourOf(leftOfRing)));

    rig.drag(3, {0, 17}, rightButton);
    CHECK(changes().size() == 1);
    CHECK(changes().contains("effect.4.eq.band.3.q"));
    CHECK(rig.eq() == Eq{});
    rig.click(rig.point(1)); // The chosen point is larger.
    CHECK(test::isNearPurple(rig.colourOf(leftOfRing)));

    rig.click(rig.point(3), rightButton);
    CHECK(changes().empty());
    CHECK(rig.choiceOfBand().amount() == 3);
}

TEST_CASE("the large view of an EQ opens and closes with Edit and with the frog, and no more with the small screen")
{
    ScreenRig rig;
    const auto design = mixer::boardEq();
    const auto frog = design->frog.getCentre().toFloat(), edit = design->hatch->face.getCentre().toFloat();
    for (const auto& opens : {frog, edit})
        for (const auto& closes : {frog, edit}) {
            rig.click(opens);
            CHECK(rig.isOpen());
            rig.click(besidePoints);
            rig.click(rig.point(4));
            CHECK(rig.isOpen());
            rig.click(closes);
            CHECK_FALSE(rig.isOpen());
        }
}

TEST_CASE("a drag on the small screen or on the frog leaves the pedal in its place, and one beside them picks it up")
{
    const juce::ScopedValueSetter<bool (*)()> notLost{MouseCarry::isMouseLost, +[] { return false; }};
    ScreenRig rig;
    const auto frog = mixer::boardEq()->frog.getCentre().toFloat();
    const juce::Point<float> besideControls{8, 8};
    REQUIRE(rig.card().getComponentAt(besideControls) == &rig.card());
    for (const auto& from : {besideControls, rig.point(3), besidePoints, frog}) {
        CAPTURE(from.toString());
        const auto to = from.translated(6, 14);
        rig.press(from);
        rig.dragTo(to);
        const bool isPickedUp = rig.card().getAlpha() < 0.5f;
        CHECK(isPickedUp == (from == besideControls));
        rig.release(to);
        CHECK(rig.card().getAlpha() == 1.0f);
    }
}

TEST_CASE("the small screen takes no press while its EQ is off, and a drag ends when something switches it off")
{
    ScreenRig rig;
    rig.change(Eq{.isOn = false});
    const auto place = rig.point(4);
    CHECK(rig.card().getComponentAt(place) == &rig.card());
    rig.click(place);
    CHECK(rig.choiceOfBand().amount() == 1);

    rig.change(Eq{});
    rig.press(place);
    CHECK(rig.choiceOfBand().amount() == 4);
    rig.change(Eq{.isOn = false});
    rig.dragTo(place.translated(0, -20));
    rig.release(place.translated(0, -20));
    CHECK(rig.eq() == Eq{.isOn = false});
}

TEST_CASE("on the small screen, the chosen point is a filled circle, others are rings, and that of a band off is faint")
{
    ScreenRig rig;
    Eq eq;
    eq.bands[1].type = EqBand::Type::off;
    rig.change(eq);
    rig.choose(3);
    const auto isLit = [&](juce::Point<int> dot) { return test::isNear(rig.colourOf(dot), mixer::lineDot); };
    const auto isDark = [&](juce::Point<int> dot) { return test::isNear(rig.colourOf(dot), mixer::darkDot); };
    const auto chosen = dotOnFlatCurve(1000), other = dotOnFlatCurve(4000), off = dotOnFlatCurve(250);
    for (const auto& way : {juce::Point{1, 0}, juce::Point{-1, 0}, juce::Point{0, 1}, juce::Point{0, -1}}) {
        CAPTURE(way.toString());
        CHECK(isLit(chosen + way * 3));
        CHECK(isDark(chosen + way * 4));
        CHECK(isLit(other + way * 2));
        CHECK(isDark(other + way));
        CHECK_FALSE(isLit(off + way * 2));
        CHECK_FALSE(isDark(off + way * 2));
        CHECK(isDark(off + way));
    }
    CHECK(isLit(chosen));
    CHECK(isDark(other));
}

TEST_CASE("a point beyond the edge of the small screen stands at the edge, where the mouse can take it")
{
    ScreenRig rig;
    Eq eq;
    eq.bands[2] = {.frequency = EqFrequency{EqFrequency::lowest}, .gain = EqGain{EqGain::highest}};
    rig.change(eq);
    rig.choose(3);
    for (int across = 0; across < 7; ++across) {
        CAPTURE(across);
        CHECK(test::isNear(rig.colourOf({across, 3}), mixer::lineDot));
        CHECK(test::isNear(rig.colourOf({3, across}), mixer::lineDot));
    }
    rig.choose(5);
    rig.click(mixer::boardEq()->screen.getPosition().toFloat().translated(6, 6));
    CHECK(rig.choiceOfBand().amount() == 3);
}
