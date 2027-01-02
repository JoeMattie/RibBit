// The large view of a reverb: the water, the points that a hand moves, and automation notes. DelayViewTest.cpp has more
// about what both views have in common.

#include "SentViewRig.h"
#include "mixer/WavePicture.h"

using namespace iconsequence;
using namespace iconsequence::test;
using mixer::WavePoint;

namespace {
const std::string gapName{"effect.4.reverb.gap_ms"}, gapStepsName{"effect.4.reverb.gap_steps"},
    lengthName{"effect.4.reverb.length_ms"}, volumeName{"effect.4.reverb.volume"};

Reverb with(int gap, int length, int volume = 70)
{
    return {.length = ReverbLength{length}, .gap = ReverbGap{gap}, .volume = Volume{volume}};
}

Reverb inSteps(int tenths, int length = 1800, int volume = 70)
{
    auto reverb = with(10, length, volume);
    reverb.gapSync = true;
    reverb.gapSteps = ReverbGapSteps{tenths};
    return reverb;
}

// With a reverb in FX 4.
struct ReverbRig : SentViewRig<mixer::WavePicture> {
    using SentViewRig::SentViewRig;

    mixer::WavePlot plot() { return mixer::WavePlot{picture().getLocalBounds()}; }
    float heightOf(int percent) { return plot().heightOf(static_cast<float>(percent) / 100); }
    // So far has a hand to go that wants to bring a point from one time to another, with the bit that does not count.
    float way(float from, float to) { return plot().xOf(to) - plot().xOf(from) + (to > from ? slip : -slip); }
};

// The picture alone, with a sound that the test makes.
struct WavesOfSound {
    explicit WavesOfSound(const Reverb& reverb)
    {
        picture.setSize(1248, 170);
        picture.show(reverb);
    }

    // A sound of 50 ms has its middle so many seconds ago.
    void soundWas(float secondsAgo)
    {
        constexpr int loud = 10, waiting = 20; // The last ones wait for sound that comes late.
        const auto silent = static_cast<size_t>(juce::roundToInt(secondsAgo * mixer::SentHistory::partsInSecond));
        std::vector<SentPiece> all(silent + loud / 2 + waiting);
        std::fill_n(all.begin(), loud, SentPiece{1, 1, 0.125f});
        history.clear();
        history.update(all, {}, 0, 0.125);
        for (int time = 0; time < 20; ++time) // It gets darker around the waves bit by bit.
            picture.followSound(true, 0.125);
    }
    void rest()
    {
        history.clear();
        for (int time = 0; time < 20; ++time)
            picture.followSound(false, 0.125);
    }
    juce::Colour colourAt(float seconds, float fromMiddle)
    {
        const mixer::WavePlot plot{picture.getLocalBounds()};
        const juce::Point place{plot.xOf(seconds), plot.middle() + fromMiddle};
        return drawn(picture).getPixelAt(place.toInt().x, place.toInt().y);
    }
    float lightAt(float seconds, float fromMiddle) { return colourAt(seconds, fromMiddle).getPerceivedBrightness(); }

    mixer::SentHistory history{mixer::WavePicture::unitOfHistory};
    mixer::WavePicture picture{history};
};

const juce::Colour ground = look::fixed::meterGround;

// How far a wave reaches up at this place, in pixels. The other picture has no wave there.
int heightOfWave(const juce::Image& picture, const juce::Image& without, float seconds)
{
    const mixer::WavePlot plot{picture.getBounds()};
    const auto x = static_cast<int>(plot.xOf(seconds)), middle = static_cast<int>(plot.middle());
    int height = 0;
    for (int y = plot.area().toNearestInt().getY(); y < middle; ++y)
        height += picture.getPixelAt(x, y) != without.getPixelAt(x, y) ? 1 : 0;
    return height;
}
} // namespace

