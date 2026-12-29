// The four places for effects of Master: in its strip on the mixer, and on the shelf behind FX 8.

#include "../HiddenWindow.h"
#include "EqRig.h"
#include "FaderMouse.h"
#include "MixerRig.h"
#include "core/edit/AutomationCommands.h"
#include "core/model/Racks.h"
#include "mixer/FilterCurve.h"
#include "mixer/pedals/HotRodDrive.h"

using namespace iconsequence;
using mixer::EffectCard;
using mixer::EffectShelf;
using test::FaderMouse;

namespace {
// Both parts of the mixer in one window, as in the app. All places count from 1, as on screen.
struct MasterRig : test::MixerRig {
    MasterRig()
    {
        constexpr int spaceBetween = 7;
        content.setSize(board().getWidth(), board().getHeight() + spaceBetween + panel->getHeight());
        content.addAndMakeVisible(board());
        content.addAndMakeVisible(*panel);
        panel->setTopLeftPosition(0, board().getHeight() + spaceBetween);
        window = std::make_unique<test::HiddenWindow>(content);
        settle();
    }

    void settle()
    {
        test::deliverMessages();
        deliverChanges();
    }
    void change(const Command& command)
    {
        REQUIRE(app.workspace.change(command));
        settle();
    }
    void put(int place, const Effect& effect) { change(setMasterEffect(place - 1, effect)); }
    void fillRack()
    {
        for (int place = 0; place < effectPlaceCount; ++place)
            change(setEffect(place, TrackFilter{}));
    }
    void press(const juce::String& name)
    {
        test::find(content, name).onClick();
        settle();
    }
    void choose(const juce::String& kind, int place)
    {
        test::ListsInside lists{content};
        test::find(board(), "Add an effect to Master " + juce::String(place)).onClick(); // The shelf has a hidden one.
        lists.choose(kind);
        settle();
    }

    static constexpr SlotPosition slotOfNote{0, 8};
    void putArmedNote()
    {
        app.workspace.showSide(PatternSide::automation);
        app.workspace.putAutomationNote(slotOfNote);
        app.workspace.setArmed(true);
        settle();
        REQUIRE(app.workspace.isArmed());
    }
    ControlChanges changes() const { return app.workspace.shownAutomation().at(slotOfNote).changes; }

    const Song& song() const { return app.editor.song(); }
    const Effect& effect(int place) const { return song().masterEffects[static_cast<size_t>(place - 1)]; }
    EffectCard& card(const juce::String& name) { return test::find<EffectCard>(*panel, name); }
    EffectShelf& shelf() { return *card("FX 1").findParentComponentOfClass<EffectShelf>(); }
    juce::Range<int> onShelf(const juce::String& name) { return card(name).getBounds().getHorizontalRange(); }
    bool isWhole(const juce::String& name)
    {
        return shelf().getViewArea().getHorizontalRange().contains(onShelf(name));
    }
    // What the shelf has besides the pedals, which is the line with the word Master.
    juce::Component* sign()
    {
        for (auto* child : shelf().getViewedComponent()->getChildren())
            if (child->isVisible() && dynamic_cast<EffectCard*>(child) == nullptr)
                return child;
        return nullptr;
    }
    mixer::SliderBox& setting(int place, const juce::String& name)
    {
        return test::find<mixer::SliderBox>(*panel, "Master " + juce::String(place) + " " + name);
    }

    juce::Component content;
    std::unique_ptr<test::HiddenWindow> window;
};

juce::Component& placeInStrip(MasterRig& rig, const juce::String& title)
{
    return test::find<juce::Button>(rig.board(), title);
}
} // namespace

