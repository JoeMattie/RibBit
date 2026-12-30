#include "Bubbler.h"

#include <PedalData.h>

namespace iconsequence::mixer {

std::shared_ptr<const PedalDesign> bubbler()
{
    static std::weak_ptr<const PedalDesign> inUse;
    if (auto design = inUse.lock())
        return design;

    using namespace PedalData;
    const PedalPicture name{{vinylname_png, vinylname_pngSize}};
    const PedalLetters ink{juce::Colour{0xff18181c}, juce::Colours::transparentBlack};
    PedalDesign design{
        .body = PedalPicture{{vinylbody_png, vinylbody_pngSize}},
        .shadow = PedalPicture{{vinylshadow_png, vinylshadow_pngSize}},
        .cap = PedalPicture{{vinylcapupright_png, vinylcapupright_pngSize}, {18.0f, 17.94f}},
        .letters = ink,
        .titleLetters = PedalLetters{},
        .crossLetters = ink,
        .switchLetters = PedalLetters{},
        .hasBoldLitButtons = true,
        .place = {84, 120, 30, 17},
        .kind = {114, 120, 70, 17},
        .remove = {534, 31, 24, 24},
        .onField = {184, 105, 58, 27},
        .onWord = {190, 111, 46, 15},
        .switchTarget = juce::Rectangle<int>{188, 109, 50, 20},
        .powerKey = PedalDesign::PicturesOfButton{PedalPicture{{vinylonon_png, vinylonon_pngSize}},
                                                  PedalPicture{{vinylonoff_png, vinylonoff_pngSize}}},
        .buttons = {
            {.field = {244, 109, 60, 20},
             .face = {246.25f, 111.75f, 55.5f, 13.75f},
             .on = PedalPicture{{vinylstopon_png, vinylstopon_pngSize}, {6.25f, 6.75f}},
             .off = PedalPicture{{vinylstopoff_png, vinylstopoff_pngSize}, {6.25f, 6.75f}}},
        },
        .paintScreen = [](juce::Graphics&, const Effect&, const SoundNow&) {},
        .paintName = [name](juce::Graphics& g) { name.draw(g, {377.38f, 111.88f}); },
    };
    for (int x = 214; x <= 514; x += 60) {
        const float middle = static_cast<float>(x);
        design.sliders.push_back({.field = {x - 30, 0, 60, 108},
                                  .lowest = {middle, 67.19f},
                                  .highest = {middle, 19.7f},
                                  .name = {x - 28, 76, 56, 13},
                                  .value = {x - 28, 88, 56, 14}});
    }
    const auto kept = std::make_shared<const PedalDesign>(std::move(design));
    inUse = kept;
    return kept;
}

} // namespace iconsequence::mixer
