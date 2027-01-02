// The bands of an EQ in automation notes: what a hand does on its pedal and in its large view, and what both show.

#include "../HiddenWindow.h"
#include "EqRig.h"
#include "FaderMouse.h"
#include "PurpleEdge.h"
#include "WantsDrawing.h"
#include "core/edit/AutomationCommands.h"
#include "mixer/EqSettings.h"
#include "mixer/pedals/BoardEq.h"
#include "synth/engine/SongAutomation.h"

#include <cmath>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

constexpr SlotPosition slot{5, 0}, anotherSlot{5, 4};

/// An automation note is selected, and the large view of the EQ in FX 4 is open.
struct EqWithNote : EqRig {
    explicit EqWithNote(const ControlChanges& changesInNote = {}, bool isArmed = false)
    {
        workspace.showSide(PatternSide::automation);
        putNote(slot, changesInNote);
        workspace.tapSlot(slot);
        workspace.setArmed(isArmed);
        REQUIRE(workspace.isArmed() == isArmed);
        open();
        before = app.editor.song();
    }

    void putNote(SlotPosition where, const ControlChanges& changesInNote)
    {
        REQUIRE(workspace.change(setAutomationNote(workspace.shownPlace(), where, {.changes = changesInNote})));
        deliverChanges();
    }
    ControlChanges changes() const { return workspace.shownAutomation().at(slot).changes; }

    // Where the point of a band stands now. It counts from 1.
    juce::Point<float> point(int band)
    {
        const auto& shown =
            std::get<Eq>(workspace.songOnControls().effects[3]).bands[static_cast<std::size_t>(band - 1)];
        return curve()->placeOf(shown.frequency.value(), shown.gain.value() / 2.0);
    }

    void undo()
    {
        workspace.undo();
        deliverChanges();
    }

    Workspace& workspace = app.workspace;
    Song before;
};

double numberIn(const ControlChanges& changes, const char* name)
{
    REQUIRE(changes.contains(name));
    return std::get<double>(changes.at(name));
}

std::vector<std::string> namesIn(const ControlChanges& changes)
{
    std::vector<std::string> names;
    for (const auto& [name, value] : changes)
        names.push_back(name);
    return names;
}

} // namespace

TEST_CASE("each setting of each band goes into an armed note, and Undo takes it out again")
{
    using Setting = mixer::EffectSetting mixer::EqBandSettings::*;
    const std::vector<std::pair<const char*, Setting>> sliders{{"Freq", &mixer::EqBandSettings::frequency},
                                                               {"Gain", &mixer::EqBandSettings::gain},
                                                               {"Q", &mixer::EqBandSettings::q},
                                                               {"Slope", &mixer::EqBandSettings::slope},
                                                               {"Shift", &mixer::EqBandSettings::shift},
                                                               {"Threshold", &mixer::EqBandSettings::threshold}};
    Eq passes, shelves; // The only types with a Slope, and with a Shift.
    for (auto& band : passes.bands)
        band.type = EqBand::Type::highPass;
    for (auto& band : shelves.bands)
        band.type = EqBand::Type::lowShelf;
    for (int band = 1; band <= Eq::bandCount; ++band)
        for (const auto& [title, member] : sliders) {
            const auto& setting = mixer::eqBandSettings()[static_cast<std::size_t>(band - 1)].*member;
            CAPTURE(setting.id);
            constexpr bool isArmed = true;
            EqWithNote rig{{}, isArmed};
            const Eq eq = juce::String{title} == "Slope" ? passes : juce::String{title} == "Shift" ? shelves : Eq{};
            rig.change(eq);
            auto& box = rig.inHand(band, title);
            const int usual = box.amount();
            CHECK_FALSE(isPurple(box));
            FaderMouse{box}.turnWheel(1);
            rig.deliverChanges();
            Effect moved = eq;
            setting.write(moved, usual + 1);
            const auto& control = *mixer::controlOf(moved, setting.id);
            const auto name = "effect.4.eq." + std::string{setting.id};
            CHECK(rig.changes() == ControlChanges{{name, control.stored(control.valueIn(moved).value())}});
            CHECK(box.amount() == usual + 1);
            CHECK(isPurple(box));
            CHECK(rig.eq() == eq);

            rig.undo();
            CHECK(rig.changes().empty());
            CHECK(box.amount() == usual);
            CHECK_FALSE(isPurple(box));
        }
}

TEST_CASE("a point puts into an armed note only what the hand changes, and one drag is one step to undo")
{
    struct Case {
        const char* what;
        juce::Point<float> way;
        juce::ModifierKeys button;
        std::vector<std::string> names;
    };
    const auto left = juce::ModifierKeys::leftButtonModifier, right = juce::ModifierKeys::rightButtonModifier;
    const std::vector<Case> cases{
        {"sideways", {80, 0}, left, {"effect.4.eq.band.3.frequency"}},
        {"up", {0, -40}, left, {"effect.4.eq.band.3.gain"}},
        {"both", {80, -40}, left, {"effect.4.eq.band.3.frequency", "effect.4.eq.band.3.gain"}},
        {"the right button", {0, -40}, right, {"effect.4.eq.band.3.q"}},
    };
    for (const auto& [what, way, button, names] : cases) {
        CAPTURE(what);
        EqWithNote rig{{}, true};
        Hand hand{*rig.curve(), button};
        hand.press(rig.point(3));
        for (int move = 0; move < 4; ++move) {
            hand.moveBy(way.x / 4, way.y / 4);
            rig.deliverChanges();
        }
        hand.release();
        CHECK(namesIn(rig.changes()) == names);
        CHECK(rig.eq() == Eq{});
        CHECK(rig.box(3, "Freq").isInNote() == rig.changes().contains("effect.4.eq.band.3.frequency"));
        rig.undo();
        CHECK(rig.changes().empty());
        CHECK(rig.eq() == Eq{});
    }
}

namespace {

/// A drag that goes mainly one way, and to the other side in the middle and back again.
struct Wobble {
    const char* what;
    juce::Point<float> way, aside;
    const char* setting; // The only one that the hand means.
    bool isSlip;         // So small that it does not count at all.
};
const std::vector<Wobble> wobbles{
    {"sideways with a slip", {80, 0}, {0, -4}, "frequency", true},
    {"sideways and up between", {80, 0}, {0, -40}, "frequency", false},
    {"up with a slip", {0, -40}, {4, 0}, "gain", true},
    {"up and sideways between", {0, -40}, {60, 0}, "gain", false},
};

} // namespace

