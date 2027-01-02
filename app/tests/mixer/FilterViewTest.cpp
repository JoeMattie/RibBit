// The large view of a filter: how it opens and closes, its curve, the point that a hand moves, and automation notes.
// CompressorViewTest.cpp has more about the frame around it, and EqInNoteTest.cpp more about points in a note.

#include "../HiddenWindow.h"
#include "EqRig.h"
#include "FaderMouse.h"
#include "InMadeUpTime.h"
#include "PurpleEdge.h"
#include "core/edit/AutomationCommands.h"
#include "mixer/FilterCurve.h"
#include "mixer/pedals/ToadFilter.h"

using namespace iconsequence;
using namespace iconsequence::test;
using Type = TrackFilter::Type;

namespace {
constexpr SlotPosition slot{5, 0};
const std::string cutoffName{"effect.4.filter.cutoff"}, resonanceName{"effect.4.filter.resonance"};

// The mixer with a filter in FX 4.
struct FilterRig : MixerRig {
    FilterRig() { add("Filter", 4); }
    explicit FilterRig(const TrackFilter& filter) : FilterRig()
    {
        change(filter);
        open();
    }
    // An automation note is selected, too.
    FilterRig(const ControlChanges& inNote, bool isArmed) : FilterRig()
    {
        app.workspace.showSide(PatternSide::automation);
        REQUIRE(app.workspace.change(setAutomationNote(app.workspace.shownPlace(), slot, {.changes = inNote})));
        deliverChanges();
        app.workspace.tapSlot(slot);
        app.workspace.setArmed(isArmed);
        REQUIRE(app.workspace.isArmed() == isArmed);
        open();
        before = app.editor.song();
    }

    TrackFilter filter() const { return std::get<TrackFilter>(app.editor.song().effects[3]); }
    ControlChanges changes() const { return app.workspace.shownAutomation().at(slot).changes; }
    void change(const Effect& effect)
    {
        REQUIRE(app.workspace.change(setEffect(3, effect)));
        deliverChanges();
    }
    void undo()
    {
        app.workspace.undo();
        deliverChanges();
    }

    void press(const juce::String& name)
    {
        find(*panel, name).onClick();
        deliverChanges();
    }
    void open() { press("Edit FX 4"); }

    template <typename Picture>
    Picture* pictureOf()
    {
        for (auto* child : board().getChildren())
            if (auto* found = dynamic_cast<Picture*>(child))
                return found;
        return nullptr;
    }
    mixer::FilterCurve* curveIfOpen() { return pictureOf<mixer::FilterCurve>(); }
    mixer::FilterCurve& curve()
    {
        REQUIRE(curveIfOpen() != nullptr);
        return *curveIfOpen();
    }
    juce::Point<float> point() { return curve().placeOfPoint(); }
    mixer::TonePlot plot() { return mixer::TonePlot{curve().getLocalBounds()}; }
    juce::Image drawn() { return curve().createComponentSnapshot(curve().getLocalBounds()); }

    Song before;
};

TrackFilter with(int cutoff, int resonance, Type type = Type::low)
{
    return {.type = type, .cutoff = Cutoff{cutoff}, .resonance = Resonance{resonance}};
}

// The one that a FilterRig starts with.
TrackFilter fromList()
{
    return std::get<TrackFilter>(mixer::kindOf(TrackFilter{})->usual);
}

std::vector<std::string> namesIn(const ControlChanges& changes)
{
    std::vector<std::string> names;
    for (const auto& [name, value] : changes)
        names.push_back(name);
    return names;
}
} // namespace

TEST_CASE("the screen of the filter's pedal opens and closes its large view, and all effects stay on the shelf")
{
    FilterRig rig;
    auto& screen = find<juce::Button>(*rig.panel, "Edit FX 4");
    CHECK(screen.getWantsKeyboardFocus());
    CHECK(screen.isAccessible());
    CHECK(rig.curveIfOpen() == nullptr);
    CHECK_FALSE(screen.getToggleState());

    rig.open();
    CHECK(rig.curve().getWidth() == rig.board().getWidth());
    CHECK(screen.getToggleState());
    CHECK(rig.app.engine.watchedSound().place() == 3);
    for (int place = 1; place <= effectPlaceCount; ++place) {
        CAPTURE(place);
        CHECK(rig.send(7, place).isVisible() == (place == 4));
        CHECK(find(*rig.panel, "FX " + juce::String(place) + " on").getParentComponent()->isVisible());
    }

    SUBCASE("the screen")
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
    SUBCASE("the filter goes away")
    {
        rig.change(NoEffect{});
    }
    SUBCASE("an EQ takes its place")
    {
        rig.change(Eq{});
    }
    CHECK(rig.curveIfOpen() == nullptr);
    CHECK_FALSE(rig.app.engine.watchedSound().place().has_value());
    CHECK(rig.send(7, 1).isVisible());
}

