#include "Drawing.h"
#include "ExamplePatterns.h"
#include "TestGrid.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <iostream>
#include <vector>

using namespace iconsequence;

namespace {
constexpr double sampleRate = 48000;
constexpr int blockFrames = 120; // 2.5 ms, so that every time below is a whole number of blocks.
constexpr double stepSeconds = 0.125;

// The grid with its line, played in made-up time and without a delay.
struct Playing : test::TestGrid {
    Playing()
    {
        openBusyPattern();
        grid.setVisible(true);
        context.engine.prepare(sampleRate, blockFrames);
    }

    void play() { context.workspace.togglePlay(); }

    // Lets this much sound be made and heard, and refreshes the screen.
    void hear(double seconds)
    {
        for (const auto until = time + seconds; time < until - 0.001; time += blockFrames / sampleRate) {
            std::vector<float> left(blockFrames), right(blockFrames);
            context.engine.process(left.data(), right.data(), blockFrames, clock());
            model.refreshHeardPlayhead();
        }
        follow();
    }

    void follow() { grid.playheadLine().follow(clock()); }

    LineMotion::Clock::time_point clock() const
    {
        const std::chrono::duration<double> sinceStart{1000 + time};
        return LineMotion::Clock::time_point{std::chrono::duration_cast<LineMotion::Clock::duration>(sinceStart)};
    }

    float leftEdgeOf(int step) const { return grid.slotPlaces().slot({0, step}).getX(); }
    std::optional<float> lineX() { return grid.playheadLine().x(); }

    double time = 0;
};

// Collects what would be drawn again in a window.
class RedrawnAreas final : public juce::CachedComponentImage {
public:
    explicit RedrawnAreas(juce::Component& componentToWatch) : watched(componentToWatch) {}

    void paint(juce::Graphics& g) override { watched.paintEntireComponent(g, true); }
    bool invalidateAll() override { return invalidate(watched.getLocalBounds()); }
    bool invalidate(const juce::Rectangle<int>& area) override
    {
        areas.add(area);
        return true;
    }
    void releaseResources() override {}

    juce::RectangleList<int> areas;

private:
    juce::Component& watched;
};

RedrawnAreas& watchRedrawing(juce::Component& component)
{
    auto* areas = new RedrawnAreas{component};
    component.setCachedComponentImage(areas); // Which owns it from now on.
    return *areas;
}

int sizeOf(const juce::RectangleList<int>& areas)
{
    int size = 0;
    for (const auto& area : areas)
        size += area.getWidth() * area.getHeight();
    return size;
}

// The columns that are white from the top of the slots to the bottom.
juce::Range<int> whiteColumns(const juce::Image& image, juce::Rectangle<int> slots)
{
    juce::Range<int> columns;
    for (int x = 0; x < image.getWidth(); ++x) {
        bool isWhite = true;
        for (int y = slots.getY(); y < slots.getBottom() && isWhite; ++y)
            isWhite = image.getPixelAt(x, y).getPerceivedBrightness() > 0.95f;
        if (isWhite)
            columns = columns.isEmpty() ? juce::Range<int>{x, x + 1} : columns.getUnionWith({x, x + 1});
    }
    return columns;
}

constexpr std::array everyStyle{PlayheadStyle::line, PlayheadStyle::box, PlayheadStyle::dash};

bool isGreen(juce::Colour colour)
{
    const auto green = look::colour::active;
    return std::abs(colour.getRed() - green.getRed()) <= 2 && std::abs(colour.getGreen() - green.getGreen()) <= 2 &&
           std::abs(colour.getBlue() - green.getBlue()) <= 2;
}

juce::Rectangle<int> aroundSlot(const grid::GridLayout& places, SlotPosition slot)
{
    return places.slot(slot).toNearestInt().expanded(4);
}

// The bright pixels of the frame around a selected slot when no playhead is near. The cursor is far away, because the
// number of its track is as green, and its round corners would count as well.
std::vector<juce::Point<int>> wholeFrame(const grid::GridLayout& places, SlotPosition slot)
{
    const SlotPosition farAway{(slot.track + trackCount / 2) % trackCount, (slot.step + stepCount / 2) % stepCount};
    const auto image = test::drawGrid({.slots = {}, .cursor = farAway, .selection = SlotRect::single(slot)});
    std::vector<juce::Point<int>> pixels;
    const auto area = aroundSlot(places, slot);
    for (int y = area.getY(); y < area.getBottom(); ++y)
        for (int x = area.getX(); x < area.getRight(); ++x)
            if (isGreen(image.getPixelAt(x, y)))
                pixels.emplace_back(x, y);
    return pixels;
}

// How many bright pixels of the frame around the selected slot something else covers.
int gapsInFrame(Playing& t, SlotPosition selected, const std::vector<juce::Point<int>>& frame)
{
    const auto area = aroundSlot(t.grid.slotPlaces(), selected);
    const auto image = t.grid.createComponentSnapshot(area);
    return static_cast<int>(std::ranges::count_if(frame, [&](juce::Point<int> pixel) {
        const auto place = pixel - area.getTopLeft();
        return !isGreen(image.getPixelAt(place.x, place.y));
    }));
}
} // namespace

