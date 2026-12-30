#include "CouchCoOp.h"

#include <PedalData.h>

namespace iconsequence::mixer {

std::shared_ptr<const PedalDesign> couchCoOp()
{
    static std::weak_ptr<const PedalDesign> inUse;
    if (auto design = inUse.lock())
        return design;

    using namespace PedalData;
    const juce::Point middleOfSwitch{26.0f, 26.02f}, middleOfLamp{7.0f, 8.02f}, cornerOfFace{6.25f, 6.75f};
    const PedalLetters dark{juce::Colour{0xff18181c}, juce::Colours::transparentBlack};
    const PedalPicture name{{chorusname_png, chorusname_pngSize}};
    PedalDesign design{
        .body = PedalPicture{{chorusbody_png, chorusbody_pngSize}},
        .shadow = PedalPicture{{chorusshadow_png, chorusshadow_pngSize}},
        .switchUp = PedalPicture{{chorusswitchup_png, chorusswitchup_pngSize}, middleOfSwitch},
        .switchPressed = PedalPicture{{chorusswitchpressed_png, chorusswitchpressed_pngSize}, middleOfSwitch},
        .lampOn = PedalPicture{{choruslampon_png, choruslampon_pngSize}, middleOfLamp},
        .lampOff = PedalPicture{{choruslampoff_png, choruslampoff_pngSize}, middleOfLamp},
        .letters = dark,
        .crossLetters = PedalLetters{},
        .sliderLetters = PedalLetters{},
        .hasBoldLitButtons = true,
        .place = {26, 111, 34, 17},
        .kind = {60, 111, 106, 17},
        .remove = {520, 31, 24, 24},
        .onField = {42, 68, 84, 36},
        .onWord = {104, 76, 22, 16},
        .onWordAt = juce::Justification::centred,
        .footSwitch = {66.0f, 85.52f},
        .lamp = {99.0f, 85.52f},
        .saysWholeName = true,
        .hasTitleInMiddle = true,
        .buttons =
            {
                {.field = {168, 109, 54, 20},
                 .face = {170.25f, 111.75f, 49.5f, 14.0f},
                 .on = PedalPicture{{chorussyncon_png, chorussyncon_pngSize}, cornerOfFace},
                 .off = PedalPicture{{chorussyncoff_png, chorussyncoff_pngSize}, cornerOfFace}},
                {.field = {228, 109, 58, 20},
                 .face = {230.25f, 111.75f, 53.5f, 14.0f},
                 .on = PedalPicture{{choruswarmon_png, choruswarmon_pngSize}, cornerOfFace},
                 .off = PedalPicture{{choruswarmoff_png, choruswarmoff_pngSize}, cornerOfFace}},
            },
        .paintScreen = [](juce::Graphics&, const Effect&, const SoundNow&) {},
        .paintName = [name](juce::Graphics& g) { name.draw(g, {353.88f, 109.5f}); },
    };
    const auto addSlider = [&](int x, PedalPicture::File cap, float centre) {
        const float middle = static_cast<float>(x);
        const int right = std::min(x + 30, design.remove.getX());
        design.sliders.push_back({.field = {x - 30, 0, right - x + 30, 108},
                                  .lowest = {middle, 70.63f},
                                  .highest = {middle, 23.14f},
                                  .name = {x - 28, 79, 56, 13},
                                  .value = {x - 28, 91, 56, 14},
                                  .cap = PedalPicture{cap, juce::Point{18.0f, centre}}});
    };
    addSlider(198, {choruscap1_png, choruscap1_pngSize}, 18.01f);
    addSlider(258, {choruscap2_png, choruscap2_pngSize}, 18.01f);
    addSlider(318, {choruscap3_png, choruscap3_pngSize}, 17.96f);
    addSlider(378, {choruscap4_png, choruscap4_pngSize}, 17.89f);
    addSlider(438, {choruscap5_png, choruscap5_pngSize}, 18.08f);
    addSlider(498, {choruscap6_png, choruscap6_pngSize}, 17.89f);
    const auto kept = std::make_shared<const PedalDesign>(std::move(design));
    inUse = kept;
    return kept;
}

} // namespace iconsequence::mixer