TEST_CASE("an effect chosen above Master is an effect of the song, and Undo takes it out again")
{
    MasterRig rig;
    const Song before = rig.song();
    rig.choose("EQ", 1);
    CHECK(rig.effect(1) == Effect{Eq{}});
    Song expected = before;
    expected.masterEffects[0] = Eq{};
    CHECK(rig.song() == expected);
    CHECK(rig.card("Master 1").isVisible());
    CHECK(placeInStrip(rig, "Show Master 1 EQ").isVisible());

    rig.app.workspace.undo();
    rig.settle();
    CHECK(rig.song() == before);
    CHECK_FALSE(rig.card("Master 1").isVisible());
    CHECK(placeInStrip(rig, "Add an effect to Master 1").isVisible());
}

TEST_CASE("the list of effects does not take the place of what Undo has brought back in the meantime")
{
    MasterRig rig;
    test::ListsInside lists{rig.content};
    test::find(rig.board(), "Add an effect to Master 3").onClick();
    REQUIRE(rig.app.workspace.change(setMasterEffect(2, Reverb{}))); // The mixer has not heard of it yet.
    lists.choose("Delay");
    rig.settle();
    CHECK(rig.effect(3) == Effect{Reverb{}});
}

TEST_CASE("a list of effects that was open when another song came puts nothing into that song")
{
    MasterRig rig;
    const Song untouched = songWithFourPatterns();
    test::ListsInside lists{rig.content};
    for (const bool isOfMaster : {true, false}) {
        CAPTURE(isOfMaster);
        const auto& plus = isOfMaster ? test::find(rig.board(), "Add an effect to Master 3")
                                      : test::find(*rig.panel, "Add an effect to FX 2");
        const auto openList = [&] {
            plus.onClick();
            REQUIRE(lists.has("Delay"));
            REQUIRE(rig.app.workspace.openSong(songWithFourPatterns()).ok());
        };
        openList(); // The mixer hears of the other song only when an effect is chosen.
        lists.choose("Delay");
        rig.settle();
        test::letTimeGoBy(300);
        CHECK(rig.song() == untouched);

        openList();
        rig.settle(); // Without a wait, or JUCE closes the list by itself, because the tests run in the background.
        rig.settle();
        CHECK_FALSE(lists.has("Delay"));
        CHECK(rig.song() == untouched);

        plus.onClick(); // The next one works as ever.
        lists.choose("Delay");
        rig.settle();
        CHECK(rig.song() != untouched);
    }
}

TEST_CASE("the keyboard goes to the first control of an effect that it has put on Master")
{
    MasterRig rig;
    struct Choice {
        juce::String kind, firstControl;
    };
    int number = 0;
    for (const auto& [kind, firstControl] :
         {Choice{"Reverb", "Length"}, {"Compressor", "Threshold"}, {"EQ", "Band 1"}, {"Tube drive", "Drive"}}) {
        CAPTURE(kind);
        const juce::String place = "Master " + juce::String(++number);
        auto& plus = placeInStrip(rig, "Add an effect to " + place);
        plus.grabKeyboardFocus();
        REQUIRE(plus.hasKeyboardFocus(false));
        rig.choose(kind, number);
        test::letTimeGoBy(1000);
        const auto* focused = juce::Component::getCurrentlyFocusedComponent();
        REQUIRE(focused != nullptr);
        CHECK(focused->getTitle() == place + " " + kind + " " + firstControl);
        CHECK(rig.isWhole(place));
    }
}

TEST_CASE("the keyboard stays where it is after a choice for Master with the mouse, or one that is refused")
{
    MasterRig rig;
    auto& plus = placeInStrip(rig, "Add an effect to Master 1");
    plus.grabKeyboardFocus();
    rig.choose("Delay", 2); // A press with the mouse does not bring the keyboard to a place of Master.
    CHECK(rig.effect(2) == Effect{Delay{}});
    CHECK(plus.hasKeyboardFocus(false));

    rig.putArmedNote();
    plus.grabKeyboardFocus();
    rig.choose("Delay", 1);
    CHECK(rig.effect(1) == Effect{NoEffect{}});
    CHECK(plus.hasKeyboardFocus(false));
}