TEST_CASE("the line is a thin white one over all tracks, at the left edge of the step that starts")
{
    Playing t;
    t.play();
    t.hear(8 * stepSeconds);
    REQUIRE(t.lineX());
    CHECK(*t.lineX() == doctest::Approx(t.leftEdgeOf(8)).epsilon(0.001));

    const auto image = t.grid.createComponentSnapshot(t.grid.getLocalBounds());
    const auto white = whiteColumns(image, t.grid.slotPlaces().allSlots().toNearestInt());
    CHECK(white.getStart() == static_cast<int>(t.leftEdgeOf(8)) - 1);
    CHECK(white.getLength() == 2);
}

TEST_CASE("while Reverse is on, the line waits at the right edge of its step and goes to the left")
{
    Playing t;
    t.context.toggles.set(Toggle::tapMovesPlayhead, true);
    t.context.toggles.set(Toggle::playFromPatternStart, false);
    t.context.workspace.tapSlot({0, 5});
    CHECK(*t.lineX() == doctest::Approx(t.leftEdgeOf(5)));
    t.context.workspace.setReverse(Reverse::notes);
    CHECK(*t.lineX() == doctest::Approx(t.leftEdgeOf(6)));
    t.play();
    t.hear(2 * stepSeconds);
    CHECK(*t.lineX() == doctest::Approx(t.leftEdgeOf(4)).epsilon(0.001));
}

TEST_CASE("the line glides from step to step")
{
    Playing t;
    t.play();
    t.hear(0.01);
    auto before = *t.lineX();
    for (int part = 1; part < 100; ++part) {
        t.hear(0.01);
        const auto moved = *t.lineX() - before;
        CHECK(moved == doctest::Approx(39 * 0.01 / stepSeconds).epsilon(0.02));
        before = *t.lineX();
    }
}

TEST_CASE("on a fast screen the line moves at every second or third refresh, always at the same rhythm")
{
    using Screen = std::pair<int, int>; // Refreshes per second, and per movement of the line.
    for (const auto& [perSecond, perMove] :
         {Screen{60, 1}, {75, 1}, {100, 1}, {120, 2}, {144, 2}, {165, 2}, {240, 3}}) {
        CAPTURE(perSecond);
        juce::Random dice{1};
        MovePace pace;
        for (int refresh = 0; refresh < 500; ++refresh) {
            const auto inexact = (dice.nextDouble() - 0.5) * 0.0006;
            CHECK(pace.isTimeToMove(1 + refresh / static_cast<double>(perSecond) + inexact) ==
                  (refresh % perMove == 0));
        }
    }
}

