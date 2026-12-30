#include "AstroMatic.h"

#include <PedalData.h>

namespace iconsequence::mixer {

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
        .remove = {550, 31, 24, 24},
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
        .paintScreen = [](juce::Graphics&, const Effect&, const SoundNow&) {},
        .paintName = [name = PedalPicture{{flangername_png, flangername_pngSize}}](juce::Graphics& g) {
            name.draw(g, {378.75f, 101.25f});
        },
    };
    for (int x = 218; x <= 518; x += 60) {
        const float middle = static_cast<float>(x);
        design.sliders.push_back({.field = {x - 30, 0, 60, 100},
                                  .lowest = {middle, 70.9f},
                                  .highest = {middle, 23.41f},
                                  .name = {x - 28, 79, 56, 13},
                                  .value = {x - 28, 90, 56, 14}});
    }
    const auto kept = std::make_shared<const PedalDesign>(std::move(design));
    inUse = kept;
    return kept;
}

} // namespace iconsequence::mixer
