#include "Drawing.h"
#include "ExamplePatterns.h"
#include "TestGrid.h"
#include "core/edit/AutomationCommands.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <vector>

using namespace iconsequence;
using test::drawGrid;

namespace {
using Silent = std::array<bool, trackCount>;

const grid::GridLayout places{layout::areaBounds().grid.withZeroOrigin()};

struct GridWithTracks : test::TestGrid {
    void mute(int track, bool isMuted = true) { change(setMuted(track, isMuted)); }
    void solo(int track, bool isSolo = true) { change(setSolo(track, isSolo)); }
    void change(const Command& command)
    {
        REQUIRE(context.workspace.change(command));
        settle();
    }
    void goBack()
    {
        context.workspace.undo();
        settle();
    }

    Silent marked() const { return grid.shownPicture().isSilent; }
    juce::String spoken() const { return grid.getDescription(); }
    juce::String tooltip(int track) const { return grid.tooltipAt(grid.slotPlaces().trackLabel(track).getCentre()); }
};

Silent all()
{
    Silent every{};
    every.fill(true);
    return every;
}

Silent allBut(std::initializer_list<size_t> heard)
{
    auto silent = all();
    for (const auto track : heard)
        silent[track] = false;
    return silent;
}

Silent only(size_t track)
{
    Silent silent{};
    silent[track] = true;
    return silent;
}

// "Tracks 1, 2 and 4", with every track of the song but these.
juce::String tracksBut(std::initializer_list<int> left)
{
    juce::StringArray numbers;
    for (int number = 1; number <= trackCount; ++number)
        if (std::ranges::find(left, number) == left.end())
            numbers.add(juce::String{number});
    const auto last = numbers[numbers.size() - 1];
    numbers.remove(numbers.size() - 1);
    return "Tracks " + numbers.joinIntoString(", ") + " and " + last;
}

// Tracks 3 and 5 are silent. They have notes and stops, and gaps between them.
grid::GridPicture busyPicture(SlotPosition cursor)
{
    grid::GridPicture picture{.slots = test::busyPattern(), .cursor = cursor, .selection = SlotRect::single(cursor)};
    picture.isSilent[2] = picture.isSilent[4] = true;
    picture.slots.at({2, 6}) = Stop{};
    picture.slots.at({2, 7}) = Empty{};
    return picture;
}

grid::GridPicture withoutSigns(grid::GridPicture picture)
{
    picture.isSilent = {};
    return picture;
}

// Track 2 is muted in the song. The notes on the back change that while the song plays.
struct GridWithNotes : GridWithTracks {
    GridWithNotes()
    {
        mute(1);
        const ControlValue on{std::string{"on"}}, off{std::string{"off"}};
        putNote(2, {{"track.3.mute", on}});
        putNote(4, {{"track.2.mute", off}, {"track.3.mute", off}, {"group.2.mute", on}});
        putNote(6, {{"group.2.mute", off}, {"track.5.solo", on}});
        putNote(8, {{"track.5.solo", off}, {"group.4.solo", on}});
    }
    void putNote(int at, ControlChanges changes)
    {
        const AutomationNote note{.changes = std::move(changes)};
        change(setAutomationNote(context.workspace.shownPlace(), {0, at}, note));
    }
    // Until the middle of this step.
    void playTo(int wanted)
    {
        constexpr int framesPerStep = 5513; // At 120 beats per minute.
        if (!context.workspace.isPlaying())
            context.workspace.togglePlay();
        for (; step < wanted; ++step)
            listen(step < 0 ? framesPerStep / 2 : framesPerStep);
    }

    int step = -1;
};

juce::Image part(const juce::Image& image, juce::Rectangle<float> area, float scale)
{
    return image.getClippedImage((area * scale).getSmallestIntegerContainer());
}

float contrast(juce::Colour one, juce::Colour other)
{
    const auto lightness = [](juce::Colour colour) {
        const auto linear = [](float c) { return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f); };
        return 0.2126f * linear(colour.getFloatRed()) + 0.7152f * linear(colour.getFloatGreen()) +
               0.0722f * linear(colour.getFloatBlue());
    };
    const auto [dark, bright] = std::minmax({lightness(one), lightness(other)});
    return (bright + 0.05f) / (dark + 0.05f);
}