TEST_CASE("the line goes on when the window moves to a screen that counts its time from later")
{
    MovePace pace;
    CHECK(pace.isTimeToMove(500));
    CHECK(pace.isTimeToMove(3));
    CHECK_FALSE(pace.isTimeToMove(3.005));
}

TEST_CASE("while nothing plays, the line waits at the start of the step where the playhead is")
{
    Playing t;
    CHECK(t.lineX() == t.leftEdgeOf(0));
    t.play();
    t.hear(5.6 * stepSeconds);
    CHECK(*t.lineX() > t.leftEdgeOf(5) + 10);
    t.play();
    CHECK(t.lineX() == t.leftEdgeOf(5));
    t.hear(1);
    CHECK(t.lineX() == t.leftEdgeOf(5));
    t.context.workspace.backToStart();
    CHECK(t.lineX() == t.leftEdgeOf(0));
}

TEST_CASE("after Stop and Play on the same step, the line waits at its start until the new Play is heard")
{
    Playing t;
    t.play();
    t.hear(0.5 * stepSeconds);
    REQUIRE(*t.lineX() > t.leftEdgeOf(0) + 10);
    t.play();
    t.play();
    for (int refresh = 0; refresh < 3; ++refresh) { // The sound from before is still on its way to the ears.
        t.time += 0.01;
        t.follow();
        CHECK(t.lineX() == t.leftEdgeOf(0));
    }
    t.hear(0.5 * stepSeconds);
    CHECK(*t.lineX() > t.leftEdgeOf(0) + 10);
}

TEST_CASE("the line is hidden while another column is on screen")
{
    Playing t;
    const auto other = t.addColumn();
    t.play();
    t.hear(2.5 * stepSeconds);
    REQUIRE(t.lineX());
    t.context.workspace.showPlace(other);
    CHECK_FALSE(t.lineX());
    t.hear(stepSeconds);
    CHECK_FALSE(t.lineX());
    t.context.workspace.showPlace(0);
    CHECK(*t.lineX() == doctest::Approx((t.leftEdgeOf(3) + t.leftEdgeOf(4)) / 2).epsilon(0.01));
}

TEST_CASE("the line, the box and the dash take turns, also during playback")
{
    Playing t;
    t.play();
    t.hear(4.5 * stepSeconds);
    CHECK(t.lineX());
    CHECK_FALSE(t.grid.shownPicture().playheadStep);
    for (const auto style : {PlayheadStyle::box, PlayheadStyle::dash}) {
        t.context.toggles.setPlayheadStyle(style);
        CHECK_FALSE(t.lineX());
        CHECK(t.grid.shownPicture().playheadStyle == style);
        CHECK(t.grid.shownPicture().playheadStep == 4);
    }
    t.hear(stepSeconds);
    CHECK_FALSE(t.lineX());
    CHECK(t.grid.shownPicture().playheadStep == 5);
    t.context.toggles.setPlayheadStyle(PlayheadStyle::line);
    CHECK_FALSE(t.grid.shownPicture().playheadStep);
    CHECK(*t.lineX() == doctest::Approx((t.leftEdgeOf(5) + t.leftEdgeOf(6)) / 2).epsilon(0.01));
}