TEST_CASE("the name of each place and of its effect has room on the pedal or box, and stands beside its controls")
{
    MasterRig rig;
    const auto check = [&](const juce::String& place) {
        CAPTURE(place);
        auto& card = rig.card(place);
        const auto title = card.titleNow();
        if (title.place.isEmpty()) // Dolphins do not say where they swim.
            return;
        const auto widthOf = juce::GlyphArrangement::getStringWidthInt;
        CHECK(widthOf(look::font::heading(), place) <= title.place.getWidth());
        const int width = widthOf(look::font::label(), title.nameOfKind);
        CHECK(width > 0);
        CHECK(width <= title.kind.getWidth());
        const auto words = title.place.getUnion(title.kind.withWidth(width));
        CHECK(card.getLocalBounds().contains(words));
        const auto letters = words.reduced(0, 2); // They do not fill the height of their line.
        const auto& remove = test::find(card, "Remove " + place);
        CHECK_FALSE(card.getLocalArea(&remove, remove.getLocalBounds()).intersects(letters));
        for (const auto& each : card.rackButtons())
            if (each.button.isShowing())
                CHECK_FALSE(card.getLocalArea(&each.button, each.button.getLocalBounds()).intersects(letters));
        for (const auto& each : card.boxes())
            if (each.box.isShowing())
                CHECK_FALSE(card.getLocalArea(&each.box, each.box.getLocalBounds()).intersects(letters));
    };
    for (const auto& kind : mixer::effectKinds()) {
        const juce::String name{kind.name};
        CAPTURE(name);
        rig.put(4, kind.usual); // It has the widest number.
        check("Master 4");
        if (!canStandIn(kind.usual, Rack::tracks))
            continue;
        rig.change(setEffect(3, kind.usual));
        check("FX 4");
    }
}

TEST_CASE("only the places of Master in use stand on the shelf, in their order behind FX 8 and the word Master")
{
    MasterRig rig;
    const auto width = [&] { return rig.shelf().getViewedComponent()->getWidth(); };
    const int without = width();
    CHECK(rig.sign() == nullptr);
    CHECK(without == rig.shelf().getWidth());

    rig.put(4, Reverb{});
    rig.put(2, Compressor{});
    for (const auto* empty : {"Master 1", "Master 3"})
        CHECK_FALSE(rig.card(empty).isVisible());
    REQUIRE(rig.sign() != nullptr);
    const auto sign = rig.sign()->getBounds().getHorizontalRange();
    CHECK(rig.onShelf("FX 8").getEnd() <= sign.getStart());
    CHECK(sign.getEnd() <= rig.onShelf("Master 2").getStart());
    CHECK(rig.onShelf("Master 2").getEnd() < rig.onShelf("Master 4").getStart());
    CHECK(rig.onShelf("Master 4").getEnd() == width());

    rig.put(2, NoEffect{});
    rig.put(4, NoEffect{});
    CHECK(rig.sign() == nullptr);
    CHECK(width() == without);
}

TEST_CASE("a place of Master in use leads to its pedal on the shelf")
{
    MasterRig rig;
    rig.fillRack();
    rig.put(1, Delay{});
    rig.put(3, Compressor{});
    rig.shelf().slideTo(0);
    REQUIRE_FALSE(rig.isWhole("Master 3"));
    const Song before = rig.song();
    rig.press("Show Master 3 Compressor");
    test::letTimeGoBy(1000);
    CHECK(rig.isWhole("Master 3"));
    CHECK(rig.song() == before);
}

