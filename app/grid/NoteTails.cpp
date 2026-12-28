#include "NoteTails.h"
#include "SlotMarks.h"

#include <cmath>

namespace iconsequence::grid {

namespace {
float xOf(double place, const GridLayout& layout)
{
    const auto all = layout.allSlots();
    return all.getX() + static_cast<float>(place / stepCount) * all.getWidth();
}

double placeAt(float x, const GridLayout& layout)
{
    const auto all = layout.allSlots();
    return static_cast<double>((x - all.getX()) / all.getWidth()) * stepCount;
}

NoteTails tailsIn(const SlotGrid& slots, std::span<const InstrumentSound> sounds, Tempo tempo, Shuffle shuffle)
{
    const auto ends = endSteps(slots.slots);
    NoteTails all;
    for (int track = 0; track < trackCount; ++track) {
        const auto index = static_cast<size_t>(track);
        for (auto& tail : tailsOf(slots.slots[index], ends, sounds, tempo, shuffle)) {
            const auto& note = std::get<Note>(slots.at({track, tail.step}));
            all[index].push_back({note.pitch, note.instrument, std::move(tail)});
        }
    }
    return all;
}
} // namespace

void TailsOnScreen::follow(std::shared_ptr<const Song> songNow)
{
    if (songNow == song)
        return;
    sounds = std::vector<InstrumentSound>(songNow->instruments.begin(), songNow->instruments.end());
    song = std::move(songNow);
    isOutdated = true;
}

std::shared_ptr<const NoteTails> TailsOnScreen::of(const SlotGrid& slotsNow, std::shared_ptr<const Song> songNow)
{
    follow(std::move(songNow));
    if (tails && !isOutdated && slotsNow == slots)
        return tails;
    slots = slotsNow;
    isOutdated = false;

    ++times;
    auto now = tailsIn(slots, sounds, song->tempo, song->shuffle);
    if (!tails || now != *tails)
        tails = std::make_shared<const NoteTails>(std::move(now));
    return tails;
}

juce::Rectangle<float> lineOnTrack(const GridLayout& layout, int track, float start, float end)
{
    constexpr float aboveBottom = 9.5f; // Where the face of every key is, however high it stands.
    const auto middle = layout.slot({track, 0}).reduced(noteMargin).getBottom() - aboveBottom;
    return juce::Rectangle<float>::leftTopRightBottom(start, middle - lineThickness / 2, end,
                                                      middle + lineThickness / 2);
}

juce::Rectangle<float> tailBounds(const GridLayout& layout, int track, const Tail& tail)
{
    const auto key = layout.slot({track, tail.step}).reduced(noteMargin);
    auto end = xOf(tail.end, layout);
    if (tail.endedBy == TailEnd::stop)
        end += noteMargin + lineUnderKey;
    else if (tail.endedBy != TailEnd::faded)
        end -= noteMargin; // With the slot before. The gap between two slots stays free.
    constexpr float tooLittleToSee = 0.01f; // And more than the rounding of a place.
    if (end < key.getRight() + tooLittleToSee)
        return {};
    return lineOnTrack(layout, track, key.getRight() - lineUnderKey, end);
}

// How much of each pixel in a row or a column lies between two edges.
float shareOf(int pixel, float from, float to)
{
    const auto left = static_cast<float>(pixel);
    return std::max(0.0f, std::min(left + 1, to) - std::max(left, from));
}

juce::Colour colourOf(const NoteTail& note, const look::InstrumentColours& instruments)
{
    return look::noteFill(note.pitch, instruments[static_cast<size_t>(note.instrument.value() - 1)]);
}

// One picture for the whole track. A tail that fades has another opacity in every column of pixels. As rectangles they
// would be thousands of commands for each picture of the window, which macOS and Windows are slow with.
void drawTails(juce::Graphics& g, const GridLayout& layout, int track, const std::vector<NoteTail>& notes,
               const look::InstrumentColours& instruments, const Pixels& pixels)
{
    const auto toPixels = juce::AffineTransform::scale(pixels.perUnit).translated(pixels.origin);
    const auto clip = g.getClipBounds().toFloat();
    juce::Rectangle<float> all;
    for (const auto& note : notes)
        all = all.getUnion(tailBounds(layout, track, note.tail).getIntersection(clip));
    if (all.isEmpty())
        return;

    const auto area = all.transformedBy(toPixels).getSmallestIntegerContainer();
    juce::Image picture{juce::Image::ARGB, area.getWidth(), area.getHeight(), true};
    {
        const juce::Image::BitmapData data{picture, juce::Image::BitmapData::writeOnly};
        for (const auto& note : notes) {
            const auto tail = tailBounds(layout, track, note.tail).transformedBy(toPixels);
            const auto colour = colourOf(note, instruments);
            const auto last = std::nextafter(note.tail.end, 0.0); // The gap before a stop comes after the end.
            const auto columns = tail.getSmallestIntegerContainer().getIntersection(area);
            for (int x = columns.getX(); x < columns.getRight(); ++x) {
                const auto middle = (static_cast<float>(x) + 0.5f - pixels.origin.x) / pixels.perUnit;
                const auto loudness = note.tail.loudnessAt(std::min(placeAt(middle, layout), last));
                const auto opacity = tailStrength * loudness * shareOf(x, tail.getX(), tail.getRight());
                for (int y = columns.getY(); y < columns.getBottom(); ++y)
                    data.setPixelColour(x - area.getX(), y - area.getY(),
                                        colour.withAlpha(opacity * shareOf(y, tail.getY(), tail.getBottom())));
            }
        }
    }
    g.setOpacity(1.0f); // Or that of the last colour counts here too.
    g.drawImageTransformed(
        picture, juce::AffineTransform::translation(area.getPosition().toFloat()).followedBy(toPixels.inverted()));
}

} // namespace iconsequence::grid
