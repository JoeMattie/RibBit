// The tails of the notes: where they end, how strong they are, and that they follow every change.

#include "Drawing.h"
#include "ExamplePatterns.h"
#include "TestGrid.h"
#include "synth/ControlTurn.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <map>

using namespace iconsequence;
using grid::GridPicture;

namespace {
constexpr int track = 3;
constexpr double stepMs = 125; // At 120 beats per minute.
constexpr float strengthChosenByLouie = 1.0f;

const grid::GridLayout places{layout::areaBounds().grid.withZeroOrigin()};

// The sounds of the songs here, by their instrument number.
constexpr InstrumentNumber held{1}, kick{2}, risingFor8Steps{3}, fallingFor16Steps{4}, atFortyPercent{5},
    letGoAfter4Steps{6}, letGoQuickly{7}, missing{8};

Song songWithSounds()
{
    const auto sound = [](std::map<std::string, ControlValue> controls) {
        return Instrument{.name = "Sound", .controls = std::move(controls)};
    };
    auto song = songWithFourPatterns();
    song.instruments = {sound({{"sustain", 100.0}}),
                        sound({{"decay", 450.0}, {"sustain", 0.0}}),
                        sound({{"attack", 8 * stepMs}, {"sustain", 100.0}}),
                        sound({{"decay", 16 * stepMs}, {"sustain", 0.0}}),
                        sound({{"decay", stepMs}, {"sustain", 40.0}}),
                        sound({{"sustain", 100.0}, {"length_ms", 4 * stepMs}, {"release", 8 * stepMs}}),
                        sound({{"sustain", 100.0}, {"length_ms", 4 * stepMs}, {"release", stepMs}})};
    return song;
}

Note noteOf(InstrumentNumber instrument, int pitch = 88)
{
    return {.pitch = Pitch{pitch}, .instrument = instrument, .velocity = Velocity{100}};
}

struct InStep {
    int step;
    Slot slot;
};

SlotGrid onOneTrack(std::initializer_list<InStep> slots)
{
    SlotGrid grid;
    for (const auto& [step, slot] : slots)
        grid.at({track, step}) = slot;
    return grid;
}

GridPicture pictureOf(const SlotGrid& slots, const Song& song = songWithSounds())
{
    return {.slots = slots,
            .cursor = test::lastSlot,
            .selection = SlotRect::single(test::lastSlot),
            .tails = grid::TailsOnScreen{}.of(slots, std::make_shared<const Song>(song))};
}

GridPicture withoutTails(GridPicture picture)
{
    picture.tails = std::make_shared<const grid::NoteTails>();
    return picture;
}

int difference(juce::Colour a, juce::Colour b)
{
    return std::max({std::abs(a.getRed() - b.getRed()), std::abs(a.getGreen() - b.getGreen()),
                     std::abs(a.getBlue() - b.getBlue())});
}

// The outermost pixels of a key let one percent of what lies under them through.
constexpr int tooLittleToSee = 2;

// The grid with and without its tails. Beside each other they show how opaque a tail is.
class Drawn {
public:
    Drawn(const GridPicture& picture, float drawnScale)
        : scale(drawnScale), with(test::drawGrid(picture, scale)), without(test::drawGrid(withoutTails(picture), scale))
    {
    }

    // At a place in steps, where 2.5 is the middle of the third slot. `down` counts from the middle of the tail.
    float opacityAt(double place, juce::Colour fill, float down = 0, int row = track) const
    {
        const auto all = places.allSlots();
        const auto x = all.getX() + static_cast<float>(place / stepCount) * all.getWidth();
        return opacityOf(static_cast<int>(x * scale), rowOfPixels(row, down), fill);
    }

    // The columns of pixels that the tails of a track change, from the first to after the last.
    juce::Range<int> changedColumns(int row = track) const
    {
        juce::Range<int> columns;
        for (int x = 0; x < with.getWidth(); ++x)
            if (isChanged(x, rowOfPixels(row, 0)))
                columns = columns.isEmpty() ? juce::Range{x, x + 1} : columns.withEnd(x + 1);
        return columns;
    }

    bool isChanged(int x, int y) const
    {
        return difference(with.getPixelAt(x, y), without.getPixelAt(x, y)) > tooLittleToSee;
    }

    float opacityOf(int x, int y, juce::Colour fill) const
    {
        const auto below = without.getPixelAt(x, y), shown = with.getPixelAt(x, y);
        float most = 0, opacity = 0; // From the channel that tells it best.
        for (const auto channel : {&juce::Colour::getRed, &juce::Colour::getGreen, &juce::Colour::getBlue}) {
            const auto whole = static_cast<float>((fill.*channel)() - (below.*channel)());
            if (std::abs(whole) > most) {
                most = std::abs(whole);
                opacity = static_cast<float>((shown.*channel)() - (below.*channel)()) / whole;
            }
        }
        return opacity;
    }

