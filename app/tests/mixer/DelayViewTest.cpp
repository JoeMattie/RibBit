// The large view of a delay: how it opens and closes, its echoes, the points that a hand moves, and automation notes.
// CompressorViewTest.cpp has more about the frame around it, and EqInNoteTest.cpp more about points in a note.

#include "SentViewRig.h"
#include "mixer/EchoPicture.h"

using namespace iconsequence;
using namespace iconsequence::test;
using EchoPoint = mixer::EchoPicture::Point;

namespace {
const std::string leftName{"effect.4.delay.left"}, rightName{"effect.4.delay.right"},
    repeatsName{"effect.4.delay.repeats"}, volumeName{"effect.4.delay.volume"};

Delay with(EchoSteps left, EchoSteps right, int repeats = 30, int volume = 70)
{
    return {.left = left, .right = right, .repeats = Repeats{repeats}, .volume = Volume{volume}};
}
Delay with(int left, int right, int repeats = 30, int volume = 70)
{
    return with(EchoSteps{left}, EchoSteps{right}, repeats, volume);
}

Delay jumping(EchoSteps left, EchoSteps right, int repeats = 30, int volume = 70)
{
    auto delay = with(left, right, repeats, volume);
    delay.pingPong = true;
    return delay;
}
Delay jumping(int left, int right, int repeats = 30, int volume = 70)
{
    return jumping(EchoSteps{left}, EchoSteps{right}, repeats, volume);
}

// With a delay in FX 4.
struct DelayRig : SentViewRig<mixer::EchoPicture> {
    using SentViewRig::SentViewRig;
    DelayRig(const ControlChanges& inNote, bool isArmed) : SentViewRig(Delay{}, inNote, isArmed) {}

    mixer::EchoPlot plot() { return mixer::EchoPlot{picture().getLocalBounds()}; }
    float stepWidth() { return plot().stepWidth(); }
    // How far away from the middle a loudness stands, in percent.
    float heightOf(int percent) { return plot().heightOf(static_cast<float>(percent) / 100); }
};

// Whether there is sound so many steps after the bar. Ask for a place between two lines of the scale.
bool isSoundAt(const juce::Image& picture, const mixer::EchoPlot& plot, float step)
{
    const juce::Point place{plot.xOf(step), plot.middle() - 4};
    return picture.getPixelAt(place.toInt().x, place.toInt().y) != look::fixed::meterGround;
}

bool isSoundAt(DelayRig& rig, float step)
{
    return isSoundAt(drawn(rig.picture()), rig.plot(), step);
}

// In steps after the bar. 0 when there is none before the first echo, which has to stand at step 16.
float placeOfNewestSound(DelayRig& rig)
{
    const auto picture = drawn(rig.picture());
    constexpr int partsInStep = 8, besideBar = 2;
    for (int part = besideBar; part < 15 * partsInStep; ++part)
        if (const auto step = static_cast<float>(part) / partsInStep;
            part % partsInStep != 0 && isSoundAt(picture, rig.plot(), step))
            return step;
    return 0;
}

// The picture alone, with a sound that the test makes.
struct EchoesOfSound {
    explicit EchoesOfSound(const Delay& delay)
    {
        picture.setSize(1248, 170);
        picture.show(delay);
    }

    // The middle of a short sound went in so many steps ago.
    void soundWas(int stepsAgo, LoudnessOfSides loudness = {1, 1})
    {
        constexpr int piecesInStep = 25, loud = 10, waiting = 20; // The last ones wait for sound that comes late.
        std::vector<SentPiece> all(static_cast<size_t>(piecesInStep * stepsAgo + loud / 2 + waiting), {0, 0, 0.125f});
        std::fill_n(all.begin(), loud, SentPiece{loudness.left, loudness.right, 0.125f});
        history.clear();
        history.update(all, {}, 0, 0.125);
    }
    void soundGoesOn() // Without an end.
    {
        history.clear();
        history.update(std::vector<SentPiece>(1000, {1, 1, 0.125f}), {}, 0, 0.125);
    }
    juce::Colour colourAt(int step, bool isLeft)
    {
        const mixer::EchoPlot plot{picture.getLocalBounds()};
        const juce::Point place{plot.xOf(static_cast<float>(step)), plot.middle() + (isLeft ? -8.0f : 8.0f)};
        return drawn(picture).getPixelAt(place.toInt().x, place.toInt().y);
    }
    float lightAt(int step, bool isLeft) { return colourAt(step, isLeft).getPerceivedBrightness(); }

    mixer::SentHistory history{mixer::EchoPicture::unitOfHistory};
    mixer::EchoPicture picture{history};
};
} // namespace

