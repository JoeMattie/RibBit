#pragma once

#include "RaisedKey.h"

#include <map>
#include <utility>

namespace iconsequence::grid {

// A picture in whole pixels, and where it begins, from the pixel that holds the corner of the key.
struct PartOfKey {
    juce::Image image;
    juce::Point<int> begin;
};

// Pictures of a part of a key. It takes much longer to work one out than to draw it, so they are kept: one for each
// kind and each place inside a pixel. They are only for the size that was drawn last. There is a limit, so that many
// kinds do not fill the memory: those that nobody has drawn for a while go.
template <typename Kind>
class KeptPictures {
public:
    static constexpr size_t enoughForGrid = trackCount * stepCount, most = 2 * enoughForGrid;

    // When there is none yet, make gets the place inside the pixel, from 0 to 1.
    template <typename Make>
    void draw(juce::Graphics& g, const RaisedKey& key, const Pixels& pixels, const Kind& kind, const Make& make)
    {
        // All keys in tiles of one size have a face of one size.
        if (const auto face = key.face.withZeroOrigin();
            face != keptFace || !juce::exactlyEqual(pixels.perUnit, perUnit)) {
            recent.clear();
            older.clear();
            keptFace = face;
            perUnit = pixels.perUnit;
        }
        const OnPixels lies{key.body.getPosition(), pixels};
        const auto& part = find({kind, lies.number()}, [&] { return make(lies.inPixel()); });
        const auto begin = lies.pixel + part.begin.toFloat() - pixels.origin;
        g.setOpacity(1.0f);
        g.drawImageTransformed(part.image, juce::AffineTransform::translation(begin).scaled(1.0f / perUnit));
    }

    size_t count() const { return recent.size() + older.size(); }

private:
    using Name = std::pair<Kind, int>;

    template <typename Make>
    const PartOfKey& find(const Name& name, const Make& make)
    {
        if (const auto known = recent.find(name); known != recent.end())
            return known->second;
        auto known = older.extract(name);
        if (recent.size() == enoughForGrid)
            older = std::exchange(recent, {});
        return known.empty() ? recent.emplace(name, make()).first->second
                             : recent.insert(std::move(known)).position->second;
    }

    std::map<Name, PartOfKey> recent, older;
    juce::Rectangle<float> keptFace;
    float perUnit = 0;
};

} // namespace iconsequence::grid