TEST_CASE("the way from the large view of an EQ to that of a filter and back is one press")
{
    FilterRig rig;
    REQUIRE(rig.app.workspace.change(setEffect(4, Eq{})));
    REQUIRE(rig.app.workspace.change(setEffect(5, with(300, 50))));
    rig.deliverChanges();
    rig.open();
    const auto usual = rig.curve().getDescription();
    rig.press("Edit FX 5");
    CHECK(rig.curveIfOpen() == nullptr);
    CHECK(rig.pictureOf<mixer::EqCurve>() != nullptr);
    CHECK(rig.app.engine.watchedSound().place() == 4);
    rig.press("Edit FX 6");
    CHECK(rig.curve().getDescription() == "Low, Cutoff 300 Hz, Resonance 50%");
    CHECK(rig.app.engine.watchedSound().place() == 5);
    rig.press("Edit FX 4");
    CHECK(rig.curve().getDescription() == usual);
    CHECK(rig.app.engine.watchedSound().place() == 3);
}

TEST_CASE("the curve goes where the sound does, and the point lies on it at Cutoff")
{
    for (const auto type : {Type::low, Type::band, Type::high})
        for (const int resonance : {0, 20, 100}) {
            CAPTURE(static_cast<int>(type));
            CAPTURE(resonance);
            const auto filter = with(1000, resonance, type);
            FilterRig rig{filter};
            const auto image = rig.drawn();
            const auto plot = rig.plot();
            int seen = 0;
            for (const int hertz : {60, 200, 400, 700, 1500, 3000, 6000, 15000}) {
                CAPTURE(hertz);
                const auto place = plot.placeOf(hertz, mixer::loudnessAt(filter, hertz, 48000));
                if (!plot.area().reduced(8).contains(place))
                    continue;
                ++seen;
                const auto isOnCurve = [&](int y) {
                    return isNear(image.getPixelAt(place.toInt().x, y), look::colour::active);
                };
                CHECK((isOnCurve(place.toInt().y - 1) || isOnCurve(place.toInt().y) || isOnCurve(place.toInt().y + 1)));
                CHECK_FALSE(isOnCurve(place.toInt().y - 7));
                CHECK_FALSE(isOnCurve(place.toInt().y + 7));
            }
            CHECK(seen >= 2);
            const auto onCurve = plot.placeOf(1000, mixer::loudnessAt(filter, 1000, 48000));
            CHECK(rig.point().getDistanceFrom(onCurve) < 0.1f);
        }
}

TEST_CASE("the curve shows the filter without its Gain, and a drag of the point leaves Gain as it is")
{
    auto filter = with(1000, 20);
    FilterRig rig{filter};
    const auto point = rig.point();
    const auto isAsBefore = [image = rig.drawn()](const juce::Image& other) {
        for (int y = 0; y < image.getHeight(); ++y)
            for (int x = 0; x < image.getWidth(); ++x)
                if (image.getPixelAt(x, y) != other.getPixelAt(x, y))
                    return false;
        return true;
    };
    filter.gain = FilterGain{30};
    rig.change(filter);
    CHECK(isAsBefore(rig.drawn()));
    CHECK(rig.point() == point);

    Hand hand{rig.curve()};
    hand.press(point);
    hand.moveBy(80.0f, -40.0f);
    hand.release();
    CHECK(rig.filter().cutoff > Cutoff{1000});
    CHECK(rig.filter().resonance > Resonance{20});
    CHECK(rig.filter().gain == FilterGain{30});
}

TEST_CASE("the curve is grey while the filter is off")
{
    auto filter = with(1000, 20);
    filter.isOn = false;
    FilterRig rig{filter};
    const auto at = [&] { return rig.plot().placeOf(100, mixer::loudnessAt(filter, 100, 48000)).toInt(); };
    CHECK(isNear(rig.drawn().getPixelAt(at().x, at().y), look::colour::outline));
    rig.press("FX 4 on");
    REQUIRE(rig.filter().isOn);
    CHECK(isNear(rig.drawn().getPixelAt(at().x, at().y), look::colour::active));
}

