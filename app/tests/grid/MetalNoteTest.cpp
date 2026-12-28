#include "Drawing.h"
#include "ExamplePatterns.h"
#include "TestGrid.h"
#include "grid/MetalKey.h"
#include "grid/SlotMarks.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <vector>

using namespace iconsequence;
using grid::GridPicture;

namespace {
constexpr std::array everyScale{0.75f, 1.0f, 1.5f, 2.0f, 3.0f}; // From the smallest window, 960 x 600, to a 4K screen.
constexpr SlotPosition place{7, 9};
constexpr int itsInstrument = 6;
const grid::GridLayout places{layout::areaBounds().grid.withZeroOrigin()};

enum class Kind { plain, metalKey, metalFace, both };

GridPicture pictureOf(Kind kind, int velocity = Velocity::highest)
{
    Note note{.pitch = Pitch{69}, .instrument = InstrumentNumber{itsInstrument}, .velocity = Velocity{velocity}};
    if (kind == Kind::metalFace || kind == Kind::both)
        note.arp = ArpPitches{};
    GridPicture picture{.slots = {}, .cursor = {0, 0}, .selection = SlotRect::single({0, 0})};
    picture.slots.at(place) = note;
    picture.hasArp[itsInstrument - 1] = kind == Kind::metalKey || kind == Kind::both;
    return picture;
}

// A part of the note, in the units of the page and from the upper left corner of its slot.
juce::Image partOf(const GridPicture& picture, juce::Rectangle<float> part, float scale)
{
    const auto area = (part + places.slot(place).getPosition()) * scale;
    return test::drawGrid(picture, scale).getClippedImage(area.toNearestInt());
}

// Of a loud note, and a little smaller, so that the thin line between the two is in neither.
const juce::Rectangle<float> onFace{6.0f, 5.0f, 27.0f, 8.0f}, belowFace{6.0f, 17.5f, 27.0f, 3.5f};

float averageBrightness(const juce::Image& image)
{
    float sum = 0;
    for (int y = 0; y < image.getHeight(); ++y)
        for (int x = 0; x < image.getWidth(); ++x)
            sum += image.getPixelAt(x, y).getPerceivedBrightness();
    return sum / static_cast<float>(image.getWidth() * image.getHeight());
}

constexpr int easyToSee = 60;
} // namespace

TEST_CASE("the key is metal when the instrument has Arp on, and the face when the note has a chord of its own")
{
    for (const auto scale : everyScale) {
        CAPTURE(scale);
        const auto part = [&](Kind kind, juce::Rectangle<float> area) { return partOf(pictureOf(kind), area, scale); };
        const auto plainFace = part(Kind::plain, onFace), plainLip = part(Kind::plain, belowFace);
        CHECK(test::largestDifference(part(Kind::metalKey, onFace), plainFace) == 0);
        CHECK(test::largestDifference(part(Kind::metalKey, belowFace), plainLip) > easyToSee);
        CHECK(test::largestDifference(part(Kind::metalFace, onFace), plainFace) > easyToSee);
        CHECK(test::largestDifference(part(Kind::metalFace, belowFace), plainLip) == 0);
        CHECK(test::largestDifference(part(Kind::both, onFace), part(Kind::metalFace, onFace)) <= 1);
        CHECK(test::largestDifference(part(Kind::both, belowFace), part(Kind::metalKey, belowFace)) <= 1);
    }
}

TEST_CASE("Arp of another instrument leaves a note as it was")
{
    auto picture = pictureOf(Kind::plain);
    const auto before = test::drawGrid(picture);
    picture.hasArp.set();
    picture.hasArp[itsInstrument - 1] = false;
    CHECK(test::largestDifference(test::drawGrid(picture), before) == 0);
}