TEST_CASE("what a hand brings back to where the drag began is in the note as it was before")
{
    const std::string band{"effect.4.eq.band.3."};
    for (const auto& [what, way, aside, setting, isSlip] : wobbles)
        for (const bool isInNoteBefore : {false, true}) {
            CAPTURE(what);
            CAPTURE(isInNoteBefore);
            const ControlChanges both{{band + "frequency", 1500.0}, {band + "gain", 3.0}};
            const auto inNote = isInNoteBefore ? both : ControlChanges{};
            EqWithNote level{inNote, true}, rig{inNote, true};
            for (auto* each : {&level, &rig}) {
                Hand hand{*each->curve()};
                hand.press(each->point(3));
                hand.moveBy(way.x / 2, way.y / 2);
                each->deliverChanges();
                const auto before = each->changes();
                if (each == &rig) {
                    hand.moveBy(aside.x, aside.y);
                    each->deliverChanges();
                    CHECK((each->changes() == before) == isSlip);
                    hand.moveBy(-aside.x, -aside.y);
                    each->deliverChanges();
                    CHECK(each->changes() == before);
                }
                hand.moveBy(way.x / 2, way.y / 2);
                hand.release();
            }
            auto expected = inNote;
            expected[band + setting] = rig.changes().at(band + setting);
            CHECK(expected != inNote);
            CHECK(rig.changes() == expected);
            CHECK(rig.changes() == level.changes()); // So the drag went on to its end.
            CHECK(rig.eq() == Eq{});
            rig.undo();
            CHECK(rig.app.editor.song() == rig.before);
        }
}

TEST_CASE("the wheel and a double-click on a point change nothing when the EQ has gone a moment before")
{
    for (const bool isArmed : {false, true})
        for (const bool isWheel : {true, false}) {
            CAPTURE(isArmed);
            CAPTURE(isWheel);
            EqWithNote rig{{}, isArmed};
            Eq eq;
            eq.bands[2].gain = EqGain{12};
            rig.change(eq);
            Song without;
            const auto place = rig.point(3);
            const auto takeAway = [&] { // The mixer has not heard of it yet.
                REQUIRE(rig.workspace.change(setEffect(3, NoEffect{})));
                without = rig.app.editor.song();
            };
            Hand hand{*rig.curve()};
            if (isWheel)
                hand.turnWheel(place, 1, takeAway);
            else
                hand.doubleClick(place, takeAway);
            CHECK(rig.app.editor.song() == without);
            CHECK_FALSE(rig.isOpen());
        }
}

TEST_CASE("of what a point changes, a selected note gets what it holds already, and the song gets the rest")
{
    const ControlChanges inNote{{"effect.4.eq.band.3.gain", 4.0}, {"effect.4.eq.band.2.q", 2.0}};
    EqWithNote rig{inNote};
    Hand hand{*rig.curve()};
    hand.press(rig.point(3));
    hand.moveBy(80, -40);
    hand.moveBy(40, -10);
    hand.release();
    CHECK(numberIn(rig.changes(), "effect.4.eq.band.3.gain") > 4);
    CHECK(rig.changes().size() == inNote.size());
    Eq expected;
    expected.bands[2].frequency = rig.eq().bands[2].frequency;
    CHECK(expected.bands[2].frequency > EqFrequency{1000});
    CHECK(rig.eq() == expected); // What the note shows of the other bands does not get into the song either.
    rig.undo();
    CHECK(rig.app.editor.song() == rig.before);
}

TEST_CASE("what a selected note shows of one band does not get into the song with another band that a hand moves")
{
    const ControlChanges inNote{{"effect.4.eq.band.2.frequency", 300.0}, {"effect.4.eq.band.2.gain", -9.0}};
    EqWithNote rig{inNote};
    const auto showsNote = [&] {
        return rig.box(2, "Gain").amount() == -18 && rig.curve()->getDescription().contains("Band 2 Bell 300 Hz");
    };
    CHECK(showsNote());
    SUBCASE("by its point")
    {
        Hand hand{*rig.curve()};
        hand.press(rig.point(4));
        hand.moveBy(40, -40);
        hand.moveBy(20, -10);
        hand.release();
    }
    SUBCASE("by a slider")
    {
        FaderMouse{rig.inHand(4, "Gain")}.turnWheel(2);
    }
    rig.deliverChanges();
    Eq expected;
    expected.bands[3] = rig.eq().bands[3];
    CHECK(expected != Eq{});
    CHECK(rig.eq() == expected);
    CHECK(rig.changes() == inNote);
    CHECK(showsNote());
    rig.undo();
    CHECK(rig.app.editor.song() == rig.before);
}

TEST_CASE("the wheel and a double-click on a point go into the note too")
{
    EqWithNote rig{{{"effect.4.eq.band.3.gain", 4.0}}, true};
    auto& curve = *rig.curve();
    Hand{curve}.turnWheel(rig.point(3), 2);
    CHECK(numberIn(rig.changes(), "effect.4.eq.band.3.q") > 1);
    Hand{curve}.doubleClick(rig.point(3));
    CHECK(numberIn(rig.changes(), "effect.4.eq.band.3.gain") == doctest::Approx(0));
    CHECK(rig.changes().size() == 2);
    CHECK(rig.eq() == Eq{});
}

