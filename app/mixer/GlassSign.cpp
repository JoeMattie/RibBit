#include "GlassSign.h"

#include <cmath>

namespace iconsequence::mixer {

namespace {
struct Glass {
    juce::Colour atEdge, around, before; // Before the lamp, which stands behind the middle.
    juce::Colour frame, topOfFrame;
    float shine; // On the upper part.
};
const Glass litGlass{juce::Colour{0xff780408}, juce::Colour{0xfff01a14}, juce::Colour{0xffff7a54},
                     juce::Colour{0xff4a1416}, juce::Colour{0xffc46054}, 0.2f};
const Glass darkGlass{juce::Colour{0xff1a0609}, juce::Colour{0xff2e0a0d}, juce::Colour{0xff3e0f11},
                      juce::Colour{0xff3e383e}, juce::Colour{0xff767a84}, 0.1f};

// Goes softly from 0 at `from` to 1 at `to`.
float softStep(float from, float to, float place)
{
    const auto way = juce::jlimit(0.0f, 1.0f, (place - from) / (to - from));
    return way * way * (3 - 2 * way);
}

// Below 0 inside of a rectangle with round corners around the middle.
float distanceFrom(juce::Point<float> halfSize, float corner, juce::Point<float> place)
{
    const auto x = std::abs(place.x) - halfSize.x + corner, y = std::abs(place.y) - halfSize.y + corner;
    return std::hypot(std::max(x, 0.0f), std::max(y, 0.0f)) + std::min(std::max(x, y), 0.0f) - corner;
}

// Both places go from -1 at the left or the top to 1. The lamp is wide, so that the first and the last letter of a long
// name can be read as well.
juce::Colour colourOfGlass(const Glass& glass, float across, float down)
{
    const auto light = 1 - softStep(0.05f, 1.25f, std::hypot(across * 0.55f, down * 0.9f));
    constexpr float half = 0.55f;
    const auto colour = light < half ? glass.atEdge.interpolatedWith(glass.around, light / half)
                                     : glass.around.interpolatedWith(glass.before, (light - half) / (1 - half));
    const auto shadeOfFrame = 0.2f * (1 - softStep(0, 0.16f, 1 - std::abs(down)));
    const auto shine = glass.shine * softStep(-1, -0.86f, down) *
                       (1 - softStep(-0.3f, -0.1f, down + 0.1f * across * across)) *
                       (1 - softStep(0.8f, 1, std::abs(across)));
    return colour.interpolatedWith(juce::Colours::black, shadeOfFrame).interpolatedWith(juce::Colours::white, shine);
}

float lightAround(float distance)
{
    constexpr float atEdge = 0.31f, softness = 6;
    return atEdge * std::erfc(std::max(0.0f, distance) / softness) *
           (1 - softStep(GlassSign::reach - 3.0f, GlassSign::reach, distance));
}

juce::Colour colourAt(juce::Point<float> fromMiddle, juce::Point<float> halfSize, bool isLit, float scale)
{
    constexpr float corner = 5.5f, widthOfFrame = 1.6f;
    const auto& glass = isLit ? litGlass : darkGlass;
    const auto across = fromMiddle.x / halfSize.x, down = fromMiddle.y / halfSize.y;
    const auto distance = distanceFrom(halfSize, corner, fromMiddle);
    const auto covered = [&](float edge) { return juce::jlimit(0.0f, 1.0f, 0.5f - (distance - edge) * scale); };
    const auto frame = glass.frame.interpolatedWith(glass.topOfFrame, 0.9f * (1 - softStep(-1, -0.55f, down)));
    const auto sign = frame.interpolatedWith(colourOfGlass(glass, across, down), covered(-widthOfFrame));
    const auto ofSign = covered(0), ofLight = isLit ? lightAround(distance) * (1 - ofSign) : 0;
    if (ofSign + ofLight <= 0)
        return {};
    return juce::Colour{0xffff281c}
        .interpolatedWith(sign, ofSign / (ofSign + ofLight))
        .withAlpha(ofSign + ofLight);
}

juce::Image drawnSign(juce::Point<int> size, bool isLit, float scale)
{
    const auto pixels = [scale](int length) {
        return juce::roundToInt(std::ceil(static_cast<float>(length + 2 * GlassSign::reach) * scale));
    };
    juce::Image image{juce::Image::ARGB, pixels(size.x), pixels(size.y), true};
    const juce::Image::BitmapData shown{image, juce::Image::BitmapData::writeOnly};
    const auto halfSize = size.toFloat() / 2.0f;
    const juce::Point perPixel{static_cast<float>(size.x + 2 * GlassSign::reach) / static_cast<float>(shown.width),
                               static_cast<float>(size.y + 2 * GlassSign::reach) / static_cast<float>(shown.height)};
    const auto corner = halfSize + juce::Point<float>{GlassSign::reach, GlassSign::reach};
    for (int y = 0; y < shown.height; ++y)
        for (int x = 0; x < shown.width; ++x) {
            const juce::Point middleOfPixel{(static_cast<float>(x) + 0.5f) * perPixel.x,
                                            (static_cast<float>(y) + 0.5f) * perPixel.y};
            shown.setPixelColour(x, y, colourAt(middleOfPixel - corner, halfSize, isLit, scale));
        }
    return image;
}
} // namespace

juce::Colour GlassSign::ofWords(bool isLit)
{
    return isLit ? juce::Colour{0xff180002} : juce::Colour{0xffb0706a};
}

void GlassSign::paint(juce::Graphics& g, juce::Rectangle<int> sign, bool isLit)
{
    const auto& picture = pictureOf(g, sign, isLit);
    const juce::Graphics::ScopedSaveState withoutClip{g};
    g.reduceClipRegion(sign);
    g.setOpacity(1);
    g.drawImage(picture, sign.expanded(reach).toFloat());
}

void GlassSign::paintLightAround(juce::Graphics& g, juce::Rectangle<int> sign, float strength)
{
    const auto& picture = pictureOf(g, sign, true);
    const juce::Graphics::ScopedSaveState withoutClip{g};
    g.excludeClipRegion(sign);
    g.setOpacity(strength);
    g.drawImage(picture, sign.expanded(reach).toFloat());
}

const juce::Image& GlassSign::pictureOf(const juce::Graphics& g, juce::Rectangle<int> sign, bool isLit)
{
    const juce::Point size{sign.getWidth(), sign.getHeight()};
    const auto scale = g.getInternalContext().getPhysicalPixelScaleFactor();
    auto& kept = isLit ? lit : dark;
    if (kept.size != size || !juce::exactlyEqual(kept.scale, scale))
        kept = {size, scale, drawnSign(size, isLit, scale)};
    return kept.image;
}

} // namespace iconsequence::mixer
