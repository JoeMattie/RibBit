// The box between an effect and its preset, which says how the sound goes through that effect.

#include "PresetPage.h"

#include "../ListsInside.h"
#include "core/edit/EffectGoalCommands.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {
const juce::String echo = "Lily Echo (Delay)", ocean = "Deep Ocean (Reverb)";

// BarPage has a Delay in FX 1. With a Reverb in FX 5 there is something to send it into.
struct GoalPage : BarPage {
    GoalPage()
    {
        putEffect(5, Reverb{});
        goTo(1);
    }

    void goTo(int place)
    {
        const auto now = [this] { return shown().substring(3).getIntValue(); };
        while (now() != place)
            clickButton(now() < place ? next : previous);
        settle();
    }
    juce::Button& box() { return inRow("Routing: "); }
    juce::String says() { return inRowAfter("Routing: "); }
    std::optional<EffectGoal> goalOf(int place) const { return iconsequence::goalOf(app.editor.song(), place - 1); }
    juce::StringArray waysOf(int place) const
    {
        juce::StringArray names;
        for (const auto& way : mixer::waysFor(app.editor.song(), place - 1))
            names.add(way.name);
        return names;
    }
    void send(int from, int to)
    {
        REQUIRE(workspace.change(setEffectGoal(from - 1, ToEffect{to - 1})));
        settle();
    }
    void choose(const juce::String& line)
    {
        ListsInside lists{page};
        box().onClick();
        lists.choose(line);
        settle();
    }
};
} // namespace

TEST_CASE("the box beside an effect says Send to for a new delay or reverb, and Insert for all others")
{
    GoalPage rig;
    CHECK(rig.says() == "Send to Master");
    CHECK(rig.box().isEnabled());
    CHECK(rig.box().getTooltip().startsWith("FX 1 - " + echo));

    rig.goTo(2);
    CHECK(rig.says() == "Insert");
    CHECK(rig.box().isEnabled());
    CHECK(rig.box().getTooltip().contains("The tracks go through it, in order. Click to choose"));

    for (const int place : {firstPlaceOf(Rack::master), firstPlaceOf(Rack::group2)}) {
        CAPTURE(place);
        rig.putAt(place, Delay{});
        find(rig.page, "Show " + mixer::nameOfPlace(place) + " " + echo).onClick();
        rig.settle();
        CHECK(rig.says() == "Insert");
        CHECK_FALSE(rig.box().isEnabled());
        CHECK(rig.box().getTooltip().contains("Everything here goes through one after the other."));
    }
}

TEST_CASE("a choice from the list sends a delay into a reverb, and one Undo takes it back")
{
    GoalPage rig;
    {
        ListsInside lists{rig.page};
        rig.box().onClick();
        CHECK(lists.has("Send to Master"));
        CHECK(lists.has("Send to FX 5 - " + ocean));
        CHECK_FALSE(lists.has("Send to FX 1 - " + echo)); // Not into itself.
        CHECK_FALSE(lists.has("Send to FX 2 - Hot Toad (Filter)"));
        lists.choose("Send to FX 5 - " + ocean);
        rig.settle();
    }
    CHECK(rig.goalOf(1) == EffectGoal{ToEffect{4}});
    CHECK(rig.says() == "Send to FX 5");
    CHECK(rig.box().getTooltip().contains("Send to FX 5 - " + ocean));

    rig.workspace.undo();
    rig.settle();
    CHECK(rig.goalOf(1) == EffectGoal{ToMaster{}});
    CHECK(rig.says() == "Send to Master");
    rig.workspace.redo();
    rig.settle();
    CHECK(rig.says() == "Send to FX 5");

    SUBCASE("another preset does not change it")
    {
        const auto before = rig.inRowAfter("Preset: ");
        rig.clickButton(arrowOn);
        rig.settle();
        CHECK(rig.inRowAfter("Preset: ") != before);
        CHECK(rig.says() == "Send to FX 5");
    }
    SUBCASE("what it has already is no new step to undo")
    {
        rig.choose("Send to FX 5 - " + ocean);
        rig.workspace.undo();
        rig.settle();
        CHECK(rig.says() == "Send to Master");
    }
    SUBCASE("back to Master")
    {
        rig.choose("Send to Master");
        CHECK(rig.goalOf(1) == EffectGoal{ToMaster{}});
    }
}

