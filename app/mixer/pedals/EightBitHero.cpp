#include "EightBitHero.h"

#include <PedalData.h>

#include <algorithm>
#include <cmath>

namespace iconsequence::mixer {

namespace {
const juce::Rectangle consoleGlass{24, 12, 100, 46};

juce::Image crushed(const juce::Image& scene, const CrushedScreen& how, SoundNow::HeroFrame frame)
{
    const auto shade = [steps = how.shades - 1](juce::uint8 light) {
        if (steps == 255)
            return light;
        constexpr float brightest = 255;
        const auto step = std::round(static_cast<float>(light * steps) / brightest);
        return static_cast<juce::uint8>(juce::roundToInt(step * brightest / static_cast<float>(steps)));
    };
    const auto middleOfSquare = [square = how.square](int place, int count) {
        return std::min(place / square * square + square / 2, count - 1);
    };
    juce::Image result{juce::Image::ARGB, scene.getWidth(), scene.getHeight(), false, juce::SoftwareImageType{}};
    const juce::Image::BitmapData from{scene, juce::Image::BitmapData::readOnly};
    // The large frog and the hills share one picture. Only sky lies behind the frog.
    const juce::Rectangle frog{36, 6, 32, 32};
    const auto sky = from.getPixelColour(0, 0);
    const auto pixel = [&](int x, int y) {
        if (frog.contains(x, y + frame.lift)) {
            const auto colour = from.getPixelColour(x, y + frame.lift);
            if (colour != sky)
                return colour;
        }
        const int behind = (x + frame.scroll) % from.width;
        return frog.contains(behind, y) ? sky : from.getPixelColour(behind, y);
    };
    juce::Image::BitmapData to{result, juce::Image::BitmapData::writeOnly};
    for (int y = 0; y < to.height; ++y)
        for (int x = 0; x < to.width; ++x) {
            const auto colour = pixel(middleOfSquare(x, to.width), middleOfSquare(y, to.height));
            to.setPixelColour(x, y,
                              juce::Colour{shade(colour.getRed()), shade(colour.getGreen()), shade(colour.getBlue())});
        }
    return result;
}

// One pixel of the picture for each unit, with hard edges.
void drawOnGlass(juce::Graphics& g, const juce::Image& picture)
{
    constexpr float corner = 3;
    juce::Path edge;
    edge.addRoundedRectangle(consoleGlass, corner);
    const juce::Graphics::ScopedSaveState asBefore{g};
    g.reduceClipRegion(edge);
    g.setImageResamplingQuality(juce::Graphics::lowResamplingQuality);
    g.setOpacity(1);
    g.drawImageAt(picture, consoleGlass.getX(), consoleGlass.getY());
}
} // namespace

std::optional<CrushedScreen> crushedScreenOf(const Effect& effect)
{
    const auto* crusher = std::get_if<Crusher>(&effect);
    if (crusher == nullptr || !crusher->isOn)
        return {};
    CrushedScreen screen;
    for (const int hertz : {16000, 6000, 2000})
        if (nearestCrusherHertz(crusher->rate.value()) < hertz)
            screen.square *= 2;
    constexpr int bitsForAllColours = 8;
    if (const int bits = crusher->bits.value(); bits < bitsForAllColours)
        screen.shades = bits + 1;
    return screen;
}

std::shared_ptr<const PedalDesign> eightBitHero()
{
    // The mixer keeps it while it is open, and the pictures go with it.
    static std::weak_ptr<const PedalDesign> inUse;
    if (auto design = inUse.lock())
        return design;

    using namespace PedalData;
    const juce::Point middleOfSwitch{26.0f, 26.0f}, middleOfLamp{7.0f, 8.0f};
    const PedalLetters onGray{.colour = juce::Colour{0xff141416}, .edge = juce::Colours::transparentBlack};
    PedalDesign design{
        .body = PedalPicture{{crusherbody_jpg, crusherbody_jpgSize}, {crusherbodymask_png, crusherbodymask_pngSize}},
        .cap = PedalPicture{{crushercapupright_png, crushercapupright_pngSize}, juce::Point{18.0f, 18.0f}},
        .switchUp = PedalPicture{{crusherswitchup_png, crusherswitchup_pngSize}, middleOfSwitch},
        .switchPressed = PedalPicture{{crusherswitchpressed_png, crusherswitchpressed_pngSize}, middleOfSwitch},
        .lampOn = PedalPicture{{crusherlampon_png, crusherlampon_pngSize}, middleOfLamp},
        .lampOff = PedalPicture{{crusherlampoff_png, crusherlampoff_pngSize}, middleOfLamp},
        .titleLetters = onGray,
        .crossLetters = PedalLetters{},
        .nameLetters = onGray,
        .place = {16, 109, 34, 15},
        .kind = {50, 109, 74, 15},
        .remove = {434, 30, 24, 24},
        .onField = {28, 66, 84, 38},
        .onWord = {90, 76, 22, 17},
        .footSwitch = {47, 84.5f},
        .lamp = {79, 84.5f},
    };
    for (int slot = 0; slot < 5; ++slot) {
        constexpr int first = 128, width = 60;
        const juce::Rectangle field{first + width * slot, 0, width, 107};
        const auto middle = static_cast<float>(field.getCentreX());
        design.sliders.push_back({.field = field,
                                  .lowest = {middle, 65.43f},
                                  .highest = {middle, 17.94f},
                                  .name = field.reduced(2, 0).withY(75).withHeight(14),
                                  .value = field.reduced(2, 0).withY(90).withHeight(15)});
    }

    design.screen = consoleGlass;
    const auto scene = juce::ImageFileFormat::loadFrom(crusherscene_png, static_cast<size_t>(crusherscene_pngSize));
    jassert(scene.getBounds() == consoleGlass.withZeroOrigin());
    const PedalPicture shine{{crusherscreenshine_png, crusherscreenshine_pngSize}};
    design.paintScreen = [scene, shine](juce::Graphics& g, const Effect& effect, const SoundNow& sound) {
        if (const auto how = crushedScreenOf(effect))
            drawOnGlass(g, crushed(scene, *how, sound.hero));
        shine.draw(g, consoleGlass.getPosition().toFloat());
    };
    design.paintName = [name = PedalPicture{{crushername_png, crushername_pngSize}}](juce::Graphics& g) {
        name.draw(g, {269.75f, 108.5f});
    };

    design.body.omitColumn(368, 60);
    const auto kept = std::make_shared<const PedalDesign>(std::move(design));
    inUse = kept;
    return kept;
}

} // namespace iconsequence::mixer