TEST_CASE("the tube of the delay's pedal opens and closes its large view, and all effects stay on the shelf")
{
    DelayRig rig;
    auto& tube = find<juce::Button>(*rig.panel, "Edit FX 4");
    CHECK(tube.getWantsKeyboardFocus());
    CHECK(tube.isAccessible());
    CHECK(rig.pictureIfOpen() == nullptr);
    CHECK_FALSE(tube.getToggleState());

    rig.open();
    CHECK(rig.picture().getWidth() == rig.board().getWidth());
    CHECK(tube.getToggleState());
    CHECK(rig.app.engine.watchedSends().place() == 3);
    for (int place = 1; place <= effectPlaceCount; ++place) {
        CAPTURE(place);
        CHECK(rig.send(7, place).isVisible() == (place == 4));
        CHECK(find(*rig.panel, "FX " + juce::String(place) + " on").getParentComponent()->isVisible());
    }

    SUBCASE("the tube")
    {
        rig.open();
    }
    SUBCASE("All FX")
    {
        find<juce::TextButton>(rig.board(), "Back to all effects").onClick();
    }
    SUBCASE("Escape")
    {
        CHECK(rig.panel->goBack());
    }
    SUBCASE("the delay goes away")
    {
        rig.change(NoEffect{});
    }
    SUBCASE("a reverb takes its place")
    {
        rig.change(Reverb{});
    }
    CHECK(rig.pictureIfOpen() == nullptr);
    CHECK_FALSE(rig.app.engine.watchedSends().place().has_value());
    CHECK(rig.send(7, 1).isVisible());
}

TEST_CASE("the points stand at the first two echoes of each side, as tall as these are loud")
{
    DelayRig rig{with(3, 16, 50, 64)};
    const auto plot = rig.plot();
    CHECK(rig.at(EchoPoint::left) == juce::Point{plot.xOf(3), plot.middle() - rig.heightOf(64)});
    CHECK(rig.at(EchoPoint::right) == juce::Point{plot.xOf(16), plot.middle() + rig.heightOf(64)});
    CHECK(rig.at(EchoPoint::repeatsOfLeft) == juce::Point{plot.xOf(6), plot.middle() - rig.heightOf(32)});
    CHECK(rig.at(EchoPoint::repeatsOfRight) == juce::Point{plot.xOf(32), plot.middle() + rig.heightOf(32)});
    CHECK(rig.heightOf(100) == plot.tallest());
    CHECK(rig.heightOf(25) == doctest::Approx(plot.tallest() / 2));
    CHECK(rig.picture().getDescription() == "Left 3 steps, Right 16 steps, Repeats 50%, Volume 64%");
    rig.change(with(1, 2));
    CHECK(rig.picture().getDescription() == "Left 1 step, Right 2 steps, Repeats 30%, Volume 70%");
    rig.change(with(EchoSteps{1, 3}, EchoSteps{3, 2}));
    CHECK(rig.picture().getDescription() ==
          juce::String::fromUTF8("Left ⅓ step, Right 1½ steps, Repeats 30%, Volume 70%"));
    CHECK(rig.at(EchoPoint::left).x == doctest::Approx(plot.xOf(1.0f / 3)));
    CHECK(rig.at(EchoPoint::right).x == doctest::Approx(plot.xOf(1.5f)));
    CHECK(rig.at(EchoPoint::repeatsOfRight).x == doctest::Approx(plot.xOf(3)));
}

TEST_CASE("no two points lie on each other, and each is whole in the picture, however low the echoes are")
{
    using Times = std::pair<EchoSteps, EchoSteps>;
    for (const auto& [left, right] :
         {Times{{1, 4}, {1, 4}}, Times{{1, 2}, {2, 3}}, Times{1, 1}, Times{2, 4}, Times{16, 16}})
        for (const int volume : {0, 1, 100})
            for (const int repeats : {0, 90}) {
                CAPTURE(left.inSteps());
                CAPTURE(volume);
                CAPTURE(repeats);
                DelayRig rig{with(left, right, repeats, volume)};
                const auto standApart = [&rig] {
                    for (const auto one : mixer::EchoPicture::allPoints) {
                        if (!rig.picture().isThere(one))
                            continue;
                        CHECK(rig.plot().area().contains(juce::Rectangle{19.0f, 19.0f}.withCentre(rig.at(one))));
                        for (const auto other : mixer::EchoPicture::allPoints)
                            if (one != other && rig.picture().isThere(other))
                                CHECK(rig.at(one).getDistanceFrom(rig.at(other)) > 12.9f); // They may touch.
                    }
                };
                standApart();
                rig.change(jumping(left, right, repeats, volume));
                standApart();
            }
}

TEST_CASE("with Ping-pong, the points stand on both sides by turns, and R at Left and Right together")
{
    DelayRig rig{jumping(3, 5, 50, 64)};
    const auto plot = rig.plot();
    CHECK(rig.at(EchoPoint::left) == juce::Point{plot.xOf(3), plot.middle() - rig.heightOf(64)});
    CHECK(rig.at(EchoPoint::right) == juce::Point{plot.xOf(8), plot.middle() + rig.heightOf(32)});
    CHECK(rig.at(EchoPoint::repeatsOfLeft) == juce::Point{plot.xOf(11), plot.middle() - rig.heightOf(16)});
    CHECK(rig.at(EchoPoint::repeatsOfRight) == juce::Point{plot.xOf(16), plot.middle() + rig.heightOf(8)});
    CHECK(rig.picture().getDescription() == "Left 3 steps, Right 5 steps, Repeats 50%, Volume 64%, Ping-pong");

    rig.change(jumping(EchoSteps{1, 4}, EchoSteps{3, 2}));
    CHECK(rig.at(EchoPoint::left).x == doctest::Approx(plot.xOf(0.25f)));
    CHECK(rig.at(EchoPoint::right).x == doctest::Approx(plot.xOf(1.75f)));
    CHECK(rig.at(EchoPoint::repeatsOfLeft).x == doctest::Approx(plot.xOf(2)));
    CHECK(rig.at(EchoPoint::repeatsOfRight).x == doctest::Approx(plot.xOf(3.5f)));
}

