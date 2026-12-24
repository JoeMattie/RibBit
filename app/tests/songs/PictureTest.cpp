#include "SongRig.h"

#include "core/edit/SongCommands.h"

#include <chrono>

using namespace iconsequence;
using test::SongRig;

namespace {
// Saves an image for people to look at, when ICONSEQUENCE_PICTURES names a folder.
void keepToLookAt(juce::Component& component, const juce::String& name, float scale = 2.0f)
{
    const auto folder = juce::SystemStats::getEnvironmentVariable("ICONSEQUENCE_PICTURES", {});
    if (folder.isEmpty())
        return;
    const auto image = component.createComponentSnapshot(component.getLocalBounds(), true, scale);
    const auto file = juce::File{folder}.getChildFile(name + ".png");
    file.deleteFile();
    juce::FileOutputStream stream{file};
    REQUIRE(stream.openedOk());
    REQUIRE(juce::PNGImageFormat{}.writeImageToStream(image, stream));
}

// The whole page, in the smallest window that is not scaled down, and in a large one.
void keepWholePage(SongRig& rig, const juce::String& name)
{
    PageView page{rig.model};
    for (const auto& [width, height] : {std::pair{1280, 800}, std::pair{1920, 1200}}) {
        page.setSize(width, height);
        keepToLookAt(page, name + "-" + juce::String(width), 1.0f);
    }
}

std::vector<int> longSong()
{
    std::vector<int> numbers;
    for (int place = 0; place < mostOrderEntries; ++place)
        numbers.push_back(place / 4 % 100);
    return numbers;
}

void play(SongRig& rig, int steps)
{
    rig.app.workspace.togglePlay();
    rig.runSteps(steps);
}
} // namespace

TEST_CASE("pictures to check by eye")
{
    const look::AppLookAndFeel appLook;
    juce::LookAndFeel::setDefaultLookAndFeel(const_cast<look::AppLookAndFeel*>(&appLook));

    SUBCASE("a new song")
    {
        SongRig rig;
        keepToLookAt(rig.area, "new-song");
        keepWholePage(rig, "page-new-song");
    }
    SUBCASE("a long song")
    {
        SongRig rig(longSong());
        rig.app.workspace.showPattern(test::numbered(62), 250);
        rig.deliverChanges();
        keepToLookAt(rig.area, "long-song");
    }
    SUBCASE("a selected group while playing")
    {
        SongRig rig({0, 1, 1, 2, 3, 1, 4, 5});
        rig.tap(1);
        rig.selectGroup(3, 5);
        play(rig, 20);
        keepToLookAt(rig.area, "group-while-playing");
        rig.app.workspace.setLooping(true);
        keepToLookAt(rig.area, "loop-while-playing");
        keepWholePage(rig, "page-while-playing");
    }
    SUBCASE("a looped group")
    {
        SongRig rig({0, 1, 1, 2, 3, 1, 4, 5});
        rig.strip.show({.order = patternsInOrder(rig.app.editor.song()),
                        .shownPlace = 4,
                        .playing = songs::StripState::Playing{.place = 4, .soFar = 0.6f},
                        .group = PlaceRange{3, 5},
                        .looped = PlaceRange{3, 5}});
        keepToLookAt(rig.area, "looped-group");
    }
    SUBCASE("a box being dragged")
    {
        SongRig rig({0, 1, 1, 2, 3, 1, 4, 5});
        rig.mouse.press(rig.middleOf(1));
        rig.mouse.dragTo(rig.middleOf(4) + juce::Point{9.0f, 0.0f});
        keepToLookAt(rig.area, "dragging");
        rig.mouse.release();
    }
    SUBCASE("the box that plays is dragged elsewhere")
    {
        SongRig rig({0, 1, 2, 3, 1, 4});
        play(rig, 12);
        keepWholePage(rig, "page-before-the-drag");
        rig.drag(0, 3);
        keepWholePage(rig, "page-just-dropped");
        rig.runSteps(1);
        keepWholePage(rig, "page-one-step-after-the-drag");
    }
    SUBCASE("choosing a group")
    {
        SongRig rig({0, 1, 2, 3});
        rig.press("Group");
        rig.tap(2);
        keepToLookAt(rig.area, "choosing-the-last");
    }
    juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
}

TEST_CASE("the strip stays quick with 500 positions while playing")
{
    using Clock = std::chrono::steady_clock;
    const auto milliseconds = [](Clock::duration time) {
        return std::chrono::duration<double, std::milli>(time).count();
    };
    constexpr double oneScreenRefresh = 1000.0 / 60.0;
    constexpr int steps = 4 * stepCount;
    constexpr float scale = 2.0f; // A sharp screen, or a 4K window

    SongRig rig(longSong());
    juce::Image image{juce::Image::RGB, rig.area.getWidth() * 2, rig.area.getHeight() * 2, true};
    juce::Graphics g{image};
    g.addTransform(juce::AffineTransform::scale(scale));
    rig.app.workspace.togglePlay();

    const auto firstStart = Clock::now();
    rig.area.paintEntireComponent(g, true); // Loads the fonts too, once for each start of the app.
    const auto first = Clock::now() - firstStart;

    // Draws the whole area each time. The app draws less: only the boxes that changed.
    Clock::duration updating{}, drawing{}, slowest{};
    for (int step = 0; step < steps; ++step) {
        const auto start = Clock::now();
        rig.runSteps(1); // Makes the sound too, and tells the strip.
        const auto updated = Clock::now();
        rig.area.paintEntireComponent(g, true);
        const auto drawn = Clock::now();
        updating += updated - start;
        drawing += drawn - updated;
        slowest = std::max(slowest, drawn - updated);
    }
    const auto editStart = Clock::now();
    rig.press("Delete");
    rig.undo();
    const auto edited = Clock::now() - editStart;

    MESSAGE("500 positions, average of ", steps, " steps: ", milliseconds(updating) / steps,
            " ms to make one step of sound and update, ", milliseconds(drawing) / steps,
            " ms to draw the whole area, slowest ", milliseconds(slowest), " ms. The first time: ", milliseconds(first),
            " ms. Delete and undo together: ", milliseconds(edited), " ms");
    CHECK(milliseconds(drawing) / steps < oneScreenRefresh);
}
