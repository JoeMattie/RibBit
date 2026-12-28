#include "GlassChip.h"
#include "GlassNumbers.h"
#include "GlassPicture.h"

#include <GlassData.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <memory>
#include <mutex>
#include <numbers>
#include <optional>
#include <tuple>

namespace iconsequence::patterns {

namespace {
// Makes a picture of the glass as small as a chip. It stays sharp, because fine lines would become fog. This is the
// usual way with three waves of a sinc (Lanczos).
class Shrinker {
public:
    explicit Shrinker(juce::Point<float> size)
        : across{pixelsIn(GlassPicture::width, size.x)}, down{pixelsIn(GlassPicture::height, size.y)}
    {
    }

    size_t width() const { return across.size(); }
    size_t height() const { return down.size(); }

    // The average of the picture in each pixel
    GlassPicture::Field averaged(const GlassPicture::Field& picture) const
    {
        GlassPicture::Field lines(height() * GlassPicture::width), pixels;
        for (size_t y = 0; y < height(); ++y)
            for (size_t i = 0; i < down[y].weights.size(); ++i) {
                const auto weight = down[y].weights[i];
                const auto* from = picture.data() + (down[y].first + i) * GlassPicture::width;
                auto* to = lines.data() + y * GlassPicture::width;
                for (size_t x = 0; x < GlassPicture::width; ++x)
                    to[x] += weight * from[x];
            }
        pixels.reserve(width() * height());
        for (size_t y = 0; y < height(); ++y)
            for (const auto& pixel : across) {
                const auto* from = lines.data() + y * GlassPicture::width + pixel.first;
                float sum = 0;
                for (size_t i = 0; i < pixel.weights.size(); ++i)
                    sum += pixel.weights[i] * from[i];
                pixels.push_back(sum);
            }
        return pixels;
    }

    // The same for something that ends with the chip, so there is less of it in the last pixels.
    GlassPicture::Field covering(const GlassPicture::Field& picture) const
    {
        auto pixels = averaged(picture);
        for (size_t y = 0; y < height(); ++y)
            for (size_t x = 0; x < width(); ++x)
                pixels[y * width() + x] *= down[y].covered * across[x].covered;
        return pixels;
    }

private:
    struct Pixel {
        size_t first = 0; // Of the points that count for it
        std::vector<float> weights;
        float covered = 1; // How much of it the chip covers
    };

    static float weightAt(float distance)
    {
        constexpr float reach = 3;
        const auto sinc = [](float at) {
            const auto angle = std::numbers::pi_v<float> * at;
            return std::abs(angle) < 0.0001f ? 1 : std::sin(angle) / angle;
        };
        return std::abs(distance) < reach ? sinc(distance) * sinc(distance / reach) : 0;
    }

    static std::vector<Pixel> pixelsIn(size_t points, float length)
    {
        const auto perPixel = static_cast<float>(points) / length;
        const auto stretch = std::max(1.0f, perPixel), reach = 3 * stretch;
        std::vector<Pixel> pixels(static_cast<size_t>(std::ceil(length)));
        for (size_t number = 0; number < pixels.size(); ++number) {
            const auto middle = (static_cast<float>(number) + 0.5f) * perPixel - 0.5f;
            auto& [first, weights, covered] = pixels[number];
            first = static_cast<size_t>(std::max(0.0f, std::ceil(middle - reach)));
            float sum = 0;
            for (auto point = first; point < points && static_cast<float>(point) < middle + reach; ++point)
                sum += weights.emplace_back(weightAt((static_cast<float>(point) - middle) / stretch));
            for (auto& weight : weights)
                weight /= sum;
            covered = std::min(1.0f, length - static_cast<float>(number));
        }
        return pixels;
    }

    std::vector<Pixel> across, down;
};

using Channels = std::array<float, 3>; // Red, green and blue from 0 to 255

Channels channelsOf(juce::Colour colour)
{
    return {colour.getFloatRed() * 255, colour.getFloatGreen() * 255, colour.getFloatBlue() * 255};
}

struct GlassPictures {
    GlassPicture hill, light, form, bend;

