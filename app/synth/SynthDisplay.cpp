#include "SynthDisplay.h"
#include "ValueText.h"
#include "WaveShape.h"

#include <cmath>
#include <utility>

namespace iconsequence {

namespace {
constexpr int litForMs = 600;
constexpr float sideMargin = 10.0f;
constexpr float topMargin = 5.0f;
constexpr int heightOfTime = 9; // Of its digits. It has a strip of its own above the envelope.
constexpr float heightOfMiddleMark = 6.0f;

constexpr float waveThickness = 2.0f;
constexpr float edgeThickness = 1.8f; // Of the envelope.
constexpr float innerThickness = 1.0f;

constexpr float strengthOfOldWave = 0.35f; // Until the first stroke.
constexpr float strengthOfFill = 0.16f;
constexpr float strengthOfLight = 0.08f;
constexpr float strengthOfInnerWave = 0.7f;
constexpr float strengthOfLowerEdge = 0.55f;

const juce::String howToDraw = "Draw one cycle of a wave here";

constexpr int pointsInEnvelope = 400;
constexpr int cyclesInEnvelope = 11; // Few enough to be seen. A real note has many more.
constexpr int cornersInCycle = 64;
constexpr int spikesInEnvelope = 90;

// Two digits say enough about a whole note.
juce::String timeText(double ms)
{
    const auto step = ms < 995 ? 10 : 100;
    return valueText(controlInfo(Control::release), std::round(ms / step) * step);
}

using Corners = std::vector<juce::Point<float>>;

// Upwards from the middle when the side is 1, and downwards when it is -1.
Corners edgeOf(const EnvelopeShape& envelope, float side)
{
    Corners corners;
    for (size_t index = 0; index < envelope.heights.size(); ++index)
        corners.emplace_back(static_cast<float>(index) / static_cast<float>(envelope.heights.size() - 1),
                             side * envelope.heights[index]);
    return corners;
}

// The corners go from 0 to 1 to the right, and from -1 to 1 upwards.
juce::Path lineThrough(juce::Rectangle<float> area, const Corners& corners)
{
    const auto placeOf = [&](juce::Point<float> corner) {
        return juce::Point<float>{area.getX() + corner.x * area.getWidth(),
                                  area.getCentreY() - corner.y * area.getHeight() / 2};
    };
    juce::Path line;
    line.startNewSubPath(placeOf(corners.front()));
    for (const auto corner : corners)
        line.lineTo(placeOf(corner));
    return line;
}

void stroke(juce::Graphics& g, const juce::Path& line, float thickness)
{
    g.strokePath(line, juce::PathStrokeType{thickness, juce::PathStrokeType::curved});
}
} // namespace

SynthDisplay::SynthDisplay(const OpenInstrument& openInstrument, WaveDrawing& waveDrawing)
    : instrument(openInstrument),
      drawing(waveDrawing),
      sound(openInstrument.oscillatorHere()),
      wave(waveNow()),
      envelope(envelopeNow())
{
    setTitle("Display");
    refresh();
}

WaveLook SynthDisplay::waveNow() const
{
    return instrument.waveIn(instrument.oscillator());
}

EnvelopeShape SynthDisplay::envelopeNow() const
{
    return envelopeShape(InstrumentSound{instrument.oscillatorAlone()}, instrument.msPerStep(), pointsInEnvelope);
}

void SynthDisplay::refresh()
{
    show(true);
}

void SynthDisplay::followHeard()
{
    show(false);
}

void SynthDisplay::show(bool lightsUp)
{
    setEnabled(!instrument.isEmptySlot());
    const auto soundNow = instrument.oscillatorHere();
    const auto isOtherSound = std::exchange(sound, soundNow) != soundNow;
    auto nextWave = waveNow();
    auto nextEnvelope = envelopeNow();
    const auto waveChanges = wave != nextWave;
    const auto envelopeChanges = envelope != nextEnvelope;
    wave = std::move(nextWave);
    envelope = std::move(nextEnvelope);
    if (isOtherSound)
        lightUp(Part::none);
    else if (lightsUp && (waveChanges || envelopeChanges))
        lightUp(waveChanges ? Part::wave : Part::envelope);
    else if (waveChanges || envelopeChanges)
        repaint();

    if (std::exchange(showsDrawing, drawing.isOn()) != drawing.isOn()) {
        drawn.reset();
        setMouseCursor(drawing.isOn() ? juce::MouseCursor::CrosshairCursor : juce::MouseCursor::ParentCursor);
        repaint();
    }
    if (drawing.isOn())
        return setDescription(howToDraw);
    const auto name = instrument.nameOfWave(instrument.oscillator());
    const auto isNoise = !hasWidth(wave.waveform); // It has no cycle.
    const auto cycle = "One cycle of " + name + ", Width " + valueText(controlInfo(Control::width), wave.width);
    setDescription((isNoise ? name : cycle) + ". Below it a note of " + timeText(envelope.whole));
}

void SynthDisplay::lightUp(Part part)
{
    lit = part;
    if (part == Part::none)
        stopTimer();
    else
        startTimer(litForMs);
    repaint();
}

juce::Rectangle<int> SynthDisplay::boundsOf(Part part) const
{
    auto area = getLocalBounds();
    const auto upper = area.removeFromTop((getHeight() - heightOfTime) / 2);
    return part == Part::wave ? upper : area;
}

void SynthDisplay::paint(juce::Graphics& g)
{
    paintFrame(g);
    if (drawing.isOn())
        return paintDrawing(g);
    g.setColour(look::colour::divider);
    g.fillRect(boundsOf(Part::envelope).removeFromTop(1).reduced(2, 0));
    paintLight(g);
    paintWave(g, wave, boundsOf(Part::wave).toFloat().reduced(sideMargin, topMargin));

    auto below = boundsOf(Part::envelope).toFloat().reduced(sideMargin, topMargin);
    const auto strip = below.removeFromTop(heightOfTime);
    paintEnvelope(g, below);
    g.setColour(look::colour::textQuiet);
    g.setFont(look::font::label());
    g.drawText(timeText(envelope.whole), strip.expanded(0, 2), juce::Justification::centredRight);
}

void SynthDisplay::paintFrame(juce::Graphics& g) const
{
    const auto thickness = drawing.isOn() ? look::size::focusRing : look::size::outline;
    const auto edge = getLocalBounds().toFloat().reduced(thickness / 2);
    g.setColour(look::colour::page);
    g.fillRoundedRectangle(edge, look::size::corner);
    g.setColour(drawing.isOn() ? look::colour::active : look::colour::outline);
    g.drawRoundedRectangle(edge, look::size::corner, thickness);
}

// The wave is shown as somebody has drawn it, whatever its Width is.
void SynthDisplay::paintDrawing(juce::Graphics& g) const
{
    const auto area = drawingArea();
    if (drawn)
        return paintStroke(g, area);
    const auto hasWave = drawing.hasWave();
    paintWave(g, {wave.waveform, hasWave ? 50 : wave.width, wave.points}, area, hasWave ? 1.0f : strengthOfOldWave);
    if (hasWave)
        return;
    g.setColour(look::colour::text);
    g.setFont(look::font::body());
    g.drawFittedText(howToDraw, getLocalBounds().reduced(juce::roundToInt(sideMargin)),
                     juce::Justification::centred, 2);
}

void SynthDisplay::paintStroke(juce::Graphics& g, juce::Rectangle<float> area) const
{
    g.setColour(look::colour::divider);
    g.fillRect(area.withY(area.getCentreY() - 0.5f).withHeight(1));
    juce::Path line;
    for (const auto place : drawn->stroke.line()) {
        const auto point = area.getRelativePoint(place.x, 1 - place.y);
        if (line.isEmpty())
            line.startNewSubPath(point);
        line.lineTo(point);
    }
    g.setColour(look::colour::active);
    stroke(g, line, waveThickness);
}

void SynthDisplay::paintLight(juce::Graphics& g) const
{
    if (lit == Part::none)
        return;
    const juce::Graphics::ScopedSaveState whole{g};
    g.reduceClipRegion(boundsOf(lit));
    const auto edge = getLocalBounds().toFloat().reduced(look::size::outline / 2);
    g.setColour(look::colour::active.withAlpha(strengthOfLight));
    g.fillRoundedRectangle(edge, look::size::corner);
    g.setColour(look::colour::active);
    g.drawRoundedRectangle(edge, look::size::corner, look::size::outline);
}

void SynthDisplay::paintWave(juce::Graphics& g, const WaveLook& look, juce::Rectangle<float> area, float strength) const
{
    const auto shape = waveShape(look, area);
    g.setColour(look::colour::divider);
    g.fillRect(area.withY(shape.silence - 0.5f).withHeight(1));
    g.fillRect(juce::Rectangle{1.0f, heightOfMiddleMark}.withCentre({area.getCentreX(), shape.silence}));

    auto body = shape.line;
    body.lineTo(area.getRight(), shape.silence);
    body.lineTo(area.getX(), shape.silence);
    body.closeSubPath();
    const auto ink = look::colour::active.withMultipliedAlpha(isEnabled() ? strength : 0.6f);
    g.setColour(ink.withMultipliedAlpha(strengthOfFill));
    g.fillPath(body);
    g.setColour(ink);
    stroke(g, shape.line, waveThickness);
}

void SynthDisplay::paintEnvelope(juce::Graphics& g, juce::Rectangle<float> area) const
{
    const auto letGo = area.getX() + static_cast<float>(envelope.placeOfLetGo()) * area.getWidth();
    g.setColour(look::colour::divider);
    g.fillRect(area.withY(area.getCentreY() - 0.5f).withHeight(1));
    g.fillRect(area.withX(letGo - 0.5f).withWidth(1));

    const auto upper = lineThrough(area, edgeOf(envelope, 1));
    const auto lower = lineThrough(area, edgeOf(envelope, -1));
    auto body = upper;
    body.lineTo(area.getRight(), area.getCentreY());
    body.lineTo(area.getX(), area.getCentreY());
    body.closeSubPath();
    const auto ink = look::colour::active.withMultipliedAlpha(isEnabled() ? 1.0f : 0.6f);
    g.setColour(ink.withMultipliedAlpha(strengthOfFill));
    g.fillPath(body);
    g.fillPath(body, juce::AffineTransform::verticalFlip(2 * area.getCentreY()));

    g.setColour(ink.withMultipliedAlpha(strengthOfInnerWave));
    stroke(g, lineThrough(area, waveInside()), innerThickness);
    g.setColour(ink.withMultipliedAlpha(strengthOfLowerEdge));
    stroke(g, lower, innerThickness);
    g.setColour(ink);
    stroke(g, upper, edgeThickness);
}

// Noise has no cycle, so one long piece of it fills the note.
std::vector<juce::Point<float>> SynthDisplay::waveInside() const
{
    const auto isNoise = !hasWidth(wave.waveform);
    const auto cycles = isNoise ? 1 : cyclesInEnvelope;
    const auto corners = waveCorners(wave, isNoise ? spikesInEnvelope : cornersInCycle);
    Corners inside;
    for (int cycle = 0; cycle < cycles; ++cycle)
        for (const auto corner : corners) {
            const auto place = (static_cast<float>(cycle) + corner.x) / static_cast<float>(cycles);
            inside.emplace_back(place, corner.y * envelope.heightAt(place));
        }
    return inside;
}

juce::Rectangle<float> SynthDisplay::drawingArea() const
{
    return getLocalBounds().toFloat().reduced(sideMargin);
}

juce::Point<float> SynthDisplay::placeOf(const juce::MouseEvent& event) const
{
    const auto area = drawingArea();
    const auto fromCorner = event.position - area.getTopLeft();
    return {fromCorner.x / area.getWidth(), 1 - fromCorner.y / area.getHeight()};
}

void SynthDisplay::mouseDown(const juce::MouseEvent& event)
{
    if (!drawing.isOn() || drawn || !event.mods.isLeftButtonDown())
        return;
    drawn = Drawn{WaveStroke{placeOf(event)}, event.source.getIndex()};
    repaint();
}

void SynthDisplay::mouseDrag(const juce::MouseEvent& event)
{
    if (!drawn || drawn->finger != event.source.getIndex())
        return;
    drawn->stroke.goTo(placeOf(event));
    repaint();
}

void SynthDisplay::mouseUp(const juce::MouseEvent& event)
{
    if (!drawn || drawn->finger != event.source.getIndex())
        return;
    drawn->stroke.goTo(placeOf(event)); // The system may not have reported this last way on its own.
    const auto stroke = std::exchange(drawn, std::nullopt)->stroke;
    repaint();
    if (drawing.add(stroke))
        onDraw();
}

std::unique_ptr<juce::AccessibilityHandler> SynthDisplay::createAccessibilityHandler()
{
    return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::image);
}

} // namespace iconsequence