TEST_CASE("an effect on Insert can go on Send and back, and one Undo takes each of it back")
{
    GoalPage rig;
    const juce::String toad = "Hot Toad (Filter)";
    const juce::String always = "Insert, Send to Master, Send to 1-4, Send to 5-8, Send to 9-12, Send to 13-16, ";
    CHECK(rig.waysOf(2).joinIntoString(", ") == always + "Send to FX 1, Send to FX 5");
    CHECK(rig.waysOf(5).joinIntoString(", ") == always + "Send to FX 1");
    rig.goTo(2);
    rig.choose("Send to FX 1 - " + echo);
    CHECK(rig.goalOf(2) == EffectGoal{ToEffect{0}});
    CHECK(rig.says() == "Send to FX 1");
    CHECK(rig.waysOf(5).joinIntoString(", ") == always + "Send to FX 1, Send to FX 2");
    rig.workspace.undo();
    rig.settle();
    CHECK_FALSE(rig.goalOf(2).has_value());
    CHECK(rig.says() == "Insert");

    rig.choose("Send to Master");
    CHECK(rig.goalOf(2) == EffectGoal{ToMaster{}});
    CHECK(rig.says() == "Send to Master");
    rig.goTo(5);
    rig.choose("Send to FX 2 - " + toad);
    CHECK(rig.goalOf(5) == EffectGoal{ToEffect{1}});
    rig.goTo(2);
    rig.choose("Insert");
    CHECK(rig.says() == "Insert");
    CHECK_FALSE(rig.goalOf(2).has_value());
    CHECK(rig.goalOf(5) == EffectGoal{ToMaster{}}); // Nothing can go into an effect on Insert.
    rig.workspace.undo();
    rig.settle();
    CHECK(rig.says() == "Send to Master");
    CHECK(rig.goalOf(5) == EffectGoal{ToEffect{1}});
}

TEST_CASE("a delay and a reverb can go on Insert, and what went into them goes to Master then")
{
    GoalPage rig;
    for (const int place : {1, 5}) {
        CAPTURE(place);
        const int other = place == 1 ? 5 : 1;
        rig.send(other, place);
        rig.goTo(place);
        rig.choose("Insert");
        CHECK(rig.says() == "Insert");
        CHECK_FALSE(rig.goalOf(place).has_value());
        CHECK(rig.goalOf(other) == EffectGoal{ToMaster{}});
        CHECK_FALSE(rig.waysOf(other).contains("Send to FX " + juce::String{place}));
        rig.workspace.undo();
        rig.settle();
        CHECK(rig.says() == "Send to Master");
        CHECK(rig.goalOf(other) == EffectGoal{ToEffect{place - 1}});
        rig.workspace.undo(); // Or they would go in a circle.
        rig.settle();
    }
}

TEST_CASE("a pedal and the amounts of the tracks beside it say whether the tracks or a copy of them go through it")
{
    GoalPage rig;
    auto& pedal = find<mixer::EffectCard>(rig.page, "FX 2");
    auto& send = find<mixer::SliderBox>(rig.page, "Track 3 send to FX 2");
    const auto isSaidOnBoth = [&](const juce::String& words) {
        CAPTURE(words);
        CHECK(pedal.getTooltip().contains(words));
        CHECK(send.getTooltip().contains(words));
    };
    const juce::String through{"Tracks go through this effect"}, copy{"A copy of the tracks goes through this effect"};
    isSaidOnBoth(through);
    rig.goTo(2);
    rig.choose("Send to 5-8");
    isSaidOnBoth(copy);
    rig.putEffect(2, Compressor{}); // It stands there as a new one does.
    isSaidOnBoth(through + " together");
    rig.choose("Send to Master");
    isSaidOnBoth(copy);
    rig.workspace.undo();
    rig.settle();
    isSaidOnBoth(through + " together");
    rig.putEffect(2, Delay{});
    CHECK_FALSE(send.getTooltip().contains("go through")); // As people expect it.
    rig.choose("Insert");
    isSaidOnBoth(through);

    rig.putEffect(2, Distortion{});
    CHECK(rig.says() == "Insert");
    isSaidOnBoth(through);
    rig.choose("Send to Master");
    CHECK(rig.goalOf(2) == EffectGoal{ToMaster{}});
    CHECK(rig.says() == "Send to Master");
    isSaidOnBoth(copy);
    rig.workspace.undo();
    rig.settle();
    CHECK(rig.says() == "Insert");
    isSaidOnBoth(through);
}

