#pragma once

#include <map>
#include <memory>
#include <tuple>

namespace iconsequence::songs {

// Around the metal of a chip. One of very few pixels has no room for it.
enum class ChipBorder { none, steel };

// The light and shadow of polished metal, to lay over the colours of a chip. It fits every colour. To show less of it,
// draw all of it weaker, so that it stays even. The higher the chords of a pattern, the closer together lie its lights.
// The sizes are in pixels.
juce::Image metalOfChip(int width, int height, int chordHeight, ChipBorder, const juce::ImageType&);

// It takes much longer to work such a picture out than to draw it, and it is the same for many chips.
class ChipMetals {
public:
    explicit ChipMetals(std::unique_ptr<juce::ImageType> typeOfImages) : type{std::move(typeOfImages)} {}

    // Draws it over the area, from not at all with a strength of 0 to all of it with 1.
    void draw(juce::Graphics&, juce::Rectangle<float> area, int chordHeight, ChipBorder, float strength);

private:
    std::unique_ptr<juce::ImageType> type;
    std::map<std::tuple<int, int, int, ChipBorder>, juce::Image> pictures;
};

} // namespace iconsequence::songs