TEST_CASE("the point of a filter goes with the hand, and one drag is one step to undo")
{
    for (const auto type : {Type::low, Type::band, Type::high}) {
        CAPTURE(static_cast<int>(type));
        FilterRig rig{with(1000, 20, type)};
        const auto from = rig.point();
        const juce::Point to{rig.plot().xOf(2000), rig.plot().yOf(mixer::loudnessAtCutoff(Resonance{60}))};
        Hand hand{rig.curve()};
        hand.press(from + juce::Point{12.0f, -12.0f}); // Not right on it.
        hand.moveBy(3.0f, 0.0f);                       // Still a tap.
        hand.moveBy(slip - 3.0f, -slip);
        CHECK(rig.filter() == with(1000, 20, type));
        hand.moveBy((to.x - from.x) / 2, 0.0f);
        CHECK(rig.filter().resonance == Resonance{20});
        hand.moveBy((to.x - from.x) / 2, to.y - from.y);
        rig.deliverChanges();
        CHECK(rig.point().getDistanceFrom(to) < 1.0f);
        hand.release();
        CHECK(rig.filter() == with(rig.filter().cutoff.value(), 60, type));
        CHECK(std::abs(rig.filter().cutoff.value() - 2000) <= 10);
        CHECK(rig.setting(4, "Resonance", "Filter").amount() == 60);

        const auto after = rig.filter();
        hand.moveBy(50.0f, 50.0f); // Nobody holds it any more.
        CHECK(rig.filter() == after);
        rig.undo();
        CHECK(rig.filter() == with(1000, 20, type));
    }
}

TEST_CASE("after a drag of the point of a filter, the arrow keys move it by the steps of the pedal, and nothing else")
{
    FilterRig rig{with(731, 20)};
    HiddenWindow window{rig.board()};
    auto expected = rig.app.editor.song();
    const auto isNow = [&](const TrackFilter& filter) {
        rig.deliverChanges();
        expected.effects[3] = filter;
        return rig.app.editor.song() == expected;
    };
    const auto press = [&](int key) { return window.getPeer()->handleKeyPress(juce::KeyPress{key}); };
    const auto from = rig.point(), to = from.translated(0.0f, -30.0f);
    window.pressAt(rig.curve(), from, 1000);
    window.dragTo(rig.curve(), to, 1010);
    CHECK(press(juce::KeyPress::rightKey)); // The hand still holds it.
    window.releaseAt(rig.curve(), to, 1020);
    const int resonance = rig.filter().resonance.value();
    REQUIRE((resonance > 25 && resonance < Resonance::highest));
    CHECK(isNow(with(731, resonance)));
    const auto ring = (rig.point() + juce::Point{14.0f, 0.0f}).toInt();
    CHECK(isNear(rig.drawn().getPixelAt(ring.x, ring.y), look::colour::focus));

    CHECK(press(juce::KeyPress::upKey));
    CHECK(isNow(with(731, resonance + 1)));
    for (const int key : {juce::KeyPress::downKey, juce::KeyPress::downKey, juce::KeyPress::rightKey})
        CHECK(press(key));
    CHECK(isNow(with(800, resonance - 1)));
    CHECK(press(juce::KeyPress::leftKey));
    CHECK(isNow(with(710, resonance - 1)));
    CHECK_FALSE(window.getPeer()->handleKeyPress({juce::KeyPress::leftKey, juce::ModifierKeys::shiftModifier, 0}));
    CHECK(isNow(with(710, resonance - 1)));
    rig.undo(); // All of these keys, which followed each other quickly.
    CHECK(isNow(with(731, resonance)));
    rig.undo();
    CHECK(isNow(with(731, 20)));
}

TEST_CASE("the pedal says the very Cutoff that a drag of the point has put into the song")
{
    const auto hertzIn = [](const juce::String& text) {
        return juce::roundToInt(text.getDoubleValue() * (text.endsWith(" kHz") ? 1000 : 1));
    };
    for (const float way : {-311.0f, -128.0f, -47.0f, 53.0f, 139.0f, 263.0f, 389.0f}) {
        CAPTURE(way);
        FilterRig rig{with(1000, 20)};
        Hand hand{rig.curve()};
        hand.press(rig.point());
        hand.moveBy(way, 0.0f);
        hand.release();
        rig.deliverChanges();
        auto& onPedal = rig.setting(4, "Cutoff", "Filter");
        CHECK(rig.filter().cutoff != Cutoff{1000});
        CHECK(hertzIn(onPedal.getTextFromValue(onPedal.getValue())) == rig.filter().cutoff.value());
    }
}