TEST_CASE("with Ping-pong, a hand on R changes only Right, however it moves")
{
    const auto start = jumping(3, 4);
    DelayRig rig{start};
    Hand hand{rig.picture()};
    hand.press(rig.at(EchoPoint::right));
    hand.moveBy(slip + 2 * rig.stepWidth(), 60.0f);
    hand.release();
    CHECK(rig.effect() == jumping(3, 6));
    CHECK(rig.at(EchoPoint::right).x == doctest::Approx(rig.plot().xOf(9)));
    hand.turnWheel(rig.at(EchoPoint::right), 1);
    CHECK(rig.effect() == jumping(3, 7));
    hand.doubleClick(rig.at(EchoPoint::right));
    CHECK(rig.effect() == jumping(3, 3));
    hand.press(rig.at(EchoPoint::left)); // It takes the others along.
    hand.moveBy(slip + rig.stepWidth(), 0.0f);
    hand.release();
    CHECK(rig.effect() == jumping(4, 3));
    CHECK(rig.at(EchoPoint::right).x == doctest::Approx(rig.plot().xOf(7)));
}

TEST_CASE("with Ping-pong, the second echo of a side goes with the hand and changes only Repeats")
{
    for (const bool isLeft : {true, false}) {
        CAPTURE(isLeft);
        DelayRig rig{jumping(3, 4, 50, 100)};
        const auto point = isLeft ? EchoPoint::repeatsOfLeft : EchoPoint::repeatsOfRight;
        const float away = isLeft ? -1.0f : 1.0f;
        // The third and the fourth echo of the sound. A hand takes them from 50% to 80%.
        const auto from = rig.plot().heightOf(isLeft ? 0.25f : 0.125f);
        const auto to = rig.plot().heightOf(isLeft ? 0.64f : 0.512f);
        Hand hand{rig.picture()};
        hand.press(rig.at(point));
        hand.moveBy(0.0f, away * (slip + to - from));
        CHECK(rig.effect() == jumping(3, 4, 80, 100));
        CHECK(rig.at(point).y == doctest::Approx(rig.plot().middle() + away * to));
        hand.moveBy(0.0f, away * -600);
        CHECK(rig.effect() == jumping(3, 4, 0, 100));
        hand.release();
    }
}

TEST_CASE("an echo that comes after all steps of the picture has no point that a hand or a key could move")
{
    DelayRig rig{jumping(8, 8)};
    CHECK(rig.picture().isThere(EchoPoint::repeatsOfRight)); // At the last step.
    Hand hand{rig.picture()};
    hand.press(rig.at(EchoPoint::repeatsOfRight));
    hand.release();
    rig.change(jumping(16, 16));
    CHECK(rig.picture().isThere(EchoPoint::right));
    CHECK_FALSE(rig.picture().isThere(EchoPoint::repeatsOfLeft));
    CHECK_FALSE(rig.picture().isThere(EchoPoint::repeatsOfRight));
    CHECK(rig.picture().keyPressed(juce::KeyPress{juce::KeyPress::upKey})); // The first point has it now.
    CHECK(rig.effect() == jumping(16, 16, 30, 71));
}

TEST_CASE("the first echo of a side goes with the hand from one time to the next, and one drag is one step to undo")
{
    for (const bool isLeft : {true, false}) {
        CAPTURE(isLeft);
        const auto start = with(3, 4);
        DelayRig rig{start};
        const auto point = isLeft ? EchoPoint::left : EchoPoint::right;
        const auto from = rig.at(point);
        Hand hand{rig.picture()};
        hand.press(from + juce::Point{10.0f, 4.0f}); // Not right on it.
        hand.moveBy(3.0f, 3.0f);                     // Still a tap.
        CHECK(rig.effect() == start);
        hand.moveBy(slip - 3.0f + rig.stepWidth() * 0.4f, 0.0f);
        CHECK(rig.effect() == start);
        hand.moveBy(rig.stepWidth() * 0.6f, 0.0f);
        CHECK(rig.effect() == (isLeft ? with(4, 4) : with(3, 5)));
        hand.moveBy(rig.stepWidth() * 4, 0.0f);
        rig.deliverChanges();
        hand.release();
        CHECK(rig.effect() == (isLeft ? with(8, 4) : with(3, 9)));
        CHECK(rig.at(point).getDistanceFrom(from.translated(rig.stepWidth() * 5, 0.0f)) < 0.1f);
        CHECK(rig.setting(4, isLeft ? "Left" : "Right").amount() == EchoSteps{isLeft ? 8 : 9}.place());

        hand.moveBy(100.0f, 50.0f); // Nobody holds it any more.
        CHECK(rig.effect() == (isLeft ? with(8, 4) : with(3, 9)));
        rig.undo();
        CHECK(rig.effect() == start);
    }
}

