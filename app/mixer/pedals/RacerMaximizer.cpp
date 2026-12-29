#include "RacerMaximizer.h"
#include "PedalGauge.h"

#include <PedalData.h>

namespace iconsequence::mixer {

std::shared_ptr<const PedalDesign> racerMaximizer()
{
    // The mixer keeps it while it is open, and the pictures go with it.
    static std::weak_ptr<const PedalDesign> inUse;
    if (auto design = inUse.lock())
        return design;

    using namespace PedalData;
    const juce::Point middleOfSwitch{26.0f, 26.0f}, middleOfLamp{7.0f, 8.0f};
    const PedalLetters onSteel{.colour = juce::Colour{0xff111518}, .edge = juce::Colour{0x90ffffff}};
    const PedalLetters onRedAndBlack{.colour = juce::Colours::white, .edge = juce::Colour{0xb3140203}};
    PedalDesign design{
        .body = PedalPicture{{maximizerbody_jpg, maximizerbody_jpgSize},
                             {maximizerbodymask_png, maximizerbodymask_pngSize}},
        .cap = PedalPicture{{maximizercapupright_png, maximizercapupright_pngSize}, juce::Point{18.0f, 17.9f}},
        .switchUp = PedalPicture{{maximizerswitchup_png, maximizerswitchup_pngSize}, middleOfSwitch},
        .switchPressed = PedalPicture{{maximizerswitchpressed_png, maximizerswitchpressed_pngSize}, middleOfSwitch},
        .lampOn = PedalPicture{{maximizerlampon_png, maximizerlampon_pngSize}, middleOfLamp},
        .lampOff = PedalPicture{{maximizerlampoff_png, maximizerlampoff_pngSize}, middleOfLamp},
        .letters = onSteel,
        .titleLetters = onRedAndBlack,
        .switchLetters = onRedAndBlack,
        .place = {150, 130, 72, 16},
        .kind = {222, 130, 76, 16}, // Together from one black line to the other, so that the longest name fits.
        .remove = {341, 28, 24, 24},
        .onField = {86, 64, 61, 43},
        .onWord = {126, 84, 20, 16},
        .footSwitch = {106.5f, 85},
        .lamp = {135, 76},
        .saysWholeName = true,
        .hasTitleInMiddle = true,
    };
    constexpr int fieldWidth = 60;
    for (int x = 148; x < 328; x += fieldWidth) {
        const juce::Rectangle field{x, 0, fieldWidth, 107};
        const auto middle = static_cast<float>(field.getCentreX());
        design.sliders.push_back({.field = field,
                                  .lowest = {middle, 65.43f},
                                  .highest = {middle, 17.94f},
                                  .name = {x + 2, 75, 56, 14},
                                  .value = {x + 2, 88, 56, 17}});
    }

    design.screen = {90, 7, 48, 33}; // All that the needle can reach.
    const PedalGauge gauge{.middle = {114, 27.5f}, .height = 0.852f, .toTip = 21, .dial = racerDial};
    design.paintScreen = [gauge, hub = PedalPicture{{maximizerhub_png, maximizerhub_pngSize}, juce::Point{7.0f, 7.0f}}](
                             juce::Graphics& g, const Effect&, const SoundNow& sound) {
        gauge.drawNeedle(g, sound.heldBack);
        hub.draw(g, gauge.middle);
    };
    design.paintName = [name = PedalPicture{{maximizername_png, maximizername_pngSize}}](juce::Graphics& g) {
        name.draw(g, {182.75f, 109.25f});
    };

    const auto kept = std::make_shared<const PedalDesign>(std::move(design));
    inUse = kept;
    return kept;
}

} // namespace iconsequence::mixer
