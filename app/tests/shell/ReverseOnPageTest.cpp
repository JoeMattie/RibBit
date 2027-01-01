// The button that plays the song backwards, on the page of the app.

#include "../ButtonLook.h"
#include "PageWithButtons.h"
#include "controls/ToolButton.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {
constexpr int lastStep = stepCount - 1;

struct Page : PageWithButtons {
    Page()
    {
        openTwoColumns();
        song = app.editor.song();
        app.toggles.set(Toggle::tapMovesPlayhead, true);
        app.toggles.set(Toggle::playFromPatternStart, false);
    }

    void press()
    {
        clickButton("Reverse");
        isOn = !isOn;
        CHECK(workspace.isReversed() == isOn);
        CHECK(button.getToggleState() == isOn);
    }

    /// Plays, and hears the first moment of the first step.
    PlayPosition playFrom(const PlayPosition& waiting)
    {
        workspace.showPlace(waiting.place.value());
        workspace.tapSlot({start.track, waiting.step});
        workspace.togglePlay();
        run(1);
        const auto begun = app.engine.playhead().position;
        workspace.togglePlay();
        run(1);
        return begun;
    }

    int step() { return app.engine.playhead().position.step; }

    ToolButton& button = find<ToolButton>(page, "Reverse");
    bool isOn = false;
};

juce::MemoryBlock bytesOf(const juce::Image& image)
{
    juce::MemoryOutputStream bytes;
    juce::PNGImageFormat{}.writeImageToStream(image, bytes);
    return bytes.getMemoryBlock();
}
} // namespace

TEST_CASE("Reverse turns the playhead around where it is, and once more forwards")
{
    Page rig;
    CHECK_FALSE(rig.button.getToggleState());
    rig.workspace.tapSlot({0, 0});
    rig.workspace.togglePlay();
    rig.run(Rig::framesPerStep * 13 / 2); // To the middle of step 7.
    CHECK(rig.step() == 6);
    rig.press();
    rig.runSteps(3);
    CHECK(rig.step() == 3);
    rig.press();
    rig.runSteps(4);
    CHECK(rig.step() == 7);
    CHECK(rig.workspace.isPlaying());
}

TEST_CASE("with Reverse on, Play begins where the playhead waits, or at the end")
{
    Page rig;
    const int last = static_cast<int>(rig.song.order.size()) - 1;
    REQUIRE(last > 0);
    rig.press();
    CHECK(rig.playFrom({0, 9}) == PlayPosition{0, 9});
    CHECK(rig.playFrom({0, 0}) == PlayPosition{last, lastStep}); // Nothing stands before the start of the song.
    CHECK(rig.playFrom({1, 0}) == PlayPosition{1, 0});
    rig.workspace.setLooping(true);
    CHECK(rig.playFrom({1, 0}) == PlayPosition{1, lastStep});
    rig.app.toggles.set(Toggle::playFromPatternStart, true);
    CHECK(rig.playFrom({1, 9}) == PlayPosition{1, lastStep});
    CHECK(rig.playFrom({0, 0}) == PlayPosition{0, lastStep});
    rig.workspace.setLooping(false);
    CHECK(rig.playFrom({0, 0}) == PlayPosition{last, lastStep});
    CHECK(rig.playFrom({0, 9}) == PlayPosition{0, lastStep});
    rig.press();
    CHECK(rig.playFrom({1, 9}) == PlayPosition{1, 0});
}

TEST_CASE("while the song plays backwards, To start goes to the end of what plays")
{
    Page rig;
    Song song = rig.song;
    song.order.push_back({.patterns = song.order[0].patterns});
    REQUIRE(rig.workspace.openSong(song).ok());
    deliverMessages();
    int end = 2;
    SUBCASE("of the song") {}
    SUBCASE("of the song, also with a group while Loop is off") { rig.workspace.setGroup(PlaceRange{0, 1}); }
    SUBCASE("of the pattern that Loop repeats")
    {
        rig.workspace.setLooping(true);
        end = 1;
    }
    SUBCASE("of the group that Loop repeats")
    {
        rig.workspace.setGroup(PlaceRange{0, 1});
        rig.workspace.setLooping(true);
        end = 1;
    }
    rig.press();
    rig.workspace.showPlace(1);
    rig.workspace.tapSlot({Page::start.track, 9});
    rig.workspace.togglePlay();
    rig.run(Rig::framesPerStep / 2);
    REQUIRE(rig.app.engine.playhead().position == PlayPosition{1, 9});

    rig.clickButton("Back to start");
    for (int step = lastStep; step > lastStep - 3; --step) {
        rig.runSteps(1);
        CHECK(rig.app.engine.playhead().position == PlayPosition{end, step});
        CHECK(rig.workspace.shownPlace() == end);
    }
    CHECK(rig.workspace.isPlaying());
}