TEST_CASE("the dial of the reverb's pedal opens and closes its large view, and all effects stay on the shelf")
{
    ReverbRig rig;
    auto& dial = find<juce::Button>(*rig.panel, "Edit FX 4");
    CHECK(dial.getWantsKeyboardFocus());
    CHECK(rig.pictureIfOpen() == nullptr);
    rig.open();
    CHECK(rig.picture().getWidth() == rig.board().getWidth());
    CHECK(dial.getToggleState());
    CHECK(rig.app.engine.watchedSends().place() == 3);
    for (int place = 1; place <= effectPlaceCount; ++place)
        CHECK(find(*rig.panel, "FX " + juce::String(place) + " on").getParentComponent()->isVisible());

    SUBCASE("the dial")
    {
        rig.open();
    }
    SUBCASE("Escape")
    {
        CHECK(rig.panel->goBack());
    }
    SUBCASE("a delay takes its place")
    {
        rig.change(Delay{});
    }
    CHECK(rig.pictureIfOpen() == nullptr);
    CHECK_FALSE(rig.app.engine.watchedSends().place().has_value());
}

TEST_CASE("the points stand where the reverb begins and ends, and the first one is as tall as Volume")
{
    ReverbRig rig{with(100, 2000, 64)};
    const auto plot = rig.plot();
    CHECK(rig.at(WavePoint::begin) == juce::Point{plot.xOf(0.1f), plot.middle() - rig.heightOf(64)});
    CHECK(rig.at(WavePoint::end).x == doctest::Approx(plot.xOf(2.1f)));
    CHECK(rig.at(WavePoint::end).y == plot.middle());
    CHECK(rig.picture().getDescription() == "Gap 100 ms, Length 2.0 s, Volume 64%");

    rig.change(inSteps(10));
    letTimeGoBy(100);
    CHECK(rig.at(WavePoint::begin).x == doctest::Approx(plot.xOf(0.125f)));
    CHECK(rig.picture().getDescription() == "Gap 1 step, Length 1.8 s, Volume 70%");
    REQUIRE(rig.app.workspace.change(setTempo(Tempo{60}))); // Also while the song rests.
    letTimeGoBy(100);
    CHECK(rig.at(WavePoint::begin).x == doctest::Approx(plot.xOf(0.25f)));
    rig.app.workspace.setHalfSpeed(true);
    letTimeGoBy(100);
    CHECK(rig.at(WavePoint::begin).x == doctest::Approx(plot.xOf(0.5f)));
    CHECK(rig.at(WavePoint::end).x == doctest::Approx(plot.xOf(2.3f)));
}

TEST_CASE("a hand can take each point of a reverb, however short or long it is, and the sound covers none")
{
    constexpr float width = 19;
    std::vector<Reverb> all;
    for (const int length : {ReverbLength::lowest, ReverbLength::highest})
        for (const int volume : {0, 100}) {
            all.push_back(with(ReverbGap::lowest, length, volume));
            all.push_back(with(ReverbGap::highest, length, volume));
            all.push_back(inSteps(ReverbGapSteps::highest, length, volume));
        }
    for (const auto& reverb : all) {
        ReverbRig rig{reverb};
        REQUIRE(rig.app.workspace.change(setTempo(Tempo{Tempo::lowest})));
        rig.app.workspace.setHalfSpeed(true); // The longest gap in steps.
        letTimeGoBy(100);
        CAPTURE(rig.picture().getDescription());
        const auto begin = rig.at(WavePoint::begin), end = rig.at(WavePoint::end);
        CHECK(begin.getDistanceFrom(end) > 1.5f * width); // Also in a window of 960 by 600.
        CHECK(begin.x - width / 2 > rig.plot().xOfSound() + mixer::WavePlot::widthOfBar / 2);
        for (const auto each : mixer::WavePicture::allPoints)
            CHECK(rig.plot().area().contains(juce::Rectangle{width, width}.withCentre(rig.at(each))));
        for (const auto each : mixer::WavePicture::allPoints) {
            Hand hand{rig.picture()};
            hand.doubleClick(rig.at(each));
            const Reverb usual;
            auto expected = reverb;
            if (each == WavePoint::end)
                expected.length = usual.length;
            else {
                expected.volume = usual.volume;
                expected.gap = reverb.gapSync ? reverb.gap : usual.gap;
                expected.gapSteps = usual.gapSteps;
            }
            CHECK(rig.effect() == expected);
            rig.undo();
            letTimeGoBy(100);
            REQUIRE(rig.effect() == reverb);
        }
    }
}