TEST_CASE("a drag of the first echo stops at each time in the list, down to a quarter of a step")
{
    for (const bool isLeft : {true, false}) {
        CAPTURE(isLeft);
        DelayRig rig{with(4, 4)};
        Hand hand{rig.picture()};
        hand.press(rig.at(isLeft ? EchoPoint::left : EchoPoint::right));
        hand.moveBy(-slip, 0.0f);
        std::vector<EchoSteps> times;
        for (float moved = 0; moved < rig.stepWidth() * 4; ++moved) {
            hand.moveBy(-1.0f, 0.0f);
            const auto time = isLeft ? rig.effect().left : rig.effect().right;
            if (times.empty() || times.back() != time)
                times.push_back(time);
        }
        hand.release();
        REQUIRE(times.size() == static_cast<size_t>(EchoSteps{4}.place()) + 1);
        CHECK(times.front() == EchoSteps{4});
        CHECK(times.back() == EchoSteps{1, 4});
        CHECK((isLeft ? rig.effect().right : rig.effect().left) == EchoSteps{4});
        rig.undo();
        CHECK(rig.effect() == with(4, 4));
    }
}

TEST_CASE("away from the middle, the first echo gets louder on both sides, and towards it softer")
{
    for (const bool isLeft : {true, false}) {
        CAPTURE(isLeft);
        DelayRig rig{with(3, 4, 30, 25)};
        const auto point = isLeft ? EchoPoint::left : EchoPoint::right;
        const float away = isLeft ? -1.0f : 1.0f;
        const auto from = rig.at(point);
        Hand hand{rig.picture()};
        hand.press(from);
        hand.moveBy(0.0f, away * (slip + rig.heightOf(81) - rig.heightOf(25)));
        CHECK(rig.effect() == with(3, 4, 30, 81));
        CHECK(rig.at(EchoPoint::left).y == doctest::Approx(rig.plot().middle() - rig.heightOf(81)));
        CHECK(rig.at(EchoPoint::right).y == doctest::Approx(rig.plot().middle() + rig.heightOf(81)));
        hand.moveBy(0.0f, away * 500);
        CHECK(rig.effect().volume == Volume{100});
        hand.moveBy(0.0f, away * -900);
        CHECK(rig.effect().volume == Volume{0});
        hand.release();
        hand.press(rig.at(point)); // It can be taken there again.
        hand.moveBy(0.0f, away * (slip + rig.heightOf(49)));
        hand.release();
        CHECK(rig.effect() == with(3, 4, 30, 49));
    }
}

TEST_CASE("the second echo of a side changes only Repeats, and goes with the hand")
{
    for (const bool isLeft : {true, false}) {
        CAPTURE(isLeft);
        DelayRig rig{with(3, 4, 30, 80)};
        const auto point = isLeft ? EchoPoint::repeatsOfLeft : EchoPoint::repeatsOfRight;
        const float away = isLeft ? -1.0f : 1.0f;
        Hand hand{rig.picture()};
        hand.press(rig.at(point));
        hand.moveBy(100.0f, 0.0f);
        CHECK(rig.effect() == with(3, 4, 30, 80));
        hand.moveBy(0.0f, away * (slip + rig.heightOf(40) - rig.heightOf(24)));
        CHECK(rig.effect() == with(3, 4, 50, 80));
        CHECK(rig.at(point).y == doctest::Approx(rig.plot().middle() + away * rig.heightOf(40)));
        hand.moveBy(0.0f, away * 300);
        CHECK(rig.effect().repeats == Repeats{Repeats::highest});
        hand.moveBy(0.0f, away * -600);
        CHECK(rig.effect() == with(3, 4, 0, 80));
        hand.release();
        rig.undo();
        CHECK(rig.effect() == with(3, 4, 30, 80));
    }
    DelayRig rig{with(3, 4, 0, 0)}; // Nobody hears anything, and still it can be moved.
    Hand hand{rig.picture()};
    hand.press(rig.at(EchoPoint::repeatsOfLeft));
    hand.moveBy(0.0f, -100.0f);
    CHECK(rig.effect().repeats == Repeats{Repeats::highest});
}

TEST_CASE("a tap on a point and a press beside all points change nothing, nor does a drag with the right button")
{
    DelayRig rig{with(6, 6)};
    const auto step = rig.app.editor.undoStepNumber();
    Hand hand{rig.picture()};
    for (const auto point : mixer::EchoPicture::allPoints) {
        hand.press(rig.at(point));
        hand.moveBy(3.0f, -3.0f);
        hand.release();
    }
    hand.press({rig.plot().xOf(20), rig.plot().middle()});
    hand.moveBy(80.0f, 30.0f);
    hand.release();
    Hand right{rig.picture(), juce::ModifierKeys::rightButtonModifier};
    right.press(rig.at(EchoPoint::left));
    right.moveBy(80.0f, 30.0f);
    right.release();
    CHECK(rig.effect() == with(6, 6));
    CHECK(rig.app.editor.undoStepNumber() == step);
}

