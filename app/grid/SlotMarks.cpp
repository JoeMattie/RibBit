#include "SlotMarks.h"

namespace iconsequence::grid {

namespace {
void drawLoudness(juce::Graphics& g, juce::Rectangle<float> bar, Velocity velocity, juce::Colour colour)
{
    const auto share = static_cast<float>(velocity.value()) / static_cast<float>(Velocity::highest);
    // On a high note, more would hide where the loudness ends, and less would hide the empty part.
    constexpr float emptyPart = 0.2f;
    g.setColour(colour.withAlpha(emptyPart));
    g.fillRect(bar);
    g.setColour(colour);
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

constexpr float borderThickness = 2.75f;

void drawBlock(juce::Graphics& g, juce::Rectangle<float> slotBounds, const BlockColours& colours)
{
    const auto block = slotBounds.reduced(noteMargin);
    g.setColour(colours.border);
    g.fillRoundedRectangle(block, noteCorner);
    g.setColour(colours.fill);
    g.fillRoundedRectangle(block.reduced(borderThickness), noteCorner - borderThickness);
}

void drawNote(juce::Graphics& g, juce::Rectangle<float> slotBounds, const Note& note)
{
    const auto colours = noteColours(note.pitch, note.instrument);
    drawBlock(g, slotBounds, colours);

    auto block = slotBounds.reduced(noteMargin + borderThickness).reduced(1.25f, 0.75f);
    const auto name = block.removeFromTop(15.5f);
    const auto loudness = block.removeFromBottom(4.0f).withTrimmedBottom(0.5f);
    auto details = block.withTrimmedBottom(0.5f);

    g.setColour(colours.text);
    g.setFont(look::font::readout());
    g.drawText(noteName(note.pitch), name.expanded(3.0f, 0), juce::Justification::centred, false);
    g.setFont(look::font::label());
    g.drawText(juce::String{note.instrument.value()}, details, juce::Justification::centredLeft, false);
    if (note.glide)
        drawGlide(g, details.removeFromRight(15.0f).reduced(1.5f, 2.5f));
    drawLoudness(g, loudness, note.velocity, colours.text);
}

// Grey, because it ends no note in this pattern.
void drawLoneStop(juce::Graphics& g, juce::Rectangle<float> slotBounds)
{
    const auto fill = look::colour::outline.interpolatedWith(look::colour::control, 0.4f);
    drawStop(g, slotBounds, {.fill = fill, .border = look::colour::outline, .text = look::colour::textQuiet});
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

BlockColours noteColours(Pitch pitch, InstrumentNumber instrument)
{
    const auto border = look::instrumentColour(instrument.value());
    return {.fill = look::noteFill(pitch, border), .border = border, .text = look::colour::textOnNote};
}

void drawStop(juce::Graphics& g, juce::Rectangle<float> slotBounds, const BlockColours& colours)
{
    drawBlock(g, slotBounds, colours);
    g.setColour(colours.text);
    g.fillRect(slotBounds.withSizeKeepingCentre(11.0f, 11.0f));
}

void drawStopLine(juce::Graphics& g, juce::Rectangle<float> noteSlot, juce::Rectangle<float> stopSlot,
                  const BlockColours& note)
{
    constexpr float thickness = 6.0f, edge = 1.0f, underBlock = noteMargin + borderThickness / 2;
    const auto top = noteSlot.getY() + std::floor((noteSlot.getHeight() - thickness) / 2); // Sharp at 100 %.
    const auto line = juce::Rectangle<float>::leftTopRightBottom(noteSlot.getRight() - underBlock, top,
                                                                 stopSlot.getX() + underBlock, top + thickness);
    g.setColour(note.border);
    g.fillRect(line);
    g.setColour(note.fill);
    g.fillRect(line.reduced(0, edge));
}

void drawSlotMark(juce::Graphics& g, juce::Rectangle<float> slotBounds, const Slot& slot)
{
    if (const auto* note = std::get_if<Note>(&slot))
        drawNote(g, slotBounds, *note);
    else if (std::holds_alternative<Stop>(slot))
        drawLoneStop(g, slotBounds);
    else if (std::holds_alternative<PatternBreak>(slot))
        drawBreak(g, slotBounds);
}

} // namespace iconsequence::grid