TEST_CASE("the first point goes with the hand: sideways Gap, up and down Volume")
{
    ReverbRig rig{with(40, 1800, 25)};
    Hand hand{rig.picture()};
    hand.press(rig.at(WavePoint::begin));
    hand.moveBy(3, 3);
    CHECK(rig.effect() == with(40, 1800, 25)); // Still a tap.
    hand.moveBy(rig.way(0.04f, 0.15f) - 3, -3);
    CHECK(rig.effect() == with(150, 1800, 25));
    CHECK(rig.at(WavePoint::end).x == doctest::Approx(rig.plot().xOf(1.95f))); // Length stays.
    hand.moveBy(0, -slip - rig.heightOf(81) + rig.heightOf(25));
    CHECK(rig.effect() == with(150, 1800, 81));
    CHECK(rig.at(WavePoint::begin).y == doctest::Approx(rig.plot().middle() - rig.heightOf(81)));
    hand.moveBy(-2000, 500);
    CHECK(rig.effect() == with(0, 1800, 0));
    hand.moveBy(4000, -1000);
    CHECK(rig.effect() == with(250, 1800, 100));
    hand.release();
    rig.undo();
    CHECK(rig.effect() == with(40, 1800, 25)); // All of it was one step.
}

TEST_CASE("with Sync, the first point goes in tenths of a step, and the other Gap stays for later")
{
    ReverbRig rig{inSteps(5)};
    letTimeGoBy(100);
    Hand hand{rig.picture()};
    hand.press(rig.at(WavePoint::begin));
    hand.moveBy(rig.way(0.0625f, 0.15f), 0);
    CHECK(rig.effect() == inSteps(12));
    hand.moveBy(-2000, 0);
    CHECK(rig.effect() == inSteps(1));
    hand.release();
    hand.doubleClick(rig.at(WavePoint::begin));
    CHECK(rig.effect() == inSteps(5));
    hand.turnWheel(rig.at(WavePoint::begin), 3);
    CHECK(rig.effect() == inSteps(8));
}

TEST_CASE("the last point changes only Length, in tenths of a second")
{
    ReverbRig rig{with(100, 1800)};
    Hand hand{rig.picture()};
    hand.press(rig.at(WavePoint::end));
    hand.moveBy(rig.way(1.9f, 3.33f), 80);
    CHECK(rig.effect() == with(100, 3200));
    hand.moveBy(2000, 0);
    CHECK(rig.effect() == with(100, 5000));
    hand.moveBy(-4000, 0);
    CHECK(rig.effect() == with(100, 200));
    hand.release();
    rig.undo();
    CHECK(rig.effect() == with(100, 1800));
    hand.turnWheel(rig.at(WavePoint::end), 4);
    CHECK(rig.effect() == with(100, 2200));
}

TEST_CASE("a tap on the last point leaves a Length between two tenths of a second alone")
{
    ReverbRig rig{with(100, 1850)};
    Hand hand{rig.picture()};
    const auto step = rig.app.editor.undoStepNumber();
    const auto place = rig.at(WavePoint::end);
    hand.press(place);
    hand.release();
    CHECK(rig.effect() == with(100, 1850));
    CHECK(rig.app.editor.undoStepNumber() == step);
    hand.press(place);
    hand.moveBy(rig.way(1.95f, 2.45f), 0);
    REQUIRE(rig.effect().length > ReverbLength{2200});
    hand.moveBy(-rig.way(1.95f, 2.45f), 60); // Back to where it began, but lower.
    CHECK(rig.effect() == with(100, 1850));
}