TEST_CASE("whoever holds the first echo of a side reads its Volume beside its time")
{
    DelayRig rig{with(6, 9)};
    const auto isAsBefore = [&, before = drawn(rig.picture())] {
        return isSameIn(rig.plot().rowOfWords(true).toNearestInt(), before, drawn(rig.picture()));
    };
    Hand hand{rig.picture()};
    for (const auto point : {EchoPoint::left, EchoPoint::repeatsOfLeft}) {
        hand.press(rig.at(point));
        CHECK(isAsBefore() == (point == EchoPoint::repeatsOfLeft));
        hand.release();
        CHECK(isAsBefore());
    }
}

TEST_CASE("the wheel over a point brings its next time or changes Repeats by 1%, also when the point goes away from it")
{
    DelayRig rig{with(3, 4)};
    Hand hand{rig.picture()};
    const auto left = rig.at(EchoPoint::left);
    for (int notch = 0; notch < 5; ++notch)
        hand.turnWheel(left, 1); // JUCE also says after each turn that the mouse has moved.
    CHECK(rig.effect() == with(8, 4));
    hand.turnWheel(left, -20);
    CHECK(rig.effect() == with(EchoSteps{1, 4}, EchoSteps{4}));
    hand.turnWheel(rig.at(EchoPoint::left), 1);
    CHECK(rig.effect() == with(EchoSteps{1, 3}, EchoSteps{4}));
    hand.turnWheel(rig.at(EchoPoint::right), 20);
    CHECK(rig.effect() == with(EchoSteps{1, 3}, EchoSteps{16}));
    hand.turnWheel(rig.at(EchoPoint::repeatsOfRight), 5);
    const auto last = with(EchoSteps{1, 3}, EchoSteps{16}, 35);
    CHECK(rig.effect() == last);
    hand.turnWheel({rig.plot().xOf(24), rig.plot().middle()}, 3); // No point is there.
    CHECK(rig.effect() == last);
}

TEST_CASE("the wheel over one point of a view is a step to undo of its own, right after another point")
{
    DelayRig rig{with(3, 4)};
    Hand hand{rig.picture()};
    hand.turnWheel(rig.at(EchoPoint::left), 1);
    hand.turnWheel(rig.at(EchoPoint::left), 1);
    hand.turnWheel(rig.at(EchoPoint::right), 2);
    REQUIRE(rig.effect() == with(5, 6));
    rig.undo();
    CHECK(rig.effect() == with(5, 4));
    rig.undo();
    CHECK(rig.effect() == with(3, 4));
}

TEST_CASE("after a press on a point of a delay, the arrow keys move it as on the screen, and nothing else")
{
    DelayRig rig{with(4, 8)};
    HiddenWindow window{rig.board()};
    auto expected = rig.app.editor.song();
    const auto isNow = [&](const Delay& delay) {
        rig.deliverChanges();
        expected.effects[3] = delay;
        return rig.app.editor.song() == expected;
    };
    const auto press = [&](int key) { return window.getPeer()->handleKeyPress(juce::KeyPress{key}); };
    const auto from = rig.at(EchoPoint::left), to = from.translated(slip + 2 * rig.stepWidth(), 0.0f);
    window.pressAt(rig.picture(), from, 1000);
    window.dragTo(rig.picture(), to, 1010);
    CHECK(press(juce::KeyPress::upKey)); // The hand still holds it.
    window.releaseAt(rig.picture(), to, 1020);
    CHECK(isNow(with(6, 8)));
    CHECK(rig.isRingAt(EchoPoint::left));
    for (const int key : {juce::KeyPress::rightKey, juce::KeyPress::upKey, juce::KeyPress::upKey})
        CHECK(press(key));
    CHECK(isNow(with(7, 8, 30, 72)));
    CHECK(press(juce::KeyPress::downKey));
    CHECK(isNow(with(7, 8, 30, 71)));

    const auto second = rig.at(EchoPoint::repeatsOfRight); // Below the middle, so down is away from it.
    window.pressAt(rig.picture(), second, 3000);
    window.releaseAt(rig.picture(), second, 3010);
    CHECK(rig.isRingAt(EchoPoint::repeatsOfRight));
    CHECK_FALSE(rig.isRingAt(EchoPoint::left));
    for (const int key : {juce::KeyPress::downKey, juce::KeyPress::rightKey}) // It has no time of its own.
        CHECK(press(key));
    CHECK(isNow(with(7, 8, 31, 71)));
    rig.undo();
    CHECK(isNow(with(7, 8, 30, 71)));
    rig.undo();
    CHECK(isNow(with(6, 8)));
    rig.undo();
    CHECK(isNow(with(4, 8)));
}

TEST_CASE("a double-click on a point brings back what it stands for, and nothing else")
{
    DelayRig rig{with(7, 9, 80, 20)};
    Hand hand{rig.picture()};
    hand.doubleClick(rig.at(EchoPoint::repeatsOfLeft));
    CHECK(rig.effect() == with(7, 9, 30, 20));
    hand.doubleClick(rig.at(EchoPoint::left));
    CHECK(rig.effect() == with(2, 9, 30, 70));
    hand.doubleClick(rig.at(EchoPoint::right));
    CHECK(rig.effect() == with(2, 3, 30, 70));
    rig.undo();
    CHECK(rig.effect() == with(2, 9, 30, 70));
}

