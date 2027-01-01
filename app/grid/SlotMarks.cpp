#include "SlotMarks.h"
#include "ChordLine.h"
#include "Glass.h"
#include "../synth/AutomationText.h"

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

constexpr float roomForGlide = 9.0f;

void drawGlideOn(juce::Graphics& g, juce::Rectangle<float> face, float top = 3.8f)
{
    drawGlide(g, face.withTrimmedRight(1.3f).removeFromRight(7.0f).withTrimmedTop(top).withHeight(5.5f));
}

// How large a name is, and how far below the top of the face it stands. The sign for Glide begins at its own height.
struct NameSize {
    float height, line, glide;
};
constexpr NameSize nameAlone{11.5f, 10.7f, 3.8f}, nameAboveChord{10.6f, 9.05f, 2.5f};

void drawName(juce::Graphics& g, juce::Rectangle<float> face, Pitch pitch, bool glide, const NameSize& size)
{
    const auto font = look::font::readout().withPointHeight(size.height);
    const auto place = face.withTrimmedRight(glide ? roomForGlide : 0)
                           .withY(face.getY() + size.line - font.getAscent())
                           .withHeight(font.getHeight());
    g.setFont(font);
    g.drawText(noteName(pitch), place, juce::Justification::centredTop, false);
    if (glide)
        drawGlideOn(g, face, size.glide);
}

void drawNote(juce::Graphics& g, juce::Rectangle<float> slotBounds, const Note& note,
              const InstrumentLooks& instruments, const Pixels& pixels, float nameShift)
{
    const RaisedKey key{slotBounds.reduced(noteMargin), lipFor(note.velocity), pixels};
    const auto instrument = static_cast<size_t>(note.instrument.value() - 1);
    const auto body = instruments.colours[instrument], face = look::noteFill(note.pitch, body);
    if (const auto& boxes = instruments.arps[instrument]; boxes.empty())
        drawRaisedKey(g, key, body, face, pixels);
    else
        drawMetalKey(g, key, body, face, pixels, note.arp ? pitchesOf(*note.arp) : boxes);
    drawGlass(g, key, pixels);
    const auto marks = note.arp ? marksOf(*note.arp) : std::string{};
    if (!marks.empty())
        drawChordLine(g, key, marks, pixels);
    g.setColour(look::colour::textOnNote);
    drawName(g, key.face.translated(nameShift, 0), note.pitch, note.glide,
             marks.empty() ? nameAlone : nameAboveChord);
}

// Only notes and their tails have colours.
void drawStop(juce::Graphics& g, juce::Rectangle<float> slotBounds, const Pixels& pixels)
{
    const RaisedKey key{slotBounds.reduced(noteMargin), lipOfStop, pixels};
    drawRaisedKey(g, key, look::colour::stopBorder, look::colour::stopFill, pixels);
    g.setColour(look::colour::textOnNote);
    g.fillRect(key.face.withSizeKeepingCentre(8.0f, 8.0f));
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

void drawAutomationNote(juce::Graphics& g, juce::Rectangle<float> slotBounds, const AutomationNote& note,
                        bool isArmed, const Pixels& pixels)
{
    const RaisedKey key{slotBounds.reduced(noteMargin), lipOfStop, pixels};
    const auto face = isArmed ? look::colour::ribbitRed : look::colour::automation;
    const auto body = isArmed ? look::colour::ribbitRed.darker(0.6f) : look::colour::automationEdge;
    drawRaisedKey(g, key, body, note.changes.empty() ? look::colour::backDark : face, pixels);
    if (note.changes.empty()) {
        g.setColour(face);
        g.drawRoundedRectangle(key.face.reduced(0.75f), keyCorner - 0.75f, 1.5f);
    }
    const auto ink = isArmed ? look::colour::textOnDark : look::colour::textOnAutomation;
    g.setColour(note.changes.empty() ? face : ink);
    if (note.glide)
        drawGlideOn(g, key.face);
    constexpr float narrowest = 0.7f;
    constexpr int lettersBesideGlide = 3;
    const auto text = shortTextOf(note.changes);
    const auto place = key.face.withTrimmedRight(note.glide ? roomForGlide : 0).reduced(1.0f, 0);
    g.setFont(look::font::heading());
    g.drawFittedText(note.glide ? text.substring(0, lettersBesideGlide) : text, place.getSmallestIntegerContainer(),
                     juce::Justification::centred, 1, narrowest);
}

void drawSlotMark(juce::Graphics& g, juce::Rectangle<float> slotBounds, const Slot& slot,
                  const InstrumentLooks& instruments, const Pixels& pixels, float nameShift)
{
    if (const auto* note = std::get_if<Note>(&slot))
        drawNote(g, slotBounds, *note, instruments, pixels, nameShift);
    else if (std::holds_alternative<Stop>(slot))
        drawStop(g, slotBounds, pixels);
    else if (std::holds_alternative<PatternBreak>(slot))
        drawBreak(g, slotBounds);
}

} // namespace iconsequence::grid
