#include "MetalKey.h"
#include "../look/Metal.h"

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

// Metal mirrors the room: 1 is a white light, 0 the colour of the metal itself, and -1 its deepest reflection.
class Reflection {
public:
    explicit Reflection(const RaisedKey& key)
        : faceEnd{key.face.getBottom()},
          lights{look::acrossMetal(key.body)},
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
        constexpr float lightOnFront = 0.16f;
        if (place.y < faceEnd)
            return between(onSide, side.at(place));
        return between(onFront, front.at(place)) + lightOnFront * look::lightAt(lights.at(place));
    }

private:
    float faceEnd;
    look::Slope lights, side, front;
};

Layers metalOfKey(const RaisedKey& key, const Reflection& reflection, juce::Point<float> middle, float perUnit)
{
    // The horizon is much thinner than a pixel of a small window, so a few places in each pixel count.
    constexpr int places = 5;
    const juce::Colour deepest{7, 10, 16};
    Layers metal;
    for (int place = 0; place < places; ++place) {
        const auto down = (static_cast<float>(place) + 0.5f) / places - 0.5f;
        const auto light = juce::jlimit(-1.0f, 1.0f, reflection.at(middle.translated(0, down / perUnit)));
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

juce::Image makePicture(const RaisedKey& key, Metal metal, juce::Point<float> inPixel, float perUnit)
{
    const auto size = (key.body.withZeroOrigin() * perUnit).getSmallestIntegerContainer().expanded(1);
    juce::Image picture{juce::Image::ARGB, size.getWidth(), size.getHeight(), true};
    {
        const Reflection reflection{key};
        const juce::Image::BitmapData data{picture, juce::Image::BitmapData::writeOnly};
        for (int y = 0; y < data.height; ++y)
            for (int x = 0; x < data.width; ++x) {
                const auto middle =
                    key.body.getPosition() + (juce::Point{x, y}.toFloat().translated(0.5f, 0.5f) - inPixel) / perUnit;
                auto layers = metal.key ? metalOfKey(key, reflection, middle, perUnit) : Layers{};
                addSeam(layers, key, middle, perUnit);
                data.setPixelColour(x, y, layers.colour());
            }
    }
    if (metal.face) {
        juce::Graphics g{picture};
        g.addTransform(juce::AffineTransform::translation(-key.body.getPosition()).scaled(perUnit).translated(inPixel));
        look::drawPolish(g, key.face, faceCorner);
    }
    return picture;
}
} // namespace

const juce::Image& MetalPictures::pictureOf(const RaisedKey& key, Metal metal, const OnPixels& lies)
{
    const auto height = juce::roundToInt(key.body.getHeight() * perUnit);
    const Kind kind{height, lies.number(), metal.key, metal.face};
    if (const auto known = recent.find(kind); known != recent.end())
        return known->second;
    auto usedBefore = older.extract(kind);
    if (recent.size() == enoughForGrid) {
        older = std::move(recent);
        recent.clear();
    }
    return usedBefore ? recent.insert(std::move(usedBefore)).position->second
                      : recent.emplace(kind, makePicture(key, metal, lies.inPixel(), perUnit)).first->second;
}

void MetalPictures::draw(juce::Graphics& g, const RaisedKey& key, Metal metal, const Pixels& pixels)
{
    if (const auto faceNow = key.face.withZeroOrigin();
        faceNow != face || !juce::exactlyEqual(pixels.perUnit, perUnit)) {
        recent.clear();
        older.clear();
        face = faceNow;
        perUnit = pixels.perUnit;
    }
    const OnPixels lies{key.body.getPosition(), pixels};
    g.setOpacity(1.0f);
    g.drawImageTransformed(pictureOf(key, metal, lies),
                           juce::AffineTransform::translation(lies.pixel - pixels.origin).scaled(1.0f / perUnit));
}

} // namespace iconsequence::grid
