#include "ChipMetal.h"
#include "../look/Metal.h"
#include "Chip.h"

#include <algorithm>
#include <cmath>
#include <span>

namespace iconsequence::songs {

namespace {
struct Step {
    float at, value;
};

// Goes evenly from one step to the next.
float between(std::span<const Step> steps, float at)
{
    const auto next = std::ranges::upper_bound(steps, at, {}, &Step::at);
    if (next == steps.begin() || next == steps.end())
        return next == steps.end() ? steps.back().value : steps.front().value;
    const auto from = *(next - 1);
    return from.value + (next->value - from.value) * (at - from.at) / (next->at - from.at);
}

// Colour that lets what is below it through, one layer over the other. The colours are already multiplied by alpha.
struct Layers {
    std::array<float, 3> colour{};
    float alpha = 0;

    void add(std::array<float, 3> own, float strength)
    {
        for (size_t i = 0; i < colour.size(); ++i)
            colour[i] += strength * (own[i] - colour[i]);
        alpha += strength * (1 - alpha);
    }

    void addShare(const Layers& other, float share)
    {
        for (size_t i = 0; i < colour.size(); ++i)
            colour[i] += share * other.colour[i];
        alpha += share * other.alpha;
    }

    juce::Colour shown() const
    {
        return alpha <= 0 ? juce::Colour{}
                          : juce::Colour::fromFloatRGBA(colour[0] / alpha, colour[1] / alpha, colour[2] / alpha, alpha);
    }
};

// All lengths count on a chip of the usual width.
constexpr float borderEnds = 1.15f, seamEnds = 1.65f;

class MetalChip {
public:
    MetalChip(float height, float lightsInWidth, ChipBorder borderOfChip, float softnessOfEdges)
        : area{0, 0, chipWidth, height},
          down{look::downMetal(area, 7.0f)},
          across{{area.getX(), area.getCentreY()}, look::acrossMetal(area).perUnit},
          lights{lightsInWidth},
          border{borderOfChip},
          softness{softnessOfEdges}
    {
    }

    Layers at(juce::Point<float> place) const
    {
        const auto depth = depthOf(place);
        if (depth < 0)
            return {};
        constexpr std::array white{1.0f, 1.0f, 1.0f}, deepest{0.027f, 0.041f, 0.064f};
        Layers metal;
        const auto light = juce::jlimit(-1.0f, 1.0f, reflectionAt(place));
        metal.add(light < 0 ? deepest : white, light < 0 ? -0.86f * light : light);

        if (border == ChipBorder::none)
            return metal;
        const auto endsAt = [&](float end) { return juce::jlimit(0.0f, 1.0f, (end - depth) / softness + 0.5f); };
        const auto steel = steelAt(place), onBorder = endsAt(borderEnds);
        metal.add({0.97f * steel, 0.99f * steel, std::min(1.0f, 1.027f * steel)}, onBorder);
        metal.add({}, 0.5f * (endsAt(seamEnds) - onBorder)); // A fine dark line inside the border
        return metal;
    }

private:
    // 1 is a white light, 0 the colour of the chip, and -1 the deepest shadow. It is light above, dark below a sharp
    // horizon, and light again at the lower edge.
    float reflectionAt(juce::Point<float> place) const
    {
        static constexpr std::array bands{Step{-0.12f, 0.92f}, Step{0.04f, 0.66f}, Step{0.17f, 0.26f},
                                          Step{0.335f, 0.05f}, Step{0.36f, -0.6f}, Step{0.55f, -0.44f},
                                          Step{0.8f, -0.1f},   Step{0.95f, 0.34f}, Step{1.12f, 0.55f}};
        const auto light = 0.5f + 0.5f * look::lightAt(across.at(place), lights);
        return between(bands, down.at(place)) + 0.62f * std::pow(light, 5.0f) - 0.2f * (1 - light) * (1 - light);
    }

    // How bright the border is there.
    float steelAt(juce::Point<float> place) const
    {
        static constexpr std::array steel{Step{0, 1},         Step{0.16f, 0.72f}, Step{0.34f, 0.3f},
                                          Step{0.52f, 0.85f}, Step{0.7f, 1},      Step{0.92f, 0.38f},
                                          Step{1.12f, 0.8f},  Step{1.3f, 0.28f},  Step{1.5f, 0.55f}};
        return between(steel, 0.9f * place.x / area.getWidth() + 0.6f * place.y / area.getHeight() + 0.05f);
    }

    // How far inside the round edge of the chip.
    float depthOf(juce::Point<float> place) const
    {
        const auto fromCentre = place - area.getCentre();
        const auto x = std::abs(fromCentre.x) - area.getWidth() / 2 + chipCorner;
        const auto y = std::abs(fromCentre.y) - area.getHeight() / 2 + chipCorner;
        return chipCorner - std::hypot(std::max(x, 0.0f), std::max(y, 0.0f)) - std::min(std::max(x, y), 0.0f);
    }

    juce::Rectangle<float> area;
    look::Slope down, across;
    float lights;
    ChipBorder border;
    float softness;
};

// On a chip of few pixels they would flicker if they were closer together than this.
float lightsIn(int width, int chordHeight)
{
    constexpr float fewest = 1.5f, forEachSemitone = 0.26f, pixelsForOne = 4;
    const auto most = std::max(fewest, static_cast<float>(width) / pixelsForOne);
    return std::min(fewest + forEachSemitone * static_cast<float>(chordHeight), most);
}
} // namespace

juce::Image metalOfChip(int width, int height, int chordHeight, ChipBorder border, const juce::ImageType& type)
{
    // The horizon and the border are thinner than a pixel of a small chip, so several places in each pixel count.
    const auto places = juce::jlimit(1, 4, 256 / std::max(width, 1));
    const auto perPlace = chipWidth / static_cast<float>(width * places);
    const MetalChip chip{static_cast<float>(height * places) * perPlace, lightsIn(width, chordHeight), border,
                         perPlace};

    juce::Image picture{juce::Image::ARGB, width, height, false, type};
    juce::Image::BitmapData pixels{picture, juce::Image::BitmapData::writeOnly};
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x) {
            Layers pixel;
            for (int place = 0; place < places * places; ++place) {
                const juce::Point inPixel{place % places, place / places};
                const auto middle = (juce::Point{x, y} * places + inPixel).toFloat() + juce::Point{0.5f, 0.5f};
                pixel.addShare(chip.at(middle * perPlace), 1.0f / static_cast<float>(places * places));
            }
            pixels.setPixelColour(x, y, pixel.shown());
        }
    return picture;
}

void ChipMetals::draw(juce::Graphics& g, juce::Rectangle<float> area, int chordHeight, ChipBorder border,
                      float strength)
{
    const auto perUnit = g.getInternalContext().getPhysicalPixelScaleFactor();
    const auto pixels = [perUnit](float length) { return std::max(1, juce::roundToInt(length * perUnit)); };
    const std::tuple kind{pixels(area.getWidth()), pixels(area.getHeight()), chordHeight, border};
    auto known = pictures.find(kind);
    if (known == pictures.end()) {
        constexpr size_t mostKept = 64; // All that one size of a page or a song picture needs.
        if (pictures.size() >= mostKept)
            pictures.clear();
        const auto [width, height, chord, edge] = kind;
        known = pictures.emplace(kind, metalOfChip(width, height, chord, edge, *type)).first;
    }
    g.setOpacity(strength);
    g.drawImage(known->second, area);
}

} // namespace iconsequence::songs
