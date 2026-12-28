#include "ChordLine.h"
#include "KeptPictures.h"

#include <algorithm>
#include <cmath>

namespace iconsequence::grid {

namespace {
constexpr char dash = '-', dot = '.';

// How many pixels wide each of them is.
struct MarkWidths {
    int dot, gap, dash;

    int widthOf(const std::string& marks) const
    {
        const auto count = static_cast<int>(marks.size());
        const auto dashes = static_cast<int>(std::ranges::count(marks, grid::dash));
        return (count - dashes) * dot + dashes * dash + (count - 1) * gap;
    }
};

std::optional<MarkWidths> largestThatFit(const std::string& marks, int room, float pixelsPerUnit)
{
    constexpr std::array shapes{MarkWidths{1, 2, 4}, MarkWidths{1, 1, 3}, MarkWidths{1, 1, 2}};
    for (int size = std::max(2, juce::roundToInt(1.5f * pixelsPerUnit)); size > 0; --size)
        for (const auto& shape : shapes)
            if (const MarkWidths widths{size * shape.dot, size * shape.gap, size * shape.dash};
                widths.widthOf(marks) <= room)
                return widths;
    return std::nullopt;
}

void drawEachMark(juce::Graphics& g, juce::Rectangle<int> line, int heightOfDots, const std::string& marks,
                  const MarkWidths& widths)
{
    auto rest = line.withSizeKeepingCentre(widths.widthOf(marks), line.getHeight());
    for (const auto mark : marks) {
        const auto place = rest.removeFromLeft(mark == dash ? widths.dash : widths.dot);
        g.setColour(juce::Colours::white.withAlpha(mark == dash ? 1.0f : 0.85f));
        g.fillRect(mark == dash ? place : place.withTrimmedTop(line.getHeight() - heightOfDots));
        rest.removeFromLeft(widths.gap);
    }
}

// Each pitch is a bright mark at its place on a thin line, with a dark pixel at each side.
void drawOnThinLine(juce::Graphics& g, juce::Rectangle<int> line, int heightOfDots, const std::string& marks,
                    float pixelsPerUnit)
{
    g.setColour(juce::Colours::white.withAlpha(0.55f));
    g.fillRect(line.withTrimmedTop(line.getHeight() - heightOfDots));

    const auto width = std::max(2, juce::roundToInt((marks.size() < 20 ? 2.0f : 1.6f) * pixelsPerUnit));
    const auto each = static_cast<float>(line.getWidth()) / static_cast<float>(marks.size());
    juce::RectangleList<int> pitches;
    for (size_t index = 0; index < marks.size(); ++index)
        if (marks[index] == dash) {
            const auto middle = (static_cast<float>(index) + 0.5f) * each;
            const auto left = juce::roundToInt(middle - static_cast<float>(width) / 2);
            pitches.add(line.getX() + juce::jlimit(0, line.getWidth() - width, left), line.getY(), width,
                        line.getHeight());
        }
    g.setColour(juce::Colours::black);
    for (const auto& pitch : pitches)
        g.fillRect(pitch.expanded(1, 0).getIntersection(line));
    g.setColour(juce::Colours::white);
    g.fillRectList(pitches);
}

void drawMarks(juce::Graphics& g, juce::Rectangle<int> line, const std::string& marks, float pixelsPerUnit)
{
    const auto heightOfDots = std::max(1, juce::roundToInt(0.55f * static_cast<float>(line.getHeight())));
    if (const auto widths = largestThatFit(marks, line.getWidth(), pixelsPerUnit))
        drawEachMark(g, line, heightOfDots, marks, *widths);
    else
        drawOnThinLine(g, line, heightOfDots, marks, pixelsPerUnit);
}

// All of it is white and black. The picture stays when somebody chooses another skin, so it has no colour of a skin.
PartOfKey makeChordLine(const RaisedKey& key, const std::string& marks, juce::Point<float> inPixel, float perUnit)
{
    constexpr float top = 10.6f, height = 2.0f, besideLine = 1.0f; // In units of the page, from the edges of the face.
    constexpr float darkAbove = 0.95f, softEdge = 0.35f, darkness = 0.62f;
    // From here on in pixels, from the one that holds the corner of the key.
    const auto face = (key.face - key.body.getPosition()) * perUnit + inPixel;
    const auto strip = face.withTrimmedTop((top - darkAbove) * perUnit);
    const auto area = strip.getSmallestIntegerContainer();
    juce::Image picture{juce::Image::ARGB, area.getWidth(), area.getHeight(), true};
    juce::Graphics g{picture};
    g.setOrigin(-area.getPosition());
    const auto black = juce::Colours::black;
    g.setGradientFill(juce::ColourGradient::vertical(black.withAlpha(0.0f), strip.getY(), black.withAlpha(darkness),
                                                     strip.getY() + softEdge * perUnit));
    g.fillRoundedRectangle(face, faceCorner * perUnit);

    const auto width = juce::roundToInt(face.getWidth() - 2 * besideLine * perUnit);
    drawMarks(g,
              {juce::roundToInt(face.getCentreX() - static_cast<float>(width) / 2),
               juce::roundToInt(face.getY() + top * perUnit), width, std::max(2, juce::roundToInt(height * perUnit))},
              marks, perUnit);
    return {picture, area.getPosition()};
}

struct ChordLines final : KeptPictures<std::string>, private juce::DeletedAtShutdown {
    ~ChordLines() override { clearSingletonInstance(); }
    JUCE_DECLARE_SINGLETON_INLINE(ChordLines, false)
};
} // namespace

std::vector<int> pitchesOf(const ArpPitches& pitches)
{
    std::vector<int> chord;
    for (size_t place = 0; place < ArpPitches::count; ++place)
        if (const auto semitones = pitches.at(place))
            chord.push_back(*semitones);
    return chord;
}

std::string marksOf(const ArpPitches& pitches)
{
    const auto chord = pitchesOf(pitches);
    if (std::ranges::adjacent_find(chord, std::ranges::not_equal_to{}) == chord.end())
        return {};
    const auto [lowest, highest] = std::ranges::minmax(chord);
    std::string marks;
    for (int pitch = lowest < 0 ? lowest : 1; pitch <= highest; ++pitch)
        marks += std::ranges::find(chord, pitch) == chord.end() ? dot : dash;
    return marks;
}

void drawChordLine(juce::Graphics& g, const RaisedKey& key, const std::string& marks, const Pixels& pixels)
{
    ChordLines::getInstance()->draw(g, key, pixels, marks, [&](juce::Point<float> inPixel) {
        return makeChordLine(key, marks, inPixel, pixels.perUnit);
    });
}

} // namespace iconsequence::grid