// The strongest contrast between two pixels.
float strongestContrast(const juce::Image& image)
{
    auto darkest = juce::Colours::white, brightest = juce::Colours::black;
    for (int y = 0; y < image.getHeight(); ++y)
        for (int x = 0; x < image.getWidth(); ++x) {
            const auto colour = image.getPixelAt(x, y);
            darkest = colour.getPerceivedBrightness() < darkest.getPerceivedBrightness() ? colour : darkest;
            brightest = colour.getPerceivedBrightness() > brightest.getPerceivedBrightness() ? colour : brightest;
        }
    return contrast(darkest, brightest);
}

bool areSame(const juce::Image& one, const juce::Image& other)
{
    REQUIRE(one.getBounds() == other.getBounds());
    for (int y = 0; y < one.getHeight(); ++y)
        for (int x = 0; x < one.getWidth(); ++x)
            if (one.getPixelAt(x, y) != other.getPixelAt(x, y))
                return false;
    return true;
}
} // namespace

TEST_CASE("the grid marks every track that mute or solo silences, and says why")
{
    GridWithTracks t;
    CHECK(t.marked() == Silent{});
    CHECK(t.spoken().isEmpty());
    CHECK(t.tooltip(2).isEmpty());

    t.mute(2);
    CHECK(t.marked() == only(2));
    CHECK(t.spoken() == "Track 3 is muted.");
    CHECK(t.tooltip(2) == "Track 3 is muted.");
    CHECK(t.tooltip(3).isEmpty());

    t.solo(4);
    CHECK(t.marked() == allBut({4}));
    CHECK(t.spoken() == "Track 3 is muted, and another track is on solo. " + tracksBut({3, 5}) +
                            " are silent because another track is on solo.");
    CHECK(t.tooltip(0) == "Track 1 is silent because another track is on solo.");
    CHECK(t.tooltip(2) == "Track 3 is muted, and another track is on solo.");
    CHECK(t.tooltip(4).isEmpty());

    t.solo(2); // Mute wins.
    CHECK(t.marked() == allBut({4}));
    CHECK(t.spoken() == "Track 3 is muted. " + tracksBut({3, 5}) + " are silent because another track is on solo.");
    CHECK(t.tooltip(2) == "Track 3 is muted.");

    t.solo(4, false);
    CHECK(t.marked() == all());
    CHECK(t.spoken() == "Track 3 is muted. " + tracksBut({3}) + " are silent because another track is on solo.");

    t.mute(2, false);
    CHECK(t.marked() == allBut({2}));
    t.solo(2, false);
    CHECK(t.marked() == Silent{});
    CHECK(t.spoken().isEmpty());
    CHECK(t.tooltip(0).isEmpty());

    t.mute(2);
    t.mute(3);
    t.solo(4);
    CHECK(t.marked() == allBut({4}));
    CHECK(t.spoken() == "Tracks 3 and 4 are muted, and another track is on solo. " + tracksBut({3, 4, 5}) +
                            " are silent because another track is on solo.");
}

