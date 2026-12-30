#include "RacerMaximizer.h"
#include "PedalGauge.h"

#include <PedalData.h>

#include <cmath>

namespace iconsequence::mixer {

namespace {
const juce::Rectangle<float> lufsScreen{317.5f, 17.18f, 63.0f, 33.96f};

void drawLufsScreen(juce::Graphics& g, const Effect& effect, float lufs)
{
    const auto* maximizer = std::get_if<Maximizer>(&effect);
    const bool isOn = maximizer != nullptr && maximizer->isOn;
    const juce::Graphics::ScopedSaveState clipped{g};
    g.reduceClipRegion(lufsScreen.getSmallestIntegerContainer());

    const auto inside = lufsScreen.reduced(2.0f, 2.0f).toNearestInt();
    const auto numberArea = inside.withHeight(19);
    const auto labelArea = inside.withTrimmedTop(19);

    g.setFont(look::font::readout());
    g.setColour(isOn ? juce::Colour{0xffffd430} : juce::Colour{0xff5c5538});
    g.drawText(isOn ? lufsText(lufs) : juce::String{"--"}, numberArea, juce::Justification::centred, false);

    g.setFont(look::font::tiny().boldened());
    g.setColour(isOn ? juce::Colour{0xffb8c2d0} : juce::Colour{0xff58606c});
    g.drawText("LUFS (3s)", labelArea, juce::Justification::centred, false);
}
} // namespace

juce::String lufsText(float lufs)
{
    if (!std::isfinite(lufs) || lufs < static_cast<float>(lufsAbsoluteGate))
        return "--";
    const double rounded = std::round(static_cast<double>(lufs) * 10.0) / 10.0;
    const double normalized = rounded > -0.05 && rounded <= 0.0 ? 0.0 : rounded;
    return juce::String{normalized, 1};
}

std::shared_ptr<const PedalDesign> racerMaximizer()
{
    // The mixer keeps it while it is open, and the pictures go with it.
    static std::weak_ptr<const PedalDesign> inUse;
    if (auto design = inUse.lock())
        return design;

    using namespace PedalData;
    const juce::Point middleOfSwitch{26.0f, 26.0f}, middleOfLamp{7.0f, 8.0f}, cornerOfCompare{6.5f, 6.5f};
    const PedalLetters onSteel{.colour = juce::Colour{0xff111518}, .edge = juce::Colour{0x90ffffff}};
    const PedalLetters onRedAndBlack{.colour = juce::Colours::white, .edge = juce::Colour{0xb3140203}};
    const PedalLetters onDarkButton{.colour = juce::Colour{0xfff2f4f7}, .edge = juce::Colour{0x90000000}};
    const PedalLetters onYellowButton{.colour = juce::Colour{0xff141204}, .edge = juce::Colours::transparentBlack};
    PedalDesign design{
        .body = PedalPicture{{maximizerbody_jpg, maximizerbody_jpgSize},
                             {maximizerbodymask_png, maximizerbodymask_pngSize}},
        .cap = PedalPicture{{maximizercapupright_png, maximizercapupright_pngSize}, juce::Point{18.0f, 17.9f}},
        .switchUp = PedalPicture{{maximizerswitchup_png, maximizerswitchup_pngSize}, middleOfSwitch},
        .switchPressed = PedalPicture{{maximizerswitchpressed_png, maximizerswitchpressed_pngSize}, middleOfSwitch},
        .lampOn = PedalPicture{{maximizerlampon_png, maximizerlampon_pngSize}, middleOfLamp},
        .lampOff = PedalPicture{{maximizerlampoff_png, maximizerlampoff_pngSize}, middleOfLamp},
        .letters = onDarkButton,
        .titleLetters = onRedAndBlack,
        .sliderLetters = onSteel,
        .switchLetters = onRedAndBlack,
        .litLetters = onYellowButton,
        .litWordHigher = -0.5f,
        .place = {176, 130, 72, 16},
        .kind = {248, 130, 76, 16}, // Together centered on the red bumper, so that the longest name fits.
        .remove = {394, 14, 24, 24},
        .onField = {84, 64, 61, 43},
        .onWord = {123, 82, 20, 16},
        .footSwitch = {104.5f, 85.0f},
        .lamp = {133.0f, 76.0f},
        .saysWholeName = true,
        .hasTitleInMiddle = true,
        .compare = PedalDesign::Button{
            .field = {316, 64, 64, 34},
            .face = {317.5f, 67.5f, 59.0f, 27.75f},
            .on = PedalPicture{{maximizercompareon_png, maximizercompareon_pngSize}, cornerOfCompare},
            .off = PedalPicture{{maximizercompareoff_png, maximizercompareoff_pngSize}, cornerOfCompare},
            .font = look::font::label().boldened()},
    };
    constexpr int sliderCount = 3, fieldWidth = 57;
    for (int slider = 0; slider < sliderCount; ++slider) {
        const juce::Rectangle field{145 + slider * fieldWidth, 0, fieldWidth, 106};
        const float middle = 174.0f + static_cast<float>(slider * fieldWidth);
        design.sliders.push_back({.field = field,
                                  .lowest = {middle, 65.43f},
                                  .highest = {middle, 17.94f},
                                  .name = field.withY(75).withHeight(14),
                                  .value = field.withY(88).withHeight(17)});
    }

    design.screen = {88, 7, 48, 33}; // All that the needle can reach.
    const PedalGauge gauge{.middle = {112.0f, 27.5f}, .height = 0.852f, .toTip = 21, .dial = racerDial};
    design.paintScreen = [gauge, hub = PedalPicture{{maximizerhub_png, maximizerhub_pngSize}, juce::Point{7.0f, 7.0f}}](
                             juce::Graphics& g, const Effect&, const SoundNow& sound) {
        gauge.drawNeedle(g, sound.heldBack);
        hub.draw(g, gauge.middle);
    };
    design.readout = lufsScreen.getSmallestIntegerContainer();
    design.paintReadout = [](juce::Graphics& g, const Effect& effect, const SoundNow& sound) {
        drawLufsScreen(g, effect, sound.lufs);
    };
    design.paintName = [name = PedalPicture{{maximizername_png, maximizername_pngSize}}](juce::Graphics& g) {
        name.draw(g, {208.75f, 109.25f});
    };

    const auto kept = std::make_shared<const PedalDesign>(std::move(design));
    inUse = kept;
    return kept;
}

} // namespace iconsequence::mixer