TEST_CASE("a place of Master says what stands there, and whether that is off")
{
    MasterRig rig;
    rig.put(1, TrackFilter{});
    CHECK(placeInStrip(rig, "Show Master 1 Filter").isVisible());
    rig.change(switchMasterEffect(0, false));
    auto& place = dynamic_cast<juce::Button&>(placeInStrip(rig, "Show Master 1 Filter, off"));
    CHECK(place.getTooltip().endsWith("which is off."));
    rig.put(1, Pumper{});
    CHECK(place.getTitle() == "Show Master 1 Pumper");
    CHECK(rig.card("Master 1").getTooltip() == "Master 1 Pumper. The whole song goes through this effect");
    rig.put(1, NoEffect{});
    CHECK(place.getTitle() == "Add an effect to Master 1");
}

TEST_CASE("the name of each kind of effect has room in a place of Master, also with the word off below it")
{
    MasterRig rig;
    const auto room = placeInStrip(rig, "Add an effect to Master 1").getLocalBounds().reduced(3);
    const auto font = look::font::label();
    for (const auto& kind : mixer::effectKinds()) {
        const juce::String name = kind.shortName != nullptr ? kind.shortName : kind.name;
        CAPTURE(name);
        CHECK(juce::GlyphArrangement::getStringWidth(font, name) <= static_cast<float>(room.getWidth()));
    }
    CHECK(2 * font.getHeight() <= static_cast<float>(room.getHeight()));
}

TEST_CASE("a Maximizer is in the list of Master, and not in that of FX 1 to 8, where it would come too late")
{
    MasterRig rig;
    {
        test::ListsInside lists{rig.content};
        test::find(rig.content, "Add an effect to FX 5").onClick();
        CHECK(lists.has("Compressor"));
        CHECK_FALSE(lists.has("Maximizer"));
        lists.choose("Pumper");
        rig.settle();
        CHECK(rig.song().effects[4] == Effect{Pumper{}});
    }
    rig.choose("Maximizer", 2);
    CHECK(rig.effect(2) == Effect{Maximizer{}});
    CHECK(placeInStrip(rig, "Show Master 2 Maximizer").isVisible());

    const auto text = [&](const juce::String& name) {
        auto& box = rig.setting(2, "Maximizer " + name);
        CHECK((box.isVisible() && box.getParentComponent()->isVisible()));
        return box.getTextFromValue(box.getValue());
    };
    const auto minus = juce::String::charToString(0x2212);
    CHECK(text("Loudness") == "+6.0 dB");
    CHECK(text("Ceiling") == minus + "1.0 dB");
    CHECK(text("Release") == "150 ms");
    rig.setting(2, "Maximizer Loudness").setValue(19, juce::sendNotificationSync);
    rig.setting(2, "Maximizer Ceiling").setValue(-6, juce::sendNotificationSync);
    rig.setting(2, "Maximizer Release").setValue(0, juce::sendNotificationSync);
    rig.settle();
    CHECK(rig.effect(2) == Effect{Maximizer{MaximizerLoudness{19}, MaximizerCeiling{-6}, MaximizerRelease{10}}});
    CHECK(text("Loudness") == "+9.5 dB");
    CHECK(text("Release") == "10 ms");
}

TEST_CASE("a Tube drive can stand on Master, and its whole name has room beside that of the place")
{
    MasterRig rig;
    rig.choose("Tube drive", 4);
    rig.setting(4, "Tube drive Drive").setValue(75, juce::sendNotificationSync);
    rig.settle();
    CHECK(rig.effect(4) == Effect{TubeDrive{.drive = TubeDriveAmount{75}}});
    CHECK(placeInStrip(rig, "Show Master 4 Tube drive").isVisible());

    const auto design = mixer::hotRodDrive();
    const auto widthOf = juce::GlyphArrangement::getStringWidth;
    const auto name = widthOf(look::font::heading(), "Master 4"), kind = widthOf(look::font::label(), "Tube drive");
    constexpr float between = 6;
    CHECK(name + between + kind <= static_cast<float>(design->place.getWidth() + design->kind.getWidth()));
}

