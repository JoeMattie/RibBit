#include "SlotMarks.h"

namespace iconsequence::grid {

namespace {
// The louder a note, the higher it stands.
constexpr float lowestLip = 0.75f, lipOfStop = 2.675f;

float lipFor(Velocity velocity)
{
    const auto share = static_cast<float>(velocity.value() - Velocity::lowest) /
                       static_cast<float>(Velocity::highest - Velocity::lowest);
    return lowestLip + share * (RaisedKey::highestLip - lowestLip);
}

// A line that rises from one level to another, like the sound does.
void drawGlide(juce::Graphics& g, juce::Rectangle<float> area)
{
    juce::Path curve;
    curve.startNewSubPath(area.getBottomLeft());
    curve.cubicTo(area.getRelativePoint(0.625f, 1.0f), area.getRelativePoint(0.375f, 0.0f), area.getTopRight());
    g.strokePath(curve, juce::PathStrokeType{1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded});
}

void drawName(juce::Graphics& g, juce::Rectangle<float> face, Pitch pitch, bool glide)
{
    constexpr float roomForGlide = 9.0f, line = 11.4f; // From the top of the face to where the name stands.
    const auto font = look::font::readout().withPointHeight(11.5f);
    const auto place = face.withTrimmedRight(glide ? roomForGlide : 0)
                           .withY(face.getY() + line - font.getAscent())
                           .withHeight(font.getHeight());
    g.setFont(font);
    g.drawText(noteName(pitch), place, juce::Justification::centredTop, false);
    if (glide)
        drawGlide(g, face.withTrimmedRight(1.3f).removeFromRight(7.0f).withTrimmedTop(4.5f).withHeight(5.5f));
}

void drawNote(juce::Graphics& g, juce::Rectangle<float> slotBounds, const Note& note, const Pixels& pixels)
{
    const auto colours = noteColours(note.pitch, note.instrument);
    const RaisedKey key{slotBounds.reduced(noteMargin), lipFor(note.velocity), pixels};
    const auto drawSign = [&note](auto& onKey, auto face) { drawName(onKey, face, note.pitch, note.glide); };
    drawRaisedKey(g, key,
                  {.body = colours.border,
                   .face = colours.fill,
                   .sign = colours.text,
                   .signNumber = 2 * note.pitch.value() + (note.glide ? 1 : 0),
                   .drawSign = drawSign},
                  pixels);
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
    constexpr int noNote = -1;
    const RaisedKey key{slotBounds.reduced(noteMargin), lipOfStop, pixels};
    const auto drawSquare = [](auto& onKey, auto face) { onKey.fillRect(face.withSizeKeepingCentre(8.0f, 8.0f)); };
    drawRaisedKey(g, key,
                  {.body = colours.border,
                   .face = colours.fill,
                   .sign = colours.text,
                   .signNumber = noNote,
                   .drawSign = drawSquare},
                  pixels);
}

void drawStopLine(juce::Graphics& g, juce::Rectangle<float> noteSlot, juce::Rectangle<float> stopSlot,
                  const BlockColours& note)
{
    constexpr float thickness = 5.5f, edge = 1.0f, underKey = noteMargin + 1.25f;
    constexpr float aboveBottom = 9.5f; // Where the face of every key is, however high it stands.
    const auto middle = noteSlot.getBottom() - noteMargin - aboveBottom;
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
