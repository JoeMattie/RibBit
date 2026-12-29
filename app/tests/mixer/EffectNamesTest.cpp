// The name of a pedal always stands together with what it is, such as Shark Bite (Compressor).

#include "RackRig.h"

using namespace iconsequence;

namespace {
juce::String tooltipOf(juce::Component& part, const juce::String& title)
{
    return dynamic_cast<juce::TooltipClient&>(test::find<juce::Component>(part, title)).getTooltip();
}
} // namespace

TEST_CASE("the list of effects says the name of each pedal and what it is")
{
    test::RackRig rig;
    test::ListsInside lists{rig.content};
    test::find(rig.board(), "Add an effect to Tracks 1-4 FX 1").onClick();
    for (const juce::String both :
         {"Lily Echo (Delay)", "Deep Ocean (Reverb)", "Hot Toad (Filter)", "Voodoo FX 3000 (EQ)",
          "Shark Bite (Compressor)", "Hot Rod (Tube drive)", "Grand Touring (Amp)", "8-Bit Hero (Crusher)",
          "Dolphin Jumper (Pumper)", "The Black (Gate)", "Milkshake (Tremolo)", "Chick (Maximizer)"}) {
        CAPTURE(both);
        CHECK(lists.has(both));
    }
    lists.choose("Shark Bite (Compressor)");
    rig.settle();
    CHECK(rig.group(0).effects[0] == Effect{Compressor{}});
}

TEST_CASE("the tooltips of an effect begin with its place and both names")
{
    test::RackRig rig;
    rig.change(setEffect(2, Compressor{}));
    const juce::String ofThird = "FX 3 - Shark Bite (Compressor)";
    CHECK(tooltipOf(rig.board(), "Show FX 3") == look::withHeader(ofThird, "Click to show settings"));
    // The click only brings the place into view. Its plus on the shelf has the list.
    CHECK(tooltipOf(rig.board(), "Show FX 4") == look::withHeader("FX 4 - empty", "Click to go to this place"));
    for (const juce::String title : {"Track 1 send to FX 3", "FX 3 on", "Remove FX 3"}) {
        CAPTURE(title);
        CHECK(tooltipOf(rig.content, title).startsWith(look::withHeader(ofThird, {})));
    }

    for (const auto& [place, header] : {std::pair{firstPlaceOf(Rack::master) + 2, "MASTER 3"},
                                        std::pair{firstPlaceOf(Rack::group4) + 3, "13-16 FX 4"}}) {
        CAPTURE(header);
        const auto name = mixer::nameOfPlace(place);
        const auto empty = look::withHeader(header + juce::String{" - empty"}, "Click to choose an effect");
        rig.change(setEffectAt(place, NoEffect{}));
        CHECK(tooltipOf(rig.board(), "Add an effect to " + name) == empty);
        CHECK(tooltipOf(*rig.panel, "Add an effect to " + name) == empty);
        rig.change(setEffectAt(place, Pumper{}));
        const auto both = header + juce::String{" - Dolphin Jumper (Pumper)"};
        const auto title = "Show " + name + " Dolphin Jumper (Pumper)";
        CHECK(tooltipOf(rig.board(), title) == look::withHeader(both, "Click to show settings"));
        rig.change(switchEffectAt(place, false));
        CHECK(tooltipOf(rig.board(), title + ", off") == look::withHeader(both, "Off. Click to show settings"));
    }
}
