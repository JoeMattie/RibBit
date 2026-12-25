#include "RaisedKey.h"
#include "core/model/Pattern.h"

#include <cmath>
#include <unordered_map>

namespace iconsequence::grid {

namespace {
constexpr float borderThickness = 2.5f, lipThickness = 3 * borderThickness, faceCorner = 3.5f;

// Lit from above, so the top edge is light and the bottom one dark.
juce::ColourGradient shadedBody(juce::Colour colour, juce::Rectangle<float> body)
{
    const auto towards = [colour](juce::Colour other, float share) { return colour.interpolatedWith(other, share); };
    auto shading = juce::ColourGradient::vertical(towards(juce::Colours::white, 0.22f), body.getY(),
                                                  towards(juce::Colours::black, 0.5f), body.getBottom());
    shading.addColour(0.12, colour);
    shading.addColour(0.86, colour);
    shading.addColour(0.93, towards(juce::Colours::black, 0.28f));
    return shading;
}

// All of a key except its face.
void drawBody(juce::Graphics& g, juce::Rectangle<float> body, juce::Colour colour)
{
    g.setGradientFill(shadedBody(colour, body));
    g.fillRoundedRectangle(body, keyCorner);
    constexpr float lightLine = 1.0f; // What the face leaves free of it, below and around the lower corners.
    g.setColour(colour.interpolatedWith(juce::Colours::white, 0.5f));
    g.fillRoundedRectangle(faceOf(body).translated(0, lightLine), faceCorner);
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

    const juce::Image& find(juce::Colour colour, juce::Rectangle<float> size, float pixelsPerUnit,
                            juce::Point<float> placeInPixel)
    {
        // Pictures of another size are of no use any more, and would only pile up while somebody resizes the window.
        if (size != keptSize || !juce::exactlyEqual(pixelsPerUnit, keptPixelsPerUnit))
            pictures.clear();
        keptSize = size;
        keptPixelsPerUnit = pixelsPerUnit;

        const auto quarters = (placeInPixel * 4.0f).toInt();
        const auto place = static_cast<juce::uint32>(quarters.y * 4 + quarters.x);
        const auto key = (juce::uint64{colour.getARGB()} << 32) | place;
        if (const auto known = pictures.find(key); known != pictures.end())
            return known->second;
        constexpr size_t mostKept = trackCount * stepCount; // A full pattern never needs more at once.
        if (pictures.size() == mostKept)
            pictures.clear();
        return pictures.emplace(key, draw(colour, size, pixelsPerUnit, placeInPixel)).first->second;
    }

private:
    static juce::Image draw(juce::Colour colour, juce::Rectangle<float> body, float pixelsPerUnit,
                            juce::Point<float> placeInPixel)
    {
        const auto pixels = (body * pixelsPerUnit + placeInPixel).getSmallestIntegerContainer();
        juce::Image picture{juce::Image::ARGB, pixels.getRight(), pixels.getBottom(), true};
        juce::Graphics g{picture};
        g.addTransform(juce::AffineTransform::scale(pixelsPerUnit).translated(placeInPixel));
        drawBody(g, body, colour);
        return picture;
    }

    juce::Rectangle<float> keptSize;
    float keptPixelsPerUnit = 0;
    std::unordered_map<juce::uint64, juce::Image> pictures;
};
} // namespace

Pixels Pixels::under(const juce::Component& component, const juce::Graphics& g)
{
    const auto bounds = component.getLocalBounds().toFloat();
    const auto inWindow = component.getTopLevelComponent()->getLocalArea(&component, bounds);
    const auto perUnit = g.getInternalContext().getPhysicalPixelScaleFactor();
    return {perUnit, inWindow.getPosition() * (perUnit * bounds.getWidth() / inWindow.getWidth())};
}

juce::Rectangle<float> faceOf(juce::Rectangle<float> body)
{
    return body.reduced(borderThickness, 0).withTrimmedTop(borderThickness).withTrimmedBottom(lipThickness);
}

void drawRaisedKey(juce::Graphics& g, juce::Rectangle<float> body, juce::Colour bodyColour, juce::Colour faceColour,
                   const Pixels& pixels)
{
    const auto places = placesInPixel(pixels.perUnit);
    const auto nearest = [places](float position) { return std::round(position * places) / places; };
    const auto exact = pixels.origin + body.getPosition() * pixels.perUnit;
    const juce::Point drawn{nearest(exact.x), nearest(exact.y)};
    const juce::Point pixel{std::floor(drawn.x), std::floor(drawn.y)};

    const auto fromPixels = juce::AffineTransform::translation(pixel - pixels.origin).scaled(1.0f / pixels.perUnit);
    auto& bodies = *PreparedBodies::getInstance();
    g.setOpacity(1.0f);
    g.drawImageTransformed(bodies.find(bodyColour, body.withZeroOrigin(), pixels.perUnit, drawn - pixel), fromPixels);
    g.setColour(faceColour);
    g.fillRoundedRectangle(faceOf(body), faceCorner);
}

} // namespace iconsequence::grid