    int rowOfPixels(int row, float down) const
    {
        const auto tile = places.slot({row, 0}).reduced(1.0f);
        return static_cast<int>((tile.getY() + 11.5f + down) * scale);
    }

    float scale;
    juce::Image with, without;
};

constexpr float fromRounding = 0.012f;

struct Moment {
    double stepsAfterTheNote;
    float loudness; // 1 at the top of the Attack.
};

void checkLoudness(InstrumentNumber instrument, std::initializer_list<Moment> moments)
{
    constexpr int step = 2;
    const auto note = noteOf(instrument);
    const Drawn drawn{pictureOf(onOneTrack({{step, note}})), 4.0f};
    for (const auto& [later, loudness] : moments) {
        CAPTURE(later);
        const auto shown = drawn.opacityAt(step + later, look::noteFill(note.pitch));
        CHECK(std::abs(shown - strengthChosenByLouie * loudness) <= fromRounding);
    }
}

// The pattern on screen after each change has to look as if it were drawn anew.
struct WatchedGrid : test::TestGrid {
    explicit WatchedGrid(const SlotGrid& slots) { openPattern(slots, songWithSounds()); }

    // Whether anything was drawn again.
    bool checkRedraw()
    {
        settle();
        const auto now = grid.shownPicture();
        const auto isDrawnAgain = !changedAreas(places, before, now).isEmpty();
        test::redrawChanges(image, before, now);
        before = now;
        CHECK(test::largestDifference(image, test::drawGrid(before)) <= 8); // Clipping can round a soft edge.
        return isDrawnAgain;
    }
    const std::vector<grid::NoteTail>& tails(int row = track) const
    {
        return (*grid.shownPicture().tails)[static_cast<size_t>(row)];
    }

    GridPicture before = grid.shownPicture();
    juce::Image image = test::drawGrid(before);
};

const ControlInfo& control(std::string_view id)
{
    return *std::ranges::find(controlTable(), id, &ControlInfo::id);
}

// Counts how often the component asks for a part of it to be drawn again. JUCE sends every such request here first.
class RepaintCount final : public juce::CachedComponentImage {
public:
    explicit RepaintCount(int& requests) : count(requests) {}

    void paint(juce::Graphics&) override {}
    bool invalidateAll() override { return ++count, true; }
    bool invalidate(const juce::Rectangle<int>&) override { return ++count, true; }
    void releaseResources() override {}

private:
    int& count;
};

// Counts the commands that draw something. macOS keeps a list of them and goes through it several times for each
// picture, so many small ones make the whole window slow.
class DrawingCommands final : public juce::LowLevelGraphicsSoftwareRenderer {
    using Renderer = juce::LowLevelGraphicsSoftwareRenderer;

public:
    explicit DrawingCommands(const juce::Image& image) : Renderer(image) {}

    void fillRect(const juce::Rectangle<int>& area, bool replaces) override
    {
        ++count;
        Renderer::fillRect(area, replaces);
    }
    void fillRect(const juce::Rectangle<float>& area) override
    {
        ++count;
        Renderer::fillRect(area);
    }
    void fillRectList(const juce::RectangleList<float>& areas) override
    {
        count += areas.getNumRectangles();
        Renderer::fillRectList(areas);
    }
    void fillPath(const juce::Path& path, const juce::AffineTransform& transform) override
    {
        ++count;
        Renderer::fillPath(path, transform);
    }
    void drawImage(const juce::Image& image, const juce::AffineTransform& transform) override
    {
        ++count;
        Renderer::drawImage(image, transform);
    }
    void drawLine(const juce::Line<float>& line) override
    {
        ++count;
        Renderer::drawLine(line);
    }

    int count = 0;
};

int commandsToDraw(const GridPicture& picture, float scale)
{
    const auto size = (layout::areaBounds().grid.withZeroOrigin().toFloat() * scale).getSmallestIntegerContainer();
    const juce::Image image{juce::Image::ARGB, size.getWidth(), size.getHeight(), true, juce::SoftwareImageType{}};
    DrawingCommands commands{image};
    juce::Graphics g{commands};
    g.addTransform(juce::AffineTransform::scale(scale));
    paintGrid(g, places, picture, {.perUnit = scale, .origin = {}});
    return commands.count;
}
} // namespace

TEST_CASE("the strength is the one that Louie has chosen")
{
    CHECK(grid::tailStrength == strengthChosenByLouie);
}