TEST_CASE("the frame of the selected slot is whole while a playhead stands beside it, and the playhead is in sight")
{
    Playing t;
    const auto& places = t.grid.slotPlaces();
    for (const int step : {0, 9, 20}) {
        t.context.workspace.backToStart();
        if (step > 0) {
            t.play();
            t.hear((step + 0.5) * stepSeconds);
            t.play();
        }
        for (const auto style : everyStyle)
            for (const SlotPosition selected : {SlotPosition{0, step}, {4, step}, {4, std::max(step - 1, 0)}}) {
                CAPTURE(static_cast<int>(style));
                CAPTURE(selected.track);
                CAPTURE(selected.step);
                CAPTURE(step);
                t.context.toggles.setPlayheadStyle(style);
                t.context.workspace.select(SlotRect::single(selected));
                const auto frame = wholeFrame(places, selected);
                REQUIRE(frame.size() > 150); // Two sides of about 40 and two of about 25, most of them two pixels wide.
                CHECK(gapsInFrame(t, selected, frame) == 0);

                const auto image = t.grid.createComponentSnapshot(t.grid.getLocalBounds());
                if (style == PlayheadStyle::dash) {
                    const auto dash = places.header(step).getCentre().toInt();
                    CHECK(image.getPixelAt(dash.x, dash.y) == look::colour::focus);
                    continue;
                }
                for (const int track : {selected.track, 6}) { // Thinner beside the frame, but still there.
                    const auto row = places.slots(SlotRect::wholeTrack(track)).toNearestInt().reduced(0, 8);
                    CHECK(whiteColumns(image, row).getLength() >= (track == 6 ? 2 : 1));
                }
            }
    }
}

TEST_CASE("the frame of the selected slot stays whole while a playhead moves over it")
{
    for (const auto style : everyStyle)
        for (const SlotPosition selected : {SlotPosition{0, 0}, {3, 9}}) {
            CAPTURE(static_cast<int>(style));
            CAPTURE(selected.step);
            Playing t;
            const auto frame = wholeFrame(t.grid.slotPlaces(), selected);
            t.context.toggles.setPlayheadStyle(style);
            t.context.workspace.select(SlotRect::single(selected));
            t.play();
            if (selected.step > 0)
                t.hear((selected.step - 0.1) * stepSeconds);
            for (int part = 0; part < 60; ++part) { // Past both sides of the slot, less than a pixel at a time.
                CAPTURE(part);
                CHECK(gapsInFrame(t, selected, frame) == 0);
                t.hear(blockFrames / sampleRate);
            }
        }
}

TEST_CASE("the line on the first step covers no part of a track number")
{
    constexpr float scale = 4.0f;
    Playing t;
    const auto image = test::drawGrid({.slots = {}, .cursor = {0, 9}, .selection = SlotRect::single({0, 9})}, scale);
    REQUIRE(t.lineX() == t.leftEdgeOf(0));
    const auto covered = static_cast<float>(t.grid.playheadLine().coveredArea().getX());
    for (int track = 1; track < trackCount; ++track) { // The label of the first one is lit.
        CAPTURE(track);
        const auto label = t.grid.slotPlaces().trackLabel(track).reduced(0, 4.0f);
        const auto part = (label.withLeft(covered) * scale).toNearestInt();
        REQUIRE_FALSE(part.isEmpty());
        for (int y = part.getY(); y < part.getBottom(); ++y)
            for (int x = part.getX(); x < part.getRight(); ++x)
                CHECK(image.getPixelAt(x, y) == image.getPixelAt(part.getX(), part.getY()));
    }
}

TEST_CASE("the frame around several slots is whole beside the line too")
{
    Playing t;
    t.context.workspace.select({.track = 2, .step = 0, .tracks = 3, .steps = 4});
    const auto selected = t.grid.slotPlaces().slots(t.context.workspace.selection()).toNearestInt();
    const auto withLine = t.grid.createComponentSnapshot(t.grid.getLocalBounds());
    const auto withoutLine = test::drawGrid(t.grid.shownPicture());
    int checked = 0;
    for (int y = selected.getY() + 6; y < selected.getBottom() - 6; ++y)
        for (const int x : {selected.getX() - 3, selected.getX() - 2})
            if (isGreen(withoutLine.getPixelAt(x, y))) {
                CHECK(isGreen(withLine.getPixelAt(x, y)));
                ++checked;
            }
    CHECK(checked > 100);
}

