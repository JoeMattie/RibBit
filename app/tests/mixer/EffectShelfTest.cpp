// The places of a rack side by side, and how they slide when they need more room than there is.

#include "../HiddenWindow.h"
#include "FaderMouse.h"
#include "MixerRig.h"
#include "core/edit/AutomationCommands.h"
#include "mixer/pedals/GlassDelay.h"

using namespace iconsequence;
using mixer::EffectShelf;
using mixer::placesOnShelf;

namespace {
constexpr int room = 1248; // Of the whole panel. The buttons for the racks take some of it.
constexpr float oneNotch = test::FaderMouse::oneNotch;

const juce::Point<float> besideName{120.0f, 10.0f}; // On a card, where it has no control.

// The mixer with a Delay in FX 1 and a Filter in FX 2 and in FX 3. With the empty places, that is wider than the shelf.
struct ShelfRig : test::MixerRig {
    ShelfRig()
    {
        put(1, Delay{});
        put(2, TrackFilter{});
        put(3, TrackFilter{});
        open();
        shelf().slideTo(0); // The third came into view as a whole, and that is not quite the beginning.
    }

    void open()
    {
        window.reset();
        panel.reset(); // As in the app, the old one is gone before the next one opens.
        panel = std::make_unique<MixerPanel>(app, positions);
        panel->setSize(room, 165);
        board().setSize(room, 377);
        window = std::make_unique<test::HiddenWindow>(*panel);
        settle();
    }
    void put(int place, const Effect& effect)
    {
        REQUIRE(app.workspace.change(setEffect(place - 1, effect)));
        settle();
    }
    void settle()
    {
        test::deliverMessages();
        deliverChanges();
    }

    EffectShelf& shelf()
    {
        for (auto* child : panel->getChildren())
            if (auto* found = dynamic_cast<EffectShelf*>(child))
                return *found;
        FAIL("There is no shelf");
        std::abort();
    }
    mixer::EffectCard& card(int place) { return test::find<mixer::EffectCard>(*panel, "FX " + juce::String(place)); }
    // Where it stands in the window.
    juce::Range<int> placeOf(int place)
    {
        const auto area = shelf().getLocalArea(&card(place), card(place).getLocalBounds());
        return area.getHorizontalRange();
    }
    int widthOfShelf() { return shelf().getWidth(); }
    bool isWhole(int place) { return juce::Range<int>{0, widthOfShelf()}.contains(placeOf(place)); }

    mixer::SliderBox& left() { return setting(1, "Left"); }
    mixer::SliderBox& cutoff() { return setting(3, "Cutoff", "Filter"); }

    void turn(const juce::Component& over, float x, float y, int keys = 0, bool isSmooth = false)
    {
        turnAt(over, over.getLocalBounds().toFloat().getCentre(), x, y, keys, isSmooth);
    }
    void turnAt(const juce::Component& over, juce::Point<float> place, float x, float y, int keys = 0,
                bool isSmooth = false)
    {
        window->button = juce::ModifierKeys{juce::ModifierKeys::leftButtonModifier | keys};
        window->turnWheelAt(over, place, {x, y, false, isSmooth, false}, time += 10);
        settle();
    }
    void pause() { time += 1000; }
    // To the left, and so fast that the shelf slides on afterwards.
    void flick(const juce::Component& from, juce::Point<float> start)
    {
        const auto inShelf = shelf().getLocalPoint(&from, start);
        window->pressAt(from, start, time += 1000);
        for (int step = 1; step <= 5; ++step)
            window->dragTo(shelf(), inShelf.translated(-12.0f * static_cast<float>(step), 0), time += 10);
        window->releaseAt(shelf(), inShelf.translated(-60.0f, 0), time += 10);
    }
    void press(const juce::String& name)
    {
        test::find(*panel, name).onClick();
        settle();
    }
    // The finger lets go while it still moves, so the shelf goes on by itself.
    void flickToTheLeft()
    {
        flick(card(2), besideName);
        const int letGoAt = shelf().position();
        test::letTimeGoBy(50);
        REQUIRE(shelf().position() > letGoAt);
    }
    void clickName(int place) { test::find(board(), "Show FX " + juce::String(place)).onClick(); }
    void openSong(const Song& song)
    {
        REQUIRE(app.workspace.openSong(song).ok());
        settle();
    }
    void press(const juce::KeyPress& key)
    {
        window->getPeer()->handleKeyPress(key);
        settle();
    }

    juce::int64 time = 1000;
    std::unique_ptr<test::HiddenWindow> window;
};
} // namespace

TEST_CASE("empty places share the room that the effects leave")
{
    const auto end = [](const mixer::PlacesOnShelf& places) { return places.back().getEnd(); };
    using Widths = std::vector<std::optional<int>>;
    constexpr auto none = std::nullopt;
    SUBCASE("without any effect, and with eight of today")
    {
        for (const auto& width : {std::optional<int>{}, std::optional{149}}) {
            const auto places = placesOnShelf(Widths(8, width), room);
            CHECK(end(places) == room);
            CHECK(places[7].getLength() == 149);
        }
    }
    SUBCASE("beside one, they end with the window")
    {
        const auto places = placesOnShelf({438, none, none, none, none, none, none, none}, room);
        CHECK(places[0] == juce::Range<int>{0, 438});
        CHECK(places[1].getStart() == 446);
        CHECK(end(places) == room);
        for (size_t place = 1; place < places.size(); ++place)
            CHECK(juce::Range<int>{107, 109}.contains(places[place].getLength()));
    }
    SUBCASE("none gets too narrow for its plus")
    {
        const auto places = placesOnShelf({438, 394, 358, none, none, none, none, none}, room);
        CHECK(places[7].getLength() == 56);
        CHECK(end(places) == 438 + 394 + 358 + 5 * 56 + 7 * 8);
    }
    SUBCASE("or very wide")
    {
        CHECK(placesOnShelf({149, none}, room)[1].getLength() == 150);
    }
}

