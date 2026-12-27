#include "SongPicture.h"
#include "../patterns/PatternGradient.h"
#include "Chip.h"
#include "ColumnBox.h"

#include <algorithm>
#include <cmath>
#include <map>

namespace iconsequence::songs {

namespace {
const juce::Colour emptyPlace{0xff101114};

class SongPainter {
public:
    SongPainter(juce::Graphics& graphics, const Song& songToDraw, const SongPictureLayout& layoutToUse,
                const DigitShapes& digitsToUse)
        : g(graphics), song(songToDraw), layout(layoutToUse), digits(digitsToUse), sounds(songToDraw)
    {
    }

    // Also the places around the song that lie partly in the square. Those before it have negative numbers.
    void paint()
    {
        const auto side = static_cast<float>(layout.side);
        const auto placesIn = [](float space, float slot) { return static_cast<int>(std::ceil(space / slot)); };
        for (int row = -placesIn(layout.top, layout.slotHeight); topOf(row) < side; ++row)
            for (int column = -placesIn(layout.left, layout.slotWidth); leftOf(column) < side; ++column)
                paint(chipAt(column, row), patternAt(column, row));
    }

private:
    float leftOf(int column) const { return layout.left + static_cast<float>(column) * layout.slotWidth; }

    float topOf(int row) const
    {
        const auto block = std::floor(static_cast<float>(row) / rowCount);
        return layout.top + static_cast<float>(row) * layout.slotHeight + block * layout.blockSpace;
    }

    // Slots begin and end on whole pixels, so that the spaces between the chips are equally wide.
    juce::Rectangle<float> chipAt(int column, int row) const
    {
        const auto left = juce::roundToInt(leftOf(column)), right = juce::roundToInt(leftOf(column + 1));
        const auto top = juce::roundToInt(topOf(row));
        const auto bottom = juce::roundToInt(topOf(row) + layout.slotHeight);
        const auto space = std::max(1, juce::roundToInt(layout.slotWidth * (1 - chipWidth / look::size::slotWidth)));
        const auto before = space / 2;
        return juce::Rectangle<int>::leftTopRightBottom(left + before, top + before, right - (space - before),
                                                        bottom - (space - before))
            .toFloat();
    }

    std::optional<PatternId> patternAt(int column, int row) const
    {
        if (column < 0 || column >= layout.across || row < 0)
            return {};
        const auto place = static_cast<size_t>(row / rowCount * layout.across + column);
        return place < song.order.size() ? song.order[place].at(row % rowCount) : std::nullopt;
    }

    void paint(juce::Rectangle<float> chip, std::optional<PatternId> pattern)
    {
        if (!pattern)
            return paintChip(g, chip, emptyPlace, layout.hasDetails ? chipline::onEmptyPlace : chipline::none);
        paintChip(g, chip, fillOf(*pattern, chip), layout.hasDetails ? chipline::usual : chipline::none);
        if (layout.hasDetails)
            paintNumber(chip, *pattern);
    }

    juce::FillType fillOf(PatternId id, juce::Rectangle<float> chip)
    {
        const auto [found, isNew] = gradients.try_emplace(id);
        auto& gradient = found->second;
        if (const auto* pattern = isNew ? song.findPattern(id) : nullptr)
            gradient = patterns::gradientOf(patterns::colouredPattern(*pattern, sounds), juce::SoftwareImageType{});
        return gradient.isValid() ? patterns::fillWith(gradient, chip) : juce::FillType{look::colour::pattern};
    }

    void paintNumber(juce::Rectangle<float> chip, PatternId pattern)
    {
        const auto scale = std::min(chip.getWidth() / chipWidth, chip.getHeight() / chipHeight);
        const auto area = chip.withTrimmedBottom(1.5f * scale);
        const auto name = patternName(shownNumber(pattern));
        float width = 0;
        for (const auto digit : name)
            width += digits.widths.at(placeOf(digit)) * scale;

        auto left = area.getCentreX() - width / 2;
        const auto baseline = std::round(area.getCentreY() + (digits.ascent - digits.height / 2) * scale); // Like JUCE
        g.setColour(look::colour::textOnNote);
        for (const auto digit : name) {
            g.fillPath(digits.outlines.at(placeOf(digit)),
                       juce::AffineTransform::scale(scale).translated(left, baseline));
            left += digits.widths.at(placeOf(digit)) * scale;
        }
    }

    static size_t placeOf(juce::juce_wchar digit) { return static_cast<size_t>(digit - '0'); }

    juce::Graphics& g;
    const Song& song;
    const SongPictureLayout& layout;
    const DigitShapes& digits;
    const patterns::SongSounds sounds;
    std::map<PatternId, juce::Image> gradients;
};
} // namespace

DigitShapes digitShapes()
{
    JUCE_ASSERT_MESSAGE_THREAD
    const auto font = look::font::label().boldened();
    DigitShapes shapes{.outlines = {}, .widths = {}, .ascent = font.getAscent(), .height = font.getHeight()};
    for (size_t digit = 0; digit < shapes.outlines.size(); ++digit) {
        juce::GlyphArrangement line;
        line.addLineOfText(font, juce::String(digit), 0, 0);
        line.getGlyph(0).createPath(shapes.outlines[digit]);
        shapes.widths[digit] = line.getGlyph(0).getRight();
    }
    return shapes;
}

juce::Image songPicture(const Song& song, const SongPictureLayout& layout, const DigitShapes& digits)
{
    juce::Image picture{juce::Image::RGB, layout.side, layout.side, true, juce::SoftwareImageType{}}; // Black
    juce::Graphics g{picture};
    SongPainter{g, song, layout, digits}.paint();
    return picture;
}

} // namespace iconsequence::songs