TEST_CASE("Escape during a drag of a point brings all back, and takes out of the note what the drag has put in")
{
    struct Case {
        ControlChanges inNote;
        bool isArmed;
    };
    for (const auto& [inNote, isArmed] : std::vector<Case>{{{}, false},
                                                           {{}, true},
                                                           {{{"effect.4.eq.band.3.gain", 4.0}}, false},
                                                           {{{"effect.4.eq.band.3.gain", 4.0}}, true}})
        for (const bool hasMoved : {false, true}) {
            CAPTURE(inNote.size());
            CAPTURE(isArmed);
            CAPTURE(hasMoved);
            EqWithNote rig{inNote, isArmed};
            HiddenWindow window{rig.board()};
            Hand hand{*rig.curve()};
            hand.press(rig.point(3));
            if (hasMoved)
                hand.moveBy(80, -40);
            CHECK((rig.app.editor.song() == rig.before) == !hasMoved);
            CHECK(window.getPeer()->handleKeyPress(juce::KeyPress{juce::KeyPress::escapeKey}));
            CHECK(rig.app.editor.song() == rig.before);
            hand.moveBy(20, 20);
            hand.release();
            CHECK(rig.app.editor.song() == rig.before);
            CHECK(rig.isOpen());
        }
}

TEST_CASE("a point has the purple edge while the note changes anything of its band, and says how to take that out")
{
    EqWithNote rig{{{"effect.4.eq.band.2.q", 2.0}, {"effect.4.eq.band.4.frequency", 5000.0}}};
    auto& curve = *rig.curve();
    const auto hasEdge = [&](int band) {
        return isPurpleAt(curve, juce::Rectangle{30, 30}.withCentre(rig.point(band).roundToInt()));
    };
    const auto tooltip = [&](int band) {
        Hand{curve}.hover(rig.point(band));
        return curve.getTooltip();
    };
    for (int band = 1; band <= Eq::bandCount; ++band) {
        CAPTURE(band);
        const bool isInNote = band == 2 || band == 4;
        CHECK(hasEdge(band) == isInNote);
        CHECK(tooltip(band) == "Band " + juce::String(band) +
                                   ". Drag to change Frequency and Gain. The wheel, or a "
                                   "drag with the right button, changes Q." +
                                   (isInNote ? "\nA right click takes it out of the note." : ""));
    }
    CHECK(curve.getDescription().contains("Band 2 Bell 250 Hz 0.0 dB changed by the note, Band 3 Bell 1 kHz"));

    rig.workspace.tapSlot(anotherSlot);
    rig.deliverChanges();
    CHECK_FALSE(hasEdge(2));
    CHECK_FALSE(hasEdge(4));
    CHECK_FALSE(tooltip(2).contains("out of the note"));

    Eq withPass;
    withPass.bands[4].type = EqBand::Type::lowPass;
    rig.change(withPass);
    Hand{curve}.hover(curve.placeOf(10000, -3));
    CHECK(curve.getTooltip() == "Band 5. Drag to change Frequency and Q.");
    Hand{curve}.hover({2, 2});
    CHECK(curve.getTooltip().isEmpty());
}

TEST_CASE("a right click on a purple point takes its whole band out of the note, and one Undo brings that back")
{
    const ControlChanges others{
        {"effect.4.eq.band.2.gain", 3.0}, {"effect.5.eq.band.3.gain", 3.0}, {"track.3.volume", 40.0}};
    auto all = others;
    all["effect.4.eq.band.3.frequency"] = 1500.0;
    all["effect.4.eq.band.3.gain"] = -6.0;
    all["effect.4.eq.band.3.q"] = 3.0;
    all["effect.4.eq.band.3.slope"] = std::string{"36"};
    all["effect.4.eq.band.3.shift"] = -40.0;
    for (const bool isArmed : {false, true}) {
        CAPTURE(isArmed);
        EqWithNote rig{all, isArmed};
        Hand hand{*rig.curve(), juce::ModifierKeys::rightButtonModifier};
        const auto place = rig.point(3);
        hand.press(place);
        CHECK(rig.changes() == all); // It counts at the release, because it can still become a drag.
        hand.moveBy(2, 2);
        hand.release();
        CHECK(rig.changes() == others);
        CHECK(rig.eq() == Eq{});
        rig.deliverChanges();
        CHECK(rig.wordsOf(3, "Freq") == "1 kHz");

        hand.press(place); // Nothing stands there any more.
        hand.release();
        hand.press(rig.point(3)); // This one is not purple any more.
        hand.release();
        CHECK(rig.changes() == others);
        rig.undo();
        CHECK(rig.app.editor.song() == rig.before);
    }
}

TEST_CASE("a drag with the right button on a purple point changes Q in the note, and takes nothing out")
{
    EqWithNote rig{{{"effect.4.eq.band.3.gain", 4.0}, {"effect.4.eq.band.3.q", 1.0}}};
    Hand hand{*rig.curve(), juce::ModifierKeys::rightButtonModifier};
    hand.press(rig.point(3));
    hand.moveBy(0, -40);
    hand.release();
    CHECK(numberIn(rig.changes(), "effect.4.eq.band.3.q") > 1);
    CHECK(numberIn(rig.changes(), "effect.4.eq.band.3.gain") == doctest::Approx(4));
    CHECK(rig.eq() == Eq{});
}

TEST_CASE("the rest of a drag of a point goes nowhere when it was meant for another note")
{
    const std::vector<std::pair<const char*, void (*)(Workspace&)>> endings{
        {"another note with the same value",
         [](Workspace& w) {
             const AutomationNote same{.changes = w.shownAutomation().at(slot).changes};
             REQUIRE(w.change(setAutomationNote(w.shownPlace(), anotherSlot, same)));
             w.tapSlot(anotherSlot);
         }},
        {"the other side", [](Workspace& w) { w.showSide(PatternSide::notes); }},
        {"Undo", [](Workspace& w) { w.undo(); }},
    };
    for (const auto& [what, act] : endings) {
        CAPTURE(what);
        EqWithNote rig{{{"effect.4.eq.band.3.gain", 4.0}}};
        Hand hand{*rig.curve()};
        hand.press(rig.point(3));
        hand.moveBy(0, -20);
        REQUIRE(numberIn(rig.changes(), "effect.4.eq.band.3.gain") > 4);
        act(rig.workspace);
        const Song now = rig.app.editor.song();
        hand.moveBy(0, -20); // Before the mixer has heard of it.
        rig.deliverChanges();
        hand.moveBy(0, 40);
        hand.release();
        rig.deliverChanges();
        CHECK(rig.app.editor.song() == now);
    }
}

