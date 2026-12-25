#include "../synth/HiddenWindow.h"
#include "PageRig.h"
#include "grid/GridArea.h"
#include "mixer/TrackStrip.h"
#include "shell/LargePanel.h"
#include "synth/NameEntry.h"
#include "synth/SynthArea.h"

using namespace iconsequence;
using test::partOf;

namespace {
// The whole page. Clicks go the whole way through JUCE, so each of them lands on whatever lies there by then.
struct QuickPage : test::DeskRig {
    QuickPage() { juce::MouseEvent::setDoubleClickTimeout(1000); }
    ~QuickPage() { juce::MouseEvent::setDoubleClickTimeout(timeBefore); }

    juce::Button& button(const juce::String& text) { return test::PageRig::button(page, text); }
    juce::String panel()
    {
        const auto* open = partOf<LargePanel>(page);
        return open != nullptr ? open->getTitle() : juce::String{};
    }

    juce::Point<int> placeOf(const juce::Component& part) const
    {
        return page.getLocalPoint(&part, part.getLocalBounds().getCentre());
    }
    void click(juce::Point<int> place, int millisecondsLater = 5000)
    {
        time += millisecondsLater;
        window.click(page, time, place - page.getLocalBounds().getCentre());
        settle();
    }
    void clickTimes(int times, juce::Point<int> place)
    {
        for (int click = 0; click < times; ++click)
            this->click(place, click == 0 ? 5000 : 150);
    }

    const int timeBefore = juce::MouseEvent::getDoubleClickTimeout();
    juce::int64 time = 1'000'000;
    PageView page{model};
    test::HiddenWindow window{page};
};
} // namespace

TEST_CASE("a double or triple click on a button that opens a panel presses nothing in the panel")
{
    QuickPage rig;
    int clicks = 2;
    SUBCASE("two clicks") {}
    SUBCASE("three clicks")
    {
        clicks = 3;
    }
    const auto song = rig.app.editor.song();
    SUBCASE("Mixer, where MUTE of a track comes up")
    {
        const auto place = rig.placeOf(rig.button("Mixer"));
        rig.clickTimes(clicks, place);
        CHECK(rig.panel() == "Mixer");
        CHECK(rig.app.editor.song() == song);

        juce::MouseEvent::setDoubleClickTimeout(0); // As if that time had gone by.
        rig.click(place);
        CHECK(rig.app.editor.song().tracks != song.tracks);
    }
    SUBCASE("Edit, where Close comes up")
    {
        rig.clickTimes(clicks, rig.placeOf(rig.button("Edit")));
        CHECK(rig.panel() == "Synth");
    }
    SUBCASE("the name of the sound, where other sounds come up")
    {
        rig.clickTimes(clicks, rig.placeOf(*partOf<SoundNameButton>(*partOf<SynthArea>(rig.page))));
        CHECK(rig.panel() == "Synth");
    }
    SUBCASE("Save as, where the line for the name comes up")
    {
        rig.click(rig.placeOf(rig.button("Edit")));
        rig.clickTimes(clicks, rig.placeOf(test::PageRig::button(*partOf<LargePanel>(rig.page), "Save as")));
        CHECK(partOf<NameEntry>(rig.page)->isVisible());
    }
    CHECK(rig.app.editor.song().instruments == song.instruments);
}

TEST_CASE("a double or triple click on Close opens nothing again")
{
    for (const int clicks : {2, 3}) {
        CAPTURE(clicks);
        QuickPage rig;
        rig.button("Edit").onClick();
        rig.settle();
        REQUIRE(rig.panel() == "Synth");
        rig.clickTimes(clicks, rig.placeOf(rig.button("Close")));
        CHECK(rig.panel().isEmpty());
    }
}

TEST_CASE("a slow triple click is still one")
{
    QuickPage rig;
    juce::MouseEvent::setDoubleClickTimeout(800);
    const auto song = rig.app.editor.song();
    const auto place = rig.placeOf(rig.button("Mixer"));
    for (int click = 0; click < 3; ++click) {
        rig.click(place, click == 0 ? 5000 : 500);
        CHECK(rig.app.editor.song() == song);
        juce::Thread::sleep(500);
    }

    juce::Thread::sleep(400);
    rig.click(place);
    CHECK(rig.app.editor.song() != song);
}

TEST_CASE("while a panel has just opened, clicks anywhere else count at once")
{
    QuickPage rig;
    rig.click(rig.placeOf(rig.button("Mixer")));
    const auto selection = rig.app.workspace.selection();
    SUBCASE("in the grid")
    {
        rig.click({900, 300}, 100);
        CHECK(rig.app.workspace.selection() != selection);
    }
    SUBCASE("in the panel, beside the place of the click")
    {
        rig.click(rig.placeOf(test::PageRig::button(*partOf<mixer::TrackStrip>(rig.page), "MUTE")), 100);
        CHECK(rig.app.editor.song().tracks.front().mute);
    }
}

TEST_CASE("every click of a quick run counts while the same thing is there")
{
    QuickPage rig;
    rig.button("Mixer").onClick();
    rig.settle();
    const auto isMuted = [&] { return rig.app.editor.song().tracks.front().mute; };
    const auto place = rig.placeOf(test::PageRig::button(*partOf<mixer::TrackStrip>(rig.page), "MUTE"));
    for (int click = 1; click <= 5; ++click) {
        rig.click(place, 100);
        CHECK(isMuted() == (click % 2 == 1));
    }
}

TEST_CASE("the next click after one on a menu does not reach what was behind the menu")
{
    QuickPage rig;
    const juce::Point<int> place{900, 300};
    const auto selection = rig.app.workspace.selection();
    {
        // Stands in for a list with a window of its own, which goes away when something in it is chosen.
        juce::Component menu;
        menu.setSize(rig.page.getWidth(), rig.page.getHeight());
        test::HiddenWindow windowOfMenu{menu};
        windowOfMenu.click(menu, rig.time += 5000, place - menu.getLocalBounds().getCentre());
    }
    rig.click(place, 150);
    CHECK(rig.app.workspace.selection() == selection);

    juce::MouseEvent::setDoubleClickTimeout(0); // As if that time had gone by.
    rig.click(place);
    CHECK(rig.app.workspace.selection() != selection);
}
