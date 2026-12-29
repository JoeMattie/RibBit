#include "StereoPumper.h"
#include "PumpView.h"
#include "SpectrumView.h"
#include "StereoControls.h"
#include "../LevelMeters.h"

#include <PedalData.h>

namespace iconsequence::mixer {

namespace {
const juce::Colour stereoCyan{0xff3ee8f6};
const juce::Rectangle<float> areaOfPoints{126.9f, 29.8f, 196.2f, 46.22f};
constexpr int restingFrogs = 11; // With less movement, and before the song has moved at all.
constexpr int stepsOfLevel = 10;

// The two bars show the same.
void drawLevel(juce::Graphics& g, int level)
{
    constexpr float width = 4.5f, height = 3.37f, lowest = 75.27f, between = 4.6f;
    juce::RectangleList<float> lit, unlit;
    for (int step = 0; step < stepsOfLevel; ++step)
        for (const float left : {118.9f, 326.6f})
            (step < level ? lit : unlit)
                .addWithoutMerging({left, lowest - static_cast<float>(step) * between - height, width, height});
    g.setColour(stereoCyan);
    g.fillRectList(lit);
    g.setColour(stereoCyan.withAlpha(0.04f));
    g.fillRectList(unlit);
}

// The light on the glass around the points, a tight one and a wide one. A small picture gets soft when it is drawn much
// larger. That takes the most time, so both go into one.
void drawGlow(juce::Graphics& g, juce::Rectangle<int> screen, const PointScreen& glass,
              const PointScreen::Points& points, int level)
{
    constexpr int unitsPerPixel = 2;
    juce::Image tight{juce::Image::ARGB, screen.getWidth() / unitsPerPixel, screen.getHeight() / unitsPerPixel, true,
                     juce::SoftwareImageType{}};
    {
        juce::Graphics onSmall{tight};
        const auto corner = -screen.getPosition().toFloat();
        constexpr float perUnit = 1.0f / unitsPerPixel;
        onSmall.addTransform(juce::AffineTransform::translation(corner).scaled(perUnit));
        glass.drawPoints(onSmall, points, stereoCyan, {perUnit, corner * perUnit});
        drawLevel(onSmall, level);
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
            .dials = {PedalPicture{{pumperdialout_jpg, pumperdialout_jpgSize},
                                   {pumperdialoutmask_png, pumperdialoutmask_pngSize}},
                      PedalPicture{{pumperdialhalfout_jpg, pumperdialhalfout_jpgSize},
                                   {pumperdialhalfoutmask_png, pumperdialhalfoutmask_pngSize}},
                      PedalPicture{{pumperdialhalfin_jpg, pumperdialhalfin_jpgSize},
                                   {pumperdialhalfinmask_png, pumperdialhalfinmask_pngSize}},
                      std::nullopt,
                      PedalPicture{{pumperdialdeep_jpg, pumperdialdeep_jpgSize},
                                   {pumperdialdeepmask_png, pumperdialdeepmask_pngSize}}},
            .ringOfDial = PedalPicture{{pumperdiallit_png, pumperdiallit_pngSize}},
            .ringOfPad = PedalPicture{{pumperpadlit_png, pumperpadlit_pngSize}},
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
                     PedalPicture{{pumpershiftlit_png, pumpershiftlit_pngSize}}},
            .view = PedalPicture{{pumperviewlit_png, pumperviewlit_pngSize}}};
}
} // namespace

int stereoLevel(float decibels)
{
    return juce::roundToInt(juce::Decibels::decibelsToGain(-decibels) * stepsOfLevel);
}

int halfStepsAt(const LineMotion::Step& now, PlayDirection direction)
{
    // Up to 131 beats per minute without shuffle. A look can come a seventh later than it should.
    constexpr double shortestWithTwo = 2 * 1.14 / meterPicturesPerSecond;
    const double over = now.seconds >= shortestWithTwo ? now.over : lineOfEntry(0, direction);
    return 2 * now.number + (over >= 0.5 ? 1 : 0);
}

std::shared_ptr<const PedalDesign> stereoPumper()
{
    // The mixer keeps it while it is open, and the pictures go with it.
    static std::weak_ptr<const PedalDesign> inUse;
    if (auto design = inUse.lock())
        return design;

    using namespace PedalData;
    const juce::Rectangle dial{27, 5, 81, 80}, sync{366, 85, 50, 14};
    const PedalLetters onGlass{.colour = juce::Colour{0xfff0f4f6}};
    PedalDesign design{
        .body = PedalPicture{{pumperbody_jpg, pumperbody_jpgSize}, {pumperbodymask_png, pumperbodymask_pngSize}},
        .buttonOn = PedalPicture{{pumpersynclit_png, pumpersynclit_pngSize}},
        .buttonOff = PedalPicture{{pumpersyncdark_png, pumpersyncdark_pngSize}},
        .letters = {.colour = onGlass.colour, .edge = juce::Colours::transparentBlack}, // On keys of one colour.
        .crossLetters = PedalLetters{.colour = juce::Colour{0xff181c20}, .edge = juce::Colour{0x60ffffff}},
        .hasBoldButtons = true,
        .remove = {398, 6, 25, 25},
        .onField = dial,
        .hasSwitchInParts = true,
        .buttons = {{sync, sync.withHeight(12).toFloat()}},
    };
    design.makeParts = [art = std::make_shared<const StereoArt>(stereoArt(onGlass))] {
        return std::make_unique<StereoControls>(art);
    };

    design.screen = {105, 16, 236, 63}; // From the name down to the keys.
    const PedalPicture name{{pumpername_png, pumpername_pngSize}};
    const PointScreen frogs{{pumperfrogs_png, pumperfrogs_pngSize}, areaOfPoints};
    design.paintScreen = [name, frogs](juce::Graphics& g, const Effect& effect, const SoundNow& sound) {
        constexpr int left = 109, top = 23, width = 232, height = 56; // With the glow around the points.
        const juce::Point<float> placeOfName{108, 16}; // The light of the dial covers what is left of it.
        constexpr float withoutLight = 0.6f; // It can still be read.
        if (!isSwitchedOn(effect))
            return name.draw(g, placeOfName, withoutLight);
        const auto* pumper = std::get_if<Pumper>(&effect);
        const auto pointsNow = [&]() -> PointScreen::Points {
            if (sound.view == ViewOfPumper::pump && pumper != nullptr)
                return pumpView(*pumper, sound.round);
            if (sound.view == ViewOfPumper::spectrum)
                return spectrumView(sound.bars);
            return frogs.picture(sound.halfSteps.value_or(restingFrogs) % frogs.count());
        };
        const auto points = pointsNow();
        drawGlow(g, {left, top, width, height}, frogs, points, sound.stereoLevel);
        frogs.drawPoints(g, points, stereoCyan, sound.pixels);
        frogs.drawLines(g, sound.pixels);
        drawLevel(g, sound.stereoLevel);
        name.draw(g, placeOfName);
    };
    design.paintName = [](juce::Graphics&) {}; // It shines on the screen.

    const auto kept = std::make_shared<const PedalDesign>(std::move(design));
    inUse = kept;
    return kept;
}

} // namespace iconsequence::mixer