TEST_CASE("the grid also marks tracks that are silent together with others, and says so")
{
    GridWithTracks t;
    t.change(setTrackGroupMuted(1, true));
    CHECK(t.marked() == allBut({0, 1, 2, 3, 8, 9, 10, 11, 12, 13, 14, 15}));
    CHECK(t.spoken() == "Tracks 5-8 are muted together.");
    CHECK(t.tooltip(4) == "Track 5 is muted together with tracks 5-8.");
    CHECK(t.tooltip(3).isEmpty());

    t.mute(6);
    CHECK(t.tooltip(6) == "Track 7 is muted, also together with tracks 5-8.");
    CHECK(t.spoken() == "Track 7 is muted. Tracks 5-8 are muted together.");
    t.solo(5); // Mute wins, also over a solo of its own.
    CHECK(t.marked() == all());
    CHECK(t.tooltip(5) == "Track 6 is muted together with tracks 5-8.");
    CHECK(t.tooltip(6) == "Track 7 is muted, also together with tracks 5-8, and another track is on solo.");
    CHECK(t.tooltip(0) == "Track 1 is silent because another track is on solo.");
    CHECK(t.spoken() == "Track 7 is muted, and another track is on solo. Tracks 5-8 are muted together. " +
                            tracksBut({6, 7}) + " are silent because another track is on solo.");

    t.change(setTrackGroupMuted(1, false));
    CHECK(t.marked() == allBut({5}));
    CHECK(t.tooltip(6) == "Track 7 is muted, and another track is on solo.");
    t.change(setTrackGroupSolo(3, true));
    CHECK(t.marked() == allBut({5, 12, 13, 14, 15}));
    t.goBack();
    CHECK(t.marked() == allBut({5}));

    t.solo(5, false);
    t.mute(6, false);
    t.change(setTrackGroupVolume(1, Volume{0}));
    CHECK(t.marked() == Silent{});
    CHECK(t.spoken().isEmpty());
}

TEST_CASE("the signs follow Undo, Redo and another song")
{
    GridWithTracks t;
    t.mute(1);
    t.mute(6);
    CHECK(t.spoken() == "Tracks 2 and 7 are muted.");
    t.goBack();
    CHECK(t.marked() == only(1));
    CHECK(t.spoken() == "Track 2 is muted.");
    t.context.workspace.redo();
    t.settle();
    CHECK(t.spoken() == "Tracks 2 and 7 are muted.");

    auto other = makeNewSong();
    other.tracks[5].solo = true;
    REQUIRE(t.context.workspace.openSong(other).ok());
    t.settle();
    CHECK(t.marked() == allBut({5}));
    CHECK(t.tooltip(1) == "Track 2 is silent because another track is on solo.");

    REQUIRE(t.context.workspace.openSong(makeNewSong()).ok());
    t.settle();
    CHECK(t.marked() == Silent{});
    CHECK(t.spoken().isEmpty());
}

TEST_CASE("a grid that opens with silent tracks marks them from the start")
{
    GridWithTracks t;
    t.mute(3);
    GridArea another{t.context};
    CHECK(another.shownPicture().isSilent == only(3));
    CHECK(another.getDescription() == "Track 4 is muted.");
}

TEST_CASE("the signs stay while the song plays, and while a note is dragged")
{
    GridWithTracks t;
    t.put({3, 4}, Note{});
    t.mute(3);
    t.context.workspace.togglePlay();
    t.listen(3 * 5513);
    CHECK(t.marked() == only(3));
    t.finger.press(t.centreOf({3, 4}));
    t.finger.dragTo(t.centreOf({5, 9}));
    CHECK(t.marked() == only(3));
    t.finger.release();
    CHECK(t.marked() == only(3));
}

TEST_CASE("while the song plays, the signs follow the notes that change MUTE and SOLO, and after Stop the song")
{
    GridWithNotes t;
    CHECK(t.marked() == only(1));
    t.playTo(1);
    CHECK(t.marked() == only(1));
    CHECK(t.spoken() == "Track 2 is muted.");

    t.playTo(2);
    CHECK(t.marked() == allBut({0, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15}));
    CHECK(t.spoken() == "Tracks 2 and 3 are muted.");
    CHECK(t.tooltip(2) == "Track 3 is muted.");

    t.playTo(4);
    CHECK(t.marked() == allBut({0, 1, 2, 3, 8, 9, 10, 11, 12, 13, 14, 15}));
    CHECK(t.spoken() == "Tracks 5-8 are muted together.");
    CHECK(t.tooltip(1).isEmpty());

    t.playTo(6);
    CHECK(t.marked() == allBut({4}));
    CHECK(t.tooltip(1) == "Track 2 is silent because another track is on solo.");

    t.playTo(8);
    CHECK(t.marked() == allBut({12, 13, 14, 15}));

    t.context.workspace.togglePlay();
    t.listen(1);
    CHECK(t.marked() == only(1));
    CHECK(t.spoken() == "Track 2 is muted.");
    CHECK(t.tooltip(1) == "Track 2 is muted.");
    CHECK(t.tooltip(2).isEmpty());
}

