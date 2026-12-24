#include "SlotMarks.h"
#include "core/edit/NoteLengths.h"

namespace iconsequence::grid {

namespace {
constexpr float slotCorner = 4.0f;

void drawLoudness(juce::Graphics& g, juce::Rectangle<float> bar, Velocity velocity)
{
    const auto share = static_cast<float>(velocity.value()) / static_cast<float>(Velocity::highest);
    g.setColour(look::textOnInstrument.withAlpha(0.28f));
    g.fillRect(bar);
    g.setColour(look::textOnInstrument);
    g.fillRect(bar.withWidth(bar.getWidth() * share));
}

// A line that rises from one level to another, like the sound does.
void drawGlide(juce::Graphics& g, juce::Rectangle<float> area)
{
    juce::Path curve;
    curve.startNewSubPath(area.getBottomLeft());
    curve.cubicTo(area.getCentreX(), area.getBottom(), area.getCentreX(), area.getY(), area.getRight(), area.getY());
    g.strokePath(curve, juce::PathStrokeType{2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded});
}

void drawNote(juce::Graphics& g, juce::Rectangle<float> slotBounds, const Note& note)
{
    auto block = slotBounds.reduced(1.0f);
    g.setColour(fillColour(note));
    g.fillRoundedRectangle(block, slotCorner);

    block.reduce(3.0f, 2.0f);
    const auto name = block.removeFromTop(17.0f);
    const auto loudness = block.removeFromBottom(5.0f).withTrimmedBottom(1.0f);
    auto details = block.withTrimmedBottom(1.0f);

    g.setColour(look::textOnInstrument);
    g.setFont(look::font::readout());
    g.drawText(noteName(note.pitch), name.expanded(3.0f, 0), juce::Justification::centred, false);
    g.setFont(look::font::label());
    g.drawText(juce::String{note.instrument.value()}, details, juce::Justification::centredLeft, false);
    if (note.glide)
        drawGlide(g, details.removeFromRight(15.0f).reduced(1.5f, 2.5f));
    drawLoudness(g, loudness, note.velocity);
}

// An unbroken bar means that a sound goes on.
void drawHold(juce::Graphics& g, juce::Rectangle<float> slotBounds, const HoldLook& look)
{
    constexpr float thickness = 5.0f, gap = 5.0f, piece = 7.0f;
    const auto area = slotBounds.withTrimmedRight(6.0f).withSizeKeepingCentre(33.0f, 2 * thickness + gap);
    g.setColour(look.colour);
    for (const auto& bar : {area.withHeight(thickness), area.withTop(area.getBottom() - thickness)}) {
        if (!look.isDimmed)
            g.fillRect(bar);
        else
            for (auto x = bar.getX() + 3.0f; x + piece <= bar.getRight(); x += piece + 3.0f)
                g.fillRect(bar.withX(x).withWidth(piece));
    }
}

void drawBreak(juce::Graphics& g, juce::Rectangle<float> slotBounds)
{
    auto area = slotBounds.reduced(0, 1.0f);
    g.setColour(look::colour::outline);
    g.fillRect(area.removeFromLeft(5.0f));
    g.setColour(look::colour::textQuiet);
    g.setFont(look::font::heading());
    g.drawText("END", area, juce::Justification::centred, false);
}
} // namespace

juce::String noteName(Pitch pitch)
{
    static constexpr std::array names{"C-", "C#", "D-", "D#", "E-", "F-", "F#", "G-", "G#", "A-", "A#", "B-"};
    const auto semitones = pitch.value() - Pitch::lowest; // The lowest note is C-0.
    constexpr auto perOctave = static_cast<int>(names.size());
    return names[static_cast<size_t>(semitones % perOctave)] + juce::String{semitones / perOctave};
}

juce::Colour fillColour(const Note& note)
{
    return look::instrumentColour(note.instrument.value());
}

HoldLook holdLook(const Pattern& pattern, SlotPosition mark)
{
    if (const auto note = noteOfMark(pattern, mark))
        return {.colour = fillColour(std::get<Note>(pattern.at(*note))).brighter(0.5f)};

    auto isFromPatternBefore = true;
    for (int step = 0; step < mark.step; ++step)
        isFromPatternBefore = isFromPatternBefore && std::holds_alternative<Hold>(pattern.at({mark.track, step}));
    return isFromPatternBefore ? HoldLook{.colour = look::colour::textQuiet}
                               : HoldLook{.colour = look::colour::outline, .isDimmed = true};
}

void drawSlotMark(juce::Graphics& g, juce::Rectangle<float> slotBounds, const Pattern& pattern, SlotPosition position)
{
    const auto& slot = pattern.at(position);
    if (const auto* note = std::get_if<Note>(&slot))
        drawNote(g, slotBounds, *note);
    else if (std::holds_alternative<Hold>(slot))
        drawHold(g, slotBounds, holdLook(pattern, position));
    else if (std::holds_alternative<PatternBreak>(slot))
        drawBreak(g, slotBounds);
}

} // namespace iconsequence::grid