TEST_CASE("eight empty places fit, and nothing slides")
{
    test::MixerRig rig;
    REQUIRE(rig.app.workspace.change(setEffect(0, NoEffect{}))); // A new song has a delay there.
    rig.deliverChanges();
    const auto& last = test::find<mixer::EffectCard>(*rig.panel, "FX 8");
    CHECK(rig.panel->getLocalArea(&last, last.getLocalBounds()) == juce::Rectangle<int>{room - 136, 0, 136, 150});
    CHECK_FALSE(test::find(rig.board(), "Show FX 8").isVisible());
}

TEST_CASE("no control moves up or down when the bar below the effects comes or goes")
{
    ShelfRig rig;
    REQUIRE(rig.shelf().canSlide());
    const auto heightOfVolume = [&rig] {
        const auto& volume = rig.setting(1, "Volume");
        return rig.shelf().getLocalArea(&volume, volume.getLocalBounds()).getVerticalRange();
    };
    const auto withBar = heightOfVolume();
    rig.put(2, NoEffect{});
    rig.put(3, NoEffect{});
    REQUIRE_FALSE(rig.shelf().canSlide());
    CHECK(heightOfVolume() == withBar);
}

TEST_CASE("the wheel over a slider changes it up and down, and slides the shelf sideways")
{
    ShelfRig rig;
    const int before = rig.left().amount();
    SUBCASE("up")
    {
        rig.turn(rig.left(), 0, oneNotch);
        CHECK(rig.left().amount() == before + 1);
        CHECK(rig.shelf().position() == 0);
    }
    SUBCASE("sideways")
    {
        rig.turn(rig.left(), -oneNotch, 0);
        CHECK(rig.left().amount() == before);
        CHECK(rig.shelf().position() > 0);
    }
    SUBCASE("up with Shift, which a Mac reports as sideways")
    {
        rig.turn(rig.left(), oneNotch, 0, juce::ModifierKeys::shiftModifier);
        CHECK(rig.left().amount() == before + 1);
        CHECK(rig.shelf().position() == 0);
    }
}

TEST_CASE("beside the sliders, the wheel slides the shelf in both directions")
{
    ShelfRig rig;
    rig.turnAt(rig.card(1), besideName, 0, -oneNotch);
    const int first = rig.shelf().position();
    CHECK(first > 0);
    rig.turnAt(rig.card(2), besideName, -oneNotch, 0);
    CHECK(rig.shelf().position() > first);
    for (int notch = 0; notch < 100; ++notch)
        rig.turnAt(rig.card(3), besideName, 0, -oneNotch);
    CHECK(rig.placeOf(8).getEnd() == rig.widthOfShelf());
}

TEST_CASE("a turn of the wheel goes on with what it began, until it rests")
{
    ShelfRig rig;
    const int cutoff = rig.cutoff().amount();
    SUBCASE("sliding, when a slider comes under the pointer")
    {
        rig.turnAt(rig.card(3), besideName, 0, -oneNotch);
        const int position = rig.shelf().position();
        rig.turn(rig.cutoff(), 0, -oneNotch);
        CHECK(rig.cutoff().amount() == cutoff);
        CHECK(rig.shelf().position() > position);
        rig.pause();
        const int after = rig.shelf().position();
        rig.turn(rig.cutoff(), 0, -oneNotch);
        CHECK(rig.cutoff().amount() < cutoff);
        CHECK(rig.shelf().position() == after);
    }
    SUBCASE("changing a slider, when the pointer slips off it")
    {
        rig.turn(rig.cutoff(), 0, -oneNotch);
        CHECK(rig.cutoff().amount() < cutoff);
        rig.turnAt(rig.card(3), besideName, 0, -oneNotch);
        CHECK(rig.shelf().position() == 0);
    }
}

TEST_CASE("a drag beside the controls slides the shelf, and one on a control does not")
{
    ShelfRig rig;
    const auto drag = [&](const juce::Component& from, juce::Point<float> start) {
        const auto inShelf = rig.shelf().getLocalPoint(&from, start);
        rig.window->pressAt(from, start, rig.time += 1000);
        for (int step = 1; step <= 10; ++step)
            rig.window->dragTo(rig.shelf(), inShelf.translated(-12.0f * static_cast<float>(step), 0), rig.time += 10);
        const int position = rig.shelf().position();
        rig.window->releaseAt(rig.shelf(), inShelf.translated(-120.0f, 0), rig.time += 10);
        return position;
    };
    const auto middleOf = [](const juce::Component& part) { return part.getLocalBounds().toFloat().getCentre(); };
    SUBCASE("beside them")
    {
        CHECK(drag(rig.card(2), besideName) > 100);
    }
    SUBCASE("on a slider")
    {
        const int before = rig.cutoff().amount();
        CHECK(drag(rig.cutoff(), middleOf(rig.cutoff())) == 0);
        CHECK(rig.cutoff().amount() < before);
    }
    SUBCASE("on Edit")
    {
        rig.put(4, Eq{});
        const int before = rig.shelf().position();
        const auto& edit = test::find(*rig.panel, "Edit FX 4");
        CHECK(drag(edit, middleOf(edit)) == before);
    }
    SUBCASE("on a button")
    {
        auto& remove = test::find(*rig.panel, "Remove FX 2");
        CHECK(drag(remove, middleOf(remove)) == 0);
        CHECK(rig.app.editor.song().effects[1] != Effect{NoEffect{}});
    }
}