    // Never destroyed, because a thread for which nobody waits can still draw a song while the app ends.
    static const GlassPictures& all()
    {
        static const auto& pictures =
            *new GlassPictures{.hill = GlassPicture::read(GlassData::hill_png, GlassData::hill_pngSize),
                               .light = GlassPicture::read(GlassData::light_png, GlassData::light_pngSize),
                               .form = GlassPicture::read(GlassData::form_png, GlassData::form_pngSize),
                               .bend = GlassPicture::read(GlassData::bend_png, GlassData::bend_pngSize)};
        return pictures;
    }
};

// The glass without the colours below it, for each pixel of a chip.
struct GlassLayers {
    GlassPicture::Field below, glow;  // How much of the colour below shows, as it is and glowing
    GlassPicture::Field light, shine; // How much light lies over that
    GlassPicture::Field inside;       // How much of the pixel the glass covers
    GlassPicture::Field right, down;  // From how much farther the colour below comes, in units

    size_t numbers() const { return 7 * inside.size(); }
};

GlassLayers layersOf(juce::Point<float> size, const PatternGlass& look)
{
    const auto amount = look.amount();
    const bool isSmall = size.x < glass::widestSmall;
    const auto& parts = look.isAlone ? glass::alone : glass::overNotes;
    const auto ink = parts.ink.with(amount), hill = parts.hill.with(amount), reflection = parts.reflection.with(amount),
               edge = parts.edge.with(amount), pane = parts.pane.with(amount);
    const auto lines =
        size.x < glass::narrowestWithLines ? 0 : parts.lines.with(amount) * (isSmall ? glass::timesLinesOnSmall : 1);
    const auto lower = parts.lower.with(amount) * (isSmall && look.isAlone ? glass::timesLowerAloneOnSmall : 1);
    const auto shine = (isSmall ? glass::shineOnSmall : glass::shine).with(amount);
    const auto brightness = look.isAlone ? 1 : glass::brightness.with(amount);
    const auto glowInHill = look.isAlone ? 0 : glass::glowInHill.with(amount),
               glowInLower = look.isAlone ? 0 : glass::glowInLower.with(amount);

    const auto& from = GlassPictures::all();
    GlassPicture::Field below(GlassPicture::points), glow = below, light = below, shines = below, right = below,
                                                     down = below;
    for (size_t point = 0; point < GlassPicture::points; ++point) {
        const auto inHill = from.hill.green[point], inLower = from.hill.blue[point], inside = from.form.blue[point];
        const auto glows = std::min(1.0f, inHill * glowInHill + inLower * glowInLower);
        const auto lights =
            std::min(glass::mostLight, inHill * hill + inLower * lower + from.light.red[point] * reflection +
                                           from.light.green[point] * lines + from.light.blue[point] * edge +
                                           from.form.red[point] * pane);
        const auto underShine = (1 - from.form.green[point] * shine) * inside;
        below[point] = (1 - from.hill.red[point] * ink) * brightness * (1 - glows) * (1 - lights) * underShine;
        glow[point] = glows * (1 - lights) * underShine;
        light[point] = lights * underShine;
        shines[point] = from.form.green[point] * shine * inside;
        right[point] = (from.bend.red[point] / glass::straightAhead - 1) * glass::farthestBend;
        down[point] = (from.bend.green[point] / glass::straightAhead - 1) * glass::farthestBend;
    }
    const Shrinker shrunk{size};
    return {.below = shrunk.covering(below),
            .glow = shrunk.covering(glow),
            .light = shrunk.covering(light),
            .shine = shrunk.covering(shines),
            .inside = shrunk.covering(from.form.blue),
            .right = shrunk.averaged(right),
            .down = shrunk.averaged(down)};
}

// These take much longer than the chip of one pattern, and there are only two of each size for each number of
// automation notes. So all chips of the app share them, on every thread.
class KeptLayers {
public:
    std::shared_ptr<const GlassLayers> with(juce::Point<float> size, const PatternGlass& look)
    {
        const std::tuple kind{size.x, size.y, look.automationNotes, look.isAlone};
        {
            const std::scoped_lock lock{mutex};
            if (const auto known = kept.find(kind); known != kept.end())
                return known->second;
        }
        const auto made = std::make_shared<const GlassLayers>(layersOf(size, look)); // Others need not wait for this.
        constexpr size_t mostNumbers = 2'000'000; // 8 MB. All amounts for a sharp page take a third of it.
        const std::scoped_lock lock{mutex};
        if (numbers + made->numbers() > mostNumbers) {
            kept.clear();
            numbers = 0;
        }
        if (kept.emplace(kind, made).second)
            numbers += made->numbers();
        return made;
    }

private:
    std::mutex mutex;
    std::map<std::tuple<float, float, int, bool>, std::shared_ptr<const GlassLayers>> kept;
    size_t numbers = 0;
};

// What lies below the glass, also between the pixels.
class ColoursBelow {
public:
    explicit ColoursBelow(const juce::Image& image) : width{image.getWidth()}, height{image.getHeight()}
    {
        const juce::Image::BitmapData from{image, juce::Image::BitmapData::readOnly};
        pixels.reserve(static_cast<size_t>(width * height));
        for (int y = 0; y < height; ++y)
            for (int x = 0; x < width; ++x)
                pixels.push_back(channelsOf(from.getPixelColour(x, y)));
    }