TEST_CASE("a tail is as strong as its note is loud: during Attack, Decay and Sustain and after it is let go")
{
    // Half of the 8 steps of the Attack, half of the loudness.
    checkLoudness(risingFor8Steps, {{1, 0.125f}, {2, 0.25f}, {4, 0.5f}, {6, 0.75f}, {9, 1.0f}, {29, 1.0f}});
    // 60 dB down after 16 steps. So 15 dB, which is 0.178, after each 4.
    checkLoudness(fallingFor16Steps, {{1, 0.649f}, {2, 0.422f}, {4, 0.178f}, {8, 0.032f}, {12, 0.006f}, {17, 0}});
    checkLoudness(atFortyPercent, {{3, 0.4f}, {10, 0.4f}, {29, 0.4f}});
    // Full until it is let go after 4 steps, and then 15 dB down after each 2.
    checkLoudness(letGoAfter4Steps, {{1, 1.0f}, {3.9, 1.0f}, {6, 0.178f}, {8, 0.032f}, {13, 0}});
    checkLoudness(kick, {{1, 0.147f}, {2, 0.022f}, {3.7, 0}, {20, 0}});
}

TEST_CASE("every pixel shows the loudness in its middle")
{
    constexpr int step = 2;
    const auto letGo = places.slot({track, step + 4}).getX();
    const auto width = places.slot({track, step}).getWidth();
    const auto note = noteOf(letGoQuickly);
    constexpr float fromOneTick = 0.034f; // The loudness is that at the start of a tick, a 200th of a step.
    for (const auto scale : {1.0f, 2.0f}) {
        const Drawn drawn{pictureOf(onOneTrack({{step, note}})), scale};
        // From here on, one pixel makes a sixth of the loudness at the usual size.
        for (auto x = static_cast<int>(letGo * scale) + 1; static_cast<float>(x) < (letGo + 15) * scale; ++x) {
            CAPTURE(x);
            const auto stepsLater = ((static_cast<float>(x) + 0.5f) / scale - letGo) / width;
            const auto shown = drawn.opacityOf(x, drawn.rowOfPixels(track, 0), look::noteFill(note.pitch));
            CHECK(std::abs(shown - strengthChosenByLouie * std::pow(0.001f, stepsLater)) <= fromOneTick + fromRounding);
        }
    }
}

TEST_CASE("a tail ends before the next note, at the tile of a stop, and at the end of the pattern")
{
    constexpr int step = 2;
    const auto leftOf = [](int slot) { return places.slot({track, slot}).getX(); };
    const auto endAt = [&](const SlotGrid& slots, float expected) {
        for (const auto scale : {1.0f, 2.0f, 0.75f, 1.25f}) {
            CAPTURE(scale);
            const Drawn drawn{pictureOf(slots), scale};
            const auto columns = drawn.changedColumns();
            const auto nearest = scale == std::floor(scale) ? 0 : 1; // A pixel can lie on both sides of an edge.
            CHECK(std::abs(columns.getStart() - juce::roundToInt((leftOf(step + 1) - 1.0f) * scale)) <= nearest);
            CHECK(std::abs(columns.getEnd() - juce::roundToInt(expected * scale)) <= nearest);
            // Of one strength all the way, so without a gap or a seam.
            for (int x = columns.getStart() + 1; x < columns.getEnd() - 1; ++x)
                CHECK(std::abs(drawn.opacityOf(x, drawn.rowOfPixels(track, 0), look::noteFill(Pitch{88})) -
                               strengthChosenByLouie) <= 0.02f);
        }
    };
    const auto note = noteOf(held);
    SUBCASE("2 px before the tile of the next note")
    {
        endAt(onOneTrack({{step, note}, {9, note}, {10, PatternBreak{}}}), leftOf(9) + 1.0f - 2.0f);
    }
    SUBCASE("in the same way at a glide note, which goes on with the sound")
    {
        auto glide = note;
        glide.glide = true;
        endAt(onOneTrack({{step, note}, {9, glide}, {10, PatternBreak{}}}), leftOf(9) - 1.0f);
    }
    SUBCASE("in the same way at a note without a sound")
    {
        endAt(onOneTrack({{step, note}, {9, noteOf(missing)}}), leftOf(9) - 1.0f);
    }
    SUBCASE("at the tile of a stop") { endAt(onOneTrack({{step, note}, {9, Stop{}}}), leftOf(9) + 1.0f); }
    SUBCASE("at the end of the last tile") { endAt(onOneTrack({{step, note}}), places.allSlots().getRight() - 1.0f); }
    SUBCASE("at an END on its track") { endAt(onOneTrack({{step, note}, {9, PatternBreak{}}}), leftOf(9) - 1.0f); }
    SUBCASE("at an END on another track")
    {
        auto slots = onOneTrack({{step, note}, {12, Stop{}}});
        slots.at({track + 9, 9}) = PatternBreak{};
        endAt(slots, leftOf(9) - 1.0f);
    }
}