TEST_CASE("a point stands still when the note has no room for what the hand changes, and RibBit says so once")
{
    ControlChanges many;
    for (int place = 1; place <= effectPlaceCount; ++place)
        for (const auto& control : effectControls())
            if (place != 4 && many.size() < mostChangesInNote)
                many["effect." + std::to_string(place) + "." + std::string{control.kind} + "." +
                     std::string{control.setting}] = control.stored(control.lowest);
    REQUIRE(many.size() == mostChangesInNote);
    EqWithNote rig{many, true};
    const auto place = rig.point(3);
    Ear ear{rig.workspace};
    Hand hand{*rig.curve()};
    hand.press(place);
    hand.moveBy(80, 0);
    CHECK(ear.message.isNotEmpty());
    CHECK(rig.curve()->getDescription().contains("Band 3 Bell 1 kHz")); // Before the hand moves on.
    ear.message.clear();
    hand.moveBy(20, 0);
    hand.release();
    rig.deliverChanges();
    CHECK(ear.message.isEmpty());
    CHECK(rig.app.editor.song() == rig.before);
    CHECK(rig.curve()->getDescription().contains("Band 3 Bell 1 kHz"));
}

TEST_CASE("the same band of two EQs has a value of its own in the note")
{
    EqWithNote rig{{}, true};
    FaderMouse{rig.inHand(1, "Gain")}.turnWheel(2);
    rig.workspace.setArmed(false);
    rig.deliverChanges();
    rig.add("EQ", 5);
    rig.workspace.setArmed(true);
    rig.deliverChanges();
    auto& other = rig.setting(5, "Band 1 Gain", "EQ");
    CHECK(other.amount() == 0);
    FaderMouse{other}.turnWheel(-3);
    CHECK(rig.changes() == ControlChanges{{"effect.4.eq.band.1.gain", 1.0}, {"effect.5.eq.band.1.gain", -1.5}});
}

TEST_CASE("a right click on a purple slider of a band takes only that one out of the note")
{
    EqWithNote rig{{}, true};
    auto& slider = rig.inHand(2, "Gain");
    FaderMouse{slider}.turnWheel(3);
    rig.deliverChanges();
    CHECK(rig.changes() == ControlChanges{{"effect.4.eq.band.2.gain", 1.5}});
    CHECK(rig.eq() == Eq{});
    CHECK(slider.amount() == 3);
    CHECK(isPurple(slider));
    CHECK_FALSE(isPurple(find(*rig.panel, "Edit FX 4")));

    HiddenWindow window{*rig.panel};
    window.button = juce::ModifierKeys::rightButtonModifier;
    window.click(slider, 1'000'000);
    rig.deliverChanges();
    CHECK(rig.changes().empty());
    CHECK(slider.amount() == 0);
    CHECK_FALSE(isPurple(slider));
}

static ControlValue word(const char* type)
{
    return std::string{type};
}

TEST_CASE("each type of each band goes into an armed note, and Undo takes it out again")
{
    // Each is another one than the one before, and none begins with the type of a new EQ.
    const std::vector<std::pair<const char*, const char*>> types{
        {"Off", "off"},             {"Low pass", "low_pass"},   {"High pass", "high_pass"},  {"Bell", "bell"},
        {"Band pass", "band_pass"}, {"Low shelf", "low_shelf"}, {"High shelf", "high_shelf"}};
    for (int band = 1; band <= Eq::bandCount; ++band) {
        CAPTURE(band);
        EqWithNote rig{{}, true};
        const auto name = "effect.4.eq.band." + std::to_string(band) + ".type";
        const auto usual = rig.wordsOf(band, "Type");
        for (const auto& [shown, type] : types) {
            CAPTURE(shown);
            rig.chooseType(band, shown);
            CHECK(rig.changes() == ControlChanges{{name, word(type)}});
            CHECK(isPurple(rig.box(band, "Type")));
            CHECK((rig.wordsOf(band, "Gain") == "off") == !rig.box(band, "Gain").isEnabled());
            CHECK(rig.eq() == Eq{});
        }
        for (std::size_t steps = 0; steps < types.size() && !rig.changes().empty(); ++steps)
            rig.undo(); // Those that came soon after each other are one step.
        CHECK(rig.changes().empty());
        CHECK(rig.wordsOf(band, "Type") == usual);
        CHECK_FALSE(isPurple(rig.box(band, "Type")));
    }
}

TEST_CASE("each type that goes into an armed note after a while is a step to undo of its own")
{
    EqWithNote rig{{}, true};
    const auto name = "effect.4.eq.band.3.type";
    for (const auto* shown : {"Off", "Band pass", "Low shelf"}) {
        rig.chooseType(3, shown);
        letTimeGoBy(600);
    }
    CHECK(rig.changes() == ControlChanges{{name, word("low_shelf")}});
    rig.undo();
    CHECK(rig.changes() == ControlChanges{{name, word("band_pass")}});
    CHECK(rig.wordsOf(3, "Type") == "Band pass");
    rig.undo();
    CHECK(rig.changes() == ControlChanges{{name, word("off")}});
    CHECK(rig.wordsOf(3, "Type") == "Off");
    rig.undo();
    CHECK(rig.changes().empty());
    CHECK(rig.wordsOf(3, "Type") == "Bell");
}

TEST_CASE("a type that a selected note holds goes into the note, and that of the other band into the song")
{
    EqWithNote rig{{{"effect.4.eq.band.1.type", word("high_pass")}}};
    CHECK(rig.wordsOf(1, "Type") == "High pass");
    CHECK(rig.box(1, "Type").isInNote());
    CHECK_FALSE(rig.box(5, "Type").isInNote());
    rig.chooseType(1, "Bell");
    rig.chooseType(5, "Low pass");
    CHECK(rig.changes() == ControlChanges{{"effect.4.eq.band.1.type", word("bell")}});
    Eq expected;
    expected.bands[4].type = EqBand::Type::lowPass;
    CHECK(rig.eq() == expected);
}

