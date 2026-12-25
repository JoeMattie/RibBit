#include "RaisedKey.h"

#include <cmath>
#include <map>

namespace iconsequence::grid {

namespace {
constexpr float sideBorder = 2.0f, topBorder = 1.5f, faceCorner = 3.25f;

// Lit from above, so the top edge is light and the bottom one dark. It is only white and black that let the colour
// below through, so it fits every instrument.
juce::ColourGradient shading(const RaisedKey& key)
{
    const auto white = juce::Colours::white, black = juce::Colours::black;
    const auto top = key.body.getY(), bottom = key.body.getBottom(), faceEnd = key.face.getBottom();
    const auto shareAt = [&](float y) { return static_cast<double>((y - top) / (bottom - top)); };
    auto shade = juce::ColourGradient::vertical(white.withAlpha(0.25f), top, black.withAlpha(0.52f), bottom);
    shade.addColour(0.1, white.withAlpha(0.0f));
    shade.addColour(shareAt(faceEnd), black.withAlpha(0.0f));
    shade.addColour(shareAt(faceEnd + 0.45f * (bottom - faceEnd)), black.withAlpha(0.12f));
    return shade;
}

// White around the two lower corners of the face, and gone a little way from them. It also lies under the face, so that
// no line of the body can show between them. A low key has no room for it.
void drawShines(juce::Graphics& g, const RaisedKey& key)
{
    constexpr float thickness = 1.2f, reach = 4.0f, fromSide = 0.75f, fromBottom = 0.6f;
    const auto lip = key.body.getBottom() - key.face.getBottom();
    const auto strength = juce::jlimit(0.0f, 1.0f, (lip - 1.0f) / 3.0f);
    const auto white = [strength](float alpha) { return juce::Colours::white.withAlpha(alpha * strength); };
    const auto y = key.face.getBottom() - fromBottom;
    for (const auto x : {key.face.getX() + fromSide, key.face.getRight() - fromSide}) {
        juce::ColourGradient shine{white(1.0f), x, y, white(0.0f), x + reach, y, true};
        shine.addColour(0.35, white(0.95f));
        g.setGradientFill(shine);
        g.fillRoundedRectangle(key.face.expanded(thickness), faceCorner + thickness);
    }
}

// A picture is only quick to draw when its pixels fall exactly on those of the screen. So a key does not lie anywhere
// inside a pixel, but only at a few places. The larger the keys are, the less a part of a pixel matters.
int placesInPixel(float pixelsPerUnit)
{
    return pixelsPerUnit < 2.0f ? 4 : pixelsPerUnit < 4.0f ? 2 : 1;
}

// Where a key lies on the pixels: the one that holds its corner, and the place in it.
struct OnPixels {
    OnPixels(juce::Point<float> corner, const Pixels& pixels) : places{placesInPixel(pixels.perUnit)}
    {
        const auto exact = (pixels.origin + corner * pixels.perUnit) * static_cast<float>(places);
        const juce::Point nearest{std::round(exact.x), std::round(exact.y)};
        const auto count = static_cast<float>(places);
        pixel = {std::floor(nearest.x / count), std::floor(nearest.y / count)};
        place = (nearest - pixel * count).roundToInt();
    }

    juce::Point<float> inPixel() const { return place.toFloat() / static_cast<float>(places); }
    int number() const { return place.y * places + place.x; }

    int places;
    juce::Point<float> pixel;
    juce::Point<int> place;
};

// The shading takes too long to draw it anew for every key, so it is kept as pictures: a strip for each height, with
// one shade for each place inside a pixel. They are only for the size that was drawn last.
class Shades final : private juce::DeletedAtShutdown {
public:
    ~Shades() override { clearSingletonInstance(); }
    JUCE_DECLARE_SINGLETON_INLINE(Shades, false)

    void draw(juce::Graphics& g, const RaisedKey& key, const Pixels& pixels)
    {
        // All keys in tiles of one size have a face of one size.
        if (const auto face = key.face.withZeroOrigin();
            face != keptFace || !juce::exactlyEqual(pixels.perUnit, perUnit)) {
            strips.clear();
            keptFace = face;
            perUnit = pixels.perUnit;
        }
        const OnPixels lies{key.body.getPosition(), pixels};
        const auto height = juce::roundToInt(key.body.getHeight() * perUnit);
        auto known = strips.find(height);
        if (known == strips.end())
            known = strips.emplace(height, make(key, lies.places)).first;
        const auto& strip = known->second;
        const auto width = strip.getWidth() / (lies.places * lies.places);
        g.setOpacity(1.0f);
        g.drawImageTransformed(
            strip.getClippedImage({lies.number() * width, 0, width, strip.getHeight()}),
            juce::AffineTransform::translation(lies.pixel - pixels.origin).scaled(1.0f / perUnit));
    }

private:
    juce::Image make(const RaisedKey& key, int places) const
    {
        const auto size = (key.body.withZeroOrigin() * perUnit).getSmallestIntegerContainer().expanded(1);
        const auto width = size.getWidth();
        juce::Image strip{juce::Image::ARGB, places * places * width, size.getHeight(), true};
        juce::Graphics g{strip};
        for (int number = 0; number < places * places; ++number) {
            const juce::Graphics::ScopedSaveState state{g};
            const auto place = juce::Point{number % places, number / places}.toFloat() / static_cast<float>(places);
            g.addTransform(juce::AffineTransform::translation(-key.body.getPosition())
                               .scaled(perUnit)
                               .translated(place.translated(static_cast<float>(number * width), 0)));
            g.setGradientFill(shading(key));
            g.fillRoundedRectangle(key.body, keyCorner);
            drawShines(g, key);
        }
        return strip;
    }

    std::map<int, juce::Image> strips; // By their height in pixels.
    juce::Rectangle<float> keptFace;
    float perUnit = 0;
};
} // namespace

Pixels Pixels::under(const juce::Component& component, const juce::Graphics& g)
{
    const auto bounds = component.getLocalBounds().toFloat();
    const auto inWindow = component.getTopLevelComponent()->getLocalArea(&component, bounds);
    const auto perUnit = g.getInternalContext().getPhysicalPixelScaleFactor();
    return {perUnit, inWindow.getPosition() * (perUnit * bounds.getWidth() / inWindow.getWidth())};
}

// The height is a whole number of pixels, so that there are only a few different shades to keep.
RaisedKey::RaisedKey(juce::Rectangle<float> tile, float lip, const Pixels& pixels)
{
    const auto missing = highestLip - lip;
    const auto height = std::round((tile.getHeight() - missing) * pixels.perUnit) / pixels.perUnit;
    const OnPixels lies{{tile.getX(), tile.getBottom() - height}, pixels};
    body = tile.withHeight(height).withPosition((lies.pixel + lies.inPixel() - pixels.origin) / pixels.perUnit);
    face = body.reduced(sideBorder, 0).withTrimmedTop(topBorder);
    face.setHeight(tile.getHeight() - topBorder - highestLip);
}

void drawRaisedKey(juce::Graphics& g, const RaisedKey& key, juce::Colour body, juce::Colour face, const Pixels& pixels)
{
    // When a shape reaches over the edge of a pixel by a rounding error, a Mac can fill that whole pixel.
    const auto lessThanSeen = 0.01f / pixels.perUnit;
    g.setColour(body);
    g.fillRoundedRectangle(key.body.reduced(lessThanSeen), keyCorner);
    Shades::getInstance()->draw(g, key, pixels);
    g.setColour(face);
    g.fillRoundedRectangle(key.face.reduced(lessThanSeen), faceCorner);
}

} // namespace iconsequence::grid