TEST_CASE("a tail that has faded shows nothing up to a later stop, and none shows for a note without a sound")
{
    const Drawn faded{pictureOf(onOneTrack({{2, noteOf(kick)}, {12, Stop{}}})), 2.0f};
    CHECK(static_cast<float>(faded.changedColumns().getEnd()) / 2.0f < places.slot({track, 2}).getX() + 3.7f * 39.0f);
    CHECK_FALSE(faded.changedColumns().isEmpty());
    CHECK(Drawn{pictureOf(onOneTrack({{2, noteOf(missing)}})), 2.0f}.changedColumns().isEmpty());
    const Drawn sideBySide{pictureOf(onOneTrack({{2, noteOf(held)}, {3, noteOf(held)}, {4, Stop{}}})), 2.0f};
    CHECK(sideBySide.changedColumns().getLength() == 2 * 2); // Only the gap of 2 px between the note and its stop.
}

TEST_CASE("a tail is 5 px high, has its middle 11.5 px below the top of the tile, and has no border")
{
    const auto fill = look::noteFill(Pitch{88});
    for (const auto scale : {1.0f, 2.0f, 4.0f}) {
        CAPTURE(scale);
        const Drawn drawn{pictureOf(onOneTrack({{2, noteOf(held)}})), scale};
        for (const auto down : {-2.49f, -1.5f, 0.0f, 1.5f, 2.4f}) {
            CAPTURE(down);
            CHECK(std::abs(drawn.opacityAt(6.5, fill, down) - strengthChosenByLouie) <= fromRounding);
        }
        for (const auto down : {-3.0f, 2.6f})
            CHECK(drawn.opacityAt(6.5, fill, down) == 0);
    }
    // Where the edges lie inside a pixel, it shows only its share of the tail.
    for (const auto scale : {0.75f, 1.25f, 1.375f, 1.5f}) {
        CAPTURE(scale);
        const Drawn drawn{pictureOf(onOneTrack({{2, noteOf(held)}})), scale};
        const auto x = static_cast<int>(places.slot({track, 6}).getCentreX() * scale);
        float height = 0;
        for (int y = drawn.rowOfPixels(track, -6); y <= drawn.rowOfPixels(track, 6); ++y)
            height += drawn.opacityOf(x, y, fill);
        CHECK(height / scale == doctest::Approx(5.0f).epsilon(0.01));
    }
}

TEST_CASE("a tail is as strong under a selection as beside it")
{
    auto picture = pictureOf(onOneTrack({{2, noteOf(held)}, {20, Stop{}}}));
    picture.selection = {.track = track - 1, .step = 8, .tracks = 3, .steps = 6};
    const Drawn drawn{picture, 2.0f};
    for (const auto place : {5.5, 9.5, 12.5, 17.5}) {
        CAPTURE(place);
        CHECK(std::abs(drawn.opacityAt(place, look::noteFill(Pitch{88})) - strengthChosenByLouie) <= fromRounding);
    }
}

TEST_CASE("tails change nothing but these strips: no note, no stop, no END and no other slot")
{
    for (const auto scale : {0.75f, 1.0f, 2.0f}) {
        CAPTURE(scale);
        const auto picture = pictureOf(test::busyPattern(), test::songWithEverySound());
        const Drawn drawn{picture, scale};
        int changed = 0, besideTheStrip = 0, onMarks = 0;
        for (int y = 0; y < drawn.with.getHeight(); ++y)
            for (int x = 0; x < drawn.with.getWidth(); ++x) {
                if (!drawn.isChanged(x, y))
                    continue;
                ++changed;
                const auto point = (juce::Point{x, y}.toFloat() + juce::Point{0.5f, 0.5f}) / scale;
                const auto slot = places.nearestSlot(point);
                const auto tile = places.slot(slot).reduced(1.0f);
                besideTheStrip += std::abs(point.y - tile.getY() - 11.5f) > 2.5f + 0.5f / scale ? 1 : 0;
                const auto isMark = !std::holds_alternative<Empty>(picture.slots.at(slot));
                onMarks += isMark && tile.reduced(1.0f / scale, 0).contains(point) ? 1 : 0;
            }
        CHECK(changed > 1000);
        CHECK(besideTheStrip == 0);
        CHECK(onMarks == 0);
    }
}