TEST_CASE("a type alone gives the point of its band the purple edge, and a right click there takes it out")
{
    const ControlChanges other{{"effect.4.eq.band.1.type", word("bell")}};
    auto both = other;
    both["effect.4.eq.band.5.type"] = word("bell");
    EqWithNote rig{both};
    const auto hasEdge = [&](int band) {
        return isPurpleAt(*rig.curve(), juce::Rectangle{30, 30}.withCentre(rig.point(band).roundToInt()));
    };
    CHECK(hasEdge(1));
    CHECK(hasEdge(5));
    CHECK_FALSE(hasEdge(3));
    Hand hand{*rig.curve(), juce::ModifierKeys::rightButtonModifier};
    hand.press(rig.point(5));
    hand.release();
    rig.deliverChanges();
    CHECK(rig.changes() == other);
    CHECK_FALSE(hasEdge(5));
    rig.undo();
    CHECK(rig.app.editor.song() == rig.before);
}

TEST_CASE("a right click on Type takes only the type out of the note")
{
    const ControlChanges gain{{"effect.4.eq.band.1.gain", 6.0}};
    auto both = gain;
    both["effect.4.eq.band.1.type"] = word("bell");
    EqWithNote rig{both};
    auto& type = rig.inHand(1, "Type");
    CHECK(type.getTooltip().endsWith("A right click takes it out of the note."));
    HiddenWindow window{*rig.panel};
    window.button = juce::ModifierKeys::rightButtonModifier;
    window.click(type, 1'000'000);
    rig.deliverChanges();
    CHECK(rig.changes() == gain);
    CHECK(rig.eq() == Eq{});
    CHECK(rig.wordsOf(1, "Type") == "Low shelf");
}

static constexpr auto howToTakeOthersOut =
    "The note changes bands that the pedal does not show. A right click takes them out of the note.";
static constexpr auto titleWithOthers = "Edit FX 4, another band changed by the note";

TEST_CASE("Edit is purple while a note changes a band that the pedal does not show, and a right click takes that out")
{
    const ControlChanges others{{"effect.5.eq.band.3.gain", 3.0},
                                {"effect.4.delay.repeats", 60.0},
                                {"track.3.volume", 40.0},
                                {"effect.4.eq.on", std::string{"off"}},
                                {"effect.4.eq.band.1.gain", 6.0}}; // The pedal shows these two.
    auto all = others;
    all["effect.4.eq.band.3.frequency"] = 1500.0;
    all["effect.4.eq.band.5.q"] = 3.0;
    all["effect.4.eq.band.5.type"] = std::string{"bell"};
    for (const bool isArmed : {false, true})
        for (const bool isOpen : {false, true}) {
            CAPTURE(isArmed);
            CAPTURE(isOpen);
            EqWithNote rig{all, isArmed};
            if (!isOpen)
                rig.close();
            auto& button = find<juce::TextButton>(*rig.panel, titleWithOthers);
            CHECK(isPurple(button));
            CHECK(button.getTooltip().endsWith(howToTakeOthersOut));
            CHECK(isPurple(rig.box(1, "Gain")));

            HiddenWindow window{*rig.panel};
            window.button = juce::ModifierKeys::rightButtonModifier;
            window.click(button, 1'000'000);
            rig.deliverChanges();
            CHECK(rig.isOpen() == isOpen);
            CHECK(rig.changes() == others);
            CHECK(rig.eq() == Eq{});
            CHECK_FALSE(isPurple(button));
            CHECK(button.getTitle() == "Edit FX 4");
            CHECK_FALSE(button.getTooltip().contains("out of the note"));
            rig.undo();
            CHECK(rig.app.editor.song() == rig.before);
            CHECK(isPurple(button));

            window.button = juce::ModifierKeys::leftButtonModifier;
            window.click(button, 2'000'000);
            rig.deliverChanges();
            CHECK(rig.isOpen() != isOpen);
            CHECK(rig.app.editor.song() == rig.before);
        }
}

TEST_CASE("the purple edge goes from Edit to the sliders when the pedal shows the band of the note, and back")
{
    EqWithNote rig{{{"effect.4.eq.band.3.frequency", 1500.0}}};
    auto& edit = find<juce::TextButton>(*rig.panel, titleWithOthers);
    auto& frequency = rig.box(3, "Freq");
    REQUIRE(isPurple(edit));
    for (const bool isByPoint : {false, true}) {
        CAPTURE(isByPoint);
        if (isByPoint) {
            Hand hand{*rig.curve()};
            hand.press(rig.point(3));
            hand.release();
            rig.deliverChanges();
        } else {
            rig.choose(3);
        }
        CHECK(rig.isShown(frequency));
        CHECK(isPurple(frequency));
        CHECK(rig.wordsOf(3, "Freq") == "1.5 kHz");
        CHECK_FALSE(isPurple(rig.box(3, "Gain")));
        CHECK_FALSE(isPurple(edit));
        CHECK_FALSE(isPurple(rig.choiceOfBand())); // No note holds it.
        rig.choose(4);
        CHECK_FALSE(isPurple(rig.box(4, "Freq")));
        CHECK(rig.wordsOf(4, "Freq") == "4 kHz");
        CHECK(isPurple(edit));
    }
    CHECK(rig.app.editor.song() == rig.before);
}

TEST_CASE("another band on the pedal leaves an armed note armed, and what comes next goes into the note for that band")
{
    EqWithNote rig{{}, true};
    FaderMouse{rig.choiceOfBand()}.turnWheel(2);
    rig.deliverChanges();
    CHECK(rig.choiceOfBand().amount() == 3);
    CHECK(rig.workspace.isArmed());
    CHECK(rig.app.editor.song() == rig.before);
    FaderMouse{rig.box(3, "Gain")}.turnWheel(4);
    FaderMouse{rig.choiceOfBand()}.turnWheel(1);
    FaderMouse{rig.box(4, "Gain")}.turnWheel(-2);
    rig.deliverChanges();
    CHECK(rig.workspace.isArmed());
    CHECK(rig.changes() == ControlChanges{{"effect.4.eq.band.3.gain", 2.0}, {"effect.4.eq.band.4.gain", -1.0}});
    CHECK(rig.eq() == Eq{});
}

