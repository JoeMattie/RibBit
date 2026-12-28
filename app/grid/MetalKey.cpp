#include "MetalKey.h"
#include "../look/Metal.h"
#include "KeptPictures.h"

#include <cmath>
#include <span>

namespace iconsequence::grid {

namespace {
struct Step {
    float at, value;
};

// Goes evenly from one step to the next, and stays the same before the first and after the last.
float between(std::span<const Step> steps, float at)
{
    if (at <= steps.front().at)
        return steps.front().value;
    for (size_t next = 1; next < steps.size(); ++next)
        if (at < steps[next].at) {
            const auto &from = steps[next - 1], &to = steps[next];
            return from.value + (to.value - from.value) * (at - from.at) / (to.at - from.at);
        }
    return steps.back().value;
}

// How much of the pixel around this place lies in a shape with round corners.
float coveredBy(juce::Rectangle<float> shape, float corner, juce::Point<float> place, float perUnit)
{
    const auto fromCentre = place - shape.getCentre();
    const auto x = std::abs(fromCentre.x) - shape.getWidth() / 2 + corner;
    const auto y = std::abs(fromCentre.y) - shape.getHeight() / 2 + corner;
    const auto outside = std::hypot(std::max(x, 0.0f), std::max(y, 0.0f)) + std::min(std::max(x, y), 0.0f) - corner;
    return juce::jlimit(0.0f, 1.0f, 0.5f - outside * perUnit);
}

// Colour that lets what is below it through, one layer over the other.
struct Layers {
    float red = 0, green = 0, blue = 0, alpha = 0; // The colours are already multiplied by alpha.

    void add(juce::Colour colour, float strength)
    {
        const auto over = [strength](float& below, float own) { below = below * (1 - strength) + own * strength; };
        over(red, colour.getFloatRed());
        over(green, colour.getFloatGreen());
        over(blue, colour.getFloatBlue());
        over(alpha, 1.0f);
    }

    // This much of these, beside what is there already.
    void addShare(const Layers& other, float share)
    {
        red += other.red * share;
        green += other.green * share;
        blue += other.blue * share;
        alpha += other.alpha * share;
    }

    juce::Colour colour() const
    {
        return alpha <= 0 ? juce::Colour{}
                          : juce::Colour::fromFloatRGBA(red / alpha, green / alpha, blue / alpha, alpha);
    }
};

// How strong the lights of the pitches are. Without a chord, the metal is calmer.
constexpr float lightOnFront = 0.20f, lightOnSide = 0.11f, calmLightOnFront = 0.16f;

// Metal mirrors the room: 1 is a white light, 0 the colour of the metal itself, and -1 its deepest reflection.
class Reflection {
public:
    Reflection(const RaisedKey& key, const std::vector<int>& pitches)
        : faceEnd{key.face.getBottom()},
          lights{pitches},
          across{look::acrossMetal(key.body)},
          side{look::downMetal(key.body.withBottom(faceEnd), 7.0f)},
          front{look::downMetal(key.body.withTop(faceEnd), 2.5f)}
    {
    }