TEST_CASE("every stop is grey with a white square, whatever note it ends")
{
    constexpr float scale = 4.0f;
    const auto picture = pictureOf(onOneTrack({{1, Stop{}}, {4, noteOf(held)}, {8, Stop{}}, {11, Stop{}}}));
    const auto image = test::drawGrid(picture, scale);
    constexpr float lip = 2.675f, faceHeight = 13.25f; // From the spec.
    for (const auto step : {1, 8, 11}) {
        CAPTURE(step);
        const auto tile = places.slot({track, step}).reduced(1.0f);
        const auto middle = tile.getBottom() - lip - faceHeight / 2;
        const auto at = [&](float x) {
            return image.getPixelAt(static_cast<int>((tile.getX() + x) * scale), static_cast<int>(middle * scale));
        };
        CHECK(difference(at(1.0f), juce::Colour{162, 170, 182}) <= 2);
        for (const auto x : {5.0f, 12.0f, 25.0f, 32.0f})
            CHECK(difference(at(x), juce::Colour{98, 106, 118}) <= 2);
        CHECK(difference(at(tile.getWidth() / 2), juce::Colours::white) <= 2);
    }
}

TEST_CASE("on a silent track a tail fades with its row, and after the end of the pattern it is as dim as its note")
{
    auto picture = pictureOf(onOneTrack({{2, noteOf(held)}, {20, PatternBreak{}}, {24, noteOf(held)}}));
    const auto fill = look::noteFill(Pitch{88});
    const Drawn drawn{picture, 2.0f};
    const auto played = drawn.opacityAt(6.5, fill), notPlayed = drawn.opacityAt(28.5, fill);
    CHECK(notPlayed > 0.1f);
    CHECK(notPlayed < 0.5f * played);
    picture.isSilent[track] = true;
    const auto faded = fill.interpolatedWith(look::colour::panel, 0.5f); // Over a slot that fades in the same way.
    CHECK(std::abs(Drawn{picture, 2.0f}.opacityAt(6.5, faded) - played) <= 2 * fromRounding);
}

TEST_CASE("a glide note goes on with the sound before it, and what shows is in its own colour")
{
    auto glide = noteOf(held, 61);
    glide.glide = true;
    const Drawn drawn{pictureOf(onOneTrack({{2, noteOf(fallingFor16Steps)}, {6, glide}})), 4.0f};
    const auto fill = look::noteFill(glide.pitch);
    // 8 steps after the first note, as if nothing had happened.
    CHECK(std::abs(drawn.opacityAt(10, fill) - strengthChosenByLouie * 0.032f) <= fromRounding);
    CHECK(static_cast<float>(drawn.changedColumns().getEnd()) / 4.0f < places.slot({track, 18}).getX());
}

TEST_CASE("tails follow a control for as long as it is dragged, on all notes of its sound, and Undo brings them back")
{
    auto slots = onOneTrack({{0, noteOf(letGoAfter4Steps)}, {16, noteOf(letGoAfter4Steps)}, {28, Stop{}}});
    slots.at({track + 4, 5}) = noteOf(letGoAfter4Steps, 50);
    slots.at({track + 5, 5}) = noteOf(kick);
    WatchedGrid t{slots};
    t.context.workspace.setInstrument(letGoAfter4Steps);
    OwnPresetsInMemory own;
    PresetList presets{builtInPresets(), own, t.context};
    OpenInstrument open{t.context, controlTable(), presets};
    t.checkRedraw();
    const auto atStart = test::drawGrid(t.grid.shownPicture());

    for (const auto& [name, way] : {std::pair{"attack", 0.05}, {"decay", 0.05}, {"sustain", -0.05}, {"release", -0.05},
                                    {"length_ms", -0.03}}) {
        const std::string id{name};
        CAPTURE(id);
        if (id == "decay") {
            open.set(control("sustain"), 20); // Or Decay has nowhere to go.
            t.checkRedraw();
        }
        const auto before = t.tails();
        const auto otherSound = t.tails(track + 5);
        ControlTurn turn{open, control(id)};
        for (int movement = 0; movement < 8; ++movement) {
            CAPTURE(movement);
            const auto last = t.tails(), lastOnOtherTrack = t.tails(track + 4);
            turn.dragBy(way);
            CHECK(t.checkRedraw());
            REQUIRE(t.tails().size() == 2);
            CHECK(t.tails()[0] != last[0]);
            CHECK(t.tails()[1] != last[1]);
            CHECK(t.tails(track + 4) != lastOnOtherTrack);
        }
        turn.end();
        CHECK(t.tails(track + 5) == otherSound);
        t.context.workspace.undo();
        CHECK(t.checkRedraw());
        CHECK(t.tails() == before);
        if (id == "decay") {
            t.context.workspace.undo();
            t.checkRedraw();
        }
    }
    CHECK(test::largestDifference(atStart, test::drawGrid(t.grid.shownPicture())) == 0);
}