TEST_CASE("an EQ whose Edit is purple can be taken out or replaced, and Undo brings both back")
{
    for (const Effect& next : std::vector<Effect>{NoEffect{}, Compressor{}})
        for (const bool isLargeViewOpen : {false, true}) {
            CAPTURE(next.index());
            CAPTURE(isLargeViewOpen);
            EqWithNote rig{{{"effect.4.eq.band.3.frequency", 1500.0}}};
            auto& button = find<juce::TextButton>(*rig.panel, titleWithOthers);
            if (!isLargeViewOpen)
                rig.close();
            rig.change(next);
            CHECK_FALSE(rig.isOpen());
            const bool hasEdit = button.getParentComponent() != nullptr;
            CHECK(hasEdit == std::holds_alternative<Compressor>(next)); // That one has an Edit, too.
            CHECK_FALSE(button.getTooltip().contains("out of the note"));
            rig.undo();
            CHECK(rig.app.editor.song() == rig.before);
            CHECK(isPurple(button));
            CHECK(button.getTooltip().endsWith(howToTakeOthersOut));
        }
}

namespace {

/// Two automation notes lead band 2 up from 100 Hz to 3 kHz, and band 3 down from +6 to -6 dB, between the steps 3 and
/// 11. The first one also makes band 1 louder.
struct PlayingEq : EqRig {
    PlayingEq()
    {
        put(0, 0, noteWith(60));
        putNote(2, {{"effect.4.eq.band.1.gain", 9.0},
                    {"effect.4.eq.band.2.frequency", 100.0},
                    {"effect.4.eq.band.3.gain", 6.0}});
        putNote(10, {{"effect.4.eq.band.2.frequency", 3000.0}, {"effect.4.eq.band.3.gain", -6.0}}, true);
        open();
        before = app.editor.song();
    }

    void putNote(int step, const ControlChanges& changes, bool glide = false)
    {
        const AutomationNote note{.changes = changes, .glide = glide};
        REQUIRE(app.workspace.change(setAutomationNote(app.workspace.shownPlace(), {0, step}, note)));
        deliverChanges();
    }

    /// Plays on to this place, which counts from 0, with 60 screen refreshes in a second.
    void playTo(double step)
    {
        constexpr int framesPerRefresh = 800;
        if (!app.workspace.isPlaying())
            app.workspace.togglePlay();
        while (played < step * framesPerStep) {
            const int frames = std::min(framesPerRefresh, static_cast<int>(step * framesPerStep) - played);
            run(frames);
            played += frames;
        }
        deliverChanges();
    }

    juce::Point<float> point(int band)
    {
        const auto& heard = app.workspace.songOnControls();
        const auto& shown = std::get<Eq>(heard.effects[3]).bands[static_cast<std::size_t>(band - 1)];
        return curve()->placeOf(shown.frequency.value(), shown.gain.value() / 2.0);
    }

    Song before;
    int played = 0;
};

} // namespace

TEST_CASE("while a song plays, the curve and the sliders of the bands move with it, and the song stays as it is")
{
    PlayingEq rig;
    rig.playTo(1.5);
    const auto usual = rig.curve()->getDescription();
    CHECK(rig.box(1, "Gain").amount() == 0);
    rig.playTo(2.5);
    CHECK(rig.box(1, "Gain").amount() == 18);
    int frequency = rig.box(2, "Freq").amount(), gain = rig.box(3, "Gain").amount();
    auto words = rig.curve()->getDescription();
    CHECK(words != usual);
    for (const double step : {4.5, 6.5, 8.5}) {
        CAPTURE(step);
        rig.playTo(step);
        CHECK(rig.box(2, "Freq").amount() > frequency);
        CHECK(rig.box(3, "Gain").amount() < gain);
        CHECK(rig.curve()->getDescription() != words);
        frequency = rig.box(2, "Freq").amount();
        gain = rig.box(3, "Gain").amount();
        words = rig.curve()->getDescription();
    }
    CHECK_FALSE(rig.box(2, "Freq").isInNote()); // The purple edge belongs to a note that is selected.
    rig.app.workspace.togglePlay();
    rig.run(480);
    rig.deliverChanges();
    CHECK(rig.curve()->getDescription() == usual);
    CHECK(rig.app.editor.song() == rig.before);
}

TEST_CASE("while a song plays, the sliders and the screen of the pedal move with it")
{
    PlayingEq rig;
    rig.close();
    auto& card = find<mixer::EffectCard>(*rig.panel, "FX 4");
    juce::Rectangle<int> drawn;
    card.setCachedComponentImage(new WantsDrawing{drawn}); // The card owns it.
    auto& falling = rig.inHand(3, "Gain");
    auto& louder = rig.box(1, "Gain");
    rig.playTo(2.5);
    CHECK(louder.amount() == 18);
    int gain = falling.amount();
    for (const double step : {4.5, 6.5, 8.5}) {
        CAPTURE(step);
        drawn = {};
        rig.playTo(step);
        CHECK(falling.amount() < gain);
        CHECK(drawn.contains(mixer::boardEq()->screen));
        gain = falling.amount();
    }
    rig.app.workspace.togglePlay();
    rig.run(480);
    rig.deliverChanges();
    CHECK(louder.amount() == 0);
    CHECK(falling.amount() == 0);
    CHECK(rig.app.editor.song() == rig.before);
    card.setCachedComponentImage(nullptr);
}

TEST_CASE("a point that is held stays with the hand while automation moves its neighbour, and only its move is kept")
{
    PlayingEq rig;
    rig.playTo(4.5);
    const int gain = rig.box(3, "Gain").amount(), neighbour = rig.box(2, "Freq").amount();
    REQUIRE(gain != 0);
    Hand hand{*rig.curve()};
    hand.press(rig.point(3));
    rig.playTo(6.5);
    CHECK(rig.box(3, "Gain").amount() == gain);
    CHECK(rig.box(2, "Freq").amount() > neighbour);
    CHECK(rig.app.editor.song() == rig.before);

    hand.moveBy(80, 0);
    rig.playTo(7.5);
    hand.moveBy(20, 0);
    Eq expected;
    expected.bands[2].frequency = rig.eq().bands[2].frequency;
    CHECK(expected.bands[2].frequency > EqFrequency{1000});
    CHECK(rig.eq() == expected);
    CHECK(rig.box(3, "Gain").amount() == gain);
    hand.release();
    rig.playTo(8.5);
    CHECK(rig.box(3, "Gain").amount() < gain);
    CHECK(rig.eq() == expected);
    rig.app.workspace.undo();
    CHECK(rig.app.editor.song() == rig.before);
}

