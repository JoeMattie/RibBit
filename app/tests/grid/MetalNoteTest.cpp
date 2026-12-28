#include "Drawing.h"
#include "ExamplePatterns.h"
#include "TestGrid.h"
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

GridPicture pictureOf(bool hasArp, int velocity = Velocity::highest)
{
    const Note note{.pitch = Pitch{69}, .instrument = InstrumentNumber{itsInstrument}, .velocity = Velocity{velocity}};
    GridPicture picture{.slots = {}, .cursor = {0, 0}, .selection = SlotRect::single({0, 0})};
    picture.slots.at(place) = note;
    if (hasArp)
        picture.arps[itsInstrument - 1] = {0};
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

constexpr int easyToSee = 60;
} // namespace

TEST_CASE("the key of a note is metal when its instrument has Arp on, and its face stays as it was")
{
    for (const auto scale : everyScale) {
        CAPTURE(scale);
        const auto part = [&](bool hasArp, juce::Rectangle<float> area) {
            return partOf(pictureOf(hasArp), area, scale);
        };
        CHECK(test::largestDifference(part(true, belowFace), part(false, belowFace)) > easyToSee);
        CHECK(test::largestDifference(part(true, onFace), part(false, onFace)) == 0);
    }
}

TEST_CASE("Arp of another instrument leaves a note as it was")
{
    auto picture = pictureOf(false);
    const auto before = test::drawGrid(picture);
    picture.arps.fill({0, 4, 7});
    picture.arps[itsInstrument - 1].clear();
    CHECK(test::largestDifference(test::drawGrid(picture), before) == 0);
}

TEST_CASE("the metal shows the pitches of the note's own chord, or else those of its instrument")
{
    const auto keyWith = [](const std::vector<int>& boxes, const std::vector<int>& own, float scale) {
        auto picture = pictureOf(true);
        picture.arps[itsInstrument - 1] = boxes;
        if (!own.empty()) {
            ArpPitches chord;
            for (size_t at = 0; at < own.size(); ++at)
                chord.set(at, own[at]);
            std::get<Note>(picture.slots.at(place)).arp = chord;
        }
        return partOf(picture, belowFace, scale);
    };
    const std::vector<int> close{0, 3, 7}, far{0, 12, 24};
    for (const auto scale : everyScale) {
        CAPTURE(scale);
        CHECK(test::largestDifference(keyWith(close, {}, scale), keyWith(far, {}, scale)) > 20);
        CHECK(test::largestDifference(keyWith(close, {}, scale), keyWith({0}, {}, scale)) > 10);
        CHECK(test::largestDifference(keyWith(close, far, scale), keyWith(far, {}, scale)) == 0);
        CHECK(test::largestDifference(keyWith(close, {0}, scale), keyWith({0}, {}, scale)) == 0);
    }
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
            const auto behind = test::drawGrid(empty, scale), drawn = test::drawGrid(pictureOf(true, velocity), scale);
            int most = 0;
            for (int y = 0; y < drawn.getHeight(); ++y)
                for (int x = 0; x < drawn.getWidth(); ++x)
                    if (!slot.contains(x, y) || y < top - 1)
                        most = std::max(
                            most, std::abs(drawn.getPixelAt(x, y).getGreen() - behind.getPixelAt(x, y).getGreen()));
            CHECK(most == 0);
        }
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
    GridPicture picture{.slots = {}, .cursor = {2, 2}, .selection = SlotRect::single({2, 2})};
    const std::array keys{std::pair{3, 69}, std::pair{1, 60}, std::pair{7, 55}, std::pair{6, 40}, std::pair{2, 88}};
    for (int track = 0; track < 3; ++track) // The first row is plain.
        for (int step = 0; step < 10; ++step) {
            const auto [instrument, pitch] = keys[static_cast<size_t>(step % 5)];
            const auto number = track == 0 ? instrument + 10 : instrument;
            picture.slots.at({track, step}) = Note{.pitch = Pitch{pitch},
                                                   .instrument = InstrumentNumber{number},
                                                   .velocity = Velocity{step < 5 ? 127 : 127 - 31 * (step - 5)},
                                                   .glide = step % 5 == 4};
            if (track > 0)
                picture.arps[static_cast<size_t>(number - 1)] = {0};
        }
    const auto part = places.slots(SlotRect::spanning({0, 0}, {2, 9})).expanded(5.0f);
    for (const auto& [scale, name] : {std::pair{0.75f, "metal-smallest"},
                                      {1.0f, "metal-usual"},
                                      {1.5f, "metal-smallest-sharp"},
                                      {2.0f, "metal-sharp"},
                                      {6.0f, "metal-close-up"}}) {
        const auto image = test::drawGrid(picture, scale);
        test::keepToLookAt(image.getClippedImage((part * scale).getSmallestIntegerContainer()), name);
    }
}
