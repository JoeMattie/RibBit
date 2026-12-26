#include "GridPicture.h"
#include "SlotMarks.h"
#include "StopLines.h"

#include <cmath>

namespace iconsequence::grid {

namespace {
constexpr float playheadThickness = 3.0f;

// Green is only for the cursor and the selection. The text on notes is as white as the playhead. The line and END where
// the pattern ends are quieter.
const auto playheadColour = look::colour::focus;
const auto selectionColour = look::colour::active;

bool isOddBeat(int step)
{
    return (step / stepsPerBeat) % 2 != 0;
}

// JUCE's drawRoundedRectangle leaves the edge out on Windows when only its outer half has to be drawn again, as beside
// the gliding line.
void drawRoundedEdge(juce::Graphics& g, juce::Rectangle<float> middleOfEdge, float corner, float thickness)
{
    juce::Path path;
    path.addRoundedRectangle(middleOfEdge, corner);
    g.strokePath(path, juce::PathStrokeType{thickness});
}

// Runs for every slot that has to be drawn now, which is only a few of them during playback.
template <typename Draw>
void forTouchedSlots(juce::Graphics& g, const GridLayout& layout, Draw draw)
{
    for (int track = 0; track < trackCount; ++track)
        for (int step = 0; step < stepCount; ++step) {
            const auto bounds = layout.slot({track, step});
            if (g.clipRegionIntersects(bounds.getSmallestIntegerContainer()))
                draw(SlotPosition{track, step}, bounds);
        }
}

// Each beat has its first step's number above it. A dash takes the place of the number it is on.
void paintBeatNumbers(juce::Graphics& g, const GridLayout& layout, const GridPicture& picture)
{
    const auto dashStep = picture.playheadStyle == PlayheadStyle::dash ? picture.playheadStep : std::nullopt;
    g.setColour(look::colour::textQuiet);
    g.setFont(look::font::heading());
    for (int step = 0; step < stepCount; step += stepsPerBeat)
        if (step != dashStep)
            g.drawText(juce::String{step + 1}, layout.header(step).withTrimmedLeft(3.0f),
                       juce::Justification::centredLeft, false);
}

// On whole pixels, because half a pixel of black is grey, and then the lines would not all look equally thick.
void paintGroupLines(juce::Graphics& g, const GridLayout& layout, const Pixels& pixels)
{
    g.setColour(look::colour::groupLine);
    for (int group = 0; group + 1 < rowCount; ++group) {
        const auto line = layout.lineUnderGroup(group);
        const auto thickness = std::round(line.getHeight() * pixels.perUnit);
        const auto top = std::round(pixels.origin.y + line.getCentreY() * pixels.perUnit - thickness / 2);
        g.fillRect(line.withY((top - pixels.origin.y) / pixels.perUnit).withHeight(thickness / pixels.perUnit));
    }
}

// A silent track also has the sign, below its number. Two digits are narrower, to stay clear of a playhead on the first
// step.
void paintTrackNumbers(juce::Graphics& g, const GridLayout& layout, const GridPicture& picture)
{
    for (int track = 0; track < trackCount; ++track) {
        auto label = layout.trackLabel(track);
        const auto isCurrent = track == picture.cursor.track;
        if (isCurrent) {
            g.setColour(selectionColour);
            g.fillRoundedRectangle(label.reduced(1.0f), 3.0f);
        }
        const auto colour = isCurrent ? look::colour::page : look::colour::textQuiet;
        if (picture.isSilent[static_cast<size_t>(track)]) {
            constexpr float playheadReach = 2.0f; // Of the line and the box, when they are on the first step.
            constexpr float numberHeight = 11.5f;
            const auto below = label.withTrimmedTop(numberHeight);
            const auto free = below.withTrimmedRight(playheadReach).withTrimmedLeft(1.0f);
            look::drawSilentSign(g, free.withTrimmedBottom(3.0f).withTrimmedTop(0.5f), colour);
            label.setHeight(numberHeight);
        }
        const auto number = juce::String{track + 1};
        g.setColour(colour);
        g.setFont(look::font::heading().withHorizontalScale(number.length() == 1 ? 1.0f : 0.8f));
        g.drawText(number, label, juce::Justification::centred, false);
    }
}

// The empty ones are hollow on a silent track, so that the whole row shows it. Notes and stops look as always.
void paintSlots(juce::Graphics& g, const GridLayout& layout, const GridPicture& picture)
{
    constexpr float edge = 1.5f;
    const auto bright = look::colour::divider;
    const auto dark = look::colour::control.interpolatedWith(look::colour::panel, 0.4f);
    forTouchedSlots(g, layout, [&](SlotPosition position, juce::Rectangle<float> bounds) {
        const auto isOdd = isOddBeat(position.step);
        const auto isEmpty = std::holds_alternative<Empty>(picture.slots.at(position));
        if (isEmpty && picture.isSilent[static_cast<size_t>(position.track)]) {
            g.setColour(isOdd ? look::colour::divider : look::colour::outline.withAlpha(0.7f));
            drawRoundedEdge(g, bounds.reduced(1.0f + edge / 2), 4.0f, edge);
        } else {
            g.setColour(isOdd ? dark : bright);
            g.fillRoundedRectangle(bounds.reduced(1.0f), 4.0f);
        }
    });
}

void paintNotesAndStops(juce::Graphics& g, const GridLayout& layout, const SlotGrid& slots, const Pixels& pixels)
{
    const auto lines = stopLines(slots);
    for (const auto& line : lines)
        if (g.clipRegionIntersects(layout.slots(SlotRect::spanning(line.from, line.to)).getSmallestIntegerContainer()))
            drawStopLine(g, layout.slot(line.from), layout.slot(line.to), noteColours(line.pitch, line.instrument));

    forTouchedSlots(g, layout, [&](SlotPosition position, juce::Rectangle<float> bounds) {
        if (const auto line = std::ranges::find(lines, position, &StopLine::to); line != lines.end())
            drawStop(g, bounds, noteColours(line->pitch, line->instrument), pixels);
        else
            drawSlotMark(g, bounds, slots.at(position), pixels);
    });
}

// The slots that hold the break, which stay bright so that it is clear what ends the pattern.
void paintEndOfPattern(juce::Graphics& g, const GridLayout& layout, const GridPicture& picture, int playedSteps,
                       const Pixels& pixels)
{
    if (playedSteps == stepCount)
        return;
    for (int track = 0; track < trackCount; ++track)
        if (const SlotPosition position{track, playedSteps};
            std::holds_alternative<PatternBreak>(picture.slots.at(position)))
            drawSlotMark(g, layout.slot(position), PatternBreak{}, pixels);
}

// Dark, with stripes, so that it does not depend on seeing the difference in brightness.
void paintStepsThatNeverPlay(juce::Graphics& g, const GridLayout& layout, int playedSteps)
{
    if (playedSteps == stepCount)
        return;

    const auto area = layout.slots(SlotRect::spanning({0, playedSteps}, {trackCount - 1, stepCount - 1}));
    const juce::Graphics::ScopedSaveState state{g};
    if (!g.reduceClipRegion(area.getSmallestIntegerContainer()))
        return;
    constexpr float cover = 0.6f; // With more, the names of the notes in the middle would be too hard to read.
    g.setColour(look::colour::page.withAlpha(cover));
    g.fillRect(area);

    constexpr float stripeGap = 13.0f;
    g.setColour(look::colour::outline.withAlpha(0.35f));
    for (auto x = area.getX() - area.getHeight(); x < area.getRight(); x += stripeGap)
        g.drawLine(x, area.getBottom(), x + area.getHeight(), area.getY(), 1.0f);

    g.setColour(look::colour::outline);
    g.fillRect(area.withWidth(2.0f));
}

// A bright line between two dark ones, so it shows on any colour of note.
void drawOutline(juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour colour, float thickness)
{
    g.setColour(look::colour::page);
    drawRoundedEdge(g, bounds, 5.0f, thickness + 2.0f);
    g.setColour(colour);
    drawRoundedEdge(g, bounds, 5.0f, thickness);
}

enum class FrameEdge { solid, dashed };

// Lies outside the slots, so that the borders of their notes stay in sight. A thin dark line keeps it apart from them,
// because a border can have nearly the same colour.
struct Frame {
    SlotRect slots;
    juce::Colour colour;
    FrameEdge edge;

