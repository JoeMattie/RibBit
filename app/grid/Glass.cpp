#include "Glass.h"

#include <cmath>
#include <map>

namespace iconsequence::grid {

namespace {
// Fine and bright at the upper edge, then weaker down to a curve, and a breath of light at the lower edge.
constexpr float atUpperEdge = 0.46f, belowUpperEdge = 0.34f, furtherDown = 0.2f, atCurve = 0.15f, atLowerEdge = 0.16f;

float between(float first, float last, float share)
{
    return first + (last - first) * juce::jlimit(0.0f, 1.0f, share);
}

// The part of a pixel that is glass, times how strong the light is there. A few places in it count, because the light
// changes a lot within one pixel of a small window.
float lightInPixel(juce::Point<float> corner, float width, juce::Rectangle<float> top)
{
    constexpr int places = 4;
    float light = 0;
    for (int y = 0; y < places; ++y)
        for (int x = 0; x < places; ++x) {
            const auto place = corner + juce::Point{x, y}.toFloat().translated(0.5f, 0.5f) * (width / places);
            const auto fromCentre = place - top.getCentre();
            const juce::Point beyondCorner{std::max(0.0f, std::abs(fromCentre.x) - top.getWidth() / 2 + faceCorner),
                                           std::max(0.0f, std::abs(fromCentre.y) - top.getHeight() / 2 + faceCorner)};
            if (beyondCorner.getDistanceFromOrigin() < faceCorner)
                light += glossAt((place - top.getPosition()) / juce::Point{top.getWidth(), top.getHeight()});
        }
    return light / (places * places);
}

// Working a picture out takes much longer than drawing it, so they are kept: one for each place inside a pixel. They
// are only for the size that was drawn last.
class GlassPictures final : private juce::DeletedAtShutdown {
public:
    ~GlassPictures() override { clearSingletonInstance(); }
    JUCE_DECLARE_SINGLETON_INLINE(GlassPictures, false)

    void draw(juce::Graphics& g, const RaisedKey& key, const Pixels& pixels)
    {
        // All keys in tiles of one size have a face of one size.
        if (const auto face = key.face.withZeroOrigin();
            face != keptFace || !juce::exactlyEqual(pixels.perUnit, perUnit)) {
            pictures.clear();
            keptFace = face;
            perUnit = pixels.perUnit;
        }
        const OnPixels lies{key.body.getPosition(), pixels};
        auto known = pictures.find(lies.number());
        if (known == pictures.end())
            known = pictures.emplace(lies.number(), make(key, lies.inPixel())).first;
        g.setOpacity(1.0f);
        g.drawImageTransformed(known->second,
                               juce::AffineTransform::translation(lies.pixel - pixels.origin).scaled(1.0f / perUnit));
    }

private:
    // Begins at the pixel that holds the corner of the key.
    juce::Image make(const RaisedKey& key, juce::Point<float> inPixel) const
    {
        const auto end = ((key.face.getBottomRight() - key.body.getPosition()) * perUnit + inPixel).roundToInt();
        juce::Image picture{juce::Image::ARGB, end.x + 1, end.y + 1, true};
        const juce::Image::BitmapData data{picture, juce::Image::BitmapData::writeOnly};
        for (int y = 0; y < data.height; ++y)
            for (int x = 0; x < data.width; ++x) {
                const auto corner = key.body.getPosition() + (juce::Point{x, y}.toFloat() - inPixel) / perUnit;
                data.setPixelColour(x, y, juce::Colours::white.withAlpha(lightInPixel(corner, 1 / perUnit, key.face)));
            }
        return picture;
    }

    std::map<int, juce::Image> pictures;
    juce::Rectangle<float> keptFace;
    float perUnit = 0;
};
} // namespace

float glossAt(juce::Point<float> place)
{
    // The curve is at half the height, and a little higher at the sides.
    const auto fromMiddle = 2 * place.x - 1, curve = 0.5f - 0.1f * fromMiddle * fromMiddle;
    const auto share = place.y / curve;
    const auto above = share < 0.12f   ? between(atUpperEdge, belowUpperEdge, share / 0.12f)
                       : share < 0.75f ? between(belowUpperEdge, furtherDown, (share - 0.12f) / 0.63f)
                                       : between(furtherDown, atCurve, (share - 0.75f) / 0.25f);
    constexpr float softness = 0.05f, lowerLightBegins = 0.72f;
    const auto withinCurve = juce::jlimit(0.0f, 1.0f, (curve - place.y) / softness + 0.5f);
    return std::max(above * withinCurve,
                    between(0, atLowerEdge, (place.y - lowerLightBegins) / (1 - lowerLightBegins)));
}

void drawGlass(juce::Graphics& g, const RaisedKey& key, const Pixels& pixels)
{
    GlassPictures::getInstance()->draw(g, key, pixels);
}

} // namespace iconsequence::grid