TEST_CASE("a Gate can stand on Master, and no text of it speaks only of a track")
{
    MasterRig rig;
    rig.choose("Gate", 3);
    rig.setting(3, "Gate Threshold").setValue(-30, juce::sendNotificationSync);
    rig.settle();
    CHECK(rig.effect(3) == Effect{Gate{.threshold = GateThreshold{-30}}});
    CHECK(placeInStrip(rig, "Show Master 3 Gate").isVisible());
    for (const char* name : {"Threshold", "Attack", "Hold", "Release"}) {
        const auto tip = rig.setting(3, juce::String{"Gate "} + name).getTooltip();
        CAPTURE(tip);
        CHECK(tip.isNotEmpty());
        for (const auto& sentence : juce::StringArray::fromTokens(tip, ".", ""))
            if (sentence.contains("track") && !sentence.contains("If you turn a track down"))
                CHECK(sentence.contains("a track or the song"));
    }
}

TEST_CASE("the settings, On and Remove of a pedal of Master change that place and nothing else")
{
    MasterRig rig;
    rig.change(setEffect(1, Delay{}));
    rig.put(1, Delay{});
    rig.put(2, Delay{});
    Song expected = rig.song();

    rig.setting(2, "Delay Repeats").setValue(70, juce::sendNotificationSync);
    rig.settle();
    expected.masterEffects[1] = Delay{.repeats = Repeats{70}};
    CHECK(rig.song() == expected);

    rig.press("Master 2 on");
    expected.masterEffects[1] = Delay{.repeats = Repeats{70}, .isOn = false};
    CHECK(rig.song() == expected);

    rig.press("Remove Master 2");
    expected.masterEffects[1] = NoEffect{};
    CHECK(rig.song() == expected);
}

TEST_CASE("one drag of a setting of Master is one step to undo")
{
    MasterRig rig;
    rig.put(1, TrackFilter{});
    const Song before = rig.song();
    FaderMouse{rig.setting(1, "Filter Cutoff")}.dragBy({-40, 0});
    rig.settle();
    REQUIRE(rig.song() != before);
    rig.app.workspace.undo();
    CHECK(rig.song() == before);
}

TEST_CASE("the pedals of Master do not speak of what tracks send there")
{
    MasterRig rig;
    rig.put(1, TrackFilter{});
    rig.change(setEffect(0, TrackFilter{}));
    CHECK(rig.card("FX 1").getTooltip() == "Tracks go through this effect");
    CHECK(rig.card("Master 1").getTooltip() == "The whole song goes through this effect");
    CHECK_FALSE(test::find(*rig.panel, "Remove Master 1").getTooltip().contains("track"));
    CHECK_FALSE(test::find(*rig.panel, "Master 1 on").getTooltip().contains("track"));
}

TEST_CASE("after Remove, the keyboard is at the empty place above Master, and the shelf stays where it was")
{
    MasterRig rig;
    rig.fillRack();
    for (const int place : {1, 2, 3})
        rig.put(place, Compressor{});
    rig.press("Show Master 2 Compressor");
    test::letTimeGoBy(1000);
    auto& remove = test::find(*rig.panel, "Remove Master 2");
    remove.grabKeyboardFocus();
    rig.settle();
    REQUIRE(remove.hasKeyboardFocus(false));
    remove.onClick();
    rig.settle();
    test::letTimeGoBy(1000);
    CHECK(placeInStrip(rig, "Add an effect to Master 2").hasKeyboardFocus(false));
    CHECK(rig.isWhole("Master 3")); // The last one. Without the keyboard there, the shelf would slide to FX 1.
}

