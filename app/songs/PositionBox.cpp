#include "PositionBox.h"

namespace iconsequence::songs {

namespace {
constexpr int placeHeight = 14;

juce::Rectangle<float> tileArea(juce::Rectangle<int> bounds)
{
    return bounds.withTrimmedTop(placeHeight + 1).withTrimmedBottom(2).reduced(2, 0).toFloat();
}

// The end of a looped stretch, drawn like the repeat sign in sheet music.
void paintRepeatSign(juce::Graphics& g, juce::Rectangle<float> bar, bool isStart)
{
    const auto draw = [&](float distance, float width, float top, float height) {
        const auto x = isStart ? bar.getX() + distance : bar.getRight() - distance - width;
        g.fillRect(juce::Rectangle{x, bar.getY() + top, width, height});
    };
    draw(2.5f, 2.5f, 2.0f, bar.getHeight() - 4.0f);
    draw(6.0f, 1.0f, 2.0f, bar.getHeight() - 4.0f);
    draw(8.5f, 2.0f, 4.0f, 2.0f);
    draw(8.5f, 2.0f, bar.getHeight() - 6.0f, 2.0f);
}

void paintDashedEdge(juce::Graphics& g, juce::Rectangle<float> area)
{
    juce::Path edge, dashes;
    edge.addRoundedRectangle(area.reduced(1.0f), look::size::corner);
    const float pattern[]{4.0f, 4.0f};
    juce::PathStrokeType{look::size::outline}.createDashedStroke(dashes, edge, pattern, 2);
    g.fillPath(dashes);
}

// A triangle, and a line that grows as the pattern plays.
void paintPlayMark(juce::Graphics& g, juce::Rectangle<float> area, float playedSoFar)
{
    const auto line = area.removeFromBottom(3.0f);
    g.fillRect(line.withWidth(line.getWidth() * playedSoFar));
    juce::Path triangle;
    triangle.addTriangle({area.getX(), area.getCentreY() - 5.0f}, {area.getX(), area.getCentreY() + 5.0f},
                         {area.getX() + 7.0f, area.getCentreY()});
    g.fillPath(triangle);
}

juce::String describe(const BoxFace& face)
{
    juce::StringArray words;
    if (face.isShown)
        words.add("on screen");
    if (face.playedSoFar)
        words.add("playing");
    if (face.sharesShownPattern)
        words.add("same pattern as on screen");
    if (face.span == BoxFace::Span::group)
        words.add("in the selected group");
    if (face.span == BoxFace::Span::loop)
        words.add("repeats while Loop is on");
    return words.joinIntoString(", ");
}
} // namespace

juce::String patternName(int number)
{
    return juce::String(number).paddedLeft('0', 2);
}

PositionBox::PositionBox()
{
    setInterceptsMouseClicks(false, false);
    setSize(width, height);
}

void PositionBox::show(const BoxFace& face)
{
    if (shown == face && getTitle().isNotEmpty())
        return;
    shown = face;
    setTitle("Position " + juce::String(face.place + 1) + ", pattern " + patternName(face.number));
    setDescription(describe(face));
    repaint();
}

void PositionBox::paint(juce::Graphics& g)
{
    paintPlace(g);
    paintPattern(g);
}

void PositionBox::paintPlace(juce::Graphics& g) const
{
    if (shown.isLifted)
        return;
    const auto bar = getLocalBounds().removeFromTop(placeHeight).toFloat();
    const bool isLoop = shown.span == BoxFace::Span::loop;
    if (shown.span != BoxFace::Span::none) {
        const auto inset =
            bar.withTrimmedLeft(shown.spanStarts ? 2.0f : 0.0f).withTrimmedRight(shown.spanEnds ? 2.0f : 0.0f);
        juce::Path shape;
        shape.addRoundedRectangle(inset.getX(), inset.getY(), inset.getWidth(), inset.getHeight(), 4.0f, 4.0f,
                                  shown.spanStarts, shown.spanEnds, shown.spanStarts, shown.spanEnds);
        g.setColour(isLoop ? look::colour::active : look::colour::textQuiet);
        g.fillPath(shape);
        g.setColour(look::colour::textOnActive);
        if (isLoop && shown.spanStarts)
            paintRepeatSign(g, inset, true);
        if (isLoop && shown.spanEnds)
            paintRepeatSign(g, inset, false);
    } else {
        g.setColour(shown.isShown ? look::colour::text : look::colour::textQuiet);
    }
    g.setFont(look::font::label());
    g.drawText(juce::String(shown.place + 1), bar, juce::Justification::centred, false);
}

void PositionBox::paintPattern(juce::Graphics& g) const
{
    const auto tile = tileArea(getLocalBounds());
    if (shown.isGap) {
        g.setColour(look::colour::focus);
        return paintDashedEdge(g, tile);
    }

    const auto fill = shown.isShown ? look::colour::active : look::colour::control;
    g.setColour(shown.isLifted ? fill.interpolatedWith(look::colour::text, 0.15f) : fill);
    g.fillRoundedRectangle(tile, look::size::corner);

    const bool isMarked = shown.isShown || shown.sharesShownPattern || shown.isLifted;
    const auto thickness = isMarked ? look::size::focusRing : 1.0f;
    g.setColour(shown.isLifted || shown.isShown ? look::colour::focus
                : shown.sharesShownPattern      ? look::colour::active
                                                : look::colour::outline);
    g.drawRoundedRectangle(tile.reduced(thickness / 2), look::size::corner, thickness);

    if (shown.sharesShownPattern) { // A folded corner
        juce::Path corner;
        corner.addTriangle(tile.getTopRight().translated(-12.0f, 1.0f), tile.getTopRight().translated(-1.0f, 1.0f),
                           tile.getTopRight().translated(-1.0f, 12.0f));
        g.fillPath(corner);
    }

    const auto ink = shown.isShown ? look::colour::textOnActive : look::colour::text;
    const auto besidePlayMark = shown.playedSoFar ? 8.0f : 0.0f;
    g.setColour(ink);
    g.setFont(look::font::readout());
    g.drawText(patternName(shown.number), tile.withTrimmedLeft(besidePlayMark), juce::Justification::centred, false);

    if (shown.playedSoFar) {
        g.setColour(shown.isShown ? ink : look::colour::active);
        paintPlayMark(g, tile.reduced(5.0f, 3.0f), *shown.playedSoFar);
    }
}

std::unique_ptr<juce::AccessibilityHandler> PositionBox::createAccessibilityHandler()
{
    auto actions = juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, [this] {
        if (onAccessiblePress)
            onAccessiblePress(shown.place);
    });
    return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::button, std::move(actions));
}

} // namespace iconsequence::songs
