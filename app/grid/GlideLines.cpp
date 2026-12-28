#include "GlideLines.h"
#include "NoteTails.h"
#include "SlotMarks.h"
#include "synth/engine/SongAutomation.h"

namespace iconsequence::grid {

namespace {
bool hasGlide(const Song& song, const Column& column)
{
    const auto glides = [](const auto& slotAndNote) { return slotAndNote.second.glide; };
    return std::ranges::any_of(column.patterns, [&](const std::optional<PatternId>& id) {
        const auto* pattern = id ? song.findPattern(*id) : nullptr;
        return pattern != nullptr && std::ranges::any_of(pattern->automation, glides);
    });
}
} // namespace

GlideLines glideLinesIn(const Song& song, std::span<const InstrumentSound> sounds, int place)
{
    if (!hasGlide(song, song.order.at(static_cast<size_t>(place))))
        return {};
    GlideLines lines;
    for (const auto& slide : SongAutomation::slidesOf(song, sounds)) {
        if (slide.toNote.place != place)
            continue;
        const auto isInColumn = slide.fromNote && slide.fromNote->place == place;
        const GlideLine line{isInColumn ? std::optional{slide.fromNote->slot} : std::nullopt, slide.toNote.slot};
        if (std::ranges::find(lines, line) == lines.end())
            lines.push_back(line);
    }
    return lines;
}

const GlideLines& GlideLinesOnScreen::of(std::shared_ptr<const Song> songNow, std::span<const InstrumentSound> sounds,
                                         int placeNow)
{
    if (song != songNow || place != placeNow) {
        lines = glideLinesIn(*songNow, sounds, placeNow);
        song = std::move(songNow);
        place = placeNow;
    }
    return lines;
}

const GlideLines& GlideLinesOfDrag::of(std::shared_ptr<const Song> before, const Song& after,
                                       std::span<const InstrumentSound> sounds, int placeNow, Contents contentsNow)
{
    if (song == before && place == placeNow && contents == contentsNow)
        return lines;
    lines = glideLinesIn(after, sounds, placeNow);
    song = std::move(before);
    place = placeNow;
    contents = std::move(contentsNow);
    ++times;
    return lines;
}

juce::RectangleList<float> partsOf(const GridLayout& layout, const GlideLine& line)
{
    juce::RectangleList<float> parts;
    if (line.to.step == 0)
        return parts; // It comes from another column, and there is no room before the note.
    const auto slot = layout.slot(line.to);
    const auto end = slot.getX() + noteMargin + lineUnderKey;
    const auto start = line.from ? layout.slot(*line.from).getRight() - noteMargin - lineUnderKey
                                 : layout.allSlots().getX();
    const auto track = line.from ? line.from->track : line.to.track;
    if (track == line.to.track) {
        parts.add(lineOnTrack(layout, track, start, end));
        return parts;
    }
    const auto before = lineOnTrack(layout, track, start, slot.getX() + lineThickness / 2);
    const auto after = lineOnTrack(layout, line.to.track, slot.getX() - lineThickness / 2, end);
    const auto rows = before.getUnion(after);
    parts.add(before);
    parts.add(rows.withLeft(after.getX()).withRight(before.getRight()));
    parts.add(after);
    return parts;
}

void drawGlideLines(juce::Graphics& g, const GridLayout& layout, const GlideLines& lines)
{
    g.setColour(look::colour::automation.interpolatedWith(look::colour::automationEdge, 0.5f));
    for (const auto& line : lines) {
        const auto parts = partsOf(layout, line);
        if (g.clipRegionIntersects(parts.getBounds().getSmallestIntegerContainer()))
            g.fillRectList(parts);
    }
}

} // namespace iconsequence::grid