TEST_CASE("the settings and On of a pedal of Master go into an armed note, and nowhere else")
{
    MasterRig rig;
    rig.change(setEffect(0, Delay{}));
    rig.put(1, Delay{});
    rig.putArmedNote();
    const Song before = rig.song();
    auto& repeats = rig.setting(1, "Delay Repeats");
    const double shown = repeats.getValue();
    repeats.setValue(shown + 9, juce::sendNotificationSync);
    rig.settle();
    CHECK(rig.changes() == ControlChanges{{"master.effect.1.delay.repeats", shown + 9}});
    CHECK(repeats.getValue() == shown + 9);
    CHECK(repeats.isInNote());
    CHECK_FALSE(test::find<mixer::SliderBox>(*rig.panel, "FX 1 Delay Repeats").isInNote());

    rig.press("Master 1 on");
    CHECK(rig.changes().at("master.effect.1.delay.on") == ControlValue{std::string{"off"}});
    CHECK(rig.changes().size() == 2);
    CHECK(rig.song().masterEffects == before.masterEffects);
    CHECK(rig.song().effects == before.effects);
    rig.app.workspace.undo();
    rig.app.workspace.undo();
    rig.settle();
    CHECK(rig.song() == before);
    CHECK(repeats.getValue() == shown);
}

TEST_CASE("after Remove beside a large view, the keyboard stays near, although the places above Master are hidden")
{
    MasterRig rig;
    rig.fillRack();
    rig.put(1, Compressor{});
    rig.put(2, TrackFilter{});
    rig.press("Show Master 2 Filter");
    test::letTimeGoBy(1000);
    rig.press("Edit Master 1");
    REQUIRE_FALSE(placeInStrip(rig, "Show Master 2 Filter").isVisible());
    const auto removeWithKeyboard = [&](const char* name) {
        auto& remove = test::find(*rig.panel, name);
        remove.grabKeyboardFocus();
        rig.settle();
        REQUIRE(remove.hasKeyboardFocus(false));
        remove.onClick();
        rig.settle();
        test::letTimeGoBy(1000);
    };
    removeWithKeyboard("Remove Master 2"); // Of the pedal beside the one whose view is open.
    CHECK(rig.effect(2) == Effect{NoEffect{}});
    CHECK(rig.card("Master 1").hasKeyboardFocus(true));
    CHECK_FALSE(test::find(*rig.panel, "Master 1 on").hasKeyboardFocus(false)); // Return would switch it off.
    CHECK(rig.isWhole("Master 1"));

    removeWithKeyboard("Remove Master 1"); // Now of that one. The view closes, and its place can be seen again.
    CHECK(placeInStrip(rig, "Add an effect to Master 1").hasKeyboardFocus(false));
    CHECK(rig.isWhole("FX 8"));
}

TEST_CASE("an armed note cannot take out an effect of Master or put another there, and RibBit says why")
{
    MasterRig rig;
    rig.put(1, Delay{});
    rig.putArmedNote();
    const Song before = rig.song();
    test::Ear ear{rig.app.workspace};
    const auto checkRefusal = [&](const char* what, const std::function<void()>& change) {
        CAPTURE(what);
        ear.message.clear();
        change();
        rig.settle();
        CHECK(ear.message.contains("Armed"));
        CHECK(rig.song() == before);
    };
    checkRefusal("Remove", [&] { rig.press("Remove Master 1"); });
    checkRefusal("another effect", [&] { rig.choose("Reverb", 2); });
}

TEST_CASE("a band in the large view of Master goes into an armed note under the name of its own EQ")
{
    MasterRig rig;
    rig.change(setEffect(0, Eq{}));
    rig.put(1, Eq{});
    rig.putArmedNote();
    const Song before = rig.song();
    rig.press("Edit Master 1");
    FaderMouse{test::find<mixer::SliderBox>(*rig.panel, "Band 2 Gain")}.turnWheel(2);
    rig.settle();
    CHECK(rig.changes() == ControlChanges{{"master.effect.1.eq.band.2.gain", 1.0}});
    CHECK(rig.song().masterEffects == before.masterEffects);
    CHECK(rig.song().effects == before.effects);
}