TEST_CASE("a delay and a reverb can go to each four tracks, which stand below Master in the list")
{
    GoalPage rig;
    for (const int place : {1, 5}) {
        CAPTURE(place);
        rig.goTo(place);
        for (const auto& way : mixer::waysFor(rig.app.editor.song(), place - 1))
            CHECK(way.canBeChosen);
        const auto names = rig.waysOf(place);
        CHECK(names.joinIntoString(", ") ==
              "Insert, Send to Master, Send to 1-4, Send to 5-8, Send to 9-12, Send to 13-16, " +
                  juce::String{place == 1 ? "Send to FX 5" : "Send to FX 1"});
        for (int group = 0; group < rowCount; ++group) {
            CAPTURE(group);
            const auto& name = names[group + 2];
            rig.choose(name);
            CHECK(rig.goalOf(place) == EffectGoal{ToGroup{group}});
            CHECK(rig.says() == name);
            CHECK(rig.box().getTooltip().contains(name + ", through the effects and the fader of these four tracks."));
        }
        rig.workspace.undo();
        rig.settle();
        CHECK(rig.goalOf(place) == EffectGoal{ToGroup{2}});
        CHECK(rig.says() == "Send to 9-12");
        rig.choose("Send to Master");
        CHECK(rig.goalOf(place) == EffectGoal{ToMaster{}});
    }
}

TEST_CASE("an effect that goes into this one already is gray in the list, which says why")
{
    GoalPage rig;
    rig.putEffect(6, Delay{});
    rig.send(5, 6);
    rig.send(6, 1); // FX 5 goes into FX 1 through FX 6.
    rig.goTo(1);
    const auto ways = mixer::waysFor(rig.app.editor.song(), 0);
    REQUIRE(ways.size() == 8);
    for (size_t each = 0; each < 6; ++each) // Insert, Master and four times four tracks.
        CHECK(ways[each].canBeChosen);
    for (const size_t other : {6u, 7u}) {
        CHECK_FALSE(ways[other].canBeChosen);
        CHECK(ways[other].note == (other == 6 ? "FX 5" : "FX 6") + juce::String{" goes into this effect already."});
    }
    ListsInside lists{rig.page};
    rig.box().onClick();
    CHECK(lists.has("Send to Master"));
    CHECK_FALSE(lists.has("Send to FX 5 - " + ocean));
}

TEST_CASE("a list that was open for something else sends nothing")
{
    GoalPage rig;
    ListsInside lists{rig.page};
    rig.box().onClick();
    REQUIRE(lists.has("Send to FX 5 - " + ocean));
    SUBCASE("the mixer has heard of it")
    {
        rig.putEffect(2, Delay{}); // A click would close any list, and so would a wait in the background.
        rig.settle();
        CHECK_FALSE(lists.has("Send to FX 5 - " + ocean));
    }
    SUBCASE("the news is still on its way")
    {
        REQUIRE(rig.workspace.change(setEffect(1, Delay{})));
        const auto before = rig.app.editor.song();
        lists.choose("Send to FX 5 - " + ocean);
        rig.settle();
        CHECK(rig.app.editor.song() == before);
    }
}

TEST_CASE("a long name of a preset keeps its remark in the narrow box, and the tooltip has all of it")
{
    GoalPage rig;
    rig.goTo(5);
    const auto show = [&](const std::string& name) {
        auto& own = rig.app.ownEffects.of(Reverb{});
        const Reverb saved{.volume = Volume{33}};
        REQUIRE(own.save({{name, saved}}));
        const auto found = std::ranges::find(own.all(), name, [](const auto& each) { return each.sound.name; });
        const auto preset = rig.app.ownEffects.pick(found->number, saved);
        REQUIRE(rig.workspace.change(chooseEffectPreset(4, Reverb{.volume = Volume{34}}, preset)));
        rig.settle();
        return rig.inRow("Preset: ").getButtonText();
    };
    const auto dots = juce::String::fromUTF8("\xe2\x80\xa6 (changed)");
    CHECK(show("Wide") == "Wide (changed)");
    CHECK(show("Choir in the big hall") == "Choir in the big hall (changed)");
    const std::string longest = "Long tail for the last chorus and ending"; // No name can be longer.
    const auto shown = show(longest);
    CHECK(shown.startsWith("Long tail for the last"));
    CHECK(shown.endsWith(dots));
    CHECK(rig.inRow("Preset: ").getTooltip().startsWith(longest + " (changed)"));
    const auto smaller = show("Electroacoustically"); // Whether it fits depends on the letters of the computer.
    CHECK((smaller == "Electroacoustically (changed)" || smaller.endsWith(dots)));
    const auto tooWide = show("Electroencephalographically");
    CHECK(tooWide.startsWith("Electro"));
    CHECK(tooWide.endsWith(dots));
}