TEST_CASE("a slider that moves away below a hand is let go")
{
    ShelfRig rig;
    test::FaderMouse hand{rig.left()};
    hand.press(20);
    hand.moveTo(0);
    const int before = rig.left().amount();
    rig.shelf().slideTo(100);
    hand.moveTo(-100);
    CHECK(rig.left().amount() == before);
    hand.release();
}

TEST_CASE("a hand on Gap lets go when Sync puts another Gap in its place")
{
    ShelfRig rig;
    rig.put(1, Reverb{});
    test::FaderMouse hand{gapOf(rig, 1)};
    hand.press(20);
    hand.moveTo(0);
    rig.settle();
    auto reverb = std::get<Reverb>(rig.app.editor.song().effects[0]);
    REQUIRE(reverb.gap != Reverb{}.gap);
    reverb.gapSync = true;
    rig.put(1, reverb);
    hand.moveTo(-100);
    hand.release();
    rig.settle();
    CHECK(rig.app.editor.song().effects[0] == Effect{reverb});
}

TEST_CASE("the keyboard stays on Gap when Sync changes in the song, as with Undo")
{
    ShelfRig rig;
    Reverb reverb;
    rig.put(1, reverb);
    gapOf(rig, 1).grabKeyboardFocus();
    for (const bool isSynced : {true, false, true}) {
        CAPTURE(isSynced);
        reverb.gapSync = isSynced;
        rig.put(1, reverb);
        CHECK(gapOf(rig, 1).hasKeyboardFocus(false));
        rig.press(juce::KeyPress{juce::KeyPress::upKey});
        if (isSynced)
            reverb.gapSteps = ReverbGapSteps{reverb.gapSteps.value() + 1};
        else
            reverb.gap = ReverbGap{reverb.gap.value() + 1};
        CHECK(rig.app.editor.song().effects[0] == Effect{reverb});
    }
}

TEST_CASE("Sync takes the keyboard from no other setting")
{
    ShelfRig rig;
    rig.put(1, Reverb{});
    auto& volume = rig.setting(1, "Volume", "Reverb");
    volume.grabKeyboardFocus();
    rig.put(1, Reverb{.gapSync = true});
    CHECK(volume.hasKeyboardFocus(false));
}

TEST_CASE("the shelf follows the keyboard, and not a click")
{
    ShelfRig rig;
    rig.shelf().slideTo(200); // FX 1 is cut off at the left, and FX 4 at the right.
    REQUIRE_FALSE(rig.isWhole(1));
    SUBCASE("the keyboard")
    {
        rig.setting(1, "Volume").grabKeyboardFocus();
        rig.settle();
        CHECK(rig.placeOf(1).getStart() == 0);
        rig.shelf().slideTo(0);
        test::find(*rig.panel, "Add an effect to FX 8").grabKeyboardFocus();
        rig.settle();
        CHECK(rig.placeOf(8).getEnd() == rig.widthOfShelf());
    }
    SUBCASE("a click")
    {
        auto& volume = rig.setting(1, "Volume");
        rig.window->click(volume, rig.time);
        rig.settle();
        CHECK(volume.hasKeyboardFocus(false));
        CHECK(rig.shelf().position() == 200);
    }
    SUBCASE("or another program that was in front")
    {
        rig.setting(1, "Volume").grabKeyboardFocus();
        rig.settle();
        rig.shelf().slideTo(200);
        rig.window->loseFocus();
        rig.settle();
        rig.window->regainFocus();
        rig.settle();
        CHECK(rig.shelf().position() == 200);
    }
}

TEST_CASE("a press on the bar or beside the controls leaves the shelf where it is, wherever the keyboard was")
{
    ShelfRig rig;
    rig.shelf().slideTo(200);
    REQUIRE_FALSE(rig.isWhole(1));
    REQUIRE_FALSE(rig.shelf().hasKeyboardFocus(true));
    SUBCASE("the bar")
    {
        const auto bar = rig.shelf().getHorizontalScrollBar().getBounds().toFloat();
        rig.window->pressAt(rig.shelf(), bar.getCentre(), rig.time += 1000);
        rig.settle();
        CHECK(rig.shelf().position() == 200);
        rig.window->dragTo(rig.shelf(), bar.getCentre().translated(20.0f, 0), rig.time += 10);
    }
    SUBCASE("a pedal that is cut off")
    {
        const auto start = rig.shelf().getLocalPoint(&rig.card(1), juce::Point{430.0f, 140.0f});
        rig.window->pressAt(rig.shelf(), start, rig.time += 1000);
        rig.settle();
        CHECK(rig.shelf().position() == 200);
        rig.window->dragTo(rig.shelf(), start.translated(-20.0f, 0), rig.time += 10);
    }
    rig.settle();
    CHECK(rig.shelf().position() > 200); // The hand still has it.
}

TEST_CASE("after a press beside the controls that leaves the keyboard where it was, the shelf follows the next Tab")
{
    ShelfRig rig;
    rig.left().grabKeyboardFocus();
    rig.settle();
    rig.shelf().slideTo(200);
    REQUIRE_FALSE(rig.isWhole(1));
    juce::Point<float> start;
    SUBCASE("on the pedal itself")
    {
        start = rig.shelf().getLocalPoint(&rig.card(1), juce::Point{430.0f, 140.0f});
    }
    SUBCASE("or in the gap between two pedals")
    {
        const juce::Range gap{rig.placeOf(1).getEnd(), rig.placeOf(2).getStart()};
        REQUIRE(gap.getLength() > 2);
        start = juce::Point{(gap.getStart() + gap.getEnd()) / 2, 80}.toFloat();
    }
    rig.window->pressAt(rig.shelf(), start, rig.time += 1000);
    rig.window->releaseAt(rig.shelf(), start, rig.time += 10);
    rig.settle();
    REQUIRE(rig.left().hasKeyboardFocus(true));
    REQUIRE(rig.shelf().position() == 200);
    rig.press(juce::KeyPress{juce::KeyPress::tabKey});
    CHECK_FALSE(rig.left().hasKeyboardFocus(true));
    CHECK(rig.card(1).hasKeyboardFocus(true));
    CHECK(rig.isWhole(1));
}

