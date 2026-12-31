#include "AstroMatic.h"
#include "SwingForTheEye.h"

#include <PedalData.h>

namespace iconsequence::mixer {

FlangerPicture flangerPicture(const Flanger& flanger, double secondsOfStep, float sweep, float hit)
{
    const int level = juce::roundToInt(16 * hit);
    if (level == 0)
        return {};
    const double hz = flanger.sync ? 1.0 / flanger.steps.of(secondsOfStep) : flanger.speed.value() / 100.0;
    return {.sweep = juce::roundToInt(32 * sweep * swingFor(hz)), .level = level};
}

namespace {
void robotFace(juce::Graphics& g, const Effect& effect, const SoundNow& sound)
{
    const auto [sweep, level] = sound.flanger;
    if (!isSwitchedOn(effect) || level == 0)
        return;

    const juce::Colour cyan{0xff33ffff};
    const float offset = static_cast<float>(sweep) / 8;
    for (const float middle : {84.75f, 135.5f}) {
        g.setColour(cyan.withAlpha(0.16f));
        g.fillRoundedRectangle(middle - 13, 16.5f, 26, 28, 8);
        // Cover just the fixed white reflection inside each eye.
        g.setColour(cyan);
        g.fillRect(middle - 6, 23.0f, 14.0f, 10.0f);
        g.setColour(juce::Colours::white);
        g.fillRoundedRectangle(middle - 5.5f + offset, 23.5f, 11, 9, 4);
    }

    constexpr float bars[] = {3, 6, 8, 5, 10, 5, 7, 4, 2};
    float x = 101.25f;
    for (const float height : bars) {
        const float half = 1 + height * static_cast<float>(level) / 16;
        g.setColour(juce::Colour{0xff32d8ff});
        g.fillRect(x, 30.6f - half, 1.4f, 2 * half);
        g.setColour(juce::Colour{0xffdcffff});
        g.fillRect(x, 30.6f - half * 0.7f, 1.4f, 1.4f * half);
        x += 2;
    }
}

void flangerTrim(juce::Graphics& g, const Effect& effect, const SoundNow& sound)
{
    if (!isSwitchedOn(effect) || sound.flanger.level == 0)
        return;
    const float x = 276 + 5.0f * static_cast<float>(sound.flanger.sweep);
    const auto clear = juce::Colours::white.withAlpha(0.0f);
    juce::ColourGradient glint{clear, x - 80, 131, clear, x + 80, 131, false};
    glint.addColour(0.5, juce::Colours::white);
    g.setGradientFill(glint);
    g.fillRect(92.0f, 129.5f, 368.0f, 3.0f);
}
} // namespace

std::shared_ptr<const PedalDesign> astroMatic()
{
    static std::weak_ptr<const PedalDesign> inUse;
    if (auto design = inUse.lock())
        return design;

    using namespace PedalData;
    const juce::Point switchPoint{26.0f, 26.02f}, lampPoint{7.0f, 8.12f}, keyPoint{6.25f, 6.0f};
    const PedalLetters dark{.colour = juce::Colour{0xff18181c}, .edge = juce::Colours::transparentBlack};
    PedalDesign design{
        .body = PedalPicture{{flangerbody_png, flangerbody_pngSize}},
        .shadow = PedalPicture{{flangershadow_png, flangershadow_pngSize}},
        .cap = PedalPicture{{flangercapupright_png, flangercapupright_pngSize}, juce::Point{18.0f, 17.9f}},
        .switchUp = PedalPicture{{flangerswitchup_png, flangerswitchup_pngSize}, switchPoint},
        .switchPressed = PedalPicture{{flangerswitchpressed_png, flangerswitchpressed_pngSize}, switchPoint},
        .lampOn = PedalPicture{{flangerlampon_png, flangerlampon_pngSize}, lampPoint},
        .lampOff = PedalPicture{{flangerlampoff_png, flangerlampoff_pngSize}, lampPoint},
        .titleLetters = dark,
        .crossLetters = dark,
        .switchLetters = dark,
        .litLetters = dark,
        .hasBoldLitButtons = true,
        .place = {72, 103, 34, 17},
        .kind = {106, 103, 84, 17},
        .remove = {490, 31, 24, 24},
        .onField = {52, 56, 88, 48},
        .onWord = {117, 74, 22, 16},
        .switchTarget = juce::Rectangle<int>{54, 65, 70, 36},
        .footSwitch = {78.0f, 82.77f},
        .lamp = {112.0f, 83.62f},
        .saysWholeName = true,
        .buttons = {
            {.field = {190, 103, 54, 20},
             .face = {192.25f, 106.0f, 49.5f, 13.25f},
             .on = PedalPicture{{flangersyncon_png, flangersyncon_pngSize}, keyPoint},
             .off = PedalPicture{{flangersyncoff_png, flangersyncoff_pngSize}, keyPoint}},
            {.field = {254, 103, 88, 20},
             .face = {256.25f, 106.0f, 83.5f, 13.25f},
             .on = PedalPicture{{flangertzon_png, flangertzon_pngSize}, keyPoint},
             .off = PedalPicture{{flangertzoff_png, flangertzoff_pngSize}, keyPoint}},
        },
        .screen = {70, 15, 80, 31},
        .paintScreen = robotFace,
        .paintName = [name = PedalPicture{{flangername_png, flangername_pngSize}}](juce::Graphics& g) {
            name.draw(g, {351.75f, 101.25f});
        },
        .readout = {92, 129, 368, 4},
        .paintReadout = flangerTrim,
    };
    for (int x = 218; x <= 458; x += 60) {
        const float middle = static_cast<float>(x);
        design.sliders.push_back({.field = {x - 30, 0, 60, 100},
                                  .lowest = {middle, 70.9f},
                                  .highest = {middle, 23.41f},
                                  .name = {x - 28, 79, 56, 13},
                                  .value = {x - 28, 90, 56, 14}});
    }
    design.body.omitColumn(428, 60);
    design.shadow->omitColumn(428, 60);
    const auto kept = std::make_shared<const PedalDesign>(std::move(design));
    inUse = kept;
    return kept;
}

} // namespace iconsequence::mixer