TEST_CASE("whoever holds the first point of a reverb reads its Volume beside its Gap")
{
    ReverbRig rig{with(200, 2000)};
    const auto isAsBefore = [&, before = drawn(rig.picture())] {
        return isSameIn(rig.plot().rowOfWords(true).toNearestInt(), before, drawn(rig.picture()));
    };
    Hand hand{rig.picture()};
    for (const auto point : mixer::WavePicture::allPoints) {
        hand.press(rig.at(point));
        CHECK(isAsBefore() == (point == WavePoint::end));
        hand.release();
        CHECK(isAsBefore());
    }
}

TEST_CASE("the wheel over the first point changes Gap as over its slider, and a double-click brings back both")
{
    ReverbRig rig{with(100, 3000, 20)};
    Hand hand{rig.picture()};
    const auto place = rig.at(WavePoint::begin);
    hand.turnWheel(place, 3); // The point goes away from the pointer.
    CHECK(rig.effect() == with(115, 3000, 20));
    hand.turnWheel(place, -30);
    CHECK(rig.effect() == with(0, 3000, 20));
    hand.doubleClick(rig.at(WavePoint::begin));
    CHECK(rig.effect() == with(10, 3000, 70));
}

TEST_CASE("after a press on a point of a reverb, the arrow keys move it by the steps of its sliders")
{
    ReverbRig rig{with(100, 3000)};
    HiddenWindow window{rig.board()};
    const auto pressAll = [&](std::initializer_list<int> keys) {
        for (const int key : keys)
            CHECK(window.getPeer()->handleKeyPress(juce::KeyPress{key}));
        rig.deliverChanges();
    };
    using Key = juce::KeyPress;
    window.clickAt(rig.picture(), rig.at(WavePoint::begin), 1000);
    CHECK(rig.isRingAt(WavePoint::begin));
    pressAll({Key::rightKey, Key::upKey, Key::upKey, Key::downKey});
    CHECK(rig.effect() == with(101, 3000, 71));
    window.clickAt(rig.picture(), rig.at(WavePoint::end), 3000);
    CHECK(rig.isRingAt(WavePoint::end));
    CHECK_FALSE(rig.isRingAt(WavePoint::begin));
    pressAll({Key::leftKey, Key::upKey}); // It has no height of its own.
    CHECK(rig.effect() == with(101, 2900, 71));

    Hand{rig.picture()}.turnWheel(rig.at(WavePoint::begin), 1);
    pressAll({Key::rightKey}); // It still moves the one that was pressed.
    CHECK(rig.effect() == with(106, 3000, 71));
    for (const auto& earlier : {with(106, 2900, 71), with(101, 2900, 71), with(101, 3000, 71), with(100, 3000)}) {
        rig.undo();
        CHECK(rig.effect() == earlier);
    }
}

TEST_CASE("with Sync, an arrow key moves the first point of a reverb by a tenth of a step, up to the longest Gap")
{
    constexpr int longest = ReverbGapSteps::highest;
    ReverbRig rig{inSteps(longest - 2)};
    HiddenWindow window{rig.board()};
    window.clickAt(rig.picture(), rig.at(WavePoint::begin), 1000);
    for (const int tenths : {longest - 1, longest, longest}) {
        CHECK(window.getPeer()->handleKeyPress(juce::KeyPress{juce::KeyPress::rightKey}));
        CHECK(rig.effect() == inSteps(tenths));
    }
}

TEST_CASE("the first point lets go when Sync gives it another place, and goes on when Length changes")
{
    ReverbRig rig{with(100, 1800)};
    Hand hand{rig.picture()};
    hand.press(rig.at(WavePoint::begin));
    hand.moveBy(rig.way(0.1f, 0.2f), 0);
    REQUIRE(rig.effect() == with(200, 1800));
    SUBCASE("Sync")
    {
        auto other = with(200, 1800);
        other.gapSync = true;
        rig.change(other);
        hand.moveBy(-80, -30);
        CHECK(rig.effect() == other);
    }
    SUBCASE("Length")
    {
        rig.change(with(200, 900));
        hand.moveBy(rig.plot().xOf(0.15f) - rig.plot().xOf(0.2f), 0);
        CHECK(rig.effect() == with(150, 900));
    }
    hand.release();
}