TEST_CASE("a change of MUTE by hand is marked at once while the song plays")
{
    GridWithNotes t;
    t.playTo(2);
    REQUIRE(t.tooltip(2) == "Track 3 is muted.");
    t.mute(1, false);
    CHECK(t.marked() == only(2));
    CHECK(t.spoken() == "Track 3 is muted.");
    t.mute(5);
    CHECK(t.spoken() == "Tracks 3 and 6 are muted.");
}

TEST_CASE("beside a note on the controls, the signs show the song while it stands still, and what is heard in play")
{
    GridWithNotes t;
    auto& workspace = t.context.workspace;
    workspace.showSide(PatternSide::automation);
    workspace.tapSlot({0, 2});
    t.settle();
    REQUIRE(workspace.songOnControls().tracks[2].mute);
    CHECK(t.marked() == only(1));
    workspace.setArmed(true);
    REQUIRE(workspace.isArmed());
    t.settle();
    CHECK(t.marked() == only(1));
    CHECK(t.spoken() == "Track 2 is muted.");

    t.playTo(4);
    REQUIRE(workspace.isArmed());
    CHECK(t.spoken() == "Tracks 5-8 are muted together.");
    CHECK(t.tooltip(5) == "Track 6 is muted together with tracks 5-8.");
}

TEST_CASE("only the number of a silent track has a tooltip")
{
    GridWithTracks t;
    t.mute(0);
    CHECK(t.tooltip(0).isNotEmpty());
    CHECK(t.grid.tooltipAt(t.centreOf({0, 0})).isEmpty());
    CHECK(t.grid.tooltipAt({5, 5}).isEmpty()); // Above the first track.
}

TEST_CASE("the sign can be read at every size, also when the cursor is on the track")
{
    constexpr float enoughForGraphics = 4.5f;
    for (const auto scale : {0.75f, 1.0f, 2.0f}) // 0.75 is the smallest window, 960 x 600.
        for (const auto cursor : {SlotPosition{2, 7}, SlotPosition{0, 0}}) {
            CAPTURE(scale);
            CAPTURE(cursor.track);
            const auto picture = busyPicture(cursor);
            const auto marked = drawGrid(picture, scale), plain = drawGrid(withoutSigns(picture), scale);
            for (const auto track : {2, 4}) {
                const auto label = places.trackLabel(track).reduced(2.0f);
                const auto lowerHalf = label.withTrimmedTop(label.getHeight() / 2);
                CHECK(strongestContrast(part(marked, lowerHalf, scale)) > enoughForGraphics);
                CHECK(strongestContrast(part(marked, lowerHalf.withLeft(label.getCentreX() + 1.0f), scale)) >
                      enoughForGraphics); // The cross, without the loudspeaker.
                CHECK(strongestContrast(part(marked, label.withBottom(label.getCentreY()), scale)) >
                      enoughForGraphics); // The number.
            }
            for (const auto track : {0, 1, 3, 5, 6, 7})
                CHECK(areSame(part(marked, places.trackLabel(track).reduced(1.0f), scale),
                              part(plain, places.trackLabel(track).reduced(1.0f), scale)));
        }
}