    static constexpr float dark = 1.25f, bright = 2.75f;
};

void drawDarkPart(juce::Graphics& g, const GridLayout& layout, const Frame& frame)
{
    constexpr float both = Frame::dark + Frame::bright;
    static_assert(both - noteMargin <= outlineReach);
    g.setColour(look::colour::page);
    drawRoundedEdge(g, layout.slots(frame.slots).reduced(noteMargin).expanded(both / 2), keyCorner + both / 2, both);
}

void drawBrightPart(juce::Graphics& g, const GridLayout& layout, const Frame& frame)
{
    constexpr float bright = Frame::bright, middle = Frame::dark + bright / 2, corner = keyCorner + middle;
    const auto line = layout.slots(frame.slots).reduced(noteMargin).expanded(middle);
    g.setColour(frame.colour);
    if (frame.edge == FrameEdge::solid)
        return drawRoundedEdge(g, line, corner, bright);

    juce::Path path, dashes;
    path.addRoundedRectangle(line, corner);
    constexpr std::array lengths{8.0f, 5.0f};
    juce::PathStrokeType{bright}.createDashedStroke(dashes, path, lengths.data(), static_cast<int>(lengths.size()));
    g.fillPath(dashes);
}

// Lies under the notes, so that they stay easy to read. The cursor is enough to mark a single slot, except
// while a box is being drawn, because then every slot that it selects lights up.
void paintSelectionTint(juce::Graphics& g, const GridLayout& layout, const GridPicture& picture)
{
    if (picture.selection == SlotRect::single(picture.cursor) && !picture.selectionBox)
        return;
    g.setColour(selectionColour.withAlpha(0.3f));
    g.fillRoundedRectangle(layout.slots(picture.selection).reduced(1.0f), 5.0f);
}

// Around the selected slots, around the cursor on top of them, and around the place that a dragged block leaves.
std::vector<Frame> framesIn(const GridPicture& picture)
{
    std::vector<Frame> frames;
    if (picture.liftedFrom)
        frames.push_back(
            {*picture.liftedFrom, look::colour::outline, picture.landsAsCopy ? FrameEdge::solid : FrameEdge::dashed});
    if (picture.liftedFrom || picture.selection != SlotRect::single(picture.cursor))
        frames.push_back(
            {picture.selection, selectionColour, picture.liftedFrom ? FrameEdge::dashed : FrameEdge::solid});
    frames.push_back({SlotRect::single(picture.cursor), selectionColour, FrameEdge::solid});
    return frames;
}

// Thin, so that it does not look like the edge of the selected slots. Bright dashes on a dark line show on any
// colour of note.
void paintSelectionBox(juce::Graphics& g, juce::Rectangle<float> box)
{
    constexpr float thickness = 1.5f;
    g.setColour(look::colour::page);
    g.drawRect(box.expanded(thickness / 2), thickness);

    const std::array dashes{6.0f, 4.0f};
    g.setColour(selectionColour);
    for (const auto& edge :
         {juce::Line{box.getTopLeft(), box.getTopRight()}, juce::Line{box.getBottomLeft(), box.getBottomRight()},
          juce::Line{box.getTopLeft(), box.getBottomLeft()}, juce::Line{box.getTopRight(), box.getBottomRight()}})
        g.drawDashedLine(edge, dashes.data(), static_cast<int>(dashes.size()), thickness);
}

// The sign that computers show for a copy. It does not depend on colour.
void paintCopySign(juce::Graphics& g, const GridLayout& layout, const SlotRect& landingPlace)
{
    const auto sign = copySign(layout, landingPlace);
    g.setColour(look::colour::page);
    g.fillEllipse(sign);
    g.setColour(selectionColour);
    g.fillEllipse(sign.reduced(1.5f));
    g.setColour(look::colour::page);
    g.fillRect(sign.withSizeKeepingCentre(10.0f, 2.5f));
    g.fillRect(sign.withSizeKeepingCentre(2.5f, 10.0f));
}

// The box and the dash mark a whole step. The line glides, so it is a component of its own on top of the grid.
void paintPlayhead(juce::Graphics& g, const GridLayout& layout, const GridPicture& picture)
{
    const auto step = *picture.playheadStep;
    switch (picture.playheadStyle) {
    case PlayheadStyle::line:
        break;
    case PlayheadStyle::box:
        drawOutline(g, layout.slots(wholeStep(step)).reduced(0.5f), playheadColour, playheadThickness);
        break;
    case PlayheadStyle::dash:
        g.setColour(playheadColour);
        g.fillRoundedRectangle(layout.header(step).reduced(1.0f, 4.5f), 3.0f);
        break;
    }
}
} // namespace

void paintGrid(juce::Graphics& g, const GridLayout& layout, const GridPicture& picture, const Pixels& pixels)
{
    paintBeatNumbers(g, layout, picture);
    paintSlots(g, layout, picture);
    paintGroupLines(g, layout, pixels);
    paintSelectionTint(g, layout, picture);

    paintNotesAndStops(g, layout, picture.slots, pixels);

    const auto playedSteps = playedStepCount(picture.slots);
    paintStepsThatNeverPlay(g, layout, playedSteps);
    paintEndOfPattern(g, layout, picture, playedSteps, pixels);
    if (picture.playheadStep)
        paintPlayhead(g, layout, picture);
    for (const auto& frame : framesIn(picture)) {
        drawDarkPart(g, layout, frame);
        drawBrightPart(g, layout, frame);
    }
    paintTrackNumbers(g, layout, picture); // Over the frames, which reach into this column at the first step.
    if (picture.landsAsCopy)
        paintCopySign(g, layout, picture.selection);
    if (picture.selectionBox)
        paintSelectionBox(g, *picture.selectionBox);
}

void paintFramesOverLine(juce::Graphics& g, const GridLayout& layout, const GridPicture& picture,
                         juce::Rectangle<int> line)
{
    const juce::Graphics::ScopedSaveState state{g};
    if (line.isEmpty() || !g.reduceClipRegion(line))
        return;
    for (const auto& frame : framesIn(picture))
        if (g.clipRegionIntersects(layout.slots(frame.slots).expanded(outlineReach).getSmallestIntegerContainer()))
            drawBrightPart(g, layout, frame);
}

} // namespace iconsequence::grid
