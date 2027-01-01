// The name of a pedal always stands together with what it is, such as Shark Bite (Compressor).

#include "RackRig.h"

using namespace iconsequence;

namespace {
juce::String tooltipOf(juce::Component& part, const juce::String& title)
{
    return dynamic_cast<juce::TooltipClient&>(test::find<juce::Component>(part, title)).getTooltip();
}
} // namespace

TEST_CASE("the pedal selector shows four groups and loads each named effect")
{
    struct Choice {
        const char* name;
        Effect effect;
    };
    const Choice choices[]{
        {"Space & Movement", NoEffect{}},
        {"Lily Echo (Delay)", Delay{}},
        {"Deep Ocean (Reverb)", Reverb{}},
        {"Couch Co-Op (Chorus)", Chorus{}},
        {"Astro-Matic (Flanger)", Flanger{}},
        {"Milkshake (Tremolo)", Tremolo{}},
        {"Drive & Tone", NoEffect{}},
        {"Hot Rod (Tube drive)", TubeDrive{}},
        {"The Wizard (Distortion)", Distortion{}},
        {"16-Bit Master (Fuzz)", Fuzz{}},
        {"Grand Touring (Amp)", Amp{}},
        {"Sound Tools", NoEffect{}},
        {"Voodoo FX 3000 (EQ)", Eq{}},
        {"Hot Toad (Filter)", TrackFilter{}},
        {"Shark Bite (Compressor)", Compressor{}},
        {"Dolphin Jumper (Pumper)", Pumper{}},
        {"The Black (Gate)", Gate{}},
        {"Chick (Maximizer)", Maximizer{}},
        {"Lo-Fi & Special FX", NoEffect{}},
        {"8-Bit Hero (Crusher)", Crusher{}},
        {"4xAA (Tiny speaker)", TinySpeaker{}},
        {"The Bubbler (Vinyl)", Vinyl{}},
        {"Final Bell II (Ring mod)", RingMod{}},
        {"Fry Switch (Stutter)", Stutter{}},
    };

    test::RackRig rig;
    rig.window.reset(); // JUCE clips popup menus to the display. HiddenWindow is far outside it.
    const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();
    rig.content.setTopLeftPosition(display->userBounds.getPosition().roundToInt());
    test::ListsInside lists{rig.content};
    const auto open = [&] {
        test::find(rig.board(), "Add an effect to Tracks 1-4 FX 1").onClick();
        auto* menu = juce::Component::getCurrentlyModalComponent();
        REQUIRE(menu != nullptr);
        return menu;
    };
    for (const int width : {960, 1280}) {
        CAPTURE(width);
        rig.content.setSize(width, width * 5 / 8);
        auto* menu = open();
        REQUIRE(rig.content.getLocalBounds().contains(menu->getBounds()));
        REQUIRE(menu->getNumChildComponents() == std::ssize(choices));
        for (int i = 0; i < menu->getNumChildComponents(); ++i) {
            auto* row = menu->getChildComponent(i);
            CAPTURE(i);
            CHECK(row->createAccessibilityHandler()->getTitle() == choices[i].name);
            CHECK(menu->getLocalBounds().contains(row->getBounds()));
            const bool leftColumn = row->getBounds().getCentreX() < menu->getWidth() / 2;
            CHECK(leftColumn == (i < 11));
        }
        REQUIRE(menu->keyPressed(juce::KeyPress{juce::KeyPress::escapeKey}));
        rig.settle();
    }

    for (const auto& choice : choices) {
        if (std::holds_alternative<NoEffect>(choice.effect))
            continue;
        CAPTURE(juce::String(choice.name));
        open();
        lists.choose(choice.name);
        rig.settle();
        CHECK(rig.group(0).effects[0].index() == choice.effect.index());
        rig.change(setEffectAt(firstPlaceOf(Rack::group1), NoEffect{}));
    }
}

TEST_CASE("the pedal selector skips headings with the arrow keys")
{
    test::RackRig rig;
    test::ListsInside lists{rig.content};
    test::find(rig.board(), "Add an effect to Tracks 1-4 FX 1").onClick();
    auto* menu = juce::Component::getCurrentlyModalComponent();
    REQUIRE(menu != nullptr);
    for (int step = 0; step < 11; ++step)
        REQUIRE(menu->keyPressed(juce::KeyPress{juce::KeyPress::downKey}));
    REQUIRE(menu->keyPressed(juce::KeyPress{juce::KeyPress::upKey}));
    REQUIRE(menu->keyPressed(juce::KeyPress{juce::KeyPress::returnKey}));
    rig.settle();
    CHECK(rig.group(0).effects[0] == Effect{Eq{}});
}

TEST_CASE("the tooltips of an effect begin with its place and both names")
{
    test::RackRig rig;
    rig.change(setEffect(2, Compressor{}));
    const juce::String ofThird = "FX 3 - Shark Bite (Compressor)";
    for (const juce::String title : {"Track 1 send to FX 3", "FX 3 on", "Remove FX 3"}) {
        CAPTURE(title);
        CHECK(tooltipOf(rig.content, title).startsWith(look::withHeader(ofThird, {})));
    }

    for (const auto& [place, header] : {std::pair{3, "FX 4"}, {firstPlaceOf(Rack::master) + 2, "MASTER 3"},
                                        {firstPlaceOf(Rack::group4) + 3, "13-16 FX 4"}}) {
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