TEST_CASE("the shelf stays when Sync puts another Gap below the keyboard")
{
    ShelfRig rig;
    const auto putNote = [&](int step, const char* sync) {
        const AutomationNote note{.changes = {{"effect.1.reverb.gap_sync", std::string{sync}}}};
        REQUIRE(rig.app.workspace.change(setAutomationNote(rig.app.workspace.shownPlace(), {0, step}, note)));
    };
    rig.put(1, Reverb{});
    putNote(2, "on");
    putNote(4, "off");
    rig.settle();
    gapOf(rig, 1).grabKeyboardFocus();
    rig.settle();
    rig.shelf().slideTo(200);
    REQUIRE_FALSE(rig.isWhole(1));
    const auto* before = &gapOf(rig, 1);
    const auto checkThatItStays = [&] {
        rig.settle();
        test::letTimeGoBy(300);
        CHECK(&gapOf(rig, 1) != before);
        CHECK(gapOf(rig, 1).hasKeyboardFocus(false));
        CHECK(rig.shelf().position() == 200);
    };
    SUBCASE("by a click")
    {
        rig.window->click(rig.effectButton("FX 1 Reverb Gap sync"), rig.time);
        REQUIRE(std::get<Reverb>(rig.app.editor.song().effects[0]).gapSync);
        checkThatItStays();
    }
    SUBCASE("by automation notes, each time")
    {
        rig.app.workspace.togglePlay();
        rig.run(ShelfRig::framesPerStep * 5 / 2);
        checkThatItStays();
        before = &gapOf(rig, 1);
        rig.run(ShelfRig::framesPerStep * 2);
        checkThatItStays();
    }
    SUBCASE("by another song that was left like this")
    {
        const auto first = rig.app.editor.song();
        auto other = first;
        other.identity = Identity{};
        other.effects[0] = Reverb{.gapSync = true};
        REQUIRE(rig.app.workspace.openSong(other).ok());
        rig.settle();
        rig.shelf().slideTo(200);
        before = &gapOf(rig, 1);
        REQUIRE(rig.app.workspace.openSong(first).ok());
        checkThatItStays();
    }
}

TEST_CASE("the shelf follows somebody who came to Gap just before Sync changed")
{
    ShelfRig rig;
    rig.put(1, Reverb{});
    rig.setting(1, "Length", "Reverb").grabKeyboardFocus();
    rig.settle();
    rig.shelf().slideTo(200);
    REQUIRE_FALSE(rig.isWhole(1));
    gapOf(rig, 1).grabKeyboardFocus();
    rig.effectButton("FX 1 Reverb Gap sync").onClick();
    rig.settle();
    CHECK(gapOf(rig, 1).hasKeyboardFocus(false));
    CHECK(rig.isWhole(1));
}

TEST_CASE("the arrow keys that a control does not use are not for the shelf")
{
    ShelfRig rig;
    auto& remove = test::find(*rig.panel, "Remove FX 1");
    remove.grabKeyboardFocus();
    rig.settle();
    CHECK_FALSE(rig.window->getPeer()->handleKeyPress(juce::KeyPress{juce::KeyPress::rightKey}));
    CHECK(rig.shelf().position() == 0);
}

TEST_CASE("a place where an effect comes or goes stays where it is, and all of it comes into view")
{
    ShelfRig rig;
    SUBCASE("a new effect in the first empty place")
    {
        REQUIRE_FALSE(rig.isWhole(4));
        rig.add("Delay", 4);
        CHECK(rig.placeOf(4) == juce::Range<int>{rig.widthOfShelf() - mixer::glassDelayWidth, rig.widthOfShelf()});
    }
    SUBCASE("one that is taken out, and comes back with Undo")
    {
        rig.put(4, Delay{});
        rig.put(5, Delay{});
        rig.shelf().slideTo(700);
        const int place = rig.placeOf(3).getStart();
        rig.put(3, NoEffect{});
        CHECK(rig.placeOf(3).getStart() == place);
        rig.shelf().slideTo(0);
        rig.app.workspace.undo();
        rig.settle();
        CHECK(rig.placeOf(3).getEnd() <= rig.widthOfShelf());
        CHECK(rig.isWhole(3));
    }
    SUBCASE("one far away, by Undo")
    {
        rig.put(8, Delay{});
        rig.shelf().slideTo(0);
        rig.app.workspace.undo();
        rig.settle();
        CHECK(rig.isWhole(8));
    }
}

TEST_CASE("a chosen effect is in view with the keyboard on its first control, and Undo leaves the shelf there")
{
    const std::vector<std::pair<Effect, const char*>> firstControls{
        {Delay{}, "Left"}, {TrackFilter{}, "Low"}, {Reverb{}, "Length"}, {Compressor{}, "Threshold"}, {Eq{}, "Band 1"}};
    for (const auto& [effect, first] : firstControls) {
        const juce::String kind{mixer::kindOf(effect)->name};
        CAPTURE(kind);
        ShelfRig rig;
        rig.put(8, Delay{});
        auto& plus = test::find(*rig.panel, "Add an effect to FX 4");
        plus.grabKeyboardFocus();
        rig.settle();
        rig.shelf().slideTo(200);
        REQUIRE(plus.hasKeyboardFocus(false));
        // Not from the open list. While the tests run in the background, JUCE soon closes that, and the keyboard is
        // lost.
        rig.card(4).onReplace(effect);
        rig.settle();
        const auto title = "FX 4 " + kind + " " + first;
        CHECK(test::find<juce::Component>(*rig.panel, title).hasKeyboardFocus(true));
        CHECK(rig.isWhole(4));
        const int position = rig.shelf().position();
        CHECK(position > 200);

        rig.app.workspace.undo();
        rig.settle();
        CHECK(plus.hasKeyboardFocus(false));
        CHECK(rig.shelf().position() == position);
        CHECK(rig.isWhole(4));
    }
}

