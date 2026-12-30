#include "FrySwitch.h"

#include <PedalData.h>

namespace iconsequence::mixer {

std::shared_ptr<const PedalDesign> frySwitch()
{
    static std::weak_ptr<const PedalDesign> inUse;
    if (auto design = inUse.lock())
        return design;

    using namespace PedalData;
    const juce::Point switchPoint{26.0f, 26.06f}, lampPoint{7.0f, 7.96f}, keyPoint{6.25f, 6.25f};
    const PedalPicture name{{stuttername_png, stuttername_pngSize}};
    PedalDesign design{
        .body = PedalPicture{{stutterbody_png, stutterbody_pngSize}},
        .shadow = PedalPicture{{stuttershadow_png, stuttershadow_pngSize}},
        .cap = PedalPicture{{stuttercapupright_png, stuttercapupright_pngSize}, juce::Point{18.0f, 17.95f}},
        .switchUp = PedalPicture{{stutterswitchup_png, stutterswitchup_pngSize}, switchPoint},
        .switchPressed = PedalPicture{{stutterswitchpressed_png, stutterswitchpressed_pngSize}, switchPoint},
        .lampOn = PedalPicture{{stutterlampon_png, stutterlampon_pngSize}, lampPoint},
        .lampOff = PedalPicture{{stutterlampoff_png, stutterlampoff_pngSize}, lampPoint},
        .litLetters = PedalLetters{.colour = juce::Colour{0xff18181c}, .edge = juce::Colours::transparentBlack},
        .hasBoldLitButtons = true,
        .place = {14, 103, 34, 17},
        .kind = {48, 103, 84, 17},
        .remove = {517, 31, 24, 24},
        .onField = {22, 59, 88, 53},
        .onWord = {87, 76, 22, 16},
        .switchTarget = juce::Rectangle<int>{24, 67, 70, 36},
        .footSwitch = {48.0f, 85.31f},
        .lamp = {82.0f, 84.46f},
        .saysWholeName = true,
        .buttons = {
            {.field = {154, 108, 60, 20},
             .face = {156.25f, 111.25f, 55.5f, 14.0f},
             .on = PedalPicture{{stutterreverseon_png, stutterreverseon_pngSize}, keyPoint},
             .off = PedalPicture{{stutterreverseoff_png, stutterreverseoff_pngSize}, keyPoint}},
            {.field = {218, 108, 52, 20},
             .face = {220.25f, 111.25f, 47.5f, 14.0f},
             .on = PedalPicture{{stutterholdon_png, stutterholdon_pngSize}, keyPoint},
             .off = PedalPicture{{stutterholdoff_png, stutterholdoff_pngSize}, keyPoint}},
            {.field = {274, 108, 52, 20},
             .face = {276.25f, 111.25f, 47.5f, 14.0f},
             .on = PedalPicture{{stutterchopon_png, stutterchopon_pngSize}, keyPoint},
             .off = PedalPicture{{stutterchopoff_png, stutterchopoff_pngSize}, keyPoint}},
        },
        .paintScreen = [](juce::Graphics&, const Effect&, const SoundNow&) {},
        .paintName = [name](juce::Graphics& g) { name.draw(g, {373.5f, 108.6f}); },
    };
    for (int x = 199; x <= 499; x += 60) {
        const float middle = static_cast<float>(x);
        design.sliders.push_back({.field = {x - 30, 0, 60, 108},
                                  .lowest = {middle, 70.9f},
                                  .highest = {middle, 23.41f},
                                  .name = {x - 28, 78, 56, 13},
                                  .value = {x - 28, 90, 56, 14}});
    }
    const auto kept = std::make_shared<const PedalDesign>(std::move(design));
    inUse = kept;
    return kept;
}

} // namespace iconsequence::mixer
