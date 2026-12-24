#include "SlotMarks.h"

namespace iconsequence::grid {

namespace {
void drawLoudness(juce::Graphics& g, juce::Rectangle<float> bar, Velocity velocity, juce::Colour colour)
{
    const auto share = static_cast<float>(velocity.value()) / static_cast<float>(Velocity::highest);
    g.setColour(colour.withAlpha(0.28f));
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

void drawNote(juce::Graphics& g, juce::Rectangle<float> slotBounds, const Note& note)
{
    constexpr float border = 2.75f;
    auto block = slotBounds.reduced(noteMargin);
    g.setColour(look::instrumentColour(note.instrument.value()));
    g.fillRoundedRectangle(block, noteCorner);
    const auto fill = look::pitchColour(note.pitch).colour();
    g.setColour(fill);
    g.fillRoundedRectangle(block.reduced(border), noteCorner - border);

    block.reduce(border + 1.25f, border + 0.75f);
    const auto name = block.removeFromTop(15.5f);
    const auto loudness = block.removeFromBottom(4.0f).withTrimmedBottom(0.5f);
    auto details = block.withTrimmedBottom(0.5f);

    const auto textColour = look::textOn(fill);
    g.setColour(textColour);
    g.setFont(look::font::readout());
    g.drawText(noteName(note.pitch), name.expanded(3.0f, 0), juce::Justification::centred, false);
    g.setFont(look::font::label());
    g.drawText(juce::String{note.instrument.value()}, details, juce::Justification::centredLeft, false);
    if (note.glide)
        drawGlide(g, details.removeFromRight(15.0f).reduced(1.5f, 2.5f));
    drawLoudness(g, loudness, note.velocity, textColour);
}

void drawStop(juce::Graphics& g, juce::Rectangle<float> slotBounds)
{
    g.setColour(look::colour::textQuiet);
    g.fillRect(slotBounds.withSizeKeepingCentre(13.0f, 13.0f));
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

void drawSlotMark(juce::Graphics& g, juce::Rectangle<float> slotBounds, const Slot& slot)
{
    if (const auto* note = std::get_if<Note>(&slot))
        drawNote(g, slotBounds, *note);
    else if (std::holds_alternative<Stop>(slot))
        drawStop(g, slotBounds);
    else if (std::holds_alternative<PatternBreak>(slot))
        drawBreak(g, slotBounds);
}

} // namespace iconsequence::grid
