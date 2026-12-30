#include "FinalBell.h"

#include <PedalData.h>

namespace iconsequence::mixer {

std::shared_ptr<const PedalDesign> finalBell()
{
    static std::weak_ptr<const PedalDesign> inUse;
    if (auto design = inUse.lock())
        return design;

    using namespace PedalData;
    const juce::Point switchPoint{26.0f, 25.98f}, lampPoint{7.0f, 8.08f}, keyPoint{6.25f, 6.5f};
    PedalDesign design{
        .body = PedalPicture{{ringbody_png, ringbody_pngSize}},
        .shadow = PedalPicture{{ringshadow_png, ringshadow_pngSize}},
        .cap = PedalPicture{{ringcapupright_png, ringcapupright_pngSize}, juce::Point{18.0f, 17.89f}},
        .switchUp = PedalPicture{{ringswitchup_png, ringswitchup_pngSize}, switchPoint},
        .switchPressed = PedalPicture{{ringswitchpressed_png, ringswitchpressed_pngSize}, switchPoint},
        .lampOn = PedalPicture{{ringlampon_png, ringlampon_pngSize}, lampPoint},
        .lampOff = PedalPicture{{ringlampoff_png, ringlampoff_pngSize}, lampPoint},
        .litLetters = PedalLetters{.colour = juce::Colour{0xff18181c}, .edge = juce::Colours::transparentBlack},
        .hasBoldLitButtons = true,
        .place = {22, 127, 34, 15},
        .kind = {56, 127, 84, 15},
        .remove = {518, 54, 24, 24},
        .onField = {26, 83, 84, 44},
        .onWord = {87, 98, 22, 16},
        .switchTarget = juce::Rectangle<int>{28, 91, 70, 36},
        .footSwitch = {52.0f, 109.48f},
        .lamp = {82.0f, 106.83f},
        .saysWholeName = true,
        .buttons = {
            {.field = {206, 122, 54, 20},
             .face = {208.25f, 124.5f, 49.5f, 14.0f},
             .on = PedalPicture{{ringsyncon_png, ringsyncon_pngSize}, keyPoint},
             .off = PedalPicture{{ringsyncoff_png, ringsyncoff_pngSize}, keyPoint}},
            {.field = {268, 122, 86, 20},
             .face = {270.25f, 124.5f, 81.5f, 14.0f},
             .on = PedalPicture{{ringfollowon_png, ringfollowon_pngSize}, keyPoint},
             .off = PedalPicture{{ringfollowoff_png, ringfollowoff_pngSize}, keyPoint}},
        },
        .paintScreen = [](juce::Graphics&, const Effect&, const SoundNow&) {},
        .paintName = [](juce::Graphics&) {}, // The marquee is part of the body.
    };
    for (int x = 201; x <= 501; x += 60) {
        const float middle = static_cast<float>(x);
        design.sliders.push_back({.field = {x - 30, 0, 60, 108},
                                  .lowest = {middle, 86.69f},
                                  .highest = {middle, 47.68f},
                                  .name = {x - 28, 101, 56, 13},
                                  .value = {x - 28, 113, 56, 14}});
    }
    const auto kept = std::make_shared<const PedalDesign>(std::move(design));
    inUse = kept;
    return kept;
}

} // namespace iconsequence::mixer
