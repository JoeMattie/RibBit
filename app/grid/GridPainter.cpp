#include "GridPicture.h"
#include "../controls/CellOutline.h"
#include "SlotMarks.h"

#include <cmath>

namespace iconsequence::grid {

namespace {
constexpr float playheadThickness = 3.0f;

juce::Colour selectionColourIn(const GridPicture& picture)
{
    if (picture.isBoxBeingDrawn)
        return juce::Colours::white;
    if (picture.landsAsCopy)
        return look::colour::ribbitRed;
    if (picture.liftedFrom)
        return look::colour::focus;
    return look::colourOf(picture.selectorColour).interpolatedWith(look::colour::ribbitRed, picture.redness);
}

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
void forTouchedSlots(juce::Graphics& g, const GridLayout& layout, const SlotGrid* marks, Draw draw)
{
    for (int track = 0; track < trackCount; ++track)
        for (int step = 0; step < stepCount; ++step) {
            const SlotPosition position{track, step};
            const auto cell = layout.slot(position);
            const auto bounds = marks ? markBounds(cell, marks->at(position)) : cell;
            const auto painted = bounds.getUnion(cell);
            if (g.clipRegionIntersects(painted.getSmallestIntegerContainer()))
                draw(position, bounds);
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
            g.setColour(look::colour::active);
            g.fillRoundedRectangle(label.reduced(1.0f), 3.0f);
        }
        const auto colour = isCurrent ? look::colour::textOnActive : look::colour::textQuiet;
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

void paintSlots(juce::Graphics& g, const GridLayout& layout, const GridPicture& picture)
{
    const auto bright = picture.back ? look::colour::backBright : look::colour::slotBright;
    const auto dark = picture.back ? look::colour::backDark : look::colour::slotDark;
    forTouchedSlots(g, layout, nullptr, [&](SlotPosition position, juce::Rectangle<float> bounds) {
        g.setColour(isOddBeat(position.step) ? dark : bright);
        g.fillRoundedRectangle(bounds.reduced(1.0f), 4.0f);
        const auto* note = std::get_if<Note>(&picture.slots.at(position));
        if (note && note->offset != NoteOffset{}) {
            const auto recess = bounds.reduced(noteMargin + 1.0f);
            g.setColour(juce::Colours::black.withAlpha(0.42f));
            g.fillRoundedRectangle(recess, 3.0f);
            g.setColour(juce::Colours::black.withAlpha(0.48f));
            g.fillRoundedRectangle(recess.withHeight(3.0f), 1.5f);
        }
    });
}

void paintTails(juce::Graphics& g, const GridLayout& layout, const GridPicture& picture, const Pixels& pixels)
{
    for (int track = 0; track < trackCount; ++track)
        if (g.clipRegionIntersects(layout.slots(SlotRect::wholeTrack(track)).getSmallestIntegerContainer()))
            drawTails(g, layout, track, (*picture.tails)[static_cast<size_t>(track)], picture.instrumentColours,
                      pixels);
}

void paintNotesAndStops(juce::Graphics& g, const GridLayout& layout, const GridPicture& picture, const Pixels& pixels)
{
    forTouchedSlots(g, layout, &picture.slots, [&](SlotPosition position, juce::Rectangle<float> bounds) {
        const auto x = layout.slot(position).getX();
        const auto nameShift = x != bounds.getX() && position.step >= firstPitchKeptInCell(picture.slots, position.track)
                                   ? x - bounds.getX()
                                   : 0.0f;
        drawSlotMark(g, bounds, picture.slots.at(position), {picture.instrumentColours, picture.arps}, pixels,
                     nameShift);
    });
}

// What stands on the front shines through a little, so that it is clear where a note of the back belongs.
void paintFrontBehindBack(juce::Graphics& g, const GridLayout& layout, const GridPicture& picture,
                          const Pixels& pixels)
{
    constexpr float strength = 0.32f;
    g.beginTransparencyLayer(strength);
    paintTails(g, layout, picture, pixels);
    paintNotesAndStops(g, layout, picture, pixels);
    g.endTransparencyLayer();
}

void paintBack(juce::Graphics& g, const GridLayout& layout, const GridPicture& picture, const Pixels& pixels)
{
    for (const auto& [position, note] : *picture.back)
        if (const auto bounds = layout.slot(position); g.clipRegionIntersects(bounds.getSmallestIntegerContainer()))
            drawAutomationNote(g, bounds, note, picture.armed == position, pixels);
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
            drawSlotMark(g, layout.slot(position), PatternBreak{}, {picture.instrumentColours, picture.arps}, pixels);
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

// Lies outside the slots, so that the borders of their notes stay in sight. A thin dark line keeps it apart from them,
// because a border can have nearly the same colour.
struct Frame {
    SlotRect slots;
    juce::Colour colour;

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
    drawRoundedEdge(g, line, corner, bright);
}

// The cursor is enough to mark a single slot, except while a box is being drawn, because then every slot that it
// selects lights up.
std::optional<juce::Colour> selectionTintIn(const GridPicture& picture)
{
    if ((picture.cells || picture.selection == SlotRect::single(picture.cursor)) && !picture.isBoxBeingDrawn)
        return std::nullopt;
    return selectionColourIn(picture).withAlpha(0.3f);
}

// Lies under the notes, so that they stay easy to read.
void paintSelectionTint(juce::Graphics& g, const GridLayout& layout, const GridPicture& picture)
{
    if (picture.cells) {
        const auto colour = picture.liftedFrom ? selectionColourIn(picture) : look::colourOf(picture.selectorColour);
        g.setColour(colour.withAlpha(0.3f));
        for (const auto box : picture.cells->rectangles())
            g.fillRect(layout.slots({box.getY(), box.getX(), box.getHeight(), box.getWidth()}));
    }
    if (const auto tint = selectionTintIn(picture)) {
        g.setColour(*tint);
        g.fillRoundedRectangle(layout.slots(picture.selection).reduced(1.0f), 5.0f);
    }
}

// Half of the panel over a row leaves half of the row. That costs a few rectangles, where a layer for each row would
// cost a picture. The tint keeps its strength, because the panel has it too where it lies over the selection.
void paintFadeOfSilentTracks(juce::Graphics& g, const GridLayout& layout, const GridPicture& picture)
{
    constexpr float strength = 0.5f;
    constexpr float besideGroupLine = 0.5f; // Which can come this far into the rows, on whole pixels.
    const auto tint = selectionTintIn(picture);
    const auto tinted = tint ? layout.slots(picture.selection).reduced(1.0f) : juce::Rectangle<float>{};
    const auto panel = look::colour::panel;
    for (int track = 0; track < trackCount; ++track) {
        auto row = layout.slots(SlotRect::wholeTrack(track));
        const auto isSilent = picture.isSilent[static_cast<size_t>(track)];
        if (!isSilent || !g.clipRegionIntersects(row.getSmallestIntegerContainer()))
            continue;
        if (track % tracksInPattern == 0)
            row.removeFromTop(besideGroupLine);
        if (track % tracksInPattern == tracksInPattern - 1)
            row.removeFromBottom(besideGroupLine);
        const auto selected = row.getIntersection(tinted);
        juce::RectangleList<float> others{row};
        others.subtract(selected);
        g.setColour(panel.withAlpha(strength));
        g.fillRectList(others);
        if (!selected.isEmpty()) {
            g.setColour(panel.overlaidWith(*tint).withAlpha(strength));
            g.fillRect(selected);
        }
    }
}

// Around the selected slots, and around the cursor on top of them. During a drag, around the place that the block
// leaves and the one where it will land. The cursor is left out then, because it would hide the colour around a single
// note.
std::vector<Frame> framesIn(const GridPicture& picture)
{
    const auto colour = selectionColourIn(picture);
    if (picture.liftedFrom && !picture.cells)
        return {{*picture.liftedFrom, look::colour::outline}, {picture.selection, colour}};
    std::vector<Frame> frames;
    if (!picture.cells || picture.isBoxBeingDrawn) {
        if (picture.selection != SlotRect::single(picture.cursor))
            frames.push_back({picture.selection, colour});
        frames.push_back({SlotRect::single(picture.cursor), colour});
    }
    if (picture.strokeFrame)
        frames.push_back({*picture.strokeFrame, look::colour::ribbitRed});
    return frames;
}

void paintConfirmedCells(juce::Graphics& g, const GridLayout& layout, const GridPicture& picture)
{
    if (!picture.cells)
        return;
    const auto outline = [&](const CellSelection& cells, juce::Colour colour) {
        const auto bounds = [&](int step, int track) {
            auto slot = layout.slot({track, step});
            if (cells.contains(step, track + 1))
                slot.setBottom(layout.slot({track + 1, step}).getY());
            return slot;
        };
        paintCellOutline(g, cells, bounds, colour);
    };
    if (picture.liftedFrom) {
        const auto box = picture.cells->bounds();
        outline(picture.cells->translated(picture.liftedFrom->step - box.getX(),
                                          picture.liftedFrom->track - box.getY()), look::colour::outline);
    }
    outline(*picture.cells, picture.liftedFrom ? selectionColourIn(picture) : look::colourOf(picture.selectorColour));
}

// The box and the dash mark a whole step. The line glides, so it is a component of its own on top of the grid.
void paintPlayhead(juce::Graphics& g, const GridLayout& layout, const GridPicture& picture)
{
    const auto step = *picture.playheadStep;
    switch (picture.playheadStyle) {
    case PlayheadStyle::line:
        break;
    case PlayheadStyle::box:
        drawOutline(g, layout.slots(wholeStep(step)).reduced(0.5f), look::colour::playhead, playheadThickness);
        break;
    case PlayheadStyle::dash:
        g.setColour(look::colour::playhead);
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

    if (picture.back) {
        paintFrontBehindBack(g, layout, picture, pixels);
        drawGlideLines(g, layout, picture.glideLines);
        paintBack(g, layout, picture, pixels);
    } else {
        paintTails(g, layout, picture, pixels);
        paintNotesAndStops(g, layout, picture, pixels);
    }
    paintFadeOfSilentTracks(g, layout, picture);

    const auto playedSteps = playedStepCount(picture.slots);
    paintStepsThatNeverPlay(g, layout, playedSteps);
    paintEndOfPattern(g, layout, picture, playedSteps, pixels);
    if (picture.playheadStep)
        paintPlayhead(g, layout, picture);
    paintConfirmedCells(g, layout, picture);
    for (const auto& frame : framesIn(picture)) {
        drawDarkPart(g, layout, frame);
        drawBrightPart(g, layout, frame);
    }
    paintTrackNumbers(g, layout, picture); // Over the frames, which reach into this column at the first step.
}

void paintFramesOverLine(juce::Graphics& g, const GridLayout& layout, const GridPicture& picture,
                         juce::Rectangle<int> line)
{
    const juce::Graphics::ScopedSaveState state{g};
    if (line.isEmpty() || !g.reduceClipRegion(line))
        return;
    paintConfirmedCells(g, layout, picture);
    for (const auto& frame : framesIn(picture))
        if (g.clipRegionIntersects(layout.slots(frame.slots).expanded(outlineReach).getSmallestIntegerContainer()))
            drawBrightPart(g, layout, frame);
}

} // namespace iconsequence::grid