TEST_CASE("a point of the delay lets go when something else moves it, but not when another setting changes")
{
    DelayRig rig{with(3, 4)};
    Hand hand{rig.picture()};
    hand.press(rig.at(EchoPoint::left));
    hand.moveBy(slip + rig.stepWidth(), 0.0f);
    REQUIRE(rig.effect() == with(4, 4));
    SUBCASE("Undo")
    {
        rig.undo();
        hand.moveBy(80.0f, 0.0f);
        CHECK(rig.effect() == with(3, 4));
    }
    SUBCASE("the delay goes away")
    {
        rig.change(NoEffect{});
        const auto song = rig.app.editor.song();
        hand.moveBy(80.0f, 0.0f);
        CHECK(rig.app.editor.song() == song);
    }
    SUBCASE("another setting")
    {
        rig.change(with(4, 9));
        hand.moveBy(rig.stepWidth(), 0.0f);
        CHECK(rig.effect() == with(5, 9));
    }
    hand.release();
}

TEST_CASE("the wheel and a double-click change nothing when the delay has gone a moment before")
{
    for (const bool isWheel : {true, false}) {
        CAPTURE(isWheel);
        DelayRig rig{with(7, 9)};
        Song without;
        const auto takeAway = [&] { // The mixer has not heard of it yet.
            REQUIRE(rig.app.workspace.change(setEffect(3, NoEffect{})));
            without = rig.app.editor.song();
        };
        const auto place = rig.at(EchoPoint::left);
        Hand hand{rig.picture()};
        if (isWheel)
            hand.turnWheel(place, 1, takeAway);
        else
            hand.doubleClick(place, takeAway);
        CHECK(rig.app.editor.song() == without);
        CHECK(rig.pictureIfOpen() == nullptr);
    }
}

TEST_CASE("a point of the delay puts into an armed note only what the hand changes in the end")
{
    struct Case {
        const char* what;
        EchoPoint point;
        juce::Point<float> way, aside;
        std::vector<std::string> names;
    };
    const std::vector<Case> cases{
        {"sideways", EchoPoint::left, {120, 0}, {0, 0}, {leftName}},
        {"sideways and up between", EchoPoint::left, {120, 0}, {0, -15}, {leftName}},
        {"down", EchoPoint::right, {0, 15}, {0, 0}, {volumeName}},
        {"both", EchoPoint::right, {120, 15}, {0, 0}, {rightName, volumeName}},
        {"the second echo", EchoPoint::repeatsOfRight, {0, 15}, {50, 0}, {repeatsName}},
    };
    for (const auto& [what, point, way, aside, names] : cases) {
        CAPTURE(what);
        DelayRig rig{{}, true};
        Hand hand{rig.picture()};
        hand.press(rig.at(point));
        for (const auto& part : {way / 2.0f, aside, -aside, way / 2.0f}) {
            hand.moveBy(part.x, part.y);
            rig.deliverChanges();
        }
        hand.release();
        CHECK(namesIn(rig.changes()) == names);
        CHECK(rig.effect() == Delay{});
        rig.undo();
        CHECK(rig.app.editor.song() == rig.before);
    }
}

TEST_CASE("a point of the delay has the purple edge while the note changes it, and a right click takes that out")
{
    const auto hasEdge = [](DelayRig& rig, EchoPoint point) {
        return isPurpleAt(rig.picture(), juce::Rectangle{30, 30}.withCentre(rig.at(point).roundToInt()));
    };
    const auto tooltip = [](DelayRig& rig, EchoPoint point) {
        Hand{rig.picture()}.hover(rig.at(point));
        return rig.picture().getTooltip();
    };
    const juce::String howToTakeOut{"\nA right click takes it out of the note."};
    struct Case {
        ControlChanges inNote;
        std::vector<EchoPoint> points;
    };
    const std::vector<Case> cases{
        {{{leftName, 5.0}}, {EchoPoint::left}},
        {{{rightName, 5.0}}, {EchoPoint::right}},
        {{{volumeName, 50.0}}, {EchoPoint::left, EchoPoint::right}},
        {{{repeatsName, 60.0}}, {EchoPoint::repeatsOfLeft, EchoPoint::repeatsOfRight}},
    };
    for (const auto& [inNote, points] : cases) {
        CAPTURE(inNote.begin()->first);
        DelayRig rig{inNote, false};
        for (const auto each : mixer::EchoPicture::allPoints) {
            CAPTURE(static_cast<int>(each));
            const bool isChanged = std::ranges::find(points, each) != points.end();
            CHECK(hasEdge(rig, each) == isChanged);
            CHECK(tooltip(rig, each).endsWith(howToTakeOut) == isChanged);
        }
        CHECK(rig.picture().getDescription().endsWith(", changed by the note"));
        Hand hand{rig.picture(), juce::ModifierKeys::rightButtonModifier};
        hand.press(rig.at(points.back()));
        CHECK(rig.changes() == inNote); // It counts at the release.
        hand.release();
        rig.deliverChanges();
        CHECK(rig.changes().empty());
        CHECK_FALSE(hasEdge(rig, points.back()));
        CHECK_FALSE(rig.picture().getDescription().contains("note"));
        rig.undo();
        CHECK(rig.app.editor.song() == rig.before);
    }
}