TEST_CASE("a drag up or down leaves a Cutoff that has more digits than the pedal shows")
{
    FilterRig rig{with(2345, 20)};
    Hand hand{rig.curve()};
    hand.press(rig.point());
    hand.moveBy(2.0f, -60.0f);
    hand.release();
    CHECK(rig.filter() == with(2345, rig.filter().resonance.value()));
    CHECK(rig.filter().resonance > Resonance{25});
}

TEST_CASE("only a press near the point takes hold of it, and a tap changes nothing")
{
    FilterRig rig{with(1000, 20)};
    const auto step = rig.app.editor.undoStepNumber();
    Hand hand{rig.curve()};
    for (const auto& [away, way] : {std::pair{40.0f, 60.0f}, {0.0f, 3.0f}, {-15.0f, 0.0f}}) {
        hand.press(rig.point().translated(away, 0.0f));
        hand.moveBy(way, -way);
        hand.release();
    }
    CHECK(rig.filter() == with(1000, 20));
    CHECK(rig.app.editor.undoStepNumber() == step);
}

TEST_CASE("every Cutoff and Resonance can be reached with a hand, and the point waits whole at the edge")
{
    struct Edge {
        float way;
        TrackFilter filter;
    };
    for (const auto& [way, filter] : {Edge{-3000.0f, with(20, 100)}, Edge{3000.0f, with(18000, 0)}}) {
        CAPTURE(way);
        FilterRig rig{with(1000, 20)};
        const auto from = rig.point();
        Hand hand{rig.curve()};
        hand.press(from);
        hand.moveBy(way, way);
        CHECK(rig.filter() == filter);
        CHECK(rig.plot().area().contains(juce::Rectangle{20.0f, 20.0f}.withCentre(rig.point())));
        hand.moveBy(-way, -way); // The hand comes back to where it was, and so does the point.
        CHECK(rig.filter() == with(1000, 20));
        hand.moveBy(way, way);
        hand.release();
        hand.press(rig.point()); // It can be taken there again.
        hand.moveBy(-way / 60, 0.0f);
        hand.release();
        CHECK(rig.filter().cutoff != filter.cutoff);
        CHECK(rig.filter().resonance == filter.resonance);
    }
}

TEST_CASE("a drag with the right button changes only Resonance, and a click with it changes nothing")
{
    FilterRig rig{with(1000, 20)};
    Hand hand{rig.curve(), juce::ModifierKeys::rightButtonModifier};
    hand.press(rig.point());
    hand.release();
    CHECK(rig.filter() == with(1000, 20));
    hand.press(rig.point());
    hand.moveBy(60.0f, -30.0f);
    hand.release();
    CHECK(rig.filter().resonance > Resonance{50});
    CHECK(rig.filter().cutoff == Cutoff{1000});
    rig.undo();
    CHECK(rig.filter() == with(1000, 20));
}

TEST_CASE("one notch of the wheel over the point is 1% of Resonance, also when the point goes away from the pointer")
{
    FilterRig rig{with(1000, 20)};
    Hand hand{rig.curve()};
    hand.turnWheel(rig.point().translated(60.0f, 0.0f), 3);
    CHECK(rig.filter() == with(1000, 20));
    const auto place = rig.point();
    for (int notch = 0; notch < 60; ++notch)
        hand.turnWheel(place, 1); // JUCE also says after each turn that the mouse has moved.
    CHECK(rig.filter() == with(1000, 80));
    hand.turnWheel(place, -70);
    CHECK(rig.filter() == with(1000, 10));
    hand.turnWheel(place.translated(slip + 30, 0.0f), 1); // The point is no longer there.
    CHECK(rig.filter() == with(1000, 10));
    rig.undo();
    CHECK(rig.filter() == with(1000, 20));
}