TEST_CASE("the shelf is where it was when the mixer opens again, and at its beginning for another song")
{
    ShelfRig rig;
    rig.shelf().slideTo(150);
    rig.open();
    CHECK(rig.shelf().position() == 150);

    auto other = rig.app.editor.song();
    other.identity = Identity{};
    REQUIRE(rig.app.workspace.openSong(other).ok());
    rig.settle();
    CHECK(rig.shelf().position() == 0);
}

TEST_CASE("the name of a place beside the sends leads to its effect")
{
    ShelfRig rig;
    auto& name = test::find(rig.board(), "Show FX 8");
    REQUIRE(name.isVisible());
    name.onClick();
    test::letTimeGoBy(50); // Far from the end, because a busy computer adds some time of its own.
    const int onTheWay = rig.shelf().position();
    CHECK(onTheWay > 0);
    CHECK_FALSE(rig.isWhole(8));
    SUBCASE("after a moment")
    {
        test::letTimeGoBy(300);
        CHECK(rig.placeOf(8).getEnd() == rig.widthOfShelf());
    }
    SUBCASE("unless the wheel says something else")
    {
        rig.turnAt(rig.card(3), besideName, 0, oneNotch);
        const int position = rig.shelf().position();
        CHECK(position < onTheWay);
        test::letTimeGoBy(300);
        CHECK(rig.shelf().position() == position);
    }
}

TEST_CASE("a setting that Undo changes comes into view, and one below a hand does not slide away")
{
    ShelfRig rig;
    const auto positionLater = [&] {
        rig.settle();
        test::letTimeGoBy(300);
        return rig.shelf().position();
    };
    SUBCASE("Undo")
    {
        rig.turn(rig.left(), 0, oneNotch);
        rig.shelf().slideTo(1000);
        const int end = rig.shelf().position();
        CHECK(positionLater() == end);
        rig.app.workspace.undo();
        CHECK(positionLater() == 0);
    }
    rig.shelf().slideTo(200);
    REQUIRE_FALSE(rig.isWhole(1));
    SUBCASE("the wheel")
    {
        const int before = rig.setting(1, "Volume").amount();
        rig.turn(rig.setting(1, "Volume"), 0, -oneNotch);
        REQUIRE(rig.setting(1, "Volume").amount() < before);
        CHECK(positionLater() == 200);
    }
    SUBCASE("a button")
    {
        test::find(*rig.panel, "FX 1 on").onClick();
        REQUIRE_FALSE(isSwitchedOn(rig.app.editor.song().effects[0]));
        CHECK(positionLater() == 200);
    }
}

const juce::Point<float> besideControls{100.0f, 100.0f}; // On the box of an EQ, beside its large view.
const juce::Point<float> belowSliders{100.0f, 130.0f};   // On a pedal.

TEST_CASE("a flick ends when the large view of an effect opens")
{
    ShelfRig rig;
    rig.put(4, Eq{});
    rig.shelf().slideTo(600); // All of FX 4 is in view.
    rig.flick(rig.card(4), belowSliders);
    const int position = rig.shelf().position();
    REQUIRE(position > 600);
    rig.press("Edit FX 4");
    rig.press("Back to all effects");
    test::letTimeGoBy(300);
    CHECK(rig.shelf().position() == position);
}

TEST_CASE("while the large view of an effect is open nothing slides, and afterwards the shelf is where it was")
{
    ShelfRig rig;
    rig.put(4, Eq{});
    constexpr int position = 600; // All of FX 4 is in view.
    rig.shelf().slideTo(position);
    const auto before = rig.placeOf(3);
    rig.press("Edit FX 4");
    const auto standsAlone = [&] {
        return rig.placeOf(4) == juce::Range<int>{0, mixer::boxWidth} && !rig.card(3).isVisible();
    };
    REQUIRE(standsAlone());
    CHECK_FALSE(test::find(rig.board(), "Show FX 8").isVisible());
    SUBCASE("the wheel")
    {
        for (int notch = 0; notch < 5; ++notch)
            rig.turnAt(rig.card(4), besideControls, -oneNotch, 0);
    }
    SUBCASE("a flick")
    {
        rig.flick(rig.card(4), besideControls);
    }
    SUBCASE("Undo in another effect")
    {
        rig.put(1, Delay{.volume = Volume{7}});
        rig.app.workspace.undo();
        rig.settle();
    }
    CHECK(standsAlone());
    rig.press("Back to all effects");
    test::letTimeGoBy(300);
    CHECK(rig.shelf().position() == position);
    CHECK(rig.placeOf(3) == before);
    CHECK(rig.card(3).isVisible());
    CHECK(test::find(rig.board(), "Show FX 8").isVisible());
}