TEST_CASE("a point of the reverb puts into an armed note what the hand changes, and a right click takes it out")
{
    struct Case {
        const char* what;
        Reverb reverb;
        WavePoint point;
        juce::Point<float> way;
        std::vector<std::string> names;
    };
    const std::vector<Case> cases{
        {"Gap", with(40, 1800), WavePoint::begin, {120, 0}, {gapName}},
        {"Gap in steps", inSteps(5), WavePoint::begin, {120, 0}, {gapStepsName}},
        {"Volume", with(40, 1800), WavePoint::begin, {0, 15}, {volumeName}},
        {"Length", with(40, 1800), WavePoint::end, {120, 30}, {lengthName}},
    };
    for (const auto& [what, reverb, point, way, names] : cases) {
        CAPTURE(what);
        ReverbRig rig{reverb, {}, true};
        Hand hand{rig.picture()};
        hand.press(rig.at(point));
        hand.moveBy(way.x, way.y);
        rig.deliverChanges();
        hand.release();
        CHECK(namesIn(rig.changes()) == names);
        CHECK(rig.effect() == reverb);
        for (const auto each : mixer::WavePicture::allPoints) {
            const auto around = juce::Rectangle{30, 30}.withCentre(rig.at(each).roundToInt());
            CHECK(isPurpleAt(rig.picture(), around) == (each == point));
        }
        Hand right{rig.picture(), juce::ModifierKeys::rightButtonModifier};
        right.press(rig.at(point));
        right.release();
        rig.deliverChanges();
        CHECK(rig.changes().empty());
    }
}

TEST_CASE("the sound goes through the Gap as a grey shape, and rolls through the reverb as a wave")
{
    WavesOfSound waves{with(250, 5000, 100)};
    const auto isGrey = [](juce::Colour colour) { return colour.getSaturation() < 0.4f; };
    waves.soundWas(0.12f);
    CHECK(waves.colourAt(0.12f, -8) != ground);
    CHECK(isGrey(waves.colourAt(0.12f, -8)));
    CHECK(waves.colourAt(0.22f, -8) == ground);
    for (const float place : {0.5f, 1.2f, 2.2f}) {
        CAPTURE(place);
        waves.soundWas(place);
        const auto onLeft = waves.lightAt(place, -4), onRight = waves.lightAt(place, 4);
        CHECK(waves.colourAt(0.12f, -8) == ground);
        for (const float other : {place * 0.8f, place * 1.25f}) {
            waves.soundWas(other);
            CHECK(onLeft > waves.lightAt(place, -4) + 0.1f);
            CHECK(onRight > waves.lightAt(place, 4) + 0.1f);
        }
    }
}

TEST_CASE("high tones are light and end first, a low High cut leaves only deep water, and grey is a reverb that is off")
{
    auto reverb = with(100, 5000, 100);
    WavesOfSound waves{reverb};
    CHECK(waves.lightAt(0.12f, 8) > waves.lightAt(0.12f, 55) + 0.1f);
    const auto beginning = waves.lightAt(0.3f, 8);
    CHECK(beginning > waves.lightAt(1.5f, 8) + 0.2f);
    reverb.highCut = HighCut{500};
    waves.picture.show(reverb);
    CHECK(waves.lightAt(0.3f, 8) < beginning - 0.2f);

    CHECK(waves.colourAt(1, 5).getSaturation() > 0.5f);
    reverb.isOn = false;
    waves.picture.show(reverb);
    const auto whileOff = waves.colourAt(1, 5);
    CHECK(whileOff != ground);
    CHECK(whileOff.getSaturation() < 0.2f);
    waves.soundWas(1);
    CHECK(waves.colourAt(1, 5) == whileOff); // No wave either.
}