TEST_CASE("Escape during a drag of an echo brings back the song and the note")
{
    for (const auto& [inNote, isArmed] :
         {std::pair{ControlChanges{}, false}, {ControlChanges{}, true}, {ControlChanges{{leftName, 5.0}}, false}}) {
        CAPTURE(inNote.size());
        CAPTURE(isArmed);
        DelayRig rig{inNote, isArmed};
        HiddenWindow window{rig.board()};
        Hand hand{rig.picture()};
        hand.press(rig.at(EchoPoint::left));
        hand.moveBy(120, 20);
        CHECK(rig.app.editor.song() != rig.before);
        CHECK(window.getPeer()->handleKeyPress(juce::KeyPress{juce::KeyPress::escapeKey}));
        CHECK(rig.app.editor.song() == rig.before);
        hand.moveBy(20, 20);
        hand.release();
        CHECK(rig.app.editor.song() == rig.before);
        CHECK(rig.pictureIfOpen() != nullptr);
    }
}

TEST_CASE("while a song plays, the echoes stand where automation has them, and the song stays as it is")
{
    DelayRig rig;
    const AutomationNote note{.changes = {{leftName, 9.0}, {volumeName, 25.0}}};
    REQUIRE(rig.app.workspace.change(setAutomationNote(rig.app.workspace.shownPlace(), {0, 2}, note)));
    rig.deliverChanges();
    rig.open();
    const auto song = rig.app.editor.song();
    rig.app.workspace.togglePlay();
    rig.playStepByStep(1);
    CHECK(rig.at(EchoPoint::left).x == rig.plot().xOf(2));
    rig.playStepByStep(3);
    CHECK(rig.at(EchoPoint::left).x == rig.plot().xOf(9));
    CHECK(rig.at(EchoPoint::right).y == doctest::Approx(rig.plot().middle() + rig.heightOf(25)));
    CHECK(rig.app.editor.song() == song);
}

TEST_CASE("each echo is darker than the one before it, and all are with a lower High cut")
{
    for (const int hertz : {20000, 4000, 800}) {
        CAPTURE(hertz);
        for (int number = 1; number < 8; ++number) {
            CAPTURE(number);
            const auto now = mixer::colourOfEcho(number, HighCut{hertz}).getPerceivedBrightness();
            CHECK(mixer::colourOfEcho(number + 1, HighCut{hertz}).getPerceivedBrightness() <= now);
            CHECK(mixer::colourOfEcho(number, HighCut{hertz / 2}).getPerceivedBrightness() <= now);
        }
    }
    CHECK(mixer::colourOfEcho(1, HighCut{20000}) == juce::Colour{0xffffff96});
    CHECK(mixer::colourOfEcho(30, HighCut{200}) == juce::Colour{0xff84462c});
}

TEST_CASE("an echo lights up when the sound has come so far, and all are grey while the delay is off")
{
    EchoesOfSound echoes{with(3, 5, 80, 100)};
    const std::vector<std::pair<int, bool>> all{{3, true}, {6, true}, {9, true}, {5, false}, {10, false}};
    for (const auto& [step, isLeft] : all) {
        CAPTURE(step);
        echoes.soundWas(step);
        const auto lit = echoes.lightAt(step, isLeft);
        for (const int other : {step - 1, step + 1}) {
            echoes.soundWas(other);
            CHECK(lit > echoes.lightAt(step, isLeft) + 0.1f);
        }
    }
    CHECK(echoes.colourAt(3, true).getSaturation() > 0.3f);
    auto off = with(3, 5, 80, 100);
    off.isOn = false;
    echoes.picture.show(off);
    echoes.soundWas(3);
    CHECK(echoes.colourAt(3, true).getSaturation() < 0.1f);
    CHECK(echoes.colourAt(3, true) == echoes.colourAt(6, true)); // Also where the sound is just now.
    CHECK(echoes.lightAt(3, true) > look::fixed::soundLeft.getPerceivedBrightness());
}

TEST_CASE("with Ping-pong, the echoes of a sound light up by turns, also when it is only on the right")
{
    EchoesOfSound echoes{jumping(3, 5, 80, 100)};
    for (const auto& loudness : {LoudnessOfSides{1, 1}, LoudnessOfSides{0, 1}})
        for (const auto& [step, isLeft] : {std::pair{3, true}, {8, false}, {11, true}, {16, false}}) {
            CAPTURE(step);
            echoes.soundWas(step, loudness);
            const auto lit = echoes.lightAt(step, isLeft);
            echoes.soundWas(step + 1, loudness);
            CHECK(lit > echoes.lightAt(step, isLeft) + 0.05f);
        }
    echoes.soundWas(20);
    CHECK(echoes.lightAt(3, false) < echoes.lightAt(3, true)); // Nothing stands on the other side.
}