TEST_CASE("metal stays on its note, however loud that is")
{
    for (const auto scale : everyScale)
        for (const auto velocity : {127, 90, 40, 1}) {
            CAPTURE(scale);
            CAPTURE(velocity);
            GridPicture empty{.slots = {}, .cursor = {0, 0}, .selection = SlotRect::single({0, 0})};
            const auto slot = (places.slot(place) * scale).getSmallestIntegerContainer();
            const auto top = juce::roundToInt(static_cast<float>(slot.getBottom()) -
                                              (22.5f - 6.25f * static_cast<float>(127 - velocity) / 126.0f) * scale);
            const auto behind = test::drawGrid(empty, scale),
                       drawn = test::drawGrid(pictureOf(Kind::both, velocity), scale);
            int most = 0;
            for (int y = 0; y < drawn.getHeight(); ++y)
                for (int x = 0; x < drawn.getWidth(); ++x)
                    if (!slot.contains(x, y) || y < top - 1)
                        most = std::max(
                            most, std::abs(drawn.getPixelAt(x, y).getGreen() - behind.getPixelAt(x, y).getGreen()));
            CHECK(most == 0);
        }
}

TEST_CASE("the name on a polished face stands on a darker ground than on a plain one")
{
    const juce::Rectangle<float> middle{4.0f, 9.0f, 3.0f, 4.0f}; // Beside the name, as high as its middle.
    for (const auto scale : everyScale) {
        CAPTURE(scale);
        CHECK(averageBrightness(partOf(pictureOf(Kind::metalFace), middle, scale)) <
              averageBrightness(partOf(pictureOf(Kind::plain), middle, scale)));
    }
}

TEST_CASE("only as many pictures of metal are kept as two grids can need, and each comes out the same again")
{
    grid::MetalPictures pictures;
    const juce::Rectangle tile{10.0f, 10.0f, 37.0f, 21.0f};
    constexpr float perUnit = 1.9f;
    const auto draw = [&](float lip, juce::Point<float> inPixel, grid::Metal metal) {
        juce::Image image{juce::Image::RGB, 100, 90, true};
        juce::Graphics g{image};
        g.addTransform(juce::AffineTransform::scale(perUnit));
        const grid::Pixels pixels{.perUnit = perUnit, .origin = {}};
        pictures.draw(g, {tile + inPixel / perUnit, lip, pixels}, metal, pixels);
        return image;
    };
    const auto first = draw(6.25f, {}, {.key = true, .face = true});
    int drawn = 0;
    size_t most = 0;
    for (float lip = 1.0f; lip < 13.0f; lip += 1.0f / perUnit)
        for (int across = 0; across < 4; ++across)
            for (int down = 0; down < 4; ++down)
                for (const auto metal :
                     {grid::Metal{.key = true}, grid::Metal{.face = true}, grid::Metal{true, true}}) {
                    draw(lip, juce::Point{across, down}.toFloat() / 4.0f, metal);
                    ++drawn;
                    most = std::max(most, pictures.count());
                }
    CHECK(drawn > static_cast<int>(2 * pictures.enoughForGrid));
    CHECK(most <= 2 * pictures.enoughForGrid);
    CHECK(pictures.count() >= pictures.enoughForGrid);
    CHECK(test::largestDifference(draw(6.25f, {}, {.key = true, .face = true}), first) == 0);
}

TEST_CASE("switching Arp of an instrument changes the keys of its notes at once")
{
    test::SevenInstrumentGrid t;
    SlotGrid slots;
    slots.at({0, 0}) = Note{.pitch = Pitch{60}, .instrument = InstrumentNumber{2}};
    slots.at({3, 8}) = Note{.pitch = Pitch{60}, .instrument = InstrumentNumber{3}};
    t.openPattern(slots, t.context.editor.song());
    const auto picture = [&] {
        t.settle();
        return t.grid.createComponentSnapshot(t.grid.getLocalBounds(), true, 1.0f);
    };
    const auto changes = [&](const juce::Image& one, const juce::Image& other, SlotPosition position) {
        const auto slot = t.grid.slotPlaces().slot(position).toNearestInt();
        return test::largestDifference(one.getClippedImage(slot), other.getClippedImage(slot)) > easyToSee;
    };
    const auto before = picture();
    REQUIRE(t.context.editor.apply(setInstrumentControl(InstrumentNumber{2}, "arpeggio", std::string{"on"})).ok());
    const auto on = picture();
    CHECK(changes(before, on, {0, 0}));
    CHECK_FALSE(changes(before, on, {3, 8}));
    t.context.editor.undo();
    CHECK(test::largestDifference(picture(), before) == 0);
}