TEST_CASE("a double-click on the point brings back the usual Cutoff and Resonance, and leaves the type")
{
    FilterRig rig{with(300, 70, Type::high)};
    Hand hand{rig.curve()};
    hand.turnWheel(rig.point(), 1);
    hand.doubleClick(rig.point());
    CHECK(rig.filter() == with(1000, 20, Type::high));
    hand.turnWheel(rig.point(), 1);
    CHECK(rig.filter() == with(1000, 21, Type::high));
    rig.undo(); // Each of the three is a step of its own.
    CHECK(rig.filter() == with(1000, 20, Type::high));
    rig.undo();
    CHECK(rig.filter() == with(300, 71, Type::high));
    rig.undo();
    CHECK(rig.filter() == with(300, 70, Type::high));
}

TEST_CASE("the point of a filter lets go when something else moves it, and another type changes nothing about the drag")
{
    FilterRig rig{with(1000, 20)};
    Hand hand{rig.curve()};
    hand.press(rig.point());
    hand.moveBy(60.0f, 0.0f);
    const auto moved = rig.filter();
    REQUIRE(moved != with(1000, 20));
    SUBCASE("Undo")
    {
        rig.undo();
        hand.moveBy(20.0f, -20.0f);
        CHECK(rig.filter() == with(1000, 20));
    }
    SUBCASE("the filter goes away")
    {
        rig.change(NoEffect{});
        const auto song = rig.app.editor.song();
        hand.moveBy(20.0f, -20.0f);
        CHECK(rig.app.editor.song() == song);
    }
    SUBCASE("another type")
    {
        rig.press("FX 4 Filter High");
        hand.moveBy(20.0f, 0.0f);
        CHECK(rig.filter().type == Type::high);
        CHECK(rig.filter().cutoff > moved.cutoff);
    }
    hand.release();
}

TEST_CASE("the wheel and a double-click change nothing when the filter has gone a moment before")
{
    for (const bool isWheel : {true, false}) {
        CAPTURE(isWheel);
        FilterRig rig{with(300, 70)};
        Song without;
        const auto takeAway = [&] { // The mixer has not heard of it yet.
            REQUIRE(rig.app.workspace.change(setEffect(3, NoEffect{})));
            without = rig.app.editor.song();
        };
        const auto place = rig.point();
        Hand hand{rig.curve()};
        if (isWheel)
            hand.turnWheel(place, 1, takeAway);
        else
            hand.doubleClick(place, takeAway);
        CHECK(rig.app.editor.song() == without);
        CHECK(rig.curveIfOpen() == nullptr);
    }
}

TEST_CASE("the curve of the filter ends where the sound device has no more tones")
{
    FilterRig rig{with(18000, 0)};
    const auto hasCurveAt = [&](int hertz) {
        const auto image = rig.drawn();
        for (int y = 0; y < image.getHeight(); ++y)
            if (isNear(image.getPixelAt(static_cast<int>(rig.plot().xOf(hertz)), y), look::colour::active))
                return true;
        return false;
    };
    rig.curve().setSampleRate(48000);
    CHECK(hasCurveAt(7000));
    CHECK(hasCurveAt(12000));
    rig.curve().setSampleRate(16000); // As with a headset that also has its microphone on.
    CHECK(hasCurveAt(7000));
    CHECK_FALSE(hasCurveAt(12000));
}

namespace {
// By two octaves to each side. It is as high for the first half of a wave.
TrackFilter swinging(WobbleSteps steps)
{
    return {.wobble = Wobble{50}, .shape = TrackFilter::Shape::square, .steps = steps};
}

// A song with this filter in FX 4 plays.
struct SwingingRig : test::InMadeUpTime<FilterRig> {
    explicit SwingingRig(const TrackFilter& filter, bool isLess = false, const std::vector<int>& stepsOfNotes = {})
    {
        panel->showsLessMovement = [isLess] { return isLess; };
        auto song = app.editor.song();
        song.identity = Identity{};
        song.effects[3] = filter;
        for (const int step : stepsOfNotes)
            song.patterns[0].at({0, step}) = noteWith(60);
        song.tracks[0].sends[3] = Volume{100};
        play(song);
        open();
        standing = pictures();
    }

    bool hasCurveOf(int cutoff)
    {
        const int hertz = cutoff * 3 / 2;
        const auto place = plot().placeOf(hertz, mixer::loudnessAt(with(cutoff, 20), hertz, 48000)).toInt();
        return isNear(drawn().getPixelAt(place.x, place.y), look::colour::active);
    }
    // Of the large view, and of the screen of the pedal.
    std::vector<juce::Image> pictures()
    {
        auto& card = find<mixer::EffectCard>(*panel, "FX 4");
        return {drawn(), card.createComponentSnapshot(mixer::toadFilter()->screen)};
    }
    static bool areAlike(const juce::Image& one, const juce::Image& other)
    {
        for (int y = 0; y < one.getHeight(); ++y)
            for (int x = 0; x < one.getWidth(); ++x)
                if (one.getPixelAt(x, y) != other.getPixelAt(x, y))
                    return false;
        return true;
    }