TEST_CASE("tails follow the tempo and the shuffle")
{
    WatchedGrid t{onOneTrack({{0, noteOf(fallingFor16Steps)}, {21, noteOf(kick)}})};
    t.checkRedraw();
    CHECK(t.tails()[0].tail.end == doctest::Approx(16).epsilon(0.001));
    for (const auto tempo : {100, 80, 60}) {
        REQUIRE(t.context.editor.apply(setTempo(Tempo{tempo})).ok());
        CHECK(t.checkRedraw());
        CHECK(t.tails()[0].tail.end == doctest::Approx(16.0 * tempo / 120).epsilon(0.002));
    }
    const auto kickBefore = t.tails()[1].tail.end;
    for (const auto shuffle : {20, 60, 100}) {
        REQUIRE(t.context.editor.apply(setShuffle(Shuffle{shuffle})).ok());
        CHECK(t.checkRedraw());
    }
    CHECK(t.tails()[1].tail.end != kickBefore);
}

TEST_CASE("a turn that changes no tail draws nothing")
{
    WatchedGrid t{onOneTrack({{0, noteOf(held)},
                              {8, Stop{}},
                              {12, noteOf(fallingFor16Steps)},
                              {30, noteOf(risingFor8Steps)},
                              {31, noteOf(kick)}})};
    int requests = 0;
    t.grid.setVisible(true);
    t.grid.setCachedComponentImage(new RepaintCount{requests}); // The component takes it over.
    const auto requestsFor = [&](InstrumentNumber instrument, const char* id, double value) {
        requests = 0;
        REQUIRE(t.context.editor.apply(setInstrumentControl(instrument, id, value)).ok());
        t.settle();
        return requests;
    };
    CHECK(requestsFor(held, "cutoff", 900) == 0);
    CHECK(requestsFor(held, "volume", 0.5) == 0);
    CHECK(requestsFor(held, "release", 900) == 0);           // Nothing lets go of it here before the stop does.
    CHECK(requestsFor(held, "decay", 900) == 0);             // With Sustain at 100 percent it has no way to go.
    CHECK(requestsFor(atFortyPercent, "decay", 900) == 0);   // No note on screen has this sound.
    CHECK(requestsFor(risingFor8Steps, "attack", 900) == 0); // The next note is right beside this one.
    CHECK(requestsFor(fallingFor16Steps, "decay", 900) > 0);
    CHECK(requestsFor(held, "sustain", 50) > 0);
}

TEST_CASE("one movement of a control works all tails out once and draws one area again")
{
    test::TestGrid t;
    t.openPattern(test::patternWithManyTails(), songWithSounds());
    OwnPresetsInMemory own;
    PresetList presets{builtInPresets(), own, t.context};
    OpenInstrument open{t.context, controlTable(), presets};
    open.set(control("sustain"), 50);
    t.settle();
    int requests = 0;
    t.grid.setVisible(true);
    t.grid.setCachedComponentImage(new RepaintCount{requests}); // The component takes it over.

    ControlTurn turn{open, control("decay")};
    for (int movement = 0; movement < 5; ++movement) {
        CAPTURE(movement);
        const auto before = t.grid.shownPicture().tails;
        const auto timesBefore = t.grid.tailsOnScreen().timesWorkedOut();
        requests = 0;
        turn.dragBy(0.05);
        t.settle();
        CHECK(t.grid.tailsOnScreen().timesWorkedOut() == timesBefore + 1);
        CHECK(requests == 1);
        for (size_t row = 0; row < trackCount; ++row)
            CHECK(t.grid.shownPicture().tails->at(row).front() != before->at(row).front());
    }
    turn.end();
}

TEST_CASE("all tails of a track are one drawing command, however many notes fade there and however large the window is")
{
    auto song = songWithFourPatterns();
    song.instruments[0].controls = {{"decay", 2000.0}, {"sustain", 0.0}};
    const auto picture = pictureOf(test::patternWithManyTails(), song);
    for (const auto scale : {1.0f, 2.0f, 4.0f}) {
        CAPTURE(scale);
        const auto withoutThem = commandsToDraw(withoutTails(picture), scale);
        CHECK(withoutThem > 512); // The slots alone are that many.
        CHECK(commandsToDraw(picture, scale) == withoutThem + trackCount);
    }
}

