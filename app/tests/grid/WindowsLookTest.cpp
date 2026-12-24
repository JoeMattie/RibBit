// Only on the branch windows-build/grid-only: says what the pixel tests see on Windows.
#include "Drawing.h"
#include "ExamplePatterns.h"
#include "TestGrid.h"
#include "grid/SlotMarks.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdio>
#include <map>
#include <vector>

using namespace iconsequence;

namespace {
juce::String hex(juce::Colour colour)
{
    return colour.toDisplayString(false);
}

int difference(juce::Colour a, juce::Colour b)
{
    return std::max({std::abs(a.getRed() - b.getRed()), std::abs(a.getGreen() - b.getGreen()),
                     std::abs(a.getBlue() - b.getBlue())});
}

void say(const juce::String& text)
{
    std::printf("LOOK %s\n", text.toRawUTF8());
    std::fflush(stdout);
}

struct GridOnPage : test::TestGrid {
    static constexpr int margin = look::size::gap;
    GridOnPage()
    {
        openPattern(test::fullPattern());
        page.setSize(grid.getWidth() + 2 * margin, grid.getHeight() + 2 * margin);
        grid.setTopLeftPosition(margin, margin);
        page.addAndMakeVisible(grid);
        window.setSize(page.getWidth(), page.getHeight());
        window.addAndMakeVisible(page);
    }
    juce::Image draw(float scale) { return window.createComponentSnapshot(page.getBounds(), true, scale); }
    juce::Component page, window;
};

constexpr double sampleRate = 48000;
constexpr int blockFrames = 120;

struct Playing : test::TestGrid {
    Playing()
    {
        openBusyPattern();
        grid.setVisible(true);
        context.engine.prepare(sampleRate, blockFrames);
    }
    void hear(double seconds)
    {
        for (const auto until = time + seconds; time < until - 0.001; time += blockFrames / sampleRate) {
            std::vector<float> left(blockFrames), right(blockFrames);
            context.engine.process(left.data(), right.data(), blockFrames, clock());
            model.refreshHeardPlayhead();
        }
        grid.playheadLine().follow(clock());
    }
    LineMotion::Clock::time_point clock() const
    {
        const std::chrono::duration<double> sinceStart{1000 + time};
        return LineMotion::Clock::time_point{std::chrono::duration_cast<LineMotion::Clock::duration>(sinceStart)};
    }
    double time = 0;
};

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

juce::Image blank(const juce::Component& grid, float scale)
{
    return {juce::Image::RGB, juce::roundToInt(scale * static_cast<float>(grid.getWidth())),
            juce::roundToInt(scale * static_cast<float>(grid.getHeight())), true};
}

juce::RectangleList<int> pixelsOf(const juce::RectangleList<int>& areas, float scale)
{
    juce::RectangleList<int> pixels;
    for (const auto& area : areas)
        pixels.add((area.toFloat() * scale).getSmallestIntegerContainer());
    return pixels;
}

void draw(juce::Component& grid, juce::Image& on, const juce::RectangleList<int>& areas, float scale)
{
    juce::Graphics g{on};
    g.reduceClipRegion(pixelsOf(areas, scale));
    g.fillAll(juce::Colours::black);
    g.addTransform(juce::AffineTransform::scale(scale));
    grid.paintEntireComponent(g, true);
}

// Says where two images differ by more than this, and returns an image of it.
juce::Image compare(const juce::Image& drawnInParts, const juce::Image& whole, const juce::String& what, int allowed)
{
    juce::Image picture{juce::Image::RGB, whole.getWidth(), whole.getHeight(), true};
    int largest = 0, count = 0;
    juce::StringArray places;
    for (int y = 0; y < whole.getHeight(); ++y)
        for (int x = 0; x < whole.getWidth(); ++x) {
            const auto one = drawnInParts.getPixelAt(x, y), other = whole.getPixelAt(x, y);
            const auto apart = difference(one, other);
            largest = std::max(largest, apart);
            picture.setPixelAt(x, y, juce::Colour::greyLevel(std::min(1.0f, static_cast<float>(apart) / 40.0f)));
            if (apart > allowed && ++count <= 14)
                places.add("(" + juce::String{x} + "," + juce::String{y} + " " + hex(one) + "/" + hex(other) + ")");
        }
    if (count > 0)
        say(what + ": largest " + juce::String{largest} + ", " + juce::String{count} +
            " pixels: " + places.joinIntoString(" "));
    return picture;
}

juce::String text(const juce::RectangleList<int>& areas)
{
    juce::StringArray all;
    for (const auto& area : areas)
        all.add(area.toString());
    return all.joinIntoString(" | ");
}
} // namespace