TEST_CASE("a silent track fades to half its strength for MUTE and for SOLO of another track, and comes back")
{
    GridWithTracks t;
    for (int track = 0; track < trackCount; track += 2) {
        t.put({track, 3}, Note{});
        t.put({track, 9}, Stop{});
    }
    t.context.workspace.select(SlotRect::single(test::lastSlot));
    t.settle();
    const auto draw = [&] { return t.grid.createComponentSnapshot(t.grid.getLocalBounds()); };
    const auto atFirst = draw(), half = test::atHalfStrength(atFirst);
    const auto checkRows = [&](const Silent& silent) {
        const auto now = draw();
        for (int track = 0; track < trackCount - 2; ++track) { // The frame of the cursor is around the last one.
            CAPTURE(track);
            const auto behindPlayhead = SlotRect::spanning({track, 2}, {track, stepCount - 1}); // It waits at 0.
            const auto row = places.slots(behindPlayhead).reduced(0, 1.0f);
            const auto& expected = silent[static_cast<size_t>(track)] ? half : atFirst;
            CHECK(test::largestDifference(part(now, row, 1.0f), part(expected, row, 1.0f)) <= 2); // From rounding.
        }
    };
    t.mute(2);
    checkRows(only(2));
    t.mute(2, false);
    checkRows({});
    t.solo(4);
    checkRows(allBut({4}));
    t.context.workspace.togglePlay();
    t.solo(6);
    t.mute(4);
    checkRows(allBut({6}));
    t.context.workspace.togglePlay();
    t.settle();
    t.mute(4, false);
    t.solo(4, false);
    t.solo(6, false);
    checkRows({});
}

TEST_CASE("on a silent track, the selection, the cursor and the playhead keep their strength")
{
    const SlotRect selection{.track = 1, .step = 5, .tracks = 3, .steps = 6};
    grid::GridPicture picture{.slots = {}, .cursor = {2, 5}, .selection = selection};
    picture.playheadStep = 20;
    picture.playheadStyle = PlayheadStyle::box;
    const auto plain = drawGrid(picture);
    picture.isSilent = all();
    const auto silent = drawGrid(picture);

    int ofFrames = 0, ofPlayhead = 0;
    const auto area = places.allSlots().toNearestInt(); // The sign is beside it, on the number of the cursor's track.
    for (int y = area.getY(); y < area.getBottom(); ++y)
        for (int x = area.getX(); x < area.getRight(); ++x)
            if (const auto colour = plain.getPixelAt(x, y);
                colour == look::colour::active || colour == look::colour::playhead) {
                ++(colour == look::colour::active ? ofFrames : ofPlayhead);
                if (silent.getPixelAt(x, y) != colour)
                    FAIL_CHECK("at ", x, ", ", y);
            }
    CHECK(ofFrames > 500);
    CHECK(ofPlayhead > 500);

    for (const auto step : {6, 9}) { // In a bright beat and in a dark one.
        const auto middle = places.slot({2, step}).getCentre().toInt();
        const auto cell = step == 9 ? look::colour::slotBright : look::colour::slotDark;
        const auto tint = look::colour::active.withAlpha(0.3f);
        const auto expected = cell.interpolatedWith(look::colour::panel, 0.5f).overlaidWith(tint);
        const auto shown = silent.getPixelAt(middle.x, middle.y);
        CHECK(std::abs(shown.getRed() - expected.getRed()) <= 2);
        CHECK(std::abs(shown.getGreen() - expected.getGreen()) <= 2);
        CHECK(std::abs(shown.getBlue() - expected.getBlue()) <= 2);
    }
}

TEST_CASE("pictures of silent tracks, in the smallest window, the usual one and on a sharp screen")
{
    auto picture = busyPicture({2, 7});
    picture.playheadStep = 12;
    auto withCursorElsewhere = busyPicture({5, 9});
    withCursorElsewhere.isSilent = allBut({0});
    for (const auto& [scale, name] :
         {std::pair{0.75f, "silent-smallest"}, {1.0f, "silent-usual"}, {2.0f, "silent-sharp"}})
        test::keepToLookAt(test::stacked({drawGrid(picture, scale), drawGrid(withCursorElsewhere, scale)}), name);
}
