#include "../OtherSkin.h"
#include "../TimeGoesBy.h"
#include "QuickPage.h"
#include "look/Skins.h"
#include "shell/Picture.h"

using namespace iconsequence;
using test::PageRig;

// The buttons A and B on the page, with what the desk knows about both songs.

namespace {
// "Bus" is open in A.
struct ButtonsRig : PageRig {
    ButtonsRig()
    {
        saveOpenSongAs("Bus");
        settle();
    }

    juce::Button& letter(const char* text) { return button(area(), text); }
    // As a screen reader says them. The one in view is in brackets.
    juce::String shown()
    {
        juce::StringArray all;
        for (const auto* text : {"A", "B"}) {
            const auto title = letter(text).getTitle();
            all.add(letter(text).getToggleState() ? "[" + title + "]" : title);
        }
        return all.joinIntoString(" | ");
    }
    bool areGrey() { return !letter("A").isEnabled() && !letter("B").isEnabled(); }
};
} // namespace

TEST_CASE("A and B each have a dot while their own song is not saved")
{
    ButtonsRig rig;
    CHECK(rig.shown() == "[Song A] | Song B");
    rig.edit(97);
    rig.settle();
    CHECK(rig.shown() == "[Song A, not saved] | Song B");

    rig.press(rig.area(), "B");
    CHECK(rig.shownTitle() == "New song");
    CHECK(rig.shown() == "Song A, not saved | [Song B]");
    rig.edit(133);
    rig.settle();
    CHECK(rig.shown() == "Song A, not saved | [Song B, not saved]");

    rig.press(rig.area(), "A");
    CHECK(rig.shownTitle() == "Bus, not saved");
    rig.type(juce::KeyPress{'s', test::command, 0});
    rig.settle();
    CHECK(rig.shownTitle() == "Bus");
    CHECK(rig.shown() == "[Song A] | Song B, not saved");
}

TEST_CASE("the sign for playing stands at the song that is heard, in view or not")
{
    ButtonsRig rig;
    const auto listen = [&rig](double seconds) {
        rig.hear(seconds);
        rig.model.refreshHeardPlayhead();
        rig.settle();
    };
    constexpr double partOfAStep = 0.02, severalSteps = 1;
    rig.app.workspace.togglePlay();
    listen(partOfAStep);
    CHECK(rig.shown() == "[Song A, playing] | Song B");
    rig.press(rig.area(), "B");
    CHECK(rig.shown() == "Song A, playing | [Song B]");
    listen(severalSteps);
    CHECK(rig.shown() == "Song A, playing | [Song B]");

    rig.app.workspace.togglePlay();
    listen(severalSteps); // B takes over when the step of A has ended.
    CHECK(rig.shown() == "Song A | [Song B, playing]");
    rig.press(rig.area(), "A");
    CHECK(rig.shown() == "[Song A] | Song B, playing");
    rig.press(rig.area(), "B");
    rig.app.workspace.togglePlay();
    listen(partOfAStep);
    CHECK(rig.shown() == "Song A | [Song B]");
}

TEST_CASE("A and B are grey for as long as the desk refuses the other song, and not after it")
{
    constexpr int aMoment = 150;
    ButtonsRig rig;
    rig.edit(97);
    rig.settle();
    REQUIRE_FALSE(rig.areGrey());
    SUBCASE("a question")
    {
        rig.desk.newSong();
        rig.settle();
        REQUIRE(rig.desk.question() != nullptr);
        CHECK(rig.areGrey());
        rig.answer("Cancel");
    }
    SUBCASE("the window for a new file")
    {
        rig.desk.saveAs();
        rig.settle();
        REQUIRE(rig.windows->isOpen());
        test::letTimeGoBy(aMoment);
        CHECK(rig.areGrey());
        rig.windows->cancel();
    }
    SUBCASE("a Save as")
    {
        rig.keeper->holdsSavesBack = true;
        rig.desk.saveAs();
        rig.settle();
        rig.windows->choose(rig.song("Tram"));
        rig.settle();
        REQUIRE(rig.keeper->isSaving());
        CHECK(rig.areGrey());
        rig.keeper->holdsSavesBack = false;
        rig.keeper->endSaveWell();
    }
    SUBCASE("a Rename that is not done yet")
    {
        rig.desk.rename("Tram");
        test::letTimeGoBy(aMoment);
        CHECK(rig.areGrey());
    }
    SUBCASE("a move to another folder")
    {
        const auto folder = rig.folders.songs.getChildFile("Old");
        REQUIRE(folder.createDirectory().wasOk());
        test::DeskRig::putOnDisk(rig.song("Bus"), "bus");
        rig.desk.moveSongs({rig.song("Bus")}, folder, [](const SeveralFilesEnd&) {});
        test::letTimeGoBy(aMoment);
        CHECK(rig.areGrey());
    }
    rig.settle();
    test::letTimeGoBy(aMoment);
    CHECK_FALSE(rig.areGrey());
}