TEST_CASE("an echo that Duck holds back does not light up")
{
    EchoesOfSound echoes{with(3, 5, 80, 100)};
    echoes.soundWas(3);
    const auto lit = echoes.colourAt(3, true);
    echoes.picture.showHeldBack(1, LiveEngine::Clock::time_point{std::chrono::seconds{1}});
    const auto heldBack = echoes.colourAt(3, true);
    CHECK(heldBack.getPerceivedBrightness() < lit.getPerceivedBrightness() - 0.1f);
    echoes.soundWas(20);
    CHECK(echoes.colourAt(3, true) == heldBack);
}

TEST_CASE("what Duck lets through four times a second shines on, and what it holds back for longer goes out")
{
    const auto changeOfLight = [](int millisecondsHeld) { // And then it lets it through for as long.
        EchoesOfSound echoes{with(3, 5, 80, 100)};
        echoes.soundGoesOn();
        LiveEngine::Clock::time_point now{std::chrono::seconds{1000}};
        juce::Range<float> lights;
        for (int time = 0; time < 2000; time += 25, now += std::chrono::milliseconds{25}) {
            const bool isHeldBack = time / millisecondsHeld % 2 == 1;
            echoes.picture.showHeldBack(isHeldBack ? 1.0f : 0.0f, now);
            const auto light = echoes.lightAt(3, true);
            lights = time == 0 ? juce::Range<float>{light, light} : lights.getUnionWith(light);
        }
        return lights.getLength();
    };
    CHECK(changeOfLight(125) < 0.01f);
    CHECK(changeOfLight(500) > 0.1f);
}

TEST_CASE("the sound runs through the echoes while the song plays, and only while the large view is open")
{
    DelayRig rig;
    rig.change(with(16, 16));
    REQUIRE(rig.app.workspace.change(setSend(0, 3, Volume{100})));
    rig.put(0, 0, noteWith(60));
    const auto letItPlay = [&](int times) {
        for (int time = 0; time < times; ++time) {
            rig.run(4800);
            letTimeGoBy(100);
        }
    };
    auto& watched = rig.app.engine.watchedSends();
    rig.app.workspace.togglePlay();
    letItPlay(1);
    CHECK(watched.takeNew().empty());
    rig.open();
    CHECK_FALSE(isSoundAt(rig, 1.5f));
    CHECK(rig.playUntil([&] { return isSoundAt(rig, 1.5f); }));
    CHECK_FALSE(isSoundAt(rig, 10.5f));

    SUBCASE("it runs on and out of the picture after a stop")
    {
        rig.app.workspace.togglePlay();
        CHECK(rig.playUntil([&] { return isSoundAt(rig, 10.5f); }));
        CHECK_FALSE(isSoundAt(rig, 1.5f));
        CHECK(rig.playUntil([&] { return placeOfNewestSound(rig) == 0; }));
    }
    SUBCASE("the way back ends it, and the next time the picture begins empty")
    {
        rig.open(); // The same button.
        REQUIRE(rig.pictureIfOpen() == nullptr);
        letItPlay(2);
        CHECK(watched.takeNew().empty());
        rig.open();
        CHECK_FALSE(isSoundAt(rig, 1.5f));
    }
    SUBCASE("so does a Mixer that closes")
    {
        rig.panel.reset();
        CHECK_FALSE(watched.place().has_value());
    }
}

TEST_CASE("while the song rests, the sound in the large view goes on as fast as the steps of the song are long now")
{
    struct Case {
        int tempo;
        bool isAtHalfSpeed;
        float secondsOfStep;
    };
    const std::vector<Case> cases{
        {120, false, 0.125f}, {280, false, 60.0f / 280 / 4}, {60, false, 0.25f}, {120, true, 0.25f}};
    for (const auto& [tempo, isAtHalfSpeed, secondsOfStep] : cases) {
        CAPTURE(tempo);
        CAPTURE(isAtHalfSpeed);
        DelayRig rig{with(16, 16)};
        REQUIRE(rig.app.workspace.change(setSend(0, 3, Volume{100})));
        rig.put(0, 0, noteWith(60));
        rig.app.workspace.togglePlay();
        for (int time = 0; time < 5; ++time) {
            if (time == 4)
                rig.app.workspace.togglePlay();
            rig.run(4800);
            letTimeGoBy(100);
        }
        letTimeGoBy(200); // The engine sends nothing from here on.
        const auto before = placeOfNewestSound(rig);
        const auto begin = mixer::SentHistory::Clock::now();
        REQUIRE(before > 0);
        REQUIRE(before < 6);
        REQUIRE(rig.app.workspace.change(setTempo(Tempo{tempo})));
        rig.app.workspace.setHalfSpeed(isAtHalfSpeed);
        letTimeGoBy(juce::roundToInt(6000 * secondsOfStep));
        const auto moved = placeOfNewestSound(rig) - before;
        // A busy computer needs a while for it, too, so this is a little more than six steps.
        const std::chrono::duration<float> seconds = mixer::SentHistory::Clock::now() - begin;
        CHECK(moved == doctest::Approx(seconds.count() / secondsOfStep).epsilon(0.25));
    }
}
