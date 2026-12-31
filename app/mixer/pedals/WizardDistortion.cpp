#include "WizardDistortion.h"

#include <PedalData.h>

namespace iconsequence::mixer {

std::shared_ptr<const PedalDesign> wizardDistortion()
{
    // The mixer keeps it while it is open, and the pictures go with it.
    static std::weak_ptr<const PedalDesign> inUse;
    if (auto design = inUse.lock())
        return design;

    using namespace PedalData;
    const juce::Point middleOfSwitch{26.0f, 26.03f}, middleOfLamp{7.0f, 7.88f};
    const juce::Point cornerOfFace{6.25f, 6.0f};
    PedalDesign design{
        .body = PedalPicture{{wizardbody_jpg, wizardbody_jpgSize}, {wizardbodymask_png, wizardbodymask_pngSize}},
        .cap = PedalPicture{{wizardcapupright_png, wizardcapupright_pngSize}, juce::Point{18.0f, 17.99f}},
        .switchUp = PedalPicture{{wizardswitchup_png, wizardswitchup_pngSize}, middleOfSwitch},
        .switchPressed = PedalPicture{{wizardswitchpressed_png, wizardswitchpressed_pngSize}, middleOfSwitch},
        .lampOn = PedalPicture{{wizardlampon_png, wizardlampon_pngSize}, middleOfLamp},
        .lampOff = PedalPicture{{wizardlampoff_png, wizardlampoff_pngSize}, middleOfLamp},
        .litLetters = PedalLetters{.colour = juce::Colour{0xff18181c}, .edge = juce::Colours::transparentBlack},
        .hasBoldLitButtons = true,
        .place = {12, 130, 34, 17},
        .kind = {46, 130, 92, 17},
        .remove = {573, 33, 24, 24},
        .onField = {26, 87, 72, 40},
        .onWord = {68, 108, 24, 16},
        .onWordAt = juce::Justification::centred,
        .footSwitch = {50.0f, 105.53f},
        .lamp = {80.0f, 106.38f},
        .saysWholeName = true,
        .buttons =
            {
                {.field = {146, 128, 50, 20},
                 .face = {148.25f, 131.0f, 45.5f, 14.0f},
                 .on = PedalPicture{{wizardrollon_png, wizardrollon_pngSize}, cornerOfFace},
                 .off = PedalPicture{{wizardrolloff_png, wizardrolloff_pngSize}, cornerOfFace}},
                {.field = {196, 128, 56, 20},
                 .face = {198.25f, 131.0f, 51.5f, 14.0f},
                 .on = PedalPicture{{wizardshooton_png, wizardshooton_pngSize}, cornerOfFace},
                 .off = PedalPicture{{wizardshootoff_png, wizardshootoff_pngSize}, cornerOfFace}},
                {.field = {260, 128, 50, 20},
                 .face = {262.25f, 131.0f, 45.5f, 14.0f},
                 .on = PedalPicture{{wizardsyncon_png, wizardsyncon_pngSize}, cornerOfFace},
                 .off = PedalPicture{{wizardsyncoff_png, wizardsyncoff_pngSize}, cornerOfFace}},
            },
    };
    constexpr int sliderCount = 7, fieldWidth = 57;
    for (int slider = 0; slider < sliderCount; ++slider) {
        const juce::Rectangle field{174 + slider * fieldWidth, 0, fieldWidth, 112};
        const float middle = 203.0f + static_cast<float>(slider * fieldWidth);
        design.sliders.push_back({.field = field,
                                  .lowest = {middle, 76.7f},
                                  .highest = {middle, 32.6f},
                                  .name = field.withY(80).withHeight(14),
                                  .value = field.withY(92).withHeight(16)});
    }

    design.screen = wizardBumpersArea;
    const PedalPicture red{{wizardbumperredlit_png, wizardbumperredlit_pngSize}};
    const PedalPicture blue{{wizardbumperbluelit_png, wizardbumperbluelit_pngSize}};
    const PedalPicture yellow{{wizardbumperyellowlit_png, wizardbumperyellowlit_pngSize}};
    design.paintScreen = [red, blue, yellow](juce::Graphics& g, const Effect& effect, const SoundNow& sound) {
        const auto* distortion = std::get_if<Distortion>(&effect);
        if (distortion == nullptr || !distortion->isOn || distortion->ball != Distortion::Ball::shoot)
            return;
        if (sound.bumpers[0] > 0.0f)
            red.draw(g, {44.0f, 11.0f}, sound.bumpers[0]);
        if (sound.bumpers[1] > 0.0f)
            blue.draw(g, {88.0f, 5.0f}, sound.bumpers[1]);
        if (sound.bumpers[2] > 0.0f)
            yellow.draw(g, {70.0f, 36.0f}, sound.bumpers[2]);
    };
    const PedalPicture name{{wizardname_png, wizardname_pngSize}};
    design.paintName = [name](juce::Graphics& g) { name.draw(g, {330.75f, 126.05f}); };

    design.body.omitColumn(516, 57);
    const auto kept = std::make_shared<const PedalDesign>(std::move(design));
    inUse = kept;
    return kept;
}

} // namespace iconsequence::mixer
