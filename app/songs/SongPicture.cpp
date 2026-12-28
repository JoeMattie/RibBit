#include "SongPicture.h"
#include "../patterns/PatternGradient.h"
#include "Chip.h"
#include "ColumnBox.h"

#include <algorithm>
#include <cmath>
#include <map>

namespace iconsequence::songs {

namespace {
// Between two large chips, as a share of a slot. It is as wide as in the Pattern Grid, but set here for the picture.
constexpr float gapShare = 2.0f / look::size::slotWidth;
constexpr float gapBeforeChip = 0.5f; // This much of the gap also stays free along the edges of the square.

class SongPainter {
public:
    SongPainter(juce::Graphics& graphics, const Song& songToDraw, const SongPictureLayout& layoutToUse,
                const DigitShapes& digitsToUse, const look::Palette& paletteToUse)
        : g(graphics),
          song(songToDraw),
          layout(layoutToUse),
          digits(digitsToUse),
          palette(paletteToUse),
          sounds(songToDraw),
          smallChips(layoutToUse.slotWidth, layoutToUse.slotHeight),
          fineness(finenessFor(layoutToUse.slotWidth))
    {
    }

    // Also the places around the song that lie partly in the square. Those before it have negative numbers.
    void paint()
    {
        const auto side = static_cast<float>(layout.side);
        const auto placesIn = [](float space, float slot) { return static_cast<int>(std::ceil(space / slot)); };
        for (int row = -placesIn(layout.top, layout.slotHeight); topOf(row) < side; ++row)
            for (int column = -placesIn(layout.left, layout.slotWidth); leftOf(column) < side; ++column)
                paint(slotAt(column, row), patternAt(column, row));
    }

private:
    float leftOf(int column) const { return layout.left + static_cast<float>(column) * layout.slotWidth; }

    float topOf(int row) const
    {
        const auto block = std::floor(static_cast<float>(row) / rowCount);
        return layout.top + static_cast<float>(row) * layout.slotHeight + block * layout.blockSpace;
    }

    // On whole pixels, so that the spaces between the chips are equally wide.
    juce::Rectangle<int> slotAt(int column, int row) const
    {
        const auto top = topOf(row);
        return juce::Rectangle<int>::leftTopRightBottom(
            juce::roundToInt(leftOf(column)), juce::roundToInt(top), juce::roundToInt(leftOf(column + 1)),
            juce::roundToInt(top + layout.slotHeight));
    }

    juce::Rectangle<float> largeChipIn(juce::Rectangle<int> slot) const
    {
        const auto gap = std::max(1, juce::roundToInt(layout.slotWidth * gapShare));
        const auto before = static_cast<int>(static_cast<float>(gap) * gapBeforeChip), after = gap - before;
        const auto chip = slot.withTrimmedLeft(before).withTrimmedTop(before);
        return chip.withTrimmedRight(after).withTrimmedBottom(after).toFloat();
    }

    // At least one point for each pixel, or nearly.
    static patterns::Fineness finenessFor(float slotWidth)
    {
        return slotWidth <= 6 ? patterns::Fineness::tiny
                              : slotWidth <= 26 ? patterns::Fineness::small : patterns::Fineness::full;
    }

    std::optional<PatternId> patternAt(int column, int row) const
    {
        if (column < 0 || column >= layout.across || row < 0)
            return {};
        const auto place = static_cast<size_t>(row / rowCount * layout.across + column);
        return place < song.order.size() ? song.order[place].at(row % rowCount) : std::nullopt;
    }

    void paint(juce::Rectangle<int> slot, std::optional<PatternId> pattern)
    {
        const auto chip = layout.hasDetails ? largeChipIn(slot) : smallChips.chipIn(slot);
        const auto look = pattern ? lookOf(*pattern, chip) : ChipLook{palette.skin.emptyPlace};
        if (!layout.hasDetails)
            return smallChips.paint(g, chip, look, metals);
        paintChip(g, chip, look, metals, pattern ? chipline::usual : chipline::onEmptyPlace);
        if (pattern)
            paintNumber(chip, *pattern);
    }

    ChipLook lookOf(PatternId id, juce::Rectangle<float> chip)
    {
        const auto [found, isNew] = drawn.try_emplace(id);
        auto& [gradient, metal] = found->second;
        if (const auto* pattern = isNew ? song.findPattern(id) : nullptr) {
            gradient = patterns::gradientOf(patterns::colouredPattern(*pattern, sounds, palette),
                                            juce::SoftwareImageType{}, fineness);
            metal = patterns::metalOf(*pattern, sounds);
        }
        if (!gradient.isValid())
            return {palette.skin.pattern};
        return {patterns::fillWith(gradient, chip), metal};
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
        g.setColour(palette.skin.textOnNote);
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
    const look::Palette& palette;
    const patterns::SongSounds sounds;
    const SmallChips smallChips;
    const patterns::Fineness fineness;
    std::map<PatternId, std::pair<juce::Image, patterns::PatternMetal>> drawn;
    ChipMetals metals{std::make_unique<juce::SoftwareImageType>()};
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

juce::Image songPicture(const Song& song, const SongPictureLayout& layout, const DigitShapes& digits,
                        const look::Palette& palette)
{
    juce::Image picture{juce::Image::RGB, layout.side, layout.side, false, juce::SoftwareImageType{}};
    picture.clear(picture.getBounds(), palette.skin.behindSongPicture);
    juce::Graphics g{picture};
    SongPainter{g, song, layout, digits, palette}.paint();
    return picture;
}

juce::Image songPictureForFile(const Song& song, const DigitShapes& digits, const look::Palette& palette)
{
    constexpr int side = 936;
    constexpr float pixelsInUnit = 2;
    const auto columns = static_cast<int>(song.order.size());
    return songPicture(song, songPictureLayout(columns, side, pixelsInUnit), digits, palette);
}

} // namespace iconsequence::songs