TEST_CASE("while a song plays, what a hand brings back to where the drag began does not get into the song")
{
    const auto gain = *ControlName::from("effect.4.eq.band.3.gain");
    for (const auto& [isSlip, isOnPedal] : {std::pair{true, false}, {false, false}, {true, true}, {false, true}}) {
        CAPTURE(isSlip);
        CAPTURE(isOnPedal); // Its small screen, or the large view.
        PlayingEq rig;
        rig.playTo(4.5);
        const int heard = rig.box(3, "Gain").amount();
        REQUIRE(heard != 0);
        Hand hand{isOnPedal ? rig.pointsOnPedal() : *rig.curve()};
        hand.press(isOnPedal ? rig.placeOnPedal(3) : rig.point(3));
        hand.moveBy(40, 0);
        const float aside = isSlip ? 4.0f : 40.0f;
        hand.moveBy(0, aside);
        rig.playTo(5);
        CHECK((rig.eq().bands[2].gain == EqGain{0}) == isSlip);
        hand.moveBy(0, -aside);
        rig.playTo(5.5);
        CHECK(rig.eq().bands[2].gain == EqGain{0});
        // The pedal goes with the hand on it. Else it shows what the song has now.
        CHECK(rig.box(3, "Gain").amount() == (isSlip || isOnPedal ? heard : 0));
        CHECK(rig.app.workspace.isChangedInPlay(gain) == isSlip);

        const auto before = rig.eq().bands[2].frequency;
        hand.moveBy(40, 0);
        hand.release();
        CHECK(rig.box(3, "Gain").amount() == (isSlip ? heard : 0)); // What the song has now.
        Eq expected;
        expected.bands[2].frequency = rig.eq().bands[2].frequency;
        CHECK(expected.bands[2].frequency > before); // So the drag went on to its end.
        CHECK(rig.eq() == expected);
        rig.app.workspace.undo();
        CHECK(rig.app.editor.song() == rig.before);
    }
}

TEST_CASE(
    "a change from elsewhere ends the drag of a point that is back at its start, and all of its band shows the song")
{
    PlayingEq rig;
    rig.playTo(4.5);
    REQUIRE(rig.box(3, "Gain").amount() != 0);
    Hand hand{*rig.curve()};
    hand.press(rig.point(3));
    hand.moveBy(0, -40);
    hand.moveBy(0, 40);
    const auto isGainOfSong = [&] {
        const auto words = rig.curve()->getDescription().fromFirstOccurrenceOf("Band 3 ", false, false);
        return words.upToFirstOccurrenceOf(", Band 4", false, false).endsWith(mixer::gainText(EqGain{0}));
    };
    REQUIRE_FALSE(isGainOfSong()); // The point is where the hand has it.
    Eq other = rig.eq();
    other.bands[2].q = EqQ{30};
    rig.change(other);
    CHECK(rig.box(3, "Gain").amount() == 0);
    CHECK(rig.wordsOf(3, "Q") == "3.0");
    CHECK(isGainOfSong());
    hand.moveBy(0, -60);
    hand.release();
    CHECK(rig.eq() == other);
}

TEST_CASE("Escape while a song plays brings back what the song has, and nothing before the first movement")
{
    for (const bool hasMoved : {false, true}) {
        CAPTURE(hasMoved);
        PlayingEq rig;
        HiddenWindow window{rig.board()};
        rig.playTo(4.5);
        const auto gain = *ControlName::from("effect.4.eq.band.3.gain");
        Hand hand{*rig.curve()};
        hand.press(rig.point(3));
        if (hasMoved)
            hand.moveBy(0, -30);
        CHECK((rig.eq() == Eq{}) == !hasMoved);
        CHECK(window.getPeer()->handleKeyPress(juce::KeyPress{juce::KeyPress::escapeKey}));
        hand.release();
        CHECK(rig.app.editor.song() == rig.before);
        CHECK(rig.app.workspace.isChangedInPlay(gain) == !hasMoved);
    }
}

TEST_CASE("the wheel keeps the point of a band that automation moves until it has rested")
{
    PlayingEq rig;
    rig.playTo(4.5);
    const auto place = rig.point(2);
    const int frequency = rig.box(2, "Freq").amount();
    Hand hand{*rig.curve()};
    hand.turnWheel(place, 1);
    rig.playTo(5.5);
    CHECK(rig.box(2, "Freq").amount() == frequency);
    hand.turnWheel(place, 1);
    rig.deliverChanges();
    Eq expected;
    expected.bands[1].q = mixer::narrower(expected.bands[1].q, 2);
    CHECK(rig.eq() == expected);
    letTimeGoBy(600);
    rig.playTo(6.5);
    CHECK(rig.box(2, "Freq").amount() > frequency);
    rig.app.workspace.undo();
    CHECK(rig.app.editor.song() == rig.before);
}

TEST_CASE("while a song plays, another band on the pedal shows at once what is heard of it, and notes choose none")
{
    PlayingEq rig;
    rig.playTo(6.5);
    CHECK(rig.choiceOfBand().amount() == 1); // The notes change the bands 2 and 3 all the time.
    const auto heard = std::get<Eq>(rig.app.workspace.songOnControls().effects[3]);
    REQUIRE(heard.bands[1].frequency > EqFrequency{250});
    CHECK(rig.wordsOf(2, "Freq") == mixer::hertzText(heard.bands[1].frequency.value()));
    CHECK(rig.isShown(rig.inHand(2, "Freq")));
    CHECK(rig.wordsOf(2, "Freq") == mixer::hertzText(heard.bands[1].frequency.value()));
    CHECK(rig.app.editor.song() == rig.before);
    rig.playTo(8.5);
    CHECK(rig.choiceOfBand().amount() == 2);
    CHECK(rig.wordsOf(2, "Freq") != mixer::hertzText(heard.bands[1].frequency.value()));
}

TEST_CASE("another type changes only the type while automation moves the band")
{
    PlayingEq rig;
    rig.playTo(4.5);
    REQUIRE(rig.box(1, "Gain").amount() == 18);
    rig.chooseType(1, "High pass");
    Eq expected;
    expected.bands[0].type = EqBand::Type::highPass;
    CHECK(rig.eq() == expected);
}

