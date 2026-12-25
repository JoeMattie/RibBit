#include "RaisedKey.h"
#include "core/model/Column.h"

#include <cmath>
#include <map>

namespace iconsequence::grid {

namespace {
constexpr float sideBorder = 2.0f, topBorder = 1.5f, faceCorner = 3.25f;

// Lit from above, so the top edge is light and the bottom one dark.
juce::ColourGradient shadedBody(juce::Colour colour, const RaisedKey& key)
{
    const auto towards = [colour](juce::Colour other, float share) { return colour.interpolatedWith(other, share); };
    const auto top = key.body.getY(), bottom = key.body.getBottom(), faceEnd = key.face.getBottom();
    const auto shareAt = [&](float y) { return static_cast<double>((y - top) / (bottom - top)); };
    auto shading = juce::ColourGradient::vertical(towards(juce::Colours::white, 0.25f), top,
                                                  towards(juce::Colours::black, 0.52f), bottom);
    shading.addColour(0.1, colour);
    shading.addColour(shareAt(faceEnd), colour);
    shading.addColour(shareAt(faceEnd + 0.45f * (bottom - faceEnd)), towards(juce::Colours::black, 0.12f));
    return shading;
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

// All of a key except its face.
void drawBody(juce::Graphics& g, const RaisedKey& key, juce::Colour colour)
{
    g.setGradientFill(shadedBody(colour, key));
    g.fillRoundedRectangle(key.body, keyCorner);
    drawShines(g, key);
}

// A picture is only quick to draw when its pixels fall exactly on those of the screen. So there is one for each place
// that a body can have inside a pixel. The larger the bodies are, the less a part of a pixel matters.
float placesInPixel(float pixelsPerUnit)
{
    return pixelsPerUnit < 2.0f ? 4.0f : pixelsPerUnit < 4.0f ? 2.0f : 1.0f;
}

// The shading takes too long to draw it anew for every note, so each body is drawn once and kept as a picture.
class PreparedBodies final : private juce::DeletedAtShutdown {
public:
    ~PreparedBodies() override { clearSingletonInstance(); }
    JUCE_DECLARE_SINGLETON_INLINE(PreparedBodies, false)

    const juce::Image& find(juce::Colour colour, const RaisedKey& key, float pixelsPerUnit,
                            juce::Point<float> placeInPixel)
    {
        // Pictures of another size are of no use any more, and would only pile up while somebody resizes the window.
        // All keys in tiles of one size have a face of one size.
        const auto face = key.face.withZeroOrigin();
        if (face != keptFace || !juce::exactlyEqual(pixelsPerUnit, keptPixelsPerUnit))
            pictures.clear();
        keptFace = face;
        keptPixelsPerUnit = pixelsPerUnit;

        const auto quarters = (placeInPixel * 4.0f).toInt();
        const Look look{.colour = colour.getARGB(),
                        .height = juce::roundToInt(key.body.getHeight() * pixelsPerUnit),
                        .place = quarters.y * 4 + quarters.x};
        if (const auto known = pictures.find(look); known != pictures.end())
            return known->second;
        constexpr size_t mostKept = trackCount * stepCount; // A full grid never needs more at once.
        if (pictures.size() == mostKept)
            pictures.clear();
        return pictures.emplace(look, draw(colour, key, pixelsPerUnit, placeInPixel)).first->second;
    }

private:
    struct Look {
        juce::uint32 colour;
        int height, place;

        auto operator<=>(const Look&) const = default;
    };

    static juce::Image draw(juce::Colour colour, const RaisedKey& key, float pixelsPerUnit,
                            juce::Point<float> placeInPixel)
    {
        const auto pixels = (key.body.withZeroOrigin() * pixelsPerUnit + placeInPixel).getSmallestIntegerContainer();
        juce::Image picture{juce::Image::ARGB, pixels.getRight(), pixels.getBottom(), true};
        juce::Graphics g{picture};
        g.addTransform(juce::AffineTransform::translation(-key.body.getPosition())
                           .scaled(pixelsPerUnit)
                           .translated(placeInPixel));
        drawBody(g, key, colour);
        return picture;
    }

    juce::Rectangle<float> keptFace;
    float keptPixelsPerUnit = 0;
    std::map<Look, juce::Image> pictures;
};
} // namespace

Pixels Pixels::under(const juce::Component& component, const juce::Graphics& g)
{
    const auto bounds = component.getLocalBounds().toFloat();
    const auto inWindow = component.getTopLevelComponent()->getLocalArea(&component, bounds);
    const auto perUnit = g.getInternalContext().getPhysicalPixelScaleFactor();
    return {perUnit, inWindow.getPosition() * (perUnit * bounds.getWidth() / inWindow.getWidth())};
}

// The height is a whole number of pixels, so that there are only a few different ones to prepare.
RaisedKey::RaisedKey(juce::Rectangle<float> tile, float lip, const Pixels& pixels)
{
    const auto missing = highestLip - lip;
    const auto height = std::round((tile.getHeight() - missing) * pixels.perUnit) / pixels.perUnit;
    body = tile.withTop(tile.getBottom() - height);
    face = body.reduced(sideBorder, 0).withTrimmedTop(topBorder);
    face.setHeight(tile.getHeight() - topBorder - highestLip);
}

void drawRaisedKey(juce::Graphics& g, const RaisedKey& key, juce::Colour bodyColour, juce::Colour faceColour,
                   const Pixels& pixels)
{
    const auto places = placesInPixel(pixels.perUnit);
    const auto nearest = [places](float position) { return std::round(position * places) / places; };
    const auto exact = pixels.origin + key.body.getPosition() * pixels.perUnit;
    const juce::Point drawn{nearest(exact.x), nearest(exact.y)};
    const juce::Point pixel{std::floor(drawn.x), std::floor(drawn.y)};

    const auto fromPixels = juce::AffineTransform::translation(pixel - pixels.origin).scaled(1.0f / pixels.perUnit);
    auto& bodies = *PreparedBodies::getInstance();
    g.setOpacity(1.0f);
    g.drawImageTransformed(bodies.find(bodyColour, key, pixels.perUnit, drawn - pixel), fromPixels);
    g.setColour(faceColour);
    g.fillRoundedRectangle(key.face, faceCorner);
}

} // namespace iconsequence::grid
