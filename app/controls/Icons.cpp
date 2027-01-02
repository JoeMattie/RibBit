#include "Icons.h"

namespace iconsequence {

namespace {

constexpr float boxSize = 24.0f; // The pictures below are drawn in a square of this size.
constexpr float lineWidth = 2.0f;
constexpr float largestSize = 34.0f;

constexpr auto upperGrid = "M2 2 H13 V10 H2 Z M2 6 H13 M7.5 2 V10";
constexpr auto lowerGrid = "M2 14 H13 V22 H2 Z M2 18 H13 M7.5 14 V22";

struct Drawing {
    const char* lines = "";
    const char* solid = "";
};

Drawing drawingOf(Icon icon)
{
    switch (icon) {
    case Icon::play:
        return {.solid = "M7 4 L20 12 L7 20 Z"};
    case Icon::playBackwards:
        return {.solid = "M17 4 L4 12 L17 20 Z"};
    case Icon::stop:
        return {.solid = "M6 6 H18 V18 H6 Z"};
    case Icon::toStart:
        return {.lines = "M5 5 V19", .solid = "M20 5 L9 12 L20 19 Z"};
    case Icon::loop:
        return {.lines = "M4 12 V10 A4 4 0 0 1 8 6 H19 M16 3 L19 6 L16 9 "
                         "M20 12 V14 A4 4 0 0 1 16 18 H5 M8 21 L5 18 L8 15"};
    case Icon::record:
        return {.solid = "M4 12 A8 8 0 1 0 20 12 A8 8 0 1 0 4 12 Z"};
    case Icon::metronome:
        return {.lines = "M8.5 3 H14.5 L19 21 H4 Z M5.5 16 H17.5 M11.5 16 L20 5"};
    case Icon::glide:
        return {.lines = "M2 18 H6 C12 18 12 6 18 6 H22"};
    case Icon::patternGrid:
        return {.lines = lowerGrid};
    case Icon::noteGrid:
        return {.lines = upperGrid};
    case Icon::undo:
        return {.lines = "M9 4 L4 9 L9 14 M4 9 H15 A5 5 0 0 1 15 19 H9"};
    case Icon::redo:
        return {.lines = "M15 4 L20 9 L15 14 M20 9 H9 A5 5 0 0 0 9 19 H15"};
    case Icon::stepBack:
        return {.lines = "M15 5 L8 12 L15 19"};
    case Icon::stepForward:
        return {.lines = "M9 5 L16 12 L9 19"};
    case Icon::stopNote:
        return {.lines = "M19 5 V19", .solid = "M3 9 H15 V15 H3 Z"};
    case Icon::patternBreak:
        return {.lines = "M9 4 V20", .solid = "M14 3 H19 V21 H14 Z"};
    case Icon::automationNote: // Values that stay until the next one.
        return {.lines = "M2 17 H8 V8 H15 V13 H22", .solid = "M6 6 H10 V10 H6 Z M13 11 H17 V15 H13 Z"};
    case Icon::clear:
        return {.lines = "M6 6 L18 18 M18 6 L6 18"};
    case Icon::clone: // On the pointer.
        return {.lines = "M12 11 L21.5 14.5 L17 17 L14.5 21.5 Z", .solid = "M2 3 H11 V10 H2 Z"};
    case Icon::cloneToTheRight:
        return {.lines = "M14.5 7 H22 V17 H14.5 Z", .solid = "M1 6 H10 V18 H1 Z"}; // Its word has the arrow.
    case Icon::selectBetween:
        return {.lines = "M3 8 V3 H8 M16 3 H21 V8 M21 16 V21 H16 M8 21 H3 V16", .solid = "M8 8 H16 V16 H8 Z"};
    case Icon::cut:
        return {.lines = "M8 8 L20 20 M8 16 L20 4 M3 6 A3 3 0 1 0 9 6 A3 3 0 1 0 3 6 "
                         "M3 18 A3 3 0 1 0 9 18 A3 3 0 1 0 3 18"};
    case Icon::copy:
        return {.lines = "M9 9 H20 V20 H9 Z M15 9 V4 H4 V15 H9"};
    case Icon::paste:
        return {.lines = "M9 5 H5 V21 H19 V5 H15", .solid = "M9 3 H15 V8 H9 Z"};
    case Icon::rotate:
        return {.lines = "M4 8 H20 M8 4 L4 8 L8 12 M16 4 L20 8 L16 12",
                .solid = "M2 15 H7 V20 H2 Z M9 15 H14 V20 H9 Z M17 15 H22 V20 H17 Z"};
    case Icon::selectAll:
        return {.lines = "M3 3 H21 V21 H3 Z",
                .solid = "M7 7 H10 V10 H7 Z M14 7 H17 V10 H14 Z M7 14 H10 V17 H7 Z M14 14 H17 V17 H14 Z"};
    case Icon::write:
        return {.lines = "M4 20 L5 15 L16 4 L20 8 L9 19 Z M13 7 L17 11"};
    case Icon::computerKeys:
        return {.lines = "M2 5 H22 V19 H2 Z M8 15 H16",
                .solid = "M5 9 H7 V11 H5 Z M9 9 H11 V11 H9 Z M13 9 H15 V11 H13 Z M17 9 H19 V11 H17 Z"};
    case Icon::dragMoves:
        return {.lines = "M13 13 L20 20 M20 14 V20 H14", .solid = "M3 3 H12 V12 H3 Z"};
    case Icon::dragCopies:
        return {.lines = "M12 12 H21 V21 H12 Z M18 3 V9 M15 6 H21", .solid = "M3 3 H10 V10 H3 Z"};
    case Icon::options:
        return {.solid = "M2 12 A2.5 2.5 0 1 0 7 12 A2.5 2.5 0 1 0 2 12 Z "
                         "M9.5 12 A2.5 2.5 0 1 0 14.5 12 A2.5 2.5 0 1 0 9.5 12 Z "
                         "M17 12 A2.5 2.5 0 1 0 22 12 A2.5 2.5 0 1 0 17 12 Z"};
    case Icon::cursorMovesOn:
        return {.lines = "M3 8 H11 V16 H3 Z M14 12 H21 M18 9 L21 12 L18 15"};
    case Icon::gapsErase:
        return {.lines = "M10 9.5 L14 14.5 M14 9.5 L10 14.5 M2 4 H22 V20 H2 Z",
                .solid = "M4.5 7.5 H8 V16.5 H4.5 Z M16 7.5 H19.5 V16.5 H16 Z"};
    case Icon::fromPatternStart:
        return {.lines = "M4 4 V20", .solid = "M9 5 L21 12 L9 19 Z"};
    case Icon::hearTap:
        return {.lines = "M14 9 A5 5 0 0 1 14 15 M17.5 6 A9.5 9.5 0 0 1 17.5 18", .solid = "M3 8 H11 V16 H3 Z"};
    case Icon::hearStep:
        return {.lines = "M13 9 A5 5 0 0 1 13 15 M16.5 6 A9.5 9.5 0 0 1 16.5 18",
                .solid = "M4 2 H10 V7.5 H4 Z M4 9.5 H10 V14.5 H4 Z M4 16.5 H10 V22 H4 Z"};
    case Icon::noteToInstrument:
        return {.lines = "M12 10 V14.5 M9.5 12 L12 14.5 L14.5 12 M2 17.5 H22 V22 H2 Z",
                .solid = "M7.5 2 H16.5 V8 H7.5 Z"};
    case Icon::velocityToAll:
        return {.lines = "M2 5 H22", .solid = "M3 9 H7 V21 H3 Z M10 9 H14 V21 H10 Z M17 9 H21 V21 H17 Z"};
    case Icon::tapJumps:
        return {.lines = "M4 21 V14 M20 21 V14 M4 9 A8.5 7 0 0 1 19 8 M20 3 V9 H14"};
    case Icon::pads:
        return {.solid = "M2 2 H11 V11 H2 Z M13 2 H22 V11 H13 Z M2 13 H11 V22 H2 Z M13 13 H22 V22 H13 Z"};
    case Icon::twoRowsOfKeys:
        return {.solid = "M6.5 4 H10.5 V11 H6.5 Z M13.5 4 H17.5 V11 H13.5 Z "
                         "M2 13 H8 V20 H2 Z M9 13 H15 V20 H9 Z M16 13 H22 V20 H16 Z"};
    case Icon::recordingWipes:
        return {.lines = "M14.5 8.5 L21.5 15.5 M21.5 8.5 L14.5 15.5",
                .solid = "M2 12 A4.5 4.5 0 1 0 11 12 A4.5 4.5 0 1 0 2 12 Z"};
    case Icon::trackLock:
        return {.lines = "M7.5 11 V7.5 A4.5 4.5 0 0 1 16.5 7.5 V11", .solid = "M4 11 H20 V21.5 H4 Z"};
    case Icon::playheadLine:
        return {.lines = "M12 1 V23",
                .solid = "M5 4 H9.5 V11 H5 Z M14.5 4 H19 V11 H14.5 Z M5 13 H9.5 V20 H5 Z M14.5 13 H19 V20 H14.5 Z"};
    case Icon::playheadBox:
        return {.lines = "M6 2 H18 V22 H6 Z", .solid = "M9 5 H15 V11 H9 Z M9 13 H15 V19 H9 Z"};
    case Icon::playheadDash:
        return {.lines = "M6 3 H18", .solid = "M7 7 H17 V13 H7 Z M7 15 H17 V21 H7 Z"};
    case Icon::settings: // A ring with eight teeth.
        return {.lines = "M6.6 12 A5.4 5.4 0 1 0 17.4 12 A5.4 5.4 0 1 0 6.6 12",
                .solid = "M9.9 6.2 L10.5 1.6 L13.5 1.6 L14.1 6.2 Z M14.6 6.4 L18.3 3.6 L20.4 5.7 L17.6 9.4 Z "
                         "M17.8 9.9 L22.4 10.5 L22.4 13.5 L17.8 14.1 Z M17.6 14.6 L20.4 18.3 L18.3 20.4 L14.6 17.6 Z "
                         "M14.1 17.8 L13.5 22.4 L10.5 22.4 L9.9 17.8 Z M9.4 17.6 L5.7 20.4 L3.6 18.3 L6.4 14.6 Z "
                         "M6.2 14.1 L1.6 13.5 L1.6 10.5 L6.2 9.9 Z M6.4 9.4 L3.6 5.7 L5.7 3.6 L9.4 6.4 Z"};
    case Icon::help:
        return {.lines = "M3 12 A9 9 0 1 0 21 12 A9 9 0 1 0 3 12 M9.2 9.8 A2.8 2.8 0 1 1 12 12.6 V14",
                .solid = "M10.6 17 A1.4 1.4 0 1 0 13.4 17 A1.4 1.4 0 1 0 10.6 17 Z"};
    case Icon::about:
        return {.lines = "M3 12 A9 9 0 1 0 21 12 A9 9 0 1 0 3 12 M12 11 V16.5",
                .solid = "M10.6 7.5 A1.4 1.4 0 1 0 13.4 7.5 A1.4 1.4 0 1 0 10.6 7.5 Z"};
    case Icon::folder:
        return {.solid = "M2 3 H8.5 L11 6 H22 A2 2 0 0 1 24 8 V19.5 A2 2 0 0 1 22 21.5 H2 A2 2 0 0 1 0 19.5 V5 "
                         "A2 2 0 0 1 2 3 Z"};
    case Icon::drive:
        return {.lines = "M3 7 H21 A2 2 0 0 1 23 9 V16 A2 2 0 0 1 21 18 H3 A2 2 0 0 1 1 16 V9 A2 2 0 0 1 3 7 Z",
                .solid = "M16 11 H19.5 V14 H16 Z"};
    case Icon::song:
        return {.lines = "M9 18 V6 L20 4 V16",
                .solid = "M4 18 A2.5 2.5 0 1 0 9 18 A2.5 2.5 0 1 0 4 18 Z "
                         "M15 16 A2.5 2.5 0 1 0 20 16 A2.5 2.5 0 1 0 15 16 Z"};
    }
    return {};
}

} // namespace

juce::Colour gridArrowColour(bool patterns)
{
    return patterns ? look::colour::ribbitGreen : look::colour::ribbitRed;
}

void drawIcon(juce::Graphics& g, Icon icon, juce::Rectangle<float> area, bool enabled)
{
    const Drawing drawing = drawingOf(icon);
    const float size = juce::jmin(largestSize, area.getWidth(), area.getHeight());
    const auto fit = juce::AffineTransform::scale(size / boxSize)
                         .translated(area.getCentreX() - size / 2, area.getCentreY() - size / 2);
    g.fillPath(juce::Drawable::parseSVGPath(drawing.solid), fit);
    const juce::PathStrokeType stroke{lineWidth, juce::PathStrokeType::curved, juce::PathStrokeType::rounded};
    g.strokePath(juce::Drawable::parseSVGPath(drawing.lines), stroke, fit);
    if (icon == Icon::patternGrid || icon == Icon::noteGrid) {
        const juce::Graphics::ScopedSaveState state{g};
        const bool up = icon == Icon::patternGrid;
        if (enabled)
            g.setColour(gridArrowColour(up));
        g.strokePath(juce::Drawable::parseSVGPath(up ? upperGrid : lowerGrid), stroke, fit);
        g.setColour(gridArrowColour(up));
        const auto arrow = up ? "M19 21 V3 M15.5 7 L19 3 L22.5 7" : "M19 3 V21 M15.5 17 L19 21 L22.5 17";
        g.strokePath(juce::Drawable::parseSVGPath(arrow), stroke, fit);
    }
}

} // namespace iconsequence