TEST_CASE("pictures of metal notes, close up")
{
    GridPicture picture{.slots = {}, .cursor = {4, 2}, .selection = SlotRect::single({4, 2})};
    const std::array keys{std::pair{3, 69}, std::pair{1, 60}, std::pair{7, 55}, std::pair{6, 40}, std::pair{2, 88}};
    for (int row = 0; row < 4; ++row) // Both, only the key, only the face, and plain.
        for (int step = 0; step < 10; ++step) {
            const auto [instrument, pitch] = keys[static_cast<size_t>(step % 5)];
            Note note{.pitch = Pitch{pitch}, .instrument = InstrumentNumber{instrument + 10 * (row % 2)}};
            note.velocity = Velocity{step < 5 ? 127 : 127 - 25 * (step - 4)};
            note.glide = step % 5 == 4;
            if (row == 0 || row == 2)
                note.arp = ArpPitches{};
            picture.slots.at({row, step}) = note;
            picture.slots.at({4, step}) = note;
            if (row < 2)
                picture.hasArp[static_cast<size_t>(note.instrument.value() - 1)] = true;
        }
    const auto part = places.slots(SlotRect::spanning({0, 0}, {4, 10})).expanded(5.0f);
    for (const auto& [scale, name] : {std::pair{0.75f, "metal-smallest"},
                                      {1.0f, "metal-usual"},
                                      {1.5f, "metal-smallest-sharp"},
                                      {2.0f, "metal-sharp"},
                                      {6.0f, "metal-close-up"}}) {
        const auto image = test::drawGrid(picture, scale);
        test::keepToLookAt(image.getClippedImage((part * scale).getSmallestIntegerContainer()), name);
    }
}

// All four kinds, also selected, gliding and held, among plain notes, as somebody would see them.
TEST_CASE("pictures of metal notes on the page")
{
    constexpr int lead = 1, bass = 6, pad = 12, bells = 20;
    auto song = test::songWithEverySound();
    for (const auto number : {lead, pad})
        song.instruments.at(static_cast<size_t>(number - 1)).controls["arpeggio"] = std::string{"on"};
    SlotGrid slots;
    const auto put = [&](SlotPosition position, int instrument, int pitch, std::vector<int> chord, bool glide = false) {
        Note note{.pitch = Pitch{pitch}, .instrument = InstrumentNumber{instrument}, .glide = glide};
        if (!chord.empty())
            note.arp = ArpPitches{};
        for (size_t which = 0; which < chord.size(); ++which)
            note.arp->set(which, chord[which]);
        slots.at(position) = note;
    };
    const std::vector<int> major{0, 4, 7}, minor{0, 3, 7}, seventh{0, 4, 7, 11}, wide{0, 7, 12, 16, 24};
    constexpr std::array roots{62, 58, 65, 60};
    for (int bar = 0; bar < 4; ++bar) {
        const auto step = 8 * bar, root = roots[static_cast<size_t>(bar)];
        const auto& chord = bar == 0 ? minor : major;
        put({0, step}, lead, root, chord);
        put({0, step + 4}, lead, root + 12, bar % 2 == 0 ? wide : seventh, true);
        put({1, step + 2}, lead, root + 7, {});
        put({1, step + 5}, lead, root + 4, {}, true);
        put({3, step}, pad, root - 12, chord);
        put({5, step}, pad, root, {});
        put({6, step + 1}, bells, root + 12, seventh);
        put({6, step + 3}, bells, root + 19, chord);
        for (const auto offbeat : {0, 3, 6})
            put({8, step + offbeat}, bass, root - 24, {});
        put({10, step + 4}, bells, root + 24, {});
        slots.at({3, step + 7}) = Stop{};
    }
    test::TestGrid t;
    t.openPattern(slots, song);
    PageView page{t.model};
    for (const auto& [size, name] :
         {std::pair{juce::Point{1280, 800}, "page-1280x800"}, {{960, 600}, "page-960x600"}}) {
        page.setSize(size.x, size.y);
        t.tap({0, 0});
        t.settle();
        for (const auto sharpness : {1, 2})
            test::keepToLookAt(page.createComponentSnapshot(page.getLocalBounds(), true, static_cast<float>(sharpness)),
                               juce::String{"metal-"} + name + (sharpness == 2 ? "-sharp" : ""));
    }
}
