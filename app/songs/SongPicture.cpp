#include "SongPicture.h"
#include "../patterns/GlassChip.h"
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
          palette(paletteToUse),
          sounds(songToDraw),
          smallChips(layoutToUse.slotWidth, layoutToUse.slotHeight),
          fineness(finenessFor(layoutToUse.slotWidth)),
          tools(ChipTools::with<juce::SoftwareImageType>(digitsToUse))
    {
    }

    // Each place in the blocks, also those after the last column. Around the blocks there is nothing.
    void paint()
    {
        for (int row = 0; row < layout.blocks * rowCount; ++row)
            for (int column = 0; column < layout.across; ++column)
                paint(layout.slotAt(column, row), patternAt(column, row), row % rowCount);
    }

private:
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
        const auto place = static_cast<size_t>(row / rowCount * layout.across + column);
        return place < song.order.size() ? song.order[place].at(row % rowCount) : std::nullopt;
    }

    void paint(juce::Rectangle<int> slot, std::optional<PatternId> pattern, int row)
    {
        const auto chip = layout.hasDetails ? largeChipIn(slot) : smallChips.chipIn(slot);
        const auto look = pattern ? lookOf(*pattern, chip, row) : ChipLook{palette.skin.emptyPlace};
        if (!layout.hasDetails)
            return smallChips.paint(g, chip, look, tools);
        paintChip(g, chip, look, tools, pattern ? chipline::usual : chipline::onEmptyPlace);
        if (!pattern)
            return;
        g.setColour(palette.skin.textOnNote);
        fillNumber(g, chip, look.label, tools.digits);
    }

    ChipLook lookOf(PatternId id, juce::Rectangle<float> chip, int row)
    {
        const auto [found, isNew] = drawn.try_emplace(id);
        auto& [gradient, metal, glass] = found->second;
        if (const auto* pattern = isNew ? song.findPattern(id) : nullptr) {
            const auto colours = patterns::colouredPattern(*pattern, sounds, palette);
            gradient = patterns::gradientOf(colours, juce::SoftwareImageType{}, fineness);
            metal = patterns::metalOf(*pattern, sounds);
            glass = patterns::glassOf(*pattern, colours);
        }
        const auto fill =
            gradient.isValid() ? patterns::fillWith(gradient, chip) : juce::FillType{palette.skin.pattern};
        const auto label = layout.hasDetails ? patternInRow(shownNumber(id), row) : juce::String{};
        return {fill, metal, glass, patterns::behindGlass(palette.skin.emptyPlace, palette.skin.pattern), label};
    }

    juce::Graphics& g;
    const Song& song;
    const SongPictureLayout& layout;
    const look::Palette& palette;
    const patterns::SongSounds sounds;
    const SmallChips smallChips;
    const patterns::Fineness fineness;
    struct Drawn {
        juce::Image gradient;
        patterns::PatternMetal metal;
        patterns::PatternGlass glass;
    };
    std::map<PatternId, Drawn> drawn;
    ChipTools tools;
};
} // namespace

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