TEST_CASE("the waves that Freeze holds roll on as tall as they were and come again, and no other sound becomes one")
{
    auto reverb = with(100, 1000, 100);
    WavesOfSound waves{reverb};
    mixer::SentHistory::Clock::time_point now{};
    waves.picture.clock = [&now] { return now; };
    const auto after = [&](int milliseconds) {
        now += std::chrono::milliseconds{milliseconds};
        waves.picture.followSound(false, 0.125);
        return drawn(waves.picture);
    };
    const auto hold = [&](bool isFrozen) {
        reverb.isFrozen = isFrozen;
        waves.picture.show(reverb);
        return after(0);
    };
    waves.soundWas(0.8f);
    const auto later = after(0);
    waves.soundWas(0.3f);
    const auto before = after(0);
    const int height = heightOfWave(before, later, 0.3f);
    REQUIRE(height > 10);
    CHECK(heightOfWave(later, before, 0.8f) < height / 2); // It gets flatter without Freeze.

    const auto isAsTall = [&](const juce::Image& picture, const juce::Image& without, float seconds) {
        constexpr int roundedBy = 2;
        return std::abs(heightOfWave(picture, without, seconds) - height) <= roundedBy;
    };
    CHECK(isAsTall(hold(true), later, 0.3f));
    const auto halfASecond = after(500), wholeSecond = after(500);
    CHECK(isAsTall(halfASecond, before, 0.8f));
    CHECK(isAsTall(wholeSecond, halfASecond, 1.3f));
    CHECK(isAsTall(wholeSecond, halfASecond, 0.7f)); // The same one again.
    waves.soundWas(0.2f);
    CHECK(isSameIn(wholeSecond.getBounds(), after(0), wholeSecond));

    hold(false);
    const int ringing = heightOfWave(after(500), wholeSecond, 1.2f);
    CHECK((ringing > 0 && ringing < height / 2)); // After Freeze, they get flatter where they are.
}

TEST_CASE("the water is brighter while no sound comes, and gets dark around the waves bit by bit")
{
    WavesOfSound waves{with(10, 5000, 100)};
    waves.rest();
    const auto calm = waves.lightAt(3, 4);
    waves.history.update(std::vector<SentPiece>(40, {1, 1, 0.125f}), {}, 0, 0.125);
    waves.picture.followSound(true, 0.125);
    const auto afterOne = waves.lightAt(3, 4);
    CHECK(afterOne < calm);
    waves.soundWas(0.3f);
    CHECK(waves.lightAt(3, 4) < afterOne - 0.05f);
    waves.rest();
    CHECK(waves.lightAt(3, 4) == calm);
}

TEST_CASE("closing the reverb view clears the waves held by Freeze")
{
    ReverbRig rig{with(0, 2000)};
    REQUIRE(rig.app.workspace.change(setSend(0, 3, Volume{100})));
    rig.put(0, 0, noteWith(60));
    const auto empty = drawn(rig.picture());
    rig.app.workspace.togglePlay();
    const auto playOn = [&] {
        for (int frame = 0; frame < 6; ++frame) {
            rig.run(2400);
            letTimeGoBy(50);
        }
        rig.deliverChanges();
    };
    playOn();
    auto& freeze = find<juce::Button>(*rig.panel, "FX 4 Reverb Freeze");
    freeze.onClick();
    playOn();
    REQUIRE(freeze.getToggleState());
    const auto water = rig.plot().area().toNearestInt();
    REQUIRE_FALSE(isSameIn(water, drawn(rig.picture()), empty));
    rig.open();
    REQUIRE(rig.pictureIfOpen() == nullptr);
    rig.app.workspace.togglePlay();
    playOn();
    REQUIRE_FALSE(freeze.getToggleState());
    rig.open();
    CHECK(isSameIn(water, drawn(rig.picture()), empty));
}
