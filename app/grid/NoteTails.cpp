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
            const auto pitch = std::get<Note>(slots.at({track, tail.step})).pitch;
            all[index].push_back({pitch, std::move(tail)});
        }
    }
    return all;
}
} // namespace

std::shared_ptr<const NoteTails> TailsOnScreen::of(const SlotGrid& slotsNow, std::shared_ptr<const Song> songNow)
{
    const auto isOtherSong = songNow != song;
    if (tails && !isOtherSong && slotsNow == slots)
        return tails;
    if (isOtherSong)
        sounds = std::vector<InstrumentSound>(songNow->instruments.begin(), songNow->instruments.end());
    song = std::move(songNow);
    slots = slotsNow;

    auto now = tailsIn(slots, sounds, song->tempo, song->shuffle);
    if (!tails || now != *tails)
        tails = std::make_shared<const NoteTails>(std::move(now));
    return tails;
}

juce::Rectangle<float> tailBounds(const GridLayout& layout, int track, const Tail& tail)
{
    constexpr float thickness = 5.0f, underKey = 1.25f;
    constexpr float aboveBottom = 9.5f; // Where the face of every key is, however high it stands.
    const auto key = layout.slot({track, tail.step}).reduced(noteMargin);
    const auto start = key.getRight() - underKey, middle = key.getBottom() - aboveBottom;
    auto end = xOf(tail.end, layout);
    if (tail.endedBy == TailEnd::stop)
        end += noteMargin + underKey;
    else if (tail.endedBy != TailEnd::faded)
        end -= noteMargin; // With the slot before. The gap between two slots stays free.
    constexpr float tooLittleToSee = 0.01f; // And more than the rounding of a place.
    if (end < key.getRight() + tooLittleToSee)
        return {};
    return juce::Rectangle<float>::leftTopRightBottom(start, middle - thickness / 2, end, middle + thickness / 2);
}

// One rectangle for all neighbouring columns of pixels that look the same.
void drawTail(juce::Graphics& g, const GridLayout& layout, int track, const NoteTail& note, const Pixels& pixels)
{
    const auto bounds = tailBounds(layout, track, note.tail);
    const auto shown = bounds.getIntersection(g.getClipBounds().toFloat());
    if (shown.isEmpty())
        return;
    const auto colour = look::noteFill(note.pitch);
    const auto columnAt = [&](float x) { return pixels.origin.x + x * pixels.perUnit; };
    const auto leftOf = [&](float column) { return (column - pixels.origin.x) / pixels.perUnit; };
    const auto last = std::nextafter(note.tail.end, 0.0); // The gap before a stop comes after the end.
    const auto opacityOf = [&](float column) {
        const auto place = std::min(placeAt(leftOf(column + 0.5f), layout), last);
        return colour.withAlpha(tailStrength * note.tail.loudnessAt(place)).getAlpha();
    };

    const auto end = std::ceil(columnAt(shown.getRight()));
    for (auto column = std::floor(columnAt(shown.getX())); column < end;) {
        const auto first = column;
        const auto opacity = opacityOf(first);
        do
            ++column;
        while (column < end && opacityOf(column) == opacity);
        g.setColour(colour.withAlpha(opacity));
        g.fillRect(bounds.withLeft(std::max(leftOf(first), bounds.getX()))
                       .withRight(std::min(leftOf(column), bounds.getRight())));
    }
}

} // namespace iconsequence::grid