    std::vector<juce::Image> standing;
};
} // namespace

TEST_CASE("the curve of a filter swings around its point with Wobble, on the pedal too, and stands still after Stop")
{
    SwingingRig rig{swinging(WobbleSteps{16})}; // Two seconds for a wave.
    const auto song = rig.app.editor.song();
    const auto point = rig.point();
    REQUIRE(rig.hasCurveOf(1000));
    rig.hear(500);
    CHECK(rig.hasCurveOf(4000));
    CHECK_FALSE(rig.hasCurveOf(1000));
    const auto high = rig.pictures();
    rig.hear(1000);
    CHECK(rig.hasCurveOf(250));
    const auto low = rig.pictures();
    CHECK(rig.point() == point);
    CHECK(rig.app.editor.song() == song);
    CHECK_FALSE(SwingingRig::areAlike(high[1], low[1]));
    CHECK_FALSE(SwingingRig::areAlike(high[1], rig.standing[1]));

    rig.app.workspace.togglePlay();
    rig.hear(1000);
    CHECK(rig.hasCurveOf(1000));
    CHECK(SwingingRig::areAlike(rig.pictures()[1], rig.standing[1]));
}

TEST_CASE("a stopped filter follows a Cutoff change immediately even with Wobble")
{
    auto filter = swinging(WobbleSteps{16});
    SwingingRig rig{filter};
    rig.app.workspace.togglePlay();
    rig.hear(1000);
    REQUIRE(rig.hasCurveOf(1000));
    SUBCASE("move Cutoff")
    {
        filter.cutoff = Cutoff{250};
        rig.change(filter);
    }
    SUBCASE("select an unarmed note")
    {
        auto& workspace = rig.app.workspace;
        workspace.showSide(PatternSide::automation);
        REQUIRE(workspace.change(setAutomationNote(workspace.shownPlace(), slot, {.changes = {{cutoffName, 250.0}}})));
        rig.deliverChanges();
        workspace.tapSlot(slot);
        workspace.setArmed(false);
        rig.deliverChanges();
        REQUIRE(std::get<TrackFilter>(workspace.songOnControls().effects[3]).cutoff == Cutoff{250});
    }
    rig.hear(20);
    CHECK(rig.hasCurveOf(250));
}

TEST_CASE("the curve of a filter stands still with less movement, and while its waves are too fast to follow")
{
    std::optional<SwingingRig> rig;
    SUBCASE("with less movement")
    {
        rig.emplace(swinging(WobbleSteps{16}), true);
    }
    SUBCASE("with four waves in a second")
    {
        rig.emplace(swinging(WobbleSteps{2}));
    }
    for (int look = 0; look < 8; ++look) {
        rig->hear(150);
        const auto now = rig->pictures();
        CHECK(SwingingRig::areAlike(now[0], rig->standing[0]));
        CHECK(SwingingRig::areAlike(now[1], rig->standing[1]));
    }
}

TEST_CASE("the curve of a filter opens with each sound that Follow hears, and the point stays")
{
    SwingingRig rig{{.cutoff = Cutoff{200}, .follow = Follow{100}}, false, {4}};
    const auto point = rig.point();
    rig.hear(450); // The note begins after 500 ms.
    CHECK(rig.hasCurveOf(200));
    rig.hear(150);
    CHECK_FALSE(rig.hasCurveOf(200));
    CHECK(rig.point() == point);
}

