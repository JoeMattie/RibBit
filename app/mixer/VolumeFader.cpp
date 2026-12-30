#include "VolumeFader.h"

#include <cmath>

namespace iconsequence::mixer {

namespace {
constexpr float spaceBesideBar = 2.0f; // On both sides. A press there moves the fader as well.
constexpr float thicknessOfLyingBar = 17.0f;
constexpr float barCorner = 3.0f;
constexpr float barEdge = 1.0f;
constexpr float insideBar = 2.0f; // From its outside to the blocks.
} // namespace

VolumeFader::VolumeFader(Volume usual, SliderStyle style, Appearance appearanceToUse)
    : VolumeSlider(style, usual), lookStyle(appearanceToUse)
{
    setSliderSnapsToMousePosition(false);
    setWantsKeyboardFocus(true);
}

void VolumeFader::setAppearance(Appearance appearanceToUse)
{
    if (std::exchange(lookStyle, appearanceToUse) != appearanceToUse)
        repaint();
}

juce::Rectangle<float> VolumeFader::holeBounds() const
{
    const auto area = getLocalBounds().toFloat();
    if (area.isEmpty())
        return {};
    // Leave 1.5u at the right for the bright fold-in bevel lip between the hole and the channel's own controls.
    constexpr float rightBridge = 1.5f;
    const float w = std::min(CutoutDeck::holeWidth, std::max(1.0f, area.getWidth() - rightBridge));
    const float x = std::max(0.0f, area.getRight() - rightBridge - w);
    return {x, area.getY(), w, area.getHeight()};
}

void VolumeFader::resized()
{
    Slider::resized();
    setMouseDragSensitivity(juce::jmax(1, juce::roundToInt(travel())));
}

void VolumeFader::mouseDrag(const juce::MouseEvent& event)
{
    if (isFromOther(event))
        return;
    const auto moved = event.position - event.mouseDownPosition;
    const auto along = isHorizontal() ? juce::Point{moved.x, 0.0f} : juce::Point{0.0f, moved.y};
    if (const auto way = wayOf(along, AfterTap::catchesUp))
        VolumeSlider::mouseDrag(event.withNewPosition(event.mouseDownPosition + *way));
}

juce::Rectangle<float> VolumeFader::upright() const
{
    const auto area = getLocalBounds().toFloat();
    return isHorizontal() ? area.withSize(area.getHeight(), area.getWidth()) : area;
}

// The top goes to the right.
juce::AffineTransform VolumeFader::turn() const
{
    return isHorizontal() ? juce::AffineTransform{0, -1, upright().getHeight(), 1, 0, 0} : juce::AffineTransform{};
}

// As the upright drawing finds them, so that a turned one lies on whole pixels too.
grid::Pixels VolumeFader::pixelsUnder(const juce::Graphics& g) const
{
    auto pixels = grid::Pixels::under(*this, g);
    if (isHorizontal())
        pixels.origin = {pixels.origin.y, -pixels.origin.x - upright().getHeight() * pixels.perUnit};
    return pixels;
}

juce::Rectangle<float> VolumeFader::bar() const
{
    const auto area = upright();
    return isHorizontal() ? area.withSizeKeepingCentre(thicknessOfLyingBar, area.getHeight())
                          : area.reduced(spaceBesideBar, 0);
}

// Draws only the blocks that go on or off, over the whole thickness: beside the blocks, a place would end within the
// outline of the bar, and in a small window a part of the outline would be missing there.
void VolumeFader::showLevel(float level)
{
    const auto before = std::exchange(shownLevel, level);
    if (isRecessed()) {
        const auto [lowest, end] = std::minmax({CutoutDeck::Geometry::litBars(before),
                                                CutoutDeck::Geometry::litBars(level)});
        if (lowest == end)
            return;
        const auto hole = holeBounds();
        if (hole.isEmpty())
            return;
        const CutoutDeck::Geometry geom{hole};
        const auto yRange = geom.screenYRangeForBars(lowest, end);
        constexpr float bloomMargin = 6.0f;
        const auto dirty = juce::Rectangle<float>{0.0f, yRange.getStart() - bloomMargin,
                                                  static_cast<float>(getWidth()),
                                                  yRange.getLength() + 2.0f * bloomMargin}
                               .getIntersection(getLocalBounds().toFloat())
                               .getSmallestIntegerContainer();
        repaint(dirty);
        if (onRimGlowChanged)
            onRimGlowChanged(dirty);
        return;
    }
    if (!blocks)
        return;
    const auto [lowest, end] = std::minmax({blocks->litAt(before), blocks->litAt(level)});
    if (lowest == end)
        return;
    const auto changed = blocks->block(lowest).getUnion(blocks->block(end - 1)).expanded(1);
    const auto across = changed.withX(0).withWidth(upright().getWidth());
    repaint(across.transformedBy(turn()).getSmallestIntegerContainer());
}

juce::String VolumeFader::getTooltip()
{
    return VolumeSlider::getTooltip() + " The marks are at -6, -12 and -24 dB.";
}

void VolumeFader::paint(juce::Graphics& g)
{
    if (isRecessed()) {
        CutoutDeck::paintRecessedFader(g, holeBounds(), lookStyle == Appearance::lightDeck,
                                       static_cast<float>(positionOf(getValue())), shownLevel,
                                       hasKeyboardFocus(false), isInNote(), isMouseOver(), isMouseButtonDown());
        return;
    }

    const auto pixels = pixelsUnder(g);
    g.addTransform(turn());
    g.setColour(look::fixed::meterGround);
    g.fillRoundedRectangle(bar(), barCorner);

    const auto shade = isMouseButtonDown() ? 0.6f : (isMouseOver() ? 0.3f : 0.0f);
    g.setColour(look::colour::outline.interpolatedWith(look::colour::text, shade));
    g.drawRoundedRectangle(bar().reduced(barEdge / 2), barCorner, barEdge);

    blocks.emplace(bar().reduced(insideBar), pixels);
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
    const bool hasRing = isFocused || isInNote();
    g.setColour(isFocused ? look::colour::focus : isInNote() ? look::colour::automation : look::fixed::meterGround);
    auto edge = line.expanded(0, hasRing ? look::size::focusRing : darkEdge);
    if (getValue() >= Volume::highest)
        edge.setTop(juce::jmin(edge.getY(), bar().getY())); // Or the end of the outline can stand beside it.
    g.fillRect(edge);
    g.setColour(look::fixed::faderLine);
    g.fillRect(line.reduced(hasRing ? look::size::focusRing : 0, 0));
}

} // namespace iconsequence::mixer