TEST_CASE("a hand that drags on while a large view closes does not take the shelf along")
{
    ShelfRig rig;
    rig.put(4, Eq{});
    rig.shelf().slideTo(600);
    rig.press("Edit FX 4");
    rig.window->pressAt(rig.shelf(), besideControls, rig.time += 1000);
    rig.window->dragTo(rig.shelf(), besideControls.translated(-20.0f, 0), rig.time += 10);
    rig.press("Back to all effects");
    rig.window->dragTo(rig.shelf(), besideControls.translated(-40.0f, 0), rig.time += 10);
    CHECK(rig.shelf().position() == 600);
    rig.window->releaseAt(rig.shelf(), besideControls.translated(-40.0f, 0), rig.time += 10);

    rig.window->pressAt(rig.shelf(), belowSliders, rig.time += 1000);
    rig.window->dragTo(rig.shelf(), belowSliders.translated(-40.0f, 0), rig.time += 10);
    CHECK(rig.shelf().position() == 640);
    rig.window->releaseAt(rig.shelf(), belowSliders.translated(-40.0f, 0), rig.time += 10);
}

TEST_CASE("Tab does not reach an effect that has made room for the large view of another")
{
    ShelfRig rig;
    rig.put(4, Eq{});
    test::find(*rig.panel, "Edit FX 4").grabKeyboardFocus();
    rig.press("Edit FX 4");
    bool hasReachedLastBand = false;
    for (int step = 0; step < 40; ++step) {
        rig.window->getPeer()->handleKeyPress(juce::KeyPress{juce::KeyPress::tabKey});
        rig.settle();
        if (test::find<mixer::SliderBox>(*rig.panel, "Band 5 Q").hasKeyboardFocus(true))
            hasReachedLastBand = true;
        for (int place = 1; place <= effectPlaceCount; ++place)
            CHECK_FALSE((place != 4 && rig.card(place).hasKeyboardFocus(true)));
    }
    CHECK(hasReachedLastBand);
}

TEST_CASE("Edit of an effect that is half out of view brings all of it into view")
{
    ShelfRig rig;
    rig.put(4, Eq{});
    rig.shelf().slideTo(50);
    REQUIRE_FALSE(rig.isWhole(4));
    rig.press("Edit FX 4");
    rig.press("Back to all effects");
    CHECK(rig.placeOf(4).getEnd() == rig.widthOfShelf());
}

TEST_CASE("an effect is in view as a whole after its large view, also when Undo has put a wide one before it")
{
    ShelfRig rig;
    rig.put(4, Eq{});
    rig.put(2, NoEffect{});
    rig.put(3, NoEffect{});
    rig.shelf().slideTo(0);
    REQUIRE(rig.isWhole(4));
    rig.press("Edit FX 4");
    rig.app.workspace.undo();
    rig.settle();
    rig.press("Back to all effects");
    CHECK(rig.placeOf(4).getEnd() == rig.widthOfShelf());
}

TEST_CASE("all effects and the links to them come back when the one with the large view goes")
{
    ShelfRig rig;
    rig.put(4, Eq{});
    rig.press("Edit FX 4");
    SUBCASE("with Undo")
    {
        rig.app.workspace.undo();
        rig.settle();
    }
    SUBCASE("with its button")
    {
        rig.press("Remove FX 4");
    }
    CHECK(rig.app.editor.song().effects[3] == Effect{NoEffect{}});
    for (int place = 1; place <= effectPlaceCount; ++place) {
        CAPTURE(place);
        CHECK(rig.card(place).isVisible());
        CHECK(test::find(rig.board(), "Show FX " + juce::String(place)).isVisible());
    }
    CHECK(rig.isWhole(4));
    CHECK(rig.placeOf(5).getStart() == rig.placeOf(4).getEnd() + 8);
    const int position = rig.shelf().position();
    rig.turnAt(rig.card(3), besideName, 0, oneNotch);
    CHECK(rig.shelf().position() < position);
}

TEST_CASE("each song keeps the position of its shelf, also when the mixer or the song goes away from a large view")
{
    ShelfRig rig;
    rig.put(4, Eq{});
    rig.shelf().slideTo(600);
    rig.press("Edit FX 4");
    SUBCASE("the mixer")
    {
        rig.open();
    }
    SUBCASE("the song")
    {
        const auto song = rig.app.editor.song();
        auto other = song;
        other.identity = Identity{};
        REQUIRE(rig.app.workspace.openSong(other).ok());
        rig.settle();
        CHECK(rig.shelf().position() == 0);
        REQUIRE(rig.app.workspace.openSong(song).ok());
        rig.settle();
    }
    CHECK(rig.shelf().position() == 600);
}

TEST_CASE("while automation moves a fader, the shelf slides away and back like any other time")
{
    ShelfRig rig;
    auto& workspace = rig.app.workspace;
    REQUIRE(workspace.change(setAutomationNote(0, {0, 1}, {.changes = {{"track.3.volume", 10.0}}})));
    REQUIRE(workspace.change(setAutomationNote(0, {0, 9}, {.changes = {{"track.3.volume", 90.0}}, .glide = true})));
    rig.settle();
    const auto effects = rig.app.editor.song().effects;
    workspace.togglePlay();
    rig.playStepByStep(2);
    int last = rig.fader("Track 3").volume().value();
    for (const int position : {200, 0, 200}) {
        CAPTURE(position);
        rig.shelf().slideTo(position);
        CHECK(rig.isWhole(1) == (position == 0));
        rig.playStepByStep(1);
        rig.settle();
        CHECK(rig.fader("Track 3").volume().value() > last);
        last = rig.fader("Track 3").volume().value();
        CHECK(rig.shelf().position() == position);
        CHECK(rig.app.editor.song().effects == effects);
    }
}