TEST_CASE("a note that switches the type of a band leaves the band alone while a hand holds its point")
{
    PlayingEq rig;
    rig.putNote(5, {{"effect.4.eq.band.5.type", word("bell")}});
    rig.playTo(4.5);
    Hand hand{*rig.curve()};
    hand.press(rig.point(5));
    hand.moveBy(-40, 0);
    const auto halfway = rig.eq().bands[4].frequency;
    rig.playTo(5.5);
    CHECK(rig.wordsOf(5, "Type") == "High shelf");
    hand.moveBy(-40, 0);
    hand.release();
    CHECK(rig.eq().bands[4].frequency < halfway);
    CHECK(rig.eq().bands[4].type == EqBand::Type::highShelf);
}

TEST_CASE("while a song plays, Type goes with it, and a hand changes only the type of the song")
{
    PlayingEq rig;
    rig.putNote(4, {{"effect.4.eq.band.1.type", word("high_pass")}});
    rig.before = rig.app.editor.song();
    rig.playTo(3.5);
    CHECK(rig.wordsOf(1, "Type") == "Low shelf");
    CHECK(rig.box(1, "Gain").isEnabled());
    rig.playTo(4.5);
    CHECK(rig.wordsOf(1, "Type") == "High pass");
    CHECK_FALSE(rig.box(1, "Gain").isEnabled());
    CHECK(rig.app.editor.song() == rig.before);

    rig.chooseType(1, "Bell");
    Eq expected;
    expected.bands[0].type = EqBand::Type::bell;
    CHECK(rig.eq() == expected);
}

TEST_CASE("Stereo, Middle and Sides go into an armed note, and Solo never does")
{
    EqWithNote rig{{}, true};
    rig.choose(2);
    auto& middle = test::find<juce::Button>(*rig.panel, "FX 4 EQ Band 2 Middle");
    auto& solo = test::find<juce::Button>(*rig.panel, "FX 4 Solo");

    rig.press("FX 4 Solo");
    CHECK(solo.getToggleState());
    CHECK(rig.changes().empty());
    CHECK(rig.eq() == Eq{});

    rig.press("FX 4 EQ Band 2 Middle");
    CHECK(rig.changes() == ControlChanges{{"effect.4.eq.band.2.part", word("middle")}});
    CHECK(middle.getToggleState());
    CHECK(isPurple(middle));
    CHECK(rig.eq() == Eq{});

    // Edit gets the purple edge when another band's part is in the note.
    rig.choose(3);
    CHECK(isPurple(test::find<juce::TextButton>(*rig.panel, titleWithOthers)));

    rig.undo();
    CHECK(rig.changes().empty());
    CHECK_FALSE(isPurple(middle));
}

TEST_CASE("Follow records a continuous EQ drag across steps")
{
    EqRig rig;
    auto& w = rig.app.workspace;
    rig.open();
    const auto& settings = mixer::eqBandSettings()[2];
    const auto* setting = &settings.frequency;
    const char* title = "Freq";
    bool point = false, pedal = false;
    SUBCASE("Frequency slider") {}
    SUBCASE("Gain slider") {
        setting = &settings.gain;
        title = "Gain";
    }
    SUBCASE("Q slider") {
        setting = &settings.q;
        title = "Q";
    }
    SUBCASE("large point") { point = true; }
    SUBCASE("pedal point") { point = pedal = true; }

    auto& box = rig.inHand(3, title);
    const auto name = "effect.4.eq." + std::string{setting->id};
    const auto index = automated::numberOf(*ControlName::from(name)).value();
    const Song before = rig.app.editor.song();
    w.showSide(PatternSide::automation);
    w.setRecordOn(true);
    w.setArmed(true);
    w.togglePlay();
    rig.run(1000);
    deliverMessages();

    const auto centre = box.getLocalBounds().toFloat().getCentre();
    FaderMouse slider{box};
    Hand mouse{pedal ? rig.pointsOnPedal() : *rig.curve()};
    const auto band = rig.eq().bands[2];
    if (point)
        mouse.press(pedal ? rig.placeOnPedal(3) : rig.curve()->placeOf(band.frequency.value(), 0));
    else
        slider.pressAt(centre);
    const int track = w.cursor().track;
    int last = box.amount();
    float distance = 0;
    for (int step : {0, 1, 3}) {
        CAPTURE(step);
        REQUIRE(w.playhead().step == step);
        distance += 7;
        if (point)
            mouse.moveBy(pedal ? 10.f : 40.f, 0);
        else
            slider.moveTo(centre.translated(0, -distance));
        deliverMessages();
        const SlotPosition at{track, step};
        REQUIRE(w.shownAutomation().contains(at));
        const auto changes = w.shownAutomation().at(at).changes;
        REQUIRE(changes.size() == 1);
        const double value = numberIn(changes, name.c_str());
        Effect expected = rig.eq();
        const auto& control = *mixer::controlOf(expected, setting->id);
        control.write(expected, control.from(value).value());
        const int amount = setting->read(expected);
        CHECK(amount > last);
        last = amount;
        const auto text = setting->exactText ? setting->exactText(expected) : setting->text(amount);
        rig.runSteps(step == 1 ? 2 : 1);
        deliverMessages();
        CHECK(box.amount() == amount);
        CHECK(rig.wordsOf(3, title) == text);
        if (setting != &settings.q)
            CHECK(rig.curve()->getDescription().contains(text));
    }
    if (point)
        mouse.release();
    else
        slider.release();
    rig.runSteps(1);
    deliverMessages();
    CHECK(w.shownAutomation().size() == 3);
    CHECK(box.amount() == setting->read(w.songOnControls().effects[3]));
    w.togglePlay();

    w.togglePlay();
    rig.run(1);
    for (int step = 0; step <= 3; ++step) {
        if (step != 2) {
            const auto heard = rig.app.engine.heardValues().at(index);
            REQUIRE(heard.has_value());
            CHECK(automated::toStore(index, *heard) == w.shownAutomation().at({track, step}).changes.at(name));
        }
        rig.runSteps(1);
    }
    w.togglePlay();
    w.undo();
    CHECK(rig.app.editor.song() == before);
}