TEST_CASE("the tones that the filter lets through move behind its curve, and only while the large view is open")
{
    FilterRig rig;
    rig.change(with(18000, 0));
    REQUIRE(rig.app.workspace.change(setSend(0, 3, Volume{100})));
    rig.put(0, 0, noteWith(60));
    const auto letItPlay = [&](int times) {
        for (int time = 0; time < times; ++time) {
            rig.run(4800);
            letTimeGoBy(100);
        }
    };
    const auto colourAtTheNote = [&] { // Near the bottom, between the lines of the scale.
        const auto place = rig.plot().placeOf(262, -14).toInt();
        return rig.drawn().getPixelAt(place.x, place.y);
    };
    const auto& watched = rig.app.engine.watchedSound();
    rig.app.workspace.togglePlay();
    letItPlay(1);
    CHECK(watched.framesHeard() == 0);
    rig.open();
    const auto silent = colourAtTheNote();
    CHECK(rig.playUntil([&] { return colourAtTheNote() != silent; }));

    SUBCASE("they go down after a stop")
    {
        rig.app.workspace.togglePlay();
        CHECK(rig.playUntil([&] { return colourAtTheNote() == silent; }));
    }
    SUBCASE("they go down when the filter takes them away")
    {
        rig.change(with(18000, 0, Type::high));
        CHECK(rig.playUntil([&] { return colourAtTheNote() == look::colour::page; })); // The curve is far below, too.
    }
    SUBCASE("the way back ends it")
    {
        rig.open();
        const auto before = watched.framesHeard();
        letItPlay(1);
        CHECK(watched.framesHeard() == before);
        rig.open();
        CHECK(colourAtTheNote() == silent);
    }
    SUBCASE("so does a Mixer that closes")
    {
        rig.panel.reset();
        const auto before = watched.framesHeard();
        rig.run(4800);
        CHECK(watched.framesHeard() == before);
    }
    SUBCASE("they begin anew with the sound device")
    {
        rig.app.sound.sendChangeMessage();
        deliverMessages();
        CHECK(colourAtTheNote() == silent);
        CHECK(rig.playUntil([&] { return colourAtTheNote() != silent; }));
    }
}

TEST_CASE("the point of a filter puts into an armed note only what the hand changes in the end")
{
    struct Case {
        const char* what;
        juce::Point<float> way, aside;
        std::vector<std::string> names;
    };
    const std::vector<Case> cases{
        {"sideways", {80, 0}, {0, 0}, {cutoffName}},
        {"sideways and up between", {80, 0}, {0, -20}, {cutoffName}},
        {"up", {0, -30}, {0, 0}, {resonanceName}},
        {"up and sideways between", {0, -30}, {60, 0}, {resonanceName}},
        {"both", {80, -30}, {0, 0}, {cutoffName, resonanceName}},
    };
    for (const auto& [what, way, aside, names] : cases) {
        CAPTURE(what);
        FilterRig rig{{}, true};
        Hand hand{rig.curve()};
        hand.press(rig.point());
        for (const auto& part : {way / 2.0f, aside, -aside, way / 2.0f}) {
            hand.moveBy(part.x, part.y);
            rig.deliverChanges();
        }
        hand.release();
        CHECK(namesIn(rig.changes()) == names);
        CHECK(rig.filter() == fromList());
        rig.undo();
        CHECK(rig.app.editor.song() == rig.before);
    }
}

TEST_CASE("the wheel and a double-click on the point of a filter go into the note too")
{
    FilterRig rig{{{cutoffName, 300.0}}, true};
    Hand{rig.curve()}.turnWheel(rig.point(), 2);
    CHECK(rig.changes() == ControlChanges{{cutoffName, 300.0}, {resonanceName, 22.0}});
    Hand{rig.curve()}.doubleClick(rig.point());
    CHECK(rig.changes() == ControlChanges{{cutoffName, 1000.0}, {resonanceName, 20.0}});
    CHECK(rig.filter() == fromList());
}

TEST_CASE("the point has the purple edge while the note changes Cutoff or Resonance, and a right click takes both out")
{
    const auto hasEdge = [](FilterRig& rig) {
        return isPurpleAt(rig.curve(), juce::Rectangle{30, 30}.withCentre(rig.point().roundToInt()));
    };
    const auto tooltip = [](FilterRig& rig) {
        Hand{rig.curve()}.hover(rig.point());
        return rig.curve().getTooltip();
    };
    const juce::String howToTakeOut{"\nA right click takes it out of the note."};
    for (const auto& inNote : {ControlChanges{{cutoffName, 300.0}}, ControlChanges{{resonanceName, 60.0}},
                               ControlChanges{{cutoffName, 300.0}, {resonanceName, 60.0}}}) {
        CAPTURE(inNote.size());
        FilterRig rig{inNote, false};
        CHECK(hasEdge(rig));
        CHECK(tooltip(rig).endsWith(howToTakeOut));
        CHECK(rig.curve().getDescription().endsWith(", changed by the note"));
        Hand hand{rig.curve(), juce::ModifierKeys::rightButtonModifier};
        hand.press(rig.point());
        CHECK(rig.changes() == inNote); // It counts at the release, because it can still become a drag.
        hand.release();
        rig.deliverChanges();
        CHECK(rig.changes().empty());
        CHECK_FALSE(hasEdge(rig));
        CHECK(tooltip(rig).startsWith("Drag to the side"));
        CHECK_FALSE(tooltip(rig).contains(howToTakeOut));
        CHECK(rig.curve().getDescription() == "Low, Cutoff 1 kHz, Resonance 20%");
        rig.undo();
        CHECK(rig.app.editor.song() == rig.before);
    }
    const ControlChanges others{{"effect.4.filter.type", "high"}, {"effect.5.filter.cutoff", 300.0}};
    auto all = others;
    all[resonanceName] = 60.0;
    FilterRig rig{all, false};
    REQUIRE(hasEdge(rig));
    Hand hand{rig.curve(), juce::ModifierKeys::rightButtonModifier};
    hand.press(rig.point());
    hand.release();
    CHECK(rig.changes() == others);
}