TEST_CASE("the wheel over a slider waits until it is clear where it goes")
{
    ShelfRig rig;
    constexpr bool isSmooth = true;
    const int before = rig.left().amount();
    SUBCASE("a swipe up that begins a little sideways")
    {
        rig.turn(rig.left(), -0.006f, 0.004f, 0, isSmooth);
        for (int event = 0; event < 4; ++event)
            rig.turn(rig.left(), -0.002f, 0.03f, 0, isSmooth);
        CHECK(rig.left().amount() > before);
        CHECK(rig.shelf().position() == 0);
    }
    SUBCASE("a swipe sideways after two fingers came to rest")
    {
        rig.turn(rig.left(), 0, 0, 0, isSmooth);
        rig.turn(rig.left(), -oneNotch, 0, 0, isSmooth);
        CHECK(rig.left().amount() == before);
        CHECK(rig.shelf().position() > 0);
    }
    SUBCASE("a swipe up after they came to rest beside it")
    {
        rig.turnAt(rig.card(1), besideName, 0, 0, 0, isSmooth);
        rig.turn(rig.left(), 0, oneNotch, 0, isSmooth);
        CHECK(rig.left().amount() > before);
        CHECK(rig.shelf().position() == 0);
    }
    SUBCASE("an ordinary wheel does not wait")
    {
#if JUCE_MAC
        constexpr float slowNotch = 1.0f / 256.0f; // There, each event is a notch, and a slow one reports very little.
#else
        constexpr float slowNotch = oneNotch;
#endif
        rig.turn(rig.left(), 0, slowNotch);
        CHECK(rig.left().amount() == before + 1);
    }
}

TEST_CASE("when nothing can slide, a slider changes right after a turn beside it")
{
    ShelfRig rig;
    rig.put(2, NoEffect{});
    rig.put(3, NoEffect{});
    REQUIRE_FALSE(rig.shelf().canSlide());
    const int before = rig.left().amount();
    rig.turnAt(rig.card(1), besideName, 0, oneNotch);
    rig.turn(rig.left(), 0, oneNotch);
    CHECK(rig.left().amount() == before + 1);
}

TEST_CASE("the wheel over the bar slides the shelf, and a swipe need not be quite straight")
{
    ShelfRig rig;
    constexpr int mostOfNotch = 40;
    SUBCASE("over the bar")
    {
        rig.turn(rig.shelf().getHorizontalScrollBar(), 0, -oneNotch);
        CHECK(rig.shelf().position() > mostOfNotch);
    }
    SUBCASE("beside the controls")
    {
        rig.turnAt(rig.card(1), besideName, -0.01f, -oneNotch);
        CHECK(rig.shelf().position() > mostOfNotch);
    }
}

TEST_CASE("a flick ends when anything slides the shelf on purpose")
{
    ShelfRig rig;
    SUBCASE("the keyboard")
    {
        rig.flickToTheLeft();
        rig.setting(1, "Volume").grabKeyboardFocus();
        rig.settle();
    }
    SUBCASE("Undo")
    {
        rig.turn(rig.left(), 0, oneNotch);
        rig.flickToTheLeft();
        rig.app.workspace.undo();
        rig.settle();
    }
    SUBCASE("a name beside the sends")
    {
        rig.flickToTheLeft();
        rig.clickName(1);
    }
    SUBCASE("a new effect")
    {
        rig.flickToTheLeft();
        rig.put(4, Delay{}); // Not from the list of its plus, because each movement of the shelf closes that.
        CHECK(rig.isWhole(4));
        const int position = rig.shelf().position();
        test::letTimeGoBy(1000);
        CHECK(rig.shelf().position() == position);
        return;
    }
    test::letTimeGoBy(1000);
    CHECK(rig.shelf().position() == 0);
}

TEST_CASE("each song keeps its own place, also when another one comes during a flick")
{
    ShelfRig rig;
    const auto song = rig.app.editor.song();
    auto other = song;
    other.identity = Identity{};
    rig.openSong(other);
    rig.shelf().slideTo(90);
    rig.openSong(song);
    REQUIRE(rig.shelf().position() == 0);
    rig.flickToTheLeft();
    const int position = rig.shelf().position();
    rig.openSong(other);
    test::letTimeGoBy(1000);
    CHECK(rig.shelf().position() == 90);
    rig.openSong(song);
    CHECK(rig.shelf().position() >= position);
    rig.openSong(other);
    CHECK(rig.shelf().position() == 90);
}

TEST_CASE("what a trackpad still reports of a flick does not pull the shelf away")
{
    ShelfRig rig;
    const auto swipe = [&rig](bool isInertial) {
        constexpr bool isReversed = false, isSmooth = true;
        rig.window->turnWheelAt(rig.card(3), besideName, {-oneNotch, 0, isReversed, isSmooth, isInertial},
                                rig.time += 10);
        rig.settle();
    };
    swipe(false);
    const int first = rig.shelf().position();
    swipe(true);
    CHECK(rig.shelf().position() > first);
    rig.clickName(1);
    test::letTimeGoBy(300);
    swipe(true);
    CHECK(rig.shelf().position() == 0);
    swipe(false);
    CHECK(rig.shelf().position() == first);
}