TEST_CASE("a finger reaches the grid through the line")
{
    Playing t;
    const auto onTheLine = t.centreOf({3, 0}).withX(t.leftEdgeOf(0) + 0.5f);
    CHECK(t.grid.getComponentAt(onTheLine) == &t.grid);
}

TEST_CASE("moving the line draws two narrow strips again and nothing else")
{
    Playing t;
    t.play();
    t.hear(0.3);
    auto& redrawn = watchRedrawing(t.grid);
    const auto slots = t.grid.slotPlaces().allSlots();
    const auto wholeGrid = t.grid.getWidth() * t.grid.getHeight();
    for (int movement = 0; movement < 250; ++movement) { // Over two steps, and past the edge of several.
        const auto before = *t.lineX();
        redrawn.areas.clear();
        t.hear(0.0175); // About one refresh of the screen.
        const auto after = *t.lineX();
        REQUIRE(after != before);

        constexpr int widestStrip = 6;
        CHECK(sizeOf(redrawn.areas) <= 2 * widestStrip * juce::roundToInt(slots.getHeight()));
        CHECK(sizeOf(redrawn.areas) < wholeGrid / 100);
        for (const auto& area : redrawn.areas) {
            const auto middle = static_cast<float>(area.getCentreX());
            CHECK(std::min(std::abs(middle - before), std::abs(middle - after)) <=
                  widestStrip + std::abs(after - before));
        }
        CHECK(
            redrawn.areas.containsRectangle(juce::Rectangle{before, 100.0f, 0.0f, 0.0f}.toNearestInt().withSize(1, 1)));
        CHECK(
            redrawn.areas.containsRectangle(juce::Rectangle{after, 100.0f, 0.0f, 0.0f}.toNearestInt().withSize(1, 1)));
    }

    t.play(); // Stop. The line goes back to the start of its step, once.
    t.hear(0.1);
    redrawn.areas.clear();
    t.hear(0.5);
    CHECK(redrawn.areas.isEmpty());
}

TEST_CASE("the tails are not worked out again while the song plays")
{
    for (const auto style : everyStyle) {
        CAPTURE(static_cast<int>(style));
        Playing t;
        t.context.toggles.setPlayheadStyle(style);
        t.play();
        t.hear(0.5 * stepSeconds);
        const auto before = t.grid.tailsOnScreen().timesWorkedOut();
        REQUIRE(before > 0);
        for (int step = 0; step < 6; ++step)
            t.hear(stepSeconds);
        CHECK(t.grid.tailsOnScreen().timesWorkedOut() == before);
    }
}

TEST_CASE("drawing only the two strips looks the same as drawing everything")
{
    Playing t;
    t.play();
    for (const float scale : {1.0f, 0.6f, 1.5f}) {
        CAPTURE(scale);
        juce::Image image{juce::Image::RGB, juce::roundToInt(scale * static_cast<float>(t.grid.getWidth())),
                          juce::roundToInt(scale * static_cast<float>(t.grid.getHeight())), true};
        const auto draw = [&](juce::Image& on, const juce::RectangleList<int>& areas) {
            juce::RectangleList<int> pixels;
            for (const auto& area : areas)
                pixels.add((area.toFloat() * scale).getSmallestIntegerContainer());
            juce::Graphics g{on};
            g.reduceClipRegion(pixels);
            g.fillAll(juce::Colours::black);
            g.addTransform(juce::AffineTransform::scale(scale));
            t.grid.paintEntireComponent(g, true);
        };
        const auto nextStep = static_cast<int>(t.time / stepSeconds) + 1;
        t.context.workspace.select(SlotRect::single({2, nextStep})); // The line crosses its frame.
        draw(image, t.grid.getLocalBounds());
        auto& redrawn = watchRedrawing(t.grid);
        for (int movement = 0; movement < 20; ++movement) {
            redrawn.areas.clear();
            t.hear(0.02);
            draw(image, redrawn.areas);
        }
        juce::Image whole{juce::Image::RGB, image.getWidth(), image.getHeight(), true};
        draw(whole, t.grid.getLocalBounds());
        int largest = 0;
        for (int y = 0; y < whole.getHeight(); ++y)
            for (int x = 0; x < whole.getWidth(); ++x)
                largest =
                    std::max(largest, std::abs(whole.getPixelAt(x, y).getRed() - image.getPixelAt(x, y).getRed()));
        CHECK(largest <= 8); // Clipping can round a soft edge slightly differently.
        t.grid.setCachedComponentImage(nullptr);
    }
}