TEST_CASE("windows look: the colours outwards from a selected note")
{
    GridOnPage t;
    t.context.toggles.setPlayheadStyle(PlayheadStyle::dash);
    const auto places = grid::GridLayout{layout::areaBounds().grid.withZeroOrigin()};
    for (const auto scale : {0.6f, 1.0f})
        for (const auto slot : {SlotPosition{3, 9}, {0, 0}, {0, 31}, {7, 0}, {7, 31}}) {
            t.context.workspace.select(SlotRect::single(slot));
            const auto image = t.draw(scale);
            const auto name = juce::String{slot.track} + "-" + juce::String{slot.step} + "-" + juce::String{scale, 1};
            test::keepToLookAt(image, "frame-" + name);
            const auto& note = std::get<Note>(t.pattern().at(slot));
            say("frame " + name + " border " + hex(look::instrumentColour(note.instrument.value())) + " aqua " +
                hex(look::colour::active) + " fill " + hex(look::pitchColour(note.pitch).colour()));
            const auto bounds = places.slot(slot) + juce::Point<float>{GridOnPage::margin, GridOnPage::margin};
            for (const auto way : {juce::Point{0.0f, -1.0f}, {0.0f, 1.0f}, {-1.0f, 0.0f}, {1.0f, 0.0f}}) {
                const auto edge = bounds.getCentre() + way * (bounds.getWidth() / 2);
                juce::StringArray colours;
                for (float out = -5.0f; out <= 6.0f; out += 1 / scale) {
                    const auto point = (edge + way * out) * scale;
                    colours.add(hex(image.getPixelAt(static_cast<int>(point.x), static_cast<int>(point.y))));
                }
                say("  way " + juce::String{way.x, 0} + " " + juce::String{way.y, 0} + " edge at " +
                    juce::String{(edge * scale).toString()} + ": " + colours.joinIntoString(" "));
            }
        }
}

TEST_CASE("windows look: strips against the whole, movement by movement")
{
    for (const float scale : {1.0f, 0.6f, 1.5f}) {
        Playing t;
        t.context.workspace.togglePlay();
        auto image = blank(t.grid, scale);
        draw(t.grid, image, t.grid.getLocalBounds(), scale);
        auto* redrawn = new RedrawnAreas{t.grid};
        t.grid.setCachedComponentImage(redrawn);
        for (int movement = 0; movement < 60; ++movement) {
            redrawn->areas.clear();
            const auto before = t.grid.playheadLine().x().value_or(-1);
            t.hear(0.02);
            draw(t.grid, image, redrawn->areas, scale);
            auto whole = blank(t.grid, scale);
            draw(t.grid, whole, t.grid.getLocalBounds(), scale);
            const auto what = "strips " + juce::String{scale, 1} + " movement " + juce::String{movement} + " line " +
                              juce::String{before, 2} + " to " + juce::String{*t.grid.playheadLine().x(), 2} +
                              " areas " + text(redrawn->areas);
            const auto apart = compare(image, whole, what, 8);
            if (movement == 19) {
                const auto name = juce::String{scale, 1};
                test::keepToLookAt(image, "strips-" + name + "-in-parts");
                test::keepToLookAt(whole, "strips-" + name + "-whole");
                test::keepToLookAt(apart, "strips-" + name + "-difference");
            }
        }
        t.grid.setCachedComponentImage(nullptr);
    }
}

TEST_CASE("windows look: does the kind of clip alone change the drawing")
{
    const auto check = [](test::TestGrid& t, const juce::String& what, float scale) {
        const juce::Rectangle<int> all = t.grid.getLocalBounds();
        auto whole = blank(t.grid, scale);
        draw(t.grid, whole, all, scale);
        auto again = blank(t.grid, scale);
        draw(t.grid, again, all, scale);
        compare(again, whole, what + ", drawn twice", 0);
        for (const auto x : {13, 16, 20, 30, 53, 56, 100}) {
            const juce::Rectangle<int> one{x, 16, 6, 312}, other{x + 9, 16, 6, 312};
            auto single = whole.createCopy();
            draw(t.grid, single, one, scale);
            compare(single, whole, what + ", one strip at " + juce::String{x}, 3);
            juce::RectangleList<int> two;
            two.add(one);
            two.add(other);
            auto pair = whole.createCopy();
            draw(t.grid, pair, two, scale);
            compare(pair, whole, what + ", two strips at " + juce::String{x}, 3);
        }
    };
    for (const float scale : {1.0f, 1.5f}) {
        test::TestGrid t;
        t.openBusyPattern();
        t.grid.setVisible(true);
        check(t, "line and frame " + juce::String{scale, 1}, scale);
        t.context.toggles.setPlayheadStyle(PlayheadStyle::dash);
        check(t, "frame " + juce::String{scale, 1}, scale);
        t.context.workspace.select(SlotRect::single({7, 31}));
        check(t, "neither " + juce::String{scale, 1}, scale);
        t.openPattern(Pattern{});
        check(t, "empty " + juce::String{scale, 1}, scale);
    }
}

TEST_CASE("windows look: how long 256 rounded edges take, as a box and as a path")
{
    constexpr float scale = 2.0f;
    juce::Image image{juce::Image::RGB, 2600, 720, true};
    const auto milliseconds = [&](bool asPath) {
        std::vector<double> times;
        for (int round = 0; round < 20; ++round) {
            const auto start = juce::Time::getMillisecondCounterHiRes();
            {
                juce::Graphics g{image};
                g.addTransform(juce::AffineTransform::scale(scale));
                g.setColour(juce::Colours::white);
                for (int track = 0; track < 8; ++track)
                    for (int step = 0; step < 32; ++step) {
                        const juce::Rectangle<float> edge{39.0f * static_cast<float>(step) + 1.75f,
                                                          39.0f * static_cast<float>(track) + 1.75f, 35.5f, 35.5f};
                        juce::Path path;
                        path.addRoundedRectangle(edge, 4.0f);
                        if (asPath)
                            g.strokePath(path, juce::PathStrokeType{1.5f});
                        else
                            g.drawRoundedRectangle(edge, 4.0f, 1.5f);
                    }
            }
            times.push_back(juce::Time::getMillisecondCounterHiRes() - start);
        }
        std::ranges::sort(times);
        return times[10];
    };
    say("256 edges as boxes " + juce::String{milliseconds(false), 2} + " ms, as paths " +
        juce::String{milliseconds(true), 2} + " ms");
}
