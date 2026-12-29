#include "StereoPumper.h"
#include "StereoControls.h"
#include "../LevelMeters.h"

#include <PedalData.h>

#include <array>

namespace iconsequence::mixer {

namespace {
const juce::Colour stereoCyan{0xff3ee8f6};
const juce::Rectangle<float> dolphinPoints{126.9f, 29.8f, 196.2f, 46.22f}; // All of them.
constexpr int pointsAcross = 72, pointsDown = 20;
constexpr int restingDolphins = 21; // With less movement, and before the song has moved at all.
constexpr int stepsOfLevel = 10;

// A list of pictures, one under the other. Each pixel is one point of the screen, in one of four greys.
juce::Image readDolphins()
{
    using namespace PedalData;
    const auto image = juce::ImageFileFormat::loadFrom(pumperdolphins_png, pumperdolphins_pngSize);
    jassert(image.getWidth() == pointsAcross && image.getHeight() % pointsDown == 0);
    return juce::SoftwareImageType{}.convert(image.convertedToFormat(juce::Image::ARGB));
}

void addDolphins(std::array<juce::RectangleList<float>, 4>& steps, const juce::Image& dolphins, int number)
{
    const auto width = dolphinPoints.getWidth() / pointsAcross, height = dolphinPoints.getHeight() / pointsDown;
    constexpr float besidePoint = 0.38f, belowPoint = 0.35f;
    const juce::Image::BitmapData pixels{dolphins, juce::Image::BitmapData::readOnly};
    for (int y = 0; y < pointsDown; ++y)
        for (int x = 0; x < pointsAcross; ++x) {
            const auto grey = pixels.getPixelColour(x, number * pointsDown + y).getRed();
            const juce::Rectangle point{dolphinPoints.getX() + static_cast<float>(x) * width,
                                        dolphinPoints.getY() + static_cast<float>(y) * height, width, height};
            steps[grey / 85u].addWithoutMerging(point.reduced(besidePoint / 2, belowPoint / 2));
        }
}

// The two bars show the same.
void addLevel(juce::RectangleList<float>& lit, juce::RectangleList<float>& unlit, int level)
{
    constexpr float width = 4.5f, height = 3.37f, lowest = 75.27f, between = 4.6f;
    for (int step = 0; step < stepsOfLevel; ++step)
        for (const float left : {118.9f, 326.6f})
            (step < level ? lit : unlit)
                .addWithoutMerging({left, lowest - static_cast<float>(step) * between - height, width, height});
}

void drawLights(juce::Graphics& g, const juce::Image& dolphins, int number, int level)
{
    std::array<juce::RectangleList<float>, 4> steps;
    addDolphins(steps, dolphins, number);
    addLevel(steps[3], steps[0], level);
    constexpr std::array strengths{0.04f, 0.32f, 0.63f, 1.0f};
    for (size_t step = 0; step < steps.size(); ++step) {
        g.setColour(stereoCyan.withAlpha(strengths[step]));
        g.fillRectList(steps[step]);
    }
}

// The light on the glass around the points, a tight one and a wide one. A small picture gets soft when it is drawn much
// larger. That takes the most time, so both go into one.
void drawGlow(juce::Graphics& g, juce::Rectangle<int> screen, const juce::Image& dolphins, int number, int level)
{
    constexpr int unitsPerPixel = 2;
    juce::Image tight{juce::Image::ARGB, screen.getWidth() / unitsPerPixel, screen.getHeight() / unitsPerPixel, true,
                     juce::SoftwareImageType{}};
    {
        juce::Graphics onSmall{tight};
        const auto fromCorner = juce::AffineTransform::translation(-screen.getPosition().toFloat());
        onSmall.addTransform(fromCorner.scaled(1.0f / unitsPerPixel));
        drawLights(onSmall, dolphins, number, level);
    }
    juce::Image both{juce::Image::ARGB, tight.getWidth(), tight.getHeight(), true, juce::SoftwareImageType{}};
    {
        juce::Graphics onSmall{both};
        for (const auto& [glow, strength] : {std::pair{tight, 0.2f}, {halfOf(halfOf(tight)), 0.1f}}) {
            onSmall.setOpacity(strength);
            onSmall.drawImage(glow, both.getBounds().toFloat());
        }
    }
    const juce::Graphics::ScopedSaveState asBefore{g};
    g.setOpacity(1);
    g.drawImage(both, screen.toFloat());
}

StereoArt stereoArt(const PedalLetters& letters)
{
    using namespace PedalData;
    return {.letters = letters,
            .dial = PedalPicture{{pumperdiallit_png, pumperdiallit_pngSize}},
            .pad = PedalPicture{{pumperpadlit_png, pumperpadlit_pngSize}},
            .heldSides = {PedalPicture{{pumperpadright_png, pumperpadright_pngSize}},
                          PedalPicture{{pumperpaddown_png, pumperpaddown_pngSize}},
                          PedalPicture{{pumperpadleft_png, pumperpadleft_pngSize}},
                          PedalPicture{{pumperpadup_png, pumperpadup_pngSize}}},
            .keys = {PedalPicture{{pumperdepthlit_png, pumperdepthlit_pngSize}},
                     PedalPicture{{pumperspeedlit_png, pumperspeedlit_pngSize}},
                     PedalPicture{{pumperattacklit_png, pumperattacklit_pngSize}},
                     PedalPicture{{pumperholdlit_png, pumperholdlit_pngSize}},
                     PedalPicture{{pumperreleaselit_png, pumperreleaselit_pngSize}},
                     PedalPicture{{pumpershapelit_png, pumpershapelit_pngSize}},
                     PedalPicture{{pumpershiftlit_png, pumpershiftlit_pngSize}}}};
}
} // namespace

int stereoLevel(float decibels)
{
    return juce::roundToInt(juce::Decibels::decibelsToGain(-decibels) * stepsOfLevel);
}

int halfStepsAt(const LineMotion::Step& now)
{
    // Up to 131 beats per minute without shuffle. A look can come a seventh later than it should.
    constexpr double shortestWithTwo = 2 * 1.14 / meterPicturesPerSecond;
    const bool isSecond = now.seconds >= shortestWithTwo && now.over >= 0.5;
    return 2 * now.number + (isSecond ? 1 : 0);
}

std::shared_ptr<const PedalDesign> stereoPumper()
{
    // The mixer keeps it while it is open, and the pictures go with it.
    static std::weak_ptr<const PedalDesign> inUse;
    if (auto design = inUse.lock())
        return design;

    using namespace PedalData;
    // On is a flat button here. Its light is the lamp, and it does not move.
    const PedalPicture onDark{{pumperondark_png, pumperondark_pngSize}};
    const juce::Rectangle on{34, 85, 50, 14}, sync{366, 85, 50, 14};
    const PedalLetters onGlass{.colour = juce::Colour{0xfff0f4f6}};
    PedalDesign design{
        .body = PedalPicture{{pumperbody_jpg, pumperbody_jpgSize}, {pumperbodymask_png, pumperbodymask_pngSize}},
        .switchUp = onDark,
        .switchPressed = onDark,
        .lampOn = PedalPicture{{pumperonlit_png, pumperonlit_pngSize}},
        .lampOff = onDark,
        .buttonOn = PedalPicture{{pumpersynclit_png, pumpersynclit_pngSize}},
        .buttonOff = PedalPicture{{pumpersyncdark_png, pumpersyncdark_pngSize}},
        .letters = {.colour = onGlass.colour, .edge = juce::Colours::transparentBlack}, // On keys of one colour.
        .crossLetters = PedalLetters{.colour = juce::Colour{0xff181c20}, .edge = juce::Colour{0x60ffffff}},
        .hasBoldButtons = true,
        .remove = {398, 6, 25, 25},
        .onField = on,
        .onWord = {52, 84, 26, 14},
        .footSwitch = on.getPosition().toFloat(),
        .lamp = on.getPosition().toFloat(),
        .buttons = {{sync, sync.withHeight(12).toFloat()}},
    };
    design.makeParts = [art = std::make_shared<const StereoArt>(stereoArt(onGlass))] {
        return std::make_unique<StereoControls>(art);
    };

    design.screen = {105, 16, 236, 63}; // From the name down to the keys.
    const PedalPicture name{{pumpername_png, pumpername_pngSize}};
    design.paintScreen = [name, dolphins = readDolphins()](juce::Graphics& g, const Effect& effect,
                                                           const SoundNow& sound) {
        constexpr int left = 109, top = 23, width = 232, height = 56; // With the glow around the points.
        const juce::Point<float> placeOfName{108, 16}; // The light of the dial covers what is left of it.
        constexpr float withoutLight = 0.6f; // It can still be read.
        if (!isSwitchedOn(effect))
            return name.draw(g, placeOfName, withoutLight);
        const int number = sound.halfSteps.value_or(restingDolphins) % (dolphins.getHeight() / pointsDown);
        drawGlow(g, {left, top, width, height}, dolphins, number, sound.stereoLevel);
        drawLights(g, dolphins, number, sound.stereoLevel);
        name.draw(g, placeOfName);
    };
    design.paintName = [](juce::Graphics&) {}; // It shines on the screen.

    const auto kept = std::make_shared<const PedalDesign>(std::move(design));
    inUse = kept;
    return kept;
}

} // namespace iconsequence::mixer