TEST_CASE("Escape during a drag of the point of a filter brings back the song and the note")
{
    for (const auto& [inNote, isArmed] :
         {std::pair{ControlChanges{}, false}, {ControlChanges{}, true}, {ControlChanges{{cutoffName, 300.0}}, false}}) {
        CAPTURE(inNote.size());
        CAPTURE(isArmed);
        FilterRig rig{inNote, isArmed};
        HiddenWindow window{rig.board()};
        Hand hand{rig.curve()};
        hand.press(rig.point());
        hand.moveBy(80, -30);
        CHECK(rig.app.editor.song() != rig.before);
        CHECK(window.getPeer()->handleKeyPress(juce::KeyPress{juce::KeyPress::escapeKey}));
        CHECK(rig.app.editor.song() == rig.before);
        hand.moveBy(20, 20);
        hand.release();
        CHECK(rig.app.editor.song() == rig.before);
        CHECK(rig.curveIfOpen() != nullptr);
    }
}

TEST_CASE("while a song plays, the curve and the point of a filter move with it, and a hand holds only its point")
{
    FilterRig rig;
    rig.put(0, 0, noteWith(60));
    const auto place = rig.app.workspace.shownPlace();
    const AutomationNote begin{.changes = {{cutoffName, 100.0}}}, end{.changes = {{cutoffName, 8000.0}}, .glide = true};
    REQUIRE(rig.app.workspace.change(setAutomationNote(place, {0, 0}, begin)));
    REQUIRE(rig.app.workspace.change(setAutomationNote(place, {0, 12}, end)));
    rig.deliverChanges();
    rig.open();
    const auto song = rig.app.editor.song();
    const auto usual = rig.point();
    rig.app.workspace.togglePlay();
    rig.playStepByStep(2);
    float x = rig.point().x;
    CHECK(x < usual.x);
    for (int part = 0; part < 3; ++part) {
        rig.playStepByStep(2);
        CHECK(rig.point().x > x);
        x = rig.point().x;
    }

    Hand hand{rig.curve()};
    hand.press(rig.point());
    rig.playStepByStep(2);
    CHECK(rig.point().x == doctest::Approx(x));
    hand.moveBy(0, -30);
    rig.playStepByStep(1);
    hand.release();
    auto expected = fromList();
    expected.resonance = rig.filter().resonance;
    CHECK(rig.filter() == expected); // Not what automation has made of Cutoff.
    CHECK(rig.filter().resonance > Resonance{20});
    rig.undo();
    CHECK(rig.app.editor.song() == song);
}

TEST_CASE("Follow records a continuous filter point drag across steps")
{
    FilterRig rig{with(500, 50)};
    auto& w = rig.app.workspace;
    w.showSide(PatternSide::automation);
    w.setRecordOn(true);
    w.setArmed(true);
    w.togglePlay();
    rig.run(1000);
    deliverMessages();
    Hand hand{rig.curve()};
    hand.press(rig.point());
    for (int step : {0, 1, 2}) {
        hand.moveBy(40, 0);
        deliverMessages();
        const SlotPosition at{w.cursor().track, step};
        REQUIRE(w.shownAutomation().contains(at));
        CHECK(w.shownAutomation().at(at).changes.contains(cutoffName));
        rig.runSteps(1);
        deliverMessages();
    }
    hand.release();
    w.togglePlay();
}