    Channels at(float x, float y) const
    {
        x = juce::jlimit(0.0f, static_cast<float>(width - 1), x);
        y = juce::jlimit(0.0f, static_cast<float>(height - 1), y);
        const auto left = static_cast<int>(x), top = static_cast<int>(y);
        const auto right = std::min(left + 1, width - 1), bottom = std::min(top + 1, height - 1);
        const auto toRight = x - static_cast<float>(left), toBottom = y - static_cast<float>(top);
        Channels colour{};
        for (size_t channel = 0; channel < colour.size(); ++channel) {
            const auto between = [&](int row) {
                return pixel(left, row)[channel] * (1 - toRight) + pixel(right, row)[channel] * toRight;
            };
            colour[channel] = between(top) * (1 - toBottom) + between(bottom) * toBottom;
        }
        return colour;
    }

private:
    const Channels& pixel(int x, int y) const { return pixels[static_cast<size_t>(y * width + x)]; }

    int width, height;
    std::vector<Channels> pixels;
};

// The empty place, as it looks through the glass
Channels lighter(juce::Colour behind, float amount)
{
    auto colour = channelsOf(behind);
    for (size_t channel = 0; channel < colour.size(); ++channel)
        colour[channel] = colour[channel] * glass::timesBehind.with(amount) +
                          glass::lightBehind[channel] * glass::moreBehind.with(amount);
    return colour;
}

// How much of the number lies over each pixel, and a little around it.
GlassPicture::Field softened(const juce::Image& number, float softness)
{
    const juce::Image::BitmapData pixels{number, juce::Image::BitmapData::readOnly};
    const auto width = static_cast<size_t>(pixels.width), height = static_cast<size_t>(pixels.height);
    GlassPicture::Field sharp, across(width * height), soft(width * height);
    for (int y = 0; y < pixels.height; ++y)
        for (int x = 0; x < pixels.width; ++x)
            sharp.push_back(pixels.getPixelColour(x, y).getFloatAlpha());

    const auto reach = static_cast<int>(std::ceil(3 * softness));
    std::vector<float> weights;
    float sum = 0;
    for (int away = -reach; away <= reach; ++away) {
        const auto distance = static_cast<float>(away) / softness;
        sum += weights.emplace_back(std::exp(-distance * distance / 2));
    }
    const auto spread = [&](const GlassPicture::Field& from, GlassPicture::Field& to, size_t step) {
        for (size_t at = 0; at < from.size(); ++at)
            for (size_t i = 0; i < weights.size(); ++i) {
                const auto away = (static_cast<std::ptrdiff_t>(i) - reach) * static_cast<std::ptrdiff_t>(step);
                const auto beside = static_cast<std::ptrdiff_t>(at) + away;
                if (beside >= 0 && beside < static_cast<std::ptrdiff_t>(from.size())) // It never comes near an edge.
                    to[at] += weights[i] / sum * from[static_cast<size_t>(beside)];
            }
    };
    spread(sharp, across, 1);
    spread(across, soft, width);
    return soft;
}
} // namespace

juce::Rectangle<int> GlassChip::pixels() const
{
    return {static_cast<int>(std::ceil(size.x)), static_cast<int>(std::ceil(size.y))};
}

juce::Colour behindGlass(juce::Colour emptyPlace, juce::Colour patternWithoutNotes)
{
    return emptyPlace.getPerceivedBrightness() <= glass::brightestBehind
               ? emptyPlace
               : patternWithoutNotes.interpolatedWith(juce::Colours::black, glass::darkerThanPattern);
}

juce::Image pictureOf(const GlassChip& chip, const juce::ImageType& type)
{
    static auto& kept = *new KeptLayers; // Never destroyed either
    const auto layers = kept.with(chip.size, chip.glass);
    const auto share = chip.glass.share(), left = 1 - share;
    const auto leftOfShape = std::pow(left, glass::exponentOfShape);
    const auto pixelsPerUnit = chip.size.x * GlassPicture::perUnit / float{GlassPicture::width};
    const auto shade =
        chip.number.isValid() ? softened(chip.number, glass::softnessOfShade * pixelsPerUnit) : GlassPicture::Field{};
    const auto behind = lighter(chip.behind, chip.glass.amount());
    std::optional<ColoursBelow> below;
    std::optional<juce::Image::BitmapData> plain;
    if (!chip.glass.isAlone) {
        below.emplace(chip.below);
        plain.emplace(chip.plain, juce::Image::BitmapData::readOnly);
    }

    juce::Image picture{juce::Image::ARGB, chip.pixels().getWidth(), chip.pixels().getHeight(), false, type};
    juce::Image::BitmapData pixels{picture, juce::Image::BitmapData::writeOnly};
    size_t at = 0;
    for (int y = 0; y < pixels.height; ++y)
        for (int x = 0; x < pixels.width; ++x, ++at) {
            const auto seen = below ? below->at(static_cast<float>(x) + layers->right[at] * pixelsPerUnit,
                                                static_cast<float>(y) + layers->down[at] * pixelsPerUnit)
                                    : behind;
            const auto brightest = std::max(std::ranges::max(seen), glass::darkestGlowing);
            const auto times =
                layers->below[at] + layers->glow[at] * juce::jlimit(1.0f, glass::mostGlow, 255 / brightest);
            const auto lit = 1 - (shade.empty() ? 0 : glass::shadeOfNumber * shade[at]);
            const auto inside = juce::jlimit(0.0f, 1.0f, layers->inside[at]);

            // The colours of both are already multiplied by how much of the pixel they cover.
            const auto plainHere = plain ? plain->getPixelColour(x, y) : juce::Colour{};
            const auto ofPlain = channelsOf(plainHere);
            const auto plainCovers = plainHere.getFloatAlpha();
            const auto both = plainCovers * left + inside * share;
            const auto alpha = plainCovers * leftOfShape + inside * (1 - leftOfShape);
            Channels mixed{};
            for (size_t channel = 0; both > 0 && channel < mixed.size(); ++channel) {
                const auto ofGlass = seen[channel] * times + glass::light[channel] * layers->light[at] +
                                     glass::lightOfShine[channel] * layers->shine[at];
                mixed[channel] =
                    (juce::jlimit(0.0f, 255 * inside, ofGlass) * lit * share + ofPlain[channel] * plainCovers * left) /
                    both;
            }
            pixels.setPixelColour(x, y,
                                  juce::Colour::fromFloatRGBA(mixed[0] / 255, mixed[1] / 255, mixed[2] / 255, alpha));
        }
    return picture;
}

} // namespace iconsequence::patterns