TEST_CASE("while the song plays, a pedal of Master moves with the notes that change it, and the song stays as it is")
{
    MasterRig rig;
    rig.change(setEffect(0, Delay{}));
    rig.put(1, Delay{});
    const auto shown = [&](const juce::String& name) {
        rig.settle();
        return test::find<mixer::SliderBox>(*rig.panel, name).getValue();
    };
    const double inSong = shown("Master 1 Delay Repeats");
    rig.change(setAutomationNote(rig.app.workspace.shownPlace(), {0, 2},
                                 {.changes = {{"master.effect.1.delay.repeats", inSong + 20}}}));
    const Song before = rig.song();
    rig.app.workspace.togglePlay();
    rig.run(test::Rig::framesPerStep);
    CHECK(shown("Master 1 Delay Repeats") == inSong);
    rig.run(2 * test::Rig::framesPerStep);
    CHECK(shown("Master 1 Delay Repeats") == inSong + 20);
    CHECK(shown("FX 1 Delay Repeats") == inSong);
    CHECK(rig.song() == before);
}

TEST_CASE("the large view of an effect of Master has no sends, and hides the places until all come back")
{
    MasterRig rig;
    rig.put(1, Eq{});
    rig.put(2, Compressor{});
    const auto countCurves = [&] {
        const auto& all = rig.board().getChildren();
        return std::ranges::count_if(all, [](auto* child) { return dynamic_cast<mixer::EqCurve*>(child) != nullptr; });
    };
    auto& secondPlace = placeInStrip(rig, "Show Master 2 Compressor");
    const auto isASendShown = [&] {
        for (int track = 1; track <= trackCount; ++track)
            for (int place = 1; place <= effectPlaceCount; ++place)
                if (rig.send(track, place).isVisible())
                    return true;
        return false;
    };
    struct View
    {
        const char* opens;
        const char* closes;
        int curves;
    };
    constexpr View ofEq{"Edit Master 1", "Back to all effects", 1};
    constexpr View ofCompressor{"Edit Master 2", "Edit Master 2", 0}; // Its pedal stays there, with the same button.
    for (const auto& view : {ofEq, ofCompressor}) {
        CAPTURE(view.opens);
        REQUIRE(isASendShown());
        rig.press(view.opens);
        CHECK(countCurves() == view.curves);
        CHECK_FALSE(isASendShown());
        CHECK_FALSE(secondPlace.isVisible());
        rig.press(view.closes);
        CHECK(countCurves() == 0);
        CHECK(isASendShown());
        CHECK(secondPlace.isVisible());
    }
}

TEST_CASE("a delay and a reverb of Master have no large view yet, also when they have come a moment before a press")
{
    for (const Effect& effect : std::vector<Effect>{Delay{}, Reverb{}}) {
        CAPTURE(mixer::kindOf(effect)->name);
        MasterRig rig;
        const auto hasEdit = [&](const juce::String& name) {
            const auto& all = rig.card(name).getChildren();
            return std::ranges::any_of(all, [&](const auto* child) { return child->getTitle() == "Edit " + name; });
        };
        rig.change(setEffect(0, effect));
        rig.put(1, effect);
        CHECK(hasEdit("FX 1"));
        CHECK_FALSE(hasEdit("Master 1"));

        rig.put(1, Compressor{});
        CHECK(hasEdit("Master 1"));
        REQUIRE(rig.app.workspace.change(setMasterEffect(0, effect))); // The mixer has not heard of it yet.
        rig.press("Edit Master 1");
        CHECK(rig.send(1, 1).isVisible());
        CHECK_FALSE(rig.app.engine.watchedSends().place().has_value());
    }
}