TEST_CASE("with Reverse on, To start goes to the first step while the song stands still, and Play begins at the end")
{
    Page rig;
    const int last = static_cast<int>(rig.song.order.size()) - 1;
    rig.press();
    rig.workspace.showPlace(last);
    rig.workspace.tapSlot({Page::start.track, 9});
    rig.clickButton("Back to start");
    CHECK(rig.workspace.playhead() == PlayPosition{0, 0});
    CHECK(rig.workspace.shownPlace() == 0);
    rig.workspace.togglePlay();
    rig.run(1);
    CHECK(rig.app.engine.playhead().position == PlayPosition{last, lastStep});
}

TEST_CASE("Reverse changes nothing in the song, makes no Undo step, and stays on for the next song")
{
    Page rig;
    REQUIRE(rig.workspace.openSong(makeNewSong()).ok());
    deliverMessages();
    const auto before = rig.app.editor.snapshot();
    rig.press();
    CHECK(rig.app.editor.snapshot() == before);
    CHECK_FALSE(rig.app.editor.canUndo());

    REQUIRE(rig.workspace.openSong(makeNewSong()).ok());
    deliverMessages();
    CHECK(rig.button.getToggleState());
    CHECK(rig.playFrom({0, 9}) == PlayPosition{0, 9});
    rig.workspace.tapSlot({0, 9});
    rig.workspace.togglePlay();
    rig.runSteps(2);
    rig.run(1);
    CHECK(rig.step() == 7);
}

TEST_CASE("the app starts forwards the next time")
{
    Rig first;
    first.app.workspace.setReverse(Reverse::notes);
    Rig second{std::make_unique<juce::PropertySet>(first.app.settings)};
    CHECK_FALSE(second.app.workspace.isReversed());
    second.app.workspace.togglePlay();
    second.runSteps(3);
    second.run(1);
    CHECK(second.app.engine.playhead().position.step == 3);
}

TEST_CASE("when the engine has no room for it, the direction stays as it was and the page says so")
{
    Page rig;
    rig.fillQueue();
    rig.clickButton("Reverse");
    CHECK_FALSE(rig.workspace.isReversed());
    CHECK_FALSE(rig.button.getToggleState());
    CHECK(find<juce::Component>(rig.page, "Message").isVisible());
    rig.run(1);
    rig.press();
}

TEST_CASE("the triangle of Play points to the left while Reverse is on, and the tooltip says why")
{
    Page rig;
    auto& play = find<ToolButton>(rig.page, "Play");
    const auto looksLike = [&play](Icon icon) {
        ToolButton other{icon, "Play", "Play"};
        other.setSignColour(&look::Skin::ribbitGreen);
        other.setOn(false);
        other.setSize(play.drawnBounds().getWidth(), play.drawnBounds().getHeight());
        return bytesOf(pictureOf(play)) == bytesOf(pictureOf(other));
    };
    CHECK(looksLike(Icon::play));
    rig.press();
    CHECK(looksLike(Icon::playBackwards));
    CHECK_FALSE(looksLike(Icon::play));
    CHECK(play.getTooltip().contains("until you switch off Reverse"));
    rig.press();
    CHECK(looksLike(Icon::play));
    CHECK_FALSE(play.getTooltip().contains("Reverse"));
}

TEST_CASE("Reverse stands between half speed and Options, and is as large as half speed")
{
    Page rig;
    auto& halfSpeed = find<ToolButton>(rig.page, "Half speed");
    const auto& options = find(rig.page, "Options");
    CHECK(rig.button.getX() == halfSpeed.getRight() + 4);
    CHECK(options.getX() == rig.button.getRight() + 4);
    CHECK(rig.button.getY() == halfSpeed.getY());
    CHECK(rig.button.getHeight() == halfSpeed.getHeight());
    CHECK(std::abs(rig.button.getWidth() - halfSpeed.getWidth()) <= 1);
    const auto widthOfWord = juce::GlyphArrangement::getStringWidth(look::font::label(), rig.button.getButtonText());
    CHECK(widthOfWord <= static_cast<float>(rig.button.getWidth() - 6));
}