    float at(juce::Point<float> place) const
    {
        // Around the face it is light, dark and light again, as on a round bar.
        static constexpr std::array onSide{Step{0.0f, 0.95f},   Step{0.07f, 0.75f}, Step{0.22f, 0.1f},
                                           Step{0.42f, -0.62f}, Step{0.52f, -0.5f}, Step{0.74f, 0.25f},
                                           Step{1.0f, 0.8f}};
        // Below it is a sharp horizon, white above and dark below, and light again at the lower edge.
        static constexpr std::array onFront{Step{0.0f, 0.98f},  Step{0.1f, 0.86f},  Step{0.26f, 0.42f},
                                            Step{0.44f, 0.16f}, Step{0.5f, -0.92f}, Step{0.66f, -0.6f},
                                            Step{0.82f, 0.05f}, Step{0.92f, 0.62f}, Step{1.0f, 0.2f}};
        const auto light = lights.at(across.at(place));
        if (place.y < faceEnd)
            return between(onSide, side.at(place)) + (lights.areCalm() ? 0.0f : lightOnSide) * light;
        return between(onFront, front.at(place)) + (lights.areCalm() ? calmLightOnFront : lightOnFront) * light;
    }

private:
    float faceEnd;
    look::Lights lights;
    look::Slope across, side, front;
};

Layers metalOfKey(const RaisedKey& key, const Reflection& reflection, juce::Point<float> middle, float perUnit)
{
    // The horizon is much thinner than a pixel of a small window, and the lights of high pitches can be too. So a few
    // places in each pixel count, no two of them in one row or one column.
    constexpr int places = 5;
    const juce::Colour deepest{7, 10, 16};
    Layers metal;
    for (int place = 0; place < places; ++place) {
        const auto inPixel = juce::Point{place * 2 % places, place}.toFloat().translated(0.5f, 0.5f) / places;
        const auto from = middle + inPixel.translated(-0.5f, -0.5f) / perUnit;
        const auto light = juce::jlimit(-1.0f, 1.0f, reflection.at(from));
        Layers here;
        here.add(light < 0 ? deepest : juce::Colours::white, light < 0 ? -0.86f * light : light);
        metal.addShare(here, 1.0f / places);
    }

    constexpr float edge = 0.45f, darkAtBottom = 0.45f, lightAtTop = 0.6f, lightEnds = 4.0f;
    const auto within = coveredBy(key.body, keyCorner, middle, perUnit);
    const auto onEdge = within - coveredBy(key.body.reduced(edge), keyCorner - edge, middle, perUnit);
    const auto fromTop = std::max(0.0f, middle.y - key.body.getY());
    metal.add(juce::Colours::black, onEdge * darkAtBottom * std::min(1.0f, fromTop / key.body.getHeight()));
    metal.add(juce::Colours::white, onEdge * lightAtTop * std::max(0.0f, 1 - fromTop / lightEnds));

    // The face has a colour of its own.
    Layers aroundFace;
    aroundFace.addShare(metal, within * (1 - coveredBy(key.face, faceCorner, middle, perUnit)));
    return aroundFace;
}

// A fine dark line around the face.
void addSeam(Layers& layers, const RaisedKey& key, juce::Point<float> middle, float perUnit)
{
    constexpr float width = 0.5f, darkness = 0.55f;
    const auto around = coveredBy(key.face.expanded(width), faceCorner + width, middle, perUnit) -
                        coveredBy(key.face, faceCorner, middle, perUnit);
    layers.add(juce::Colours::black, darkness * around * coveredBy(key.body, keyCorner, middle, perUnit));
}

juce::Image makeMetal(const RaisedKey& key, const std::vector<int>& pitches, juce::Point<float> inPixel, float perUnit)
{
    const auto size = (key.body.withZeroOrigin() * perUnit).getSmallestIntegerContainer().expanded(1);
    juce::Image picture{juce::Image::ARGB, size.getWidth(), size.getHeight(), true};
    const Reflection reflection{key, pitches};
    const juce::Image::BitmapData data{picture, juce::Image::BitmapData::writeOnly};
    for (int y = 0; y < data.height; ++y)
        for (int x = 0; x < data.width; ++x) {
            const auto middle =
                key.body.getPosition() + (juce::Point{x, y}.toFloat().translated(0.5f, 0.5f) - inPixel) / perUnit;
            auto layers = metalOfKey(key, reflection, middle, perUnit);
            addSeam(layers, key, middle, perUnit);
            data.setPixelColour(x, y, layers.colour());
        }
    return picture;
}

// One kind for each height in pixels and each chord.
struct MetalPictures final : KeptPictures<std::pair<int, std::vector<int>>>, private juce::DeletedAtShutdown {
    ~MetalPictures() override { clearSingletonInstance(); }
    JUCE_DECLARE_SINGLETON_INLINE(MetalPictures, false)
};
} // namespace

void drawMetal(juce::Graphics& g, const RaisedKey& key, const std::vector<int>& pitches, const Pixels& pixels)
{
    const auto height = juce::roundToInt(key.body.getHeight() * pixels.perUnit);
    MetalPictures::getInstance()->draw(g, key, pixels, {height, pitches}, [&](juce::Point<float> inPixel) {
        return PartOfKey{makeMetal(key, pitches, inPixel, pixels.perUnit), {}};
    });
}

} // namespace iconsequence::grid