TEST_CASE("tails follow every change of the notes at once, and nothing old stays behind")
{
    WatchedGrid t{onOneTrack({{2, noteOf(held)}, {20, Stop{}}})};
    const auto ends = [&] {
        std::vector<double> found;
        for (const auto& note : t.tails())
            found.push_back(note.tail.end);
        return found;
    };
    CHECK(ends() == std::vector{20.0});
    const auto putAndCheck = [&](SlotPosition position, const Slot& slot, const std::vector<double>& expected) {
        t.put(position, slot);
        CHECK(t.checkRedraw());
        CHECK(ends() == expected);
    };
    putAndCheck({track, 9}, noteOf(atFortyPercent), {9, 20});
    t.context.workspace.undo();
    CHECK(t.checkRedraw());
    CHECK(ends() == std::vector{20.0});
    t.context.workspace.redo();
    CHECK(t.checkRedraw());
    CHECK(ends() == std::vector{9.0, 20.0});
    putAndCheck({track, 14}, Stop{}, {9, 14});
    putAndCheck({track, 9}, Empty{}, {14});
    putAndCheck({track, 2}, noteOf(held, 50), {14}); // Only another colour.
    putAndCheck({6, 10}, PatternBreak{}, {10});
    putAndCheck({6, 10}, Empty{}, {14});
    putAndCheck({track, 2}, Empty{}, {});
}

TEST_CASE("a pitch, a stop, a block or a copy that is still on the pointer shows the tails that the release will leave")
{
    WatchedGrid t{onOneTrack({{4, noteOf(held)}})};
    t.put({track, 20}, Stop{});
    t.pressMiddle({track, 20});
    for (const auto step : {7, 15, 11}) {
        t.finger.dragTo(t.centreOf({track, step}));
        CHECK(t.checkRedraw());
        CHECK(t.tails()[0].tail.end == step);
    }
    t.finger.release();
    CHECK(t.tails()[0].tail.end == 11);

    t.pressRight({track, 4});
    t.finger.dragTo(t.centreOf({track, 4}) - juce::Point{0.0f, 25.0f});
    CHECK(t.checkRedraw());
    const auto shown = std::get<Note>(t.grid.shownPicture().slots.at({track, 4}));
    CHECK(shown.pitch == Pitch{88});
    CHECK(t.tails()[0].pitch == shown.pitch);
    t.type(juce::KeyPress{juce::KeyPress::escapeKey});
    CHECK(t.checkRedraw());
    CHECK(t.tails()[0].pitch == Pitch{88});
    t.finger.release();

    t.finger.held = juce::ModifierKeys::leftButtonModifier;
    t.finger.press(t.centreOf({track, 4}));
    t.finger.dragTo(t.centreOf({track, 8}));
    CHECK(t.checkRedraw());
    CHECK(t.tails()[0].tail.step == 8);
    CHECK(t.tails()[0].tail.end == 11);
    t.finger.dragTo(t.centreOf({track + 1, 8}));
    CHECK(t.checkRedraw());
    CHECK(t.tails().empty());
    CHECK(t.tails(track + 1)[0].tail.end == stepCount);
    t.type(juce::KeyPress{juce::KeyPress::escapeKey});
    t.finger.release();
    CHECK(t.checkRedraw());
    CHECK(t.tails()[0].tail.end == 11);

    t.context.workspace.select(SlotRect::single({track, 4}));
    t.context.workspace.pressClone();
    t.finger.moveWithNothingPressed(t.centreOf({track, 6}));
    CHECK(t.checkRedraw());
    REQUIRE(t.tails().size() == 2); // The original, now up to the copy, and the copy.
    CHECK(t.tails()[0].tail.end == 6);
    CHECK(t.tails()[1].tail.end == 11);
    t.finger.leave();
    CHECK(t.checkRedraw());
    CHECK(t.tails().size() == 1);
}

TEST_CASE("a slot under a tail is an empty slot for a click, a right click, a drag and a selection")
{
    const auto pattern = onOneTrack({{4, noteOf(held)}, {12, Stop{}}});
    constexpr SlotPosition under{track, 8};
    WatchedGrid t{pattern};

    t.tap(under);
    CHECK(t.context.workspace.cursor() == under);
    CHECK(t.slots() == pattern);

    t.drag(under, {track + 1, 10}); // There is nothing to move, so this draws a box.
    CHECK(t.context.workspace.selection() == SlotRect{.track = track, .step = 8, .tracks = 2, .steps = 3});
    CHECK(t.slots() == pattern);

    t.selectBox({track, 6}, {track + 1, 9});
    CHECK(t.context.workspace.selection() == SlotRect{.track = track, .step = 6, .tracks = 2, .steps = 4});
    CHECK(t.slots() == pattern);

    t.context.workspace.select(SlotRect::single({track, 4}));
    t.finger.held = juce::ModifierKeys::rightButtonModifier;
    t.tap(under); // Which puts a copy of the selected note there.
    CHECK(t.slots().at(under) == Slot{noteOf(held)});
    CHECK(t.tails().back().tail.end == 12);
}