TEST_CASE("a band of the EQ of Master changes in its large view, and not the EQ in the rack")
{
    MasterRig rig;
    rig.change(setEffect(0, Eq{}));
    rig.put(1, Eq{});
    rig.press("Edit Master 1");
    Song expected = rig.song();
    auto& gain = test::find<mixer::SliderBox>(*rig.panel, "Band 2 Gain");
    gain.setValue(gain.getValue() + 10, juce::sendNotificationSync);
    rig.settle();
    CHECK(rig.song() != expected);
    expected.masterEffects = rig.song().masterEffects;
    CHECK(rig.song() == expected);
}

TEST_CASE("the point of the filter of Master changes it and not the one in the rack, also in an armed note")
{
    MasterRig rig;
    rig.change(setEffect(0, TrackFilter{}));
    rig.put(1, TrackFilter{});
    rig.press("Edit Master 1");
    CHECK(rig.app.engine.watchedSound().place() == effectPlaceCount); // Its sound stands behind the curve.
    mixer::FilterCurve* curve = nullptr;
    for (auto* child : rig.board().getChildren())
        if (auto* found = dynamic_cast<mixer::FilterCurve*>(child))
            curve = found;
    REQUIRE(curve != nullptr);
    const auto drag = [&] {
        test::Hand hand{*curve};
        hand.press(curve->placeOfPoint());
        hand.moveBy(60.0f, -30.0f);
        hand.release();
        rig.settle();
    };
    Song expected = rig.song();
    drag();
    const auto changed = std::get<TrackFilter>(rig.effect(1));
    CHECK(changed.cutoff > TrackFilter{}.cutoff);
    CHECK(changed.resonance > TrackFilter{}.resonance);
    expected.masterEffects = rig.song().masterEffects;
    CHECK(rig.song() == expected);

    rig.putArmedNote();
    const Song before = rig.song();
    drag();
    CHECK(rig.changes().size() == 2);
    CHECK(rig.changes().contains("master.effect.1.filter.cutoff"));
    CHECK(rig.changes().contains("master.effect.1.filter.resonance"));
    CHECK(rig.song().masterEffects == before.masterEffects);
    CHECK(rig.song().effects == before.effects);
}

TEST_CASE("Undo closes the large view of an effect of Master that it takes out")
{
    MasterRig rig;
    rig.put(1, Eq{});
    rig.press("Edit Master 1");
    REQUIRE_FALSE(rig.card("FX 1").isVisible());
    rig.app.workspace.undo();
    rig.settle();
    CHECK(rig.effect(1) == Effect{NoEffect{}});
    CHECK(rig.card("FX 1").isVisible());
    CHECK_FALSE(rig.card("Master 1").isVisible());
    CHECK(placeInStrip(rig, "Add an effect to Master 1").isVisible());
}

TEST_CASE("the pedals of a compressor and a reverb of Master show what the song does to them")
{
    MasterRig rig;
    rig.put(1, Compressor{.threshold = CompressorThreshold{-36}});
    rig.put(2, Reverb{});
    for (int step = 0; step < stepCount; ++step)
        rig.change(setSlot(0, {2, step}, Note{}));
    rig.press("Show Master 2 Reverb");
    test::letTimeGoBy(1000);
    const auto pictureOf = [&](const juce::String& name) {
        auto& card = rig.card(name);
        return card.createComponentSnapshot(card.getLocalBounds());
    };
    const auto isAsBefore = [](const juce::Image& one, const juce::Image& other) {
        for (int y = 0; y < one.getHeight(); ++y)
            for (int x = 0; x < one.getWidth(); ++x)
                if (one.getPixelAt(x, y) != other.getPixelAt(x, y))
                    return false;
        return true;
    };
    for (const auto* name : {"Master 1", "Master 2"}) {
        CAPTURE(name);
        const auto quiet = pictureOf(name);
        rig.app.engine.play({0, 0});
        bool hasMoved = false;
        for (int tries = 0; tries < 100 && !hasMoved; ++tries) {
            rig.record(480);
            test::letTimeGoBy(50);
            hasMoved = !isAsBefore(pictureOf(name), quiet);
        }
        CHECK(hasMoved);
    }
}