// Only for people to read, because the times depend on the machine. At twice the page's size, like a sharp screen.
TEST_CASE("how long one picture of the fullest pattern takes while the song plays")
{
    constexpr float scale = 2.0f;
    constexpr int refreshes = 320;
    const auto milliseconds = [] { return juce::Time::getMillisecondCounterHiRes(); };
    auto song = songWithFourPatterns();
    song.instruments[0].controls = {{"decay", 2000.0}, {"sustain", 90.0}};
    const auto withTails = test::patternWithManyTails();
    auto withoutTails = withTails;
    for (auto& track : withoutTails.slots)
        for (auto& slot : track)
            if (auto* note = std::get_if<Note>(&slot))
                note->instrument = InstrumentNumber{2}; // Which the song does not have.

    for (const auto& [name, style] :
         {std::pair{"line", PlayheadStyle::line}, {"box", PlayheadStyle::box}, {"dash", PlayheadStyle::dash}})
        for (const auto hasTails : {true, false}) {
            Playing t;
            t.openPattern(hasTails ? withTails : withoutTails, song);
            const auto& firstTail = t.grid.shownPicture().tails->front().front().tail;
            CHECK(grid::tailBounds(t.grid.slotPlaces(), 0, firstTail).isEmpty() != hasTails);
            t.context.toggles.setPlayheadStyle(style);
            t.play();
            auto image = t.grid.createComponentSnapshot(t.grid.getLocalBounds(), true, scale);
            auto& redrawn = watchRedrawing(t.grid);

            std::vector<double> times;
            for (int refresh = 0; refresh < refreshes; ++refresh) {
                redrawn.areas.clear();
                t.hear(0.01);
                if (redrawn.areas.isEmpty())
                    continue; // The box and the dash only move with a new step.
                const auto start = milliseconds();
                {
                    juce::Graphics g{image}; // On Windows the drawing is only done when this ends.
                    g.addTransform(juce::AffineTransform::scale(scale));
                    g.reduceClipRegion(redrawn.areas);
                    t.grid.paintEntireComponent(g, true);
                }
                times.push_back(milliseconds() - start);
            }
            REQUIRE(times.size() > 20);
            std::ranges::sort(times);
            std::cout << "Found out: while the song plays with the " << name << ", one picture of 256 notes "
                      << (hasTails ? "with their tails" : "without tails") << " takes " << times[times.size() / 2]
                      << " ms usually and " << times.back() << " ms at worst" << std::endl;
        }
}

TEST_CASE("pictures of the line on its way over the steps")
{
    for (const int shuffle : {0, 67}) {
        Playing t;
        REQUIRE(t.context.editor.apply(setShuffle(Shuffle{shuffle})).ok());
        t.settle();
        t.play();
        t.hear(8 * stepSeconds);
        std::vector<juce::Image> images;
        for (int part = 0; part <= 10; ++part) { // Two steps, which take as long as each other only without shuffle.
            const auto steps = t.grid.slotPlaces().slots({.track = 0, .step = 7, .tracks = 2, .steps = 5});
            images.push_back(t.grid.createComponentSnapshot(steps.toNearestInt().withTop(0), true, 2.0f));
            t.hear(stepSeconds / 5);
        }
        test::keepToLookAt(test::stacked(images), shuffle == 0 ? "line-over-two-steps" : "line-with-shuffle");
    }
}