TEST_CASE("tails are not in the song and add no step to undo")
{
    WatchedGrid t{onOneTrack({{4, noteOf(held)}})};
    const auto song = t.context.editor.snapshot();
    REQUIRE(t.tails().size() == 1);
    t.grid.resized();
    t.checkRedraw();
    CHECK(t.context.editor.snapshot() == song);
    CHECK_FALSE(t.context.editor.canUndo());
}

// Only for people to read, because the times depend on the machine. At twice the page's size, like a sharp screen.
TEST_CASE("how long one picture of the fullest pattern takes while a control is dragged")
{
    constexpr float scale = 2.0f;
    constexpr int movements = 40;
    test::TestGrid t;
    auto song = songWithFourPatterns();
    song.instruments[0].controls = {{"decay", 2000.0}, {"sustain", 90.0}};
    t.openPattern(test::patternWithManyTails(), song);
    // Like the window. On Windows, only an image without transparency is copied from one format to another each time.
    auto image = test::drawGrid(t.grid.shownPicture(), scale).convertedToFormat(juce::Image::ARGB);

    const auto now = [] { return juce::Time::getMillisecondCounterHiRes(); };
    std::vector<double> workingOut, whole;
    for (int movement = 0; movement < movements; ++movement) {
        const auto before = t.grid.shownPicture();
        REQUIRE(t.context.editor.apply(setInstrumentControl(held, "sustain", 88.0 - 2 * movement)).ok());
        const auto start = now();
        t.settle();
        workingOut.push_back(now() - start);
        const auto after = t.grid.shownPicture();
        test::redrawChanges(image, before, after, scale);
        whole.push_back(now() - start);
        size_t changed = 0;
        for (size_t row = 0; row < trackCount; ++row)
            for (size_t i = 0; i < (*after.tails)[row].size(); ++i)
                changed += (*after.tails)[row][i] != (*before.tails)[row][i] ? 1 : 0;
        REQUIRE(changed == 256);
    }
    std::ranges::sort(workingOut);
    std::ranges::sort(whole);
    std::cout << "Found out: while a control is dragged, one picture of 256 notes with their tails takes "
              << whole[movements / 2] << " ms usually and " << whole.back() << " ms at worst, of which "
              << workingOut[movements / 2] << " ms are for working the tails out" << std::endl;
}

TEST_CASE("pictures of the tails: a full pattern, the smallest window, silent tracks, a selection and drags")
{
    auto picture = test::withTails(
        {.slots = test::patternWithManyStops(), .cursor = {1, 9}, .selection = SlotRect::single({1, 9})});
    for (const auto& [scale, name] : {std::pair{0.75f, "tails-smallest"}, {1.0f, "tails-usual"}, {2.0f, "tails-sharp"}})
        test::keepToLookAt(test::drawGrid(picture, scale), name);
    test::keepToLookAt(test::drawGrid(test::withTails({.slots = test::busyPattern(),
                                                       .cursor = {2, 5},
                                                       .selection = {.track = 2, .step = 5, .tracks = 3, .steps = 6},
                                                       .playheadStep = 12}),
                                      2.0f),
                       "tails-busy");

    auto silent = picture;
    silent.isSilent[0] = silent.isSilent[1] = silent.isSilent[4] = true;
    auto selected = picture;
    selected.selection = {.track = 1, .step = 9, .tracks = 3, .steps = 8};
    selected.playheadStyle = PlayheadStyle::box;
    selected.playheadStep = 21;
    test::keepToLookAt(test::stacked({test::drawGrid(silent, 1.5f), test::drawGrid(selected, 1.5f)}),
                       "tails-silent-and-selected");

    test::TestGrid t;
    t.openPattern(test::patternWithManyStops(), test::songWithEverySound());
    std::vector<juce::Image> drags;
    t.pressMiddle({0, 0});
    t.finger.dragTo(t.centreOf({0, 3}));
    drags.push_back(test::drawGrid(t.grid.shownPicture(), 1.5f));
    t.type(juce::KeyPress{juce::KeyPress::escapeKey});
    t.finger.release();
    t.finger.held = juce::ModifierKeys::leftButtonModifier;
    t.context.workspace.select({.track = 0, .step = 0, .tracks = 3, .steps = 8});
    t.finger.press(t.centreOf({0, 0}));
    t.finger.dragTo(t.centreOf({4, 11}));
    drags.push_back(test::drawGrid(t.grid.shownPicture(), 1.5f));
    t.finger.release();
    test::keepToLookAt(test::stacked(drags), "tails-dragged");
}