TEST_CASE("an ordinary Save does not make A and B grey")
{
    ButtonsRig rig;
    rig.edit(97);
    rig.keeper->holdsSavesBack = true;
    rig.type(juce::KeyPress{'s', test::command, 0});
    rig.settle();
    REQUIRE(rig.keeper->isSaving());
    CHECK_FALSE(rig.areGrey());
    rig.press(rig.area(), "B");
    CHECK(rig.desk.songInView() == WhichSong::b);
    rig.keeper->endSaveWell();
    rig.settle();
    CHECK(rig.shown() == "Song A | [Song B]");
}

// Draws the page with two songs when this names a folder:
//   ICONSEQUENCE_PICTURES=/tmp/pictures app_files_tests -tc="pictures of A and B"
TEST_CASE("pictures of A and B")
{
    const auto folder = juce::SystemStats::getEnvironmentVariable("ICONSEQUENCE_PICTURES", {});
    if (folder.isEmpty())
        return;
    look::AppLookAndFeel style;
    juce::LookAndFeel::setDefaultLookAndFeel(&style);
    for (const auto& skin : look::readyMadeSkins()) {
        const test::SkinForATest chosen{skin.skin};
        test::QuickPage rig;
        bool isGuideOpen = false;
        const auto point = [&] {
            rig.window.releaseAt(rig.page, {1.0f, 1.0f}, rig.time += 1000);
            if (isGuideOpen) // Its sign is left of Cut.
                rig.window.releaseAt(test::find(rig.page, "Cut"), {-14.0f, 22.0f}, rig.time += 1000);
            rig.settle();
        };
        const auto save = [&](const juce::String& name) {
            for (const juce::Point size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
                rig.page.setSize(size.x, size.y);
                rig.settle();
                point();
                const auto file = name + "-" + juce::String{size.x} + "-" + skin.name + ".png";
                CHECK(savePicture(rig.page, juce::File{folder}.getChildFile(file)).wasOk());
            }
        };
        const auto listen = [&rig] {
            constexpr double severalSteps = 0.7;
            rig.hear(severalSteps);
            rig.model.refreshHeardPlayhead();
            rig.settle();
        };
        const auto press = [&rig](const char* text) { rig.click(rig.placeOf(rig.button(text))); };
        for (int step = 0; step < stepCount; step += 4) {
            rig.put(0, step, Note{.pitch = Pitch{36}});
            rig.put(2, step + 2, Note{.pitch = Pitch{60 + step / 4}});
        }
        rig.saveOpenSongAs("Night bus");
        press("B");
        for (int step = 0; step < stepCount; step += 8)
            rig.put(1, step, Note{.pitch = Pitch{48 + step / 8}});
        press("A");
        juce::Component::unfocusAllComponents();
        save("1-a-in-view");
        rig.app.workspace.togglePlay();
        listen();
        save("2-a-in-view-and-plays");
        press("B");
        save("3-b-in-view-while-a-plays");
        isGuideOpen = true;
        save("4-with-the-keys");
        isGuideOpen = false;
        rig.app.workspace.togglePlay();
        listen();
        save("5-b-has-taken-over");
        press("Song");
        save("6-with-the-song-window");
    }
    juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
}
