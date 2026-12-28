#include "VolumeFader.h"

#include <cmath>

namespace iconsequence::mixer {

namespace {
constexpr float spaceBesideBar = 4.0f; // Between it and the number. A press there moves the fader as well.
constexpr float barCorner = 3.0f;
constexpr float barEdge = 1.0f;
constexpr float insideBar = 2.0f; // From its outside to the blocks.
} // namespace

VolumeFader::VolumeFader(Volume usual) : VolumeSlider(LinearVertical, usual)
{
    setSliderSnapsToMousePosition(false);
    setWantsKeyboardFocus(true);
}

void VolumeFader::resized()
{
    Slider::resized();
    setMouseDragSensitivity(juce::jmax(1, juce::roundToInt(travel())));
}

void VolumeFader::mouseDown(const juce::MouseEvent& event)
{
    if (isPressFromOther(event))
        return;
    isMoving = false;
    slipped = 0;
    VolumeSlider::mouseDown(event);
}

void VolumeFader::mouseDrag(const juce::MouseEvent& event)
{
    if (isFromOther(event))
        return;
    const auto moved = event.position.y - event.mouseDownPosition.y;
    if (!isMoving && std::abs(moved) < tapSlip)
        return;
    if (!std::exchange(isMoving, true))
        slipped = std::copysign(tapSlip, moved); // Begins where it stands, without a jump.
    VolumeSlider::mouseDrag(event.withNewPosition(event.position.translated(0, -slipped)));
}

juce::Rectangle<float> VolumeFader::bar() const
{
    return getLocalBounds().toFloat().withTrimmedRight(spaceBesideBar);
}

// Draws only the blocks that go on or off, over the whole width: beside the blocks, a place would end within the
// outline of the bar, and in a small window a part of the outline would be missing there.
void VolumeFader::showLevel(float level)
{
    const auto before = std::exchange(shownLevel, level);
    if (!blocks)
        return;
    const auto [lowest, end] = std::minmax({blocks->litAt(before), blocks->litAt(level)});
    if (lowest == end)
        return;
    const auto changed = blocks->block(lowest).getUnion(blocks->block(end - 1)).expanded(1);
    repaint(changed.getSmallestIntegerContainer().withX(0).withWidth(getWidth()));
}

void VolumeFader::showInNote(bool isNowInNote)
{
    if (std::exchange(isInNote, isNowInNote) != isNowInNote)
        repaint();
}

juce::String VolumeFader::getTooltip()
{
    return VolumeSlider::getTooltip() + " The marks are at -6, -12 and -24 dB.";
}

void VolumeFader::paint(juce::Graphics& g)
{
    g.setColour(look::fixed::meterGround);
    g.fillRoundedRectangle(bar(), barCorner);

    const auto shade = isMouseButtonDown() ? 0.6f : (isMouseOver() ? 0.3f : 0.0f);
    g.setColour(look::colour::outline.interpolatedWith(look::colour::text, shade));
    g.drawRoundedRectangle(bar().reduced(barEdge / 2), barCorner, barEdge);

    blocks.emplace(bar().reduced(insideBar), grid::Pixels::under(*this, g));
    const int lit = blocks->litAt(shownLevel);
    for (int index = 0; index < blocks->count(); ++index) {
        g.setColour(blocks->colourOf(index, index < lit));
        g.fillRect(blocks->block(index));
    }
    drawMarks(g);
    drawLine(g);
}

// At each height two small triangles that point at each other, in the gap between two blocks. Their dark edge shows on
// blocks that are on.
void VolumeFader::drawMarks(juce::Graphics& g) const
{
    const float length = blocks->atLeastPixels(3.0f), halfHeight = blocks->atLeastPixels(1.8f);
    constexpr float darkEdge = 1.1f;
    const float left = blocks->atWholePixel(bar().getX()), right = blocks->atWholePixel(bar().getRight());
    juce::Path marks, edges;
    for (const double decibels : {-6, -12, -24}) {
        const auto y = blocks->gapNearestTo(positionOf(Volume::highest * std::pow(10.0, decibels / 20))).getCentreY();
        for (const auto& [x, way] : {std::pair{left, 1.0f}, {right, -1.0f}}) {
            const auto add = [&, from = x, to = way](juce::Path& path, float more) {
                path.addTriangle({from, y - halfHeight - more}, {from, y + halfHeight + more},
                                 {from + to * (length + more), y});
            };
            add(edges, darkEdge);
            add(marks, 0);
        }
    }
    g.setColour(look::fixed::meterGround);
    g.fillPath(edges);
    g.setColour(look::fixed::meterMark);
    g.fillPath(marks);
}

// Its dark edge shows on every block. The ring for the keyboard or for an automation note takes the place of that edge.
void VolumeFader::drawLine(juce::Graphics& g) const
{
    constexpr float darkEdge = 1.0f;
    const auto across = blocks->lineAt(positionOf(getValue()), lineThickness);
    const auto line = across.withX(bar().getX()).withWidth(bar().getWidth());
    const bool isFocused = hasKeyboardFocus(false);
    const bool hasRing = isFocused || isInNote;
    g.setColour(isFocused ? look::colour::focus : isInNote ? look::colour::automation : look::fixed::meterGround);
    g.fillRect(line.expanded(0, hasRing ? look::size::focusRing : darkEdge));
    g.setColour(look::fixed::faderLine);
    g.fillRect(line.reduced(hasRing ? look::size::focusRing : 0, 0));
}

} // namespace iconsequence::mixer