TEST_CASE("a hand that still drags the shelf does not pull it back from where something else has put it")
{
    for (const bool isOnBar : {false, true})
        for (const bool opensSong : {false, true})
            for (const bool letsGoAtOnce : {false, true}) {
                CAPTURE(isOnBar);
                CAPTURE(opensSong);
                CAPTURE(letsGoAtOnce);
                ShelfRig rig;
                auto other = rig.app.editor.song();
                other.identity = Identity{};
                rig.turn(rig.left(), 0, oneNotch); // For Undo.
                const auto bar = rig.shelf().getHorizontalScrollBar().getBounds().toFloat();
                const auto start = isOnBar ? bar.getTopLeft().translated(50.0f, bar.getHeight() / 2)
                                           : rig.shelf().getLocalPoint(&rig.card(2), besideName);
                const auto after = [&](float way) { return start.translated(isOnBar ? way : -way, 0); };
                const auto dragTo = [&](float way) {
                    rig.window->dragTo(rig.shelf(), after(way), rig.time += 10);
                    rig.settle();
                };
                rig.window->pressAt(rig.shelf(), start, rig.time += 1000);
                dragTo(50);
                dragTo(100);
                REQUIRE(rig.shelf().position() > 50);
                if (opensSong)
                    rig.openSong(other);
                else
                    rig.app.workspace.undo();
                rig.settle();
                if (!letsGoAtOnce) {
                    test::letTimeGoBy(300);
                    dragTo(120);
                    CHECK(rig.shelf().position() == 0);
                }
                rig.window->releaseAt(rig.shelf(), after(120), rig.time += 10);
                test::letTimeGoBy(1000);
                CHECK(rig.shelf().position() == 0);
            }
}

TEST_CASE("a second finger does not give the shelf back to a hand that has lost it")
{
    constexpr auto pen = juce::MouseInputSource::InputSourceType::pen; // JUCE knows no fingers on a Mac.
    ShelfRig rig;
    const auto start = rig.shelf().getLocalPoint(&rig.card(2), besideName);
    const auto dragTo = [&](float x) { rig.window->dragTo(rig.shelf(), start.translated(x, 0), rig.time += 10); };
    rig.window->clickAt(*rig.panel, {1.0f, 1.0f}, 1, pen); // The first event of a new source can be lost.
    rig.window->pressAt(rig.shelf(), start, rig.time += 1000);
    dragTo(-100);
    REQUIRE(rig.shelf().position() > 50);
    rig.shelf().slideTo(0);
    rig.window->clickAt(rig.shelf(), start.translated(20.0f, 0), rig.time += 10, pen);
    dragTo(-120);
    CHECK(rig.shelf().position() == 0);
    rig.window->releaseAt(rig.shelf(), start.translated(-120.0f, 0), rig.time += 100);
}

TEST_CASE("a swipe up right after a flick sideways changes the slider below the pointer")
{
    ShelfRig rig;
    const auto swipe = [&rig](float x, float y, bool isInertial) {
        constexpr bool isReversed = false, isSmooth = true;
        rig.window->turnWheelAt(rig.cutoff(), rig.cutoff().getLocalBounds().toFloat().getCentre(),
                                {x, y, isReversed, isSmooth, isInertial}, rig.time += 10);
        rig.settle();
    };
    swipe(-oneNotch / 4, 0, false);
    swipe(-oneNotch / 4, 0, true);
    const int position = rig.shelf().position();
    REQUIRE(position > 0);
    const int before = rig.cutoff().amount();
    swipe(0, -oneNotch, false);
    CHECK(rig.cutoff().amount() < before);
    CHECK(rig.shelf().position() == position);
}

TEST_CASE("the last effect that is asked for is in view in the end")
{
    ShelfRig rig;
    rig.clickName(8);
    rig.clickName(1);
    test::letTimeGoBy(300);
    CHECK(rig.shelf().position() == 0);
}

TEST_CASE("the wheel over a slider ends a slide, so the slider stays below the pointer")
{
    ShelfRig rig;
    rig.clickName(8);
    test::letTimeGoBy(50);
    const int onTheWay = rig.shelf().position();
    REQUIRE(onTheWay > 0);
    const int before = rig.cutoff().amount();
    rig.turn(rig.cutoff(), 0, -oneNotch);
    test::letTimeGoBy(300);
    CHECK(rig.cutoff().amount() < before);
    CHECK(rig.shelf().position() == onTheWay);
}

TEST_CASE("a control does not change out of view when the keyboard is on it")
{
    ShelfRig rig;
    const auto focusAndSlideTo = [&rig](int position, juce::Component& control) {
        control.grabKeyboardFocus();
        rig.settle();
        rig.shelf().slideTo(position);
        REQUIRE(rig.shelf().position() == position);
    };
    auto& left = rig.left(); // Near the end that is out of view.
    const int before = left.amount();
    SUBCASE("an arrow key on a slider brings its effect into view")
    {
        focusAndSlideTo(200, left);
        rig.press(juce::KeyPress{juce::KeyPress::leftKey});
        CHECK(left.amount() == before - 1);
        CHECK(rig.shelf().position() == 0);
    }
    SUBCASE("and so does Return on a button")
    {
        focusAndSlideTo(200, test::find(*rig.panel, "FX 1 on"));
        rig.press(juce::KeyPress{juce::KeyPress::returnKey});
        CHECK_FALSE(isSwitchedOn(rig.app.editor.song().effects[0]));
        CHECK(rig.shelf().position() == 0);
    }
    SUBCASE("a key that changes nothing there does not")
    {
        focusAndSlideTo(200, left);
        rig.press(juce::KeyPress{juce::KeyPress::spaceKey});
        CHECK(rig.shelf().position() == 200);
    }
    SUBCASE("nor does an arrow key while only the edge of the effect is out of view")
    {
        focusAndSlideTo(5, left);
        rig.press(juce::KeyPress{juce::KeyPress::leftKey});
        CHECK(left.amount() == before - 1);
        CHECK(rig.shelf().position() == 5);
    }
}

TEST_CASE("a control that takes no focus from a click still comes into view when the keyboard reaches it")
{
    ShelfRig rig;
    auto& on = test::find(*rig.panel, "FX 1 on");
    rig.window->click(on, rig.time);
    rig.settle();
    REQUIRE_FALSE(on.hasKeyboardFocus(false));
    rig.shelf().slideTo(200);
    on.grabKeyboardFocus();
    rig.settle();
    CHECK(rig.shelf().position() == 0);
}
