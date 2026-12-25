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

void drawTextOnLine(juce::Graphics& g, const juce::Font& font, const juce::String& text,
                    juce::Rectangle<float> lineAbove, juce::Justification justification)
{
    g.setFont(font);
    g.drawText(text, lineAbove.withTop(lineAbove.getBottom() - font.getAscent()).withHeight(font.getHeight()),
               justification.getOnlyHorizontalFlags() | juce::Justification::top, false);
}

void drawNote(juce::Graphics& g, juce::Rectangle<float> slotBounds, const Note& note, const Pixels& pixels)
{
    const auto colours = noteColours(note.pitch, note.instrument);
    const auto body = slotBounds.reduced(noteMargin), inside = body.reduced(4.0f, 0);
    drawRaisedKey(g, body, colours.border, colours.fill, pixels);

    // Where things stand, from the top of the body.
    constexpr float nameLine = 14.75f, numberLine = 24.5f, loudnessTop = 25.25f, loudnessBottom = 28.0f;
    g.setColour(colours.text);
    drawTextOnLine(g, look::font::readout().withPointHeight(13.0f), noteName(note.pitch), body.withHeight(nameLine),
                   juce::Justification::horizontallyCentred);
    drawTextOnLine(g, look::font::label().withPointHeight(10.0f), juce::String{note.instrument.value()},
                   inside.withHeight(numberLine), juce::Justification::left);
    if (note.glide)
        drawGlide(g, inside.withTrimmedRight(1.5f).removeFromRight(12.0f).withTrimmedTop(17.5f).withHeight(5.0f));
    drawLoudness(g, inside.withTrimmedTop(loudnessTop).withHeight(loudnessBottom - loudnessTop), note.velocity,
                 colours.text);
}

// Grey, because it ends no note in this pattern.
void drawLoneStop(juce::Graphics& g, juce::Rectangle<float> slotBounds, const Pixels& pixels)
{
    const auto fill = look::colour::outline.interpolatedWith(look::colour::control, 0.4f);
    const BlockColours grey{.fill = fill, .border = look::colour::outline, .text = look::colour::textQuiet};
    drawStop(g, slotBounds, grey, pixels);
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

void drawStop(juce::Graphics& g, juce::Rectangle<float> slotBounds, const BlockColours& colours, const Pixels& pixels)
{
    const auto body = slotBounds.reduced(noteMargin);
    drawRaisedKey(g, body, colours.border, colours.fill, pixels);
    g.setColour(colours.text);
    g.fillRect(faceOf(body).withSizeKeepingCentre(11.0f, 11.0f));
}

void drawStopLine(juce::Graphics& g, juce::Rectangle<float> noteSlot, juce::Rectangle<float> stopSlot,
                  const BlockColours& note)
{
    constexpr float thickness = 6.0f, edge = 1.0f, underKey = noteMargin + 1.25f;
    const auto middle = faceOf(noteSlot.reduced(noteMargin)).getCentreY();
    const auto line = juce::Rectangle<float>::leftTopRightBottom(noteSlot.getRight() - underKey, middle - thickness / 2,
                                                                 stopSlot.getX() + underKey, middle + thickness / 2);
    g.setColour(note.border);
    g.fillRect(line);
    g.setColour(note.fill);
    g.fillRect(line.reduced(0, edge));
}

void drawSlotMark(juce::Graphics& g, juce::Rectangle<float> slotBounds, const Slot& slot, const Pixels& pixels)
{
    if (const auto* note = std::get_if<Note>(&slot))
        drawNote(g, slotBounds, *note, pixels);
    else if (std::holds_alternative<Stop>(slot))
        drawLoneStop(g, slotBounds, pixels);
    else if (std::holds_alternative<PatternBreak>(slot))
        drawBreak(g, slotBounds);
}

} // namespace iconsequence::grid
