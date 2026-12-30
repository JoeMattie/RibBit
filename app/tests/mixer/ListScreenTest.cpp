// A screen on a pedal that shows one of several names, with a button for the one before and one for the next.

#include "../ListsInside.h"
#include "../TimeGoesBy.h"
#include "FaderMouse.h"
#include "mixer/pedals/GrandTouringAmp.h"
#include "mixer/pedals/ListScreen.h"

using namespace iconsequence;

namespace {
struct ListRig {
    ListRig()
    {
        auto design = *mixer::grandTouringAmp();
        design.list->paintName = [this](juce::Graphics&, const juce::String& text, bool) { shown = text; };
        const auto field = design.list->field;
        const auto textOf = [](int number) { return juce::StringArray{"Loud", "Clean", "Deep"}[number]; };
        screen.emplace("Model", mixer::SliderBox::Range{0, 2, 0}, textOf,
                       std::make_shared<const mixer::PedalDesign>(std::move(design)));
        screen->onValueChange = [this] { ++changes; };
        screen->onSetAgain = [this] { ++setAgain; };
        page.setSize(400, 400);
        page.addAndMakeVisible(*screen);
        screen->setBounds(field);
        mouse.emplace(*screen);
    }
    void press(juce::Point<float> place)
    {
        mouse->pressAt(place);
        mouse->release();
    }
    juce::String name()
    {
        screen->createComponentSnapshot(screen->getLocalBounds());
        return shown;
    }

    static constexpr juce::Point<float> back{10, 18}, glass{59, 18}, next{108, 18};
    juce::Component page;
    test::ListsInside lists{page};
    std::optional<mixer::ListScreen> screen;
    std::optional<test::FaderMouse> mouse;
    juce::String shown;
    int changes = 0;
    int setAgain = 0;
};
} // namespace

TEST_CASE("the buttons beside a list go one name back or on, and round at both ends")
{
    ListRig rig;
    CHECK(rig.name() == "Loud");
    for (const auto* name : {"Clean", "Deep", "Loud"}) {
        rig.press(ListRig::next);
        CHECK(rig.name() == name);
    }
    for (const auto* name : {"Deep", "Clean"}) {
        rig.press(ListRig::back);
        CHECK(rig.name() == name);
    }
    CHECK(rig.changes == 5);
    rig.mouse->pressAt(ListRig::next); // Let go elsewhere, as with any button.
    rig.mouse->releaseAt(ListRig::glass);
    CHECK(rig.name() == "Clean");
}

TEST_CASE("a click on the glass opens the list of all names")
{
    ListRig rig;
    rig.press(ListRig::glass);
    for (const auto* name : {"Loud", "Clean", "Deep"})
        CHECK(rig.lists.has(name));
    rig.lists.choose("Loud"); // Choosing what is already shown calls onSetAgain.
    test::letTimeGoBy(50);
    CHECK(rig.name() == "Loud");
    CHECK(rig.changes == 0);
    CHECK(rig.setAgain == 1);

    rig.press(ListRig::glass);
    rig.lists.choose("Deep");
    test::letTimeGoBy(50);
    CHECK(rig.name() == "Deep");
    CHECK(rig.changes == 1);

    rig.press(ListRig::glass);
    rig.screen->forgetInput(); // Another song has come.
    test::letTimeGoBy(50);
    CHECK_FALSE(rig.lists.has("Loud"));
    CHECK(rig.changes == 1);
}

TEST_CASE("a press beside a list counts only for what was there at that moment")
{
    ListRig rig;
    rig.mouse->pressAt(ListRig::next);
    rig.screen->showAmount(2); // Undo, for example.
    rig.mouse->release();
    CHECK(rig.name() == "Deep");
    CHECK(rig.changes == 0);
}

TEST_CASE("a right-click on a list does not step or open the menu")
{
    ListRig rig;
    const auto right = [&](juce::Point<float> place) {
        using Source = juce::MouseInputSource;
        const juce::MouseEvent event{juce::Desktop::getInstance().getMainMouseSource(),
                                     place,
                                     juce::ModifierKeys::rightButtonModifier,
                                     Source::defaultPressure,
                                     Source::defaultOrientation,
                                     Source::defaultRotation,
                                     Source::defaultTiltX,
                                     Source::defaultTiltY,
                                     &*rig.screen,
                                     &*rig.screen,
                                     juce::Time{},
                                     place,
                                     juce::Time{},
                                     1,
                                     false};
        rig.screen->mouseDown(event);
        rig.screen->mouseUp(event);
    };
    right(ListRig::next);
    right(ListRig::glass);
    CHECK(rig.name() == "Loud");
    CHECK(rig.changes == 0);
    CHECK_FALSE(rig.lists.has("Loud"));
}
