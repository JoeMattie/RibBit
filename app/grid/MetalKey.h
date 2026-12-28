#pragma once

#include "RaisedKey.h"

#include <map>
#include <tuple>

namespace iconsequence::grid {

// The light and the shadow that make metal of a key, without the colours below them. To work them out takes much longer
// than to draw a key, so they are kept as pictures: one for each height, place inside a pixel and kind of metal. They
// are only for the size that was drawn last.
class MetalPictures {
public:
    void draw(juce::Graphics&, const RaisedKey&, Metal, const Pixels&);

    // So many of them can be needed for one grid. The ones that nothing has used for the longest time go first, and
    // there are never more than twice as many.
    static constexpr size_t enoughForGrid = static_cast<size_t>(trackCount * stepCount);
    size_t count() const { return recent.size() + older.size(); }

private:
    using Kind = std::tuple<int, int, bool, bool>; // Its height, its place, and which parts are metal.
    using Pictures = std::map<Kind, juce::Image>;

    const juce::Image& pictureOf(const RaisedKey&, Metal, const OnPixels&);

    Pictures recent, older;
    juce::Rectangle<float> face;
    float perUnit = 0;
};

} // namespace iconsequence::grid
