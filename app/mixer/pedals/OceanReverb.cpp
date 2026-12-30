#include "OceanReverb.h"
#include "OceanLife.h"
#include "PedalGauge.h"

#include <PedalData.h>

namespace iconsequence::mixer {

namespace {
const PedalGauge gaugeInOcean{.middle = {96, 34.3f}, .height = 0.848f, .toTip = 23, .dial = oceanDial};
} // namespace

float needleAngle(float decibels)
{
    return gaugeInOcean.angleAt(decibels);
}

std::shared_ptr<const PedalDesign> oceanReverb()
{
    // The mixer keeps it while it is open, and the pictures go with it.
    static std::weak_ptr<const PedalDesign> inUse;
    if (auto design = inUse.lock())
        return design;

    using namespace PedalData;
    const juce::Point middleOfSwitch{26.0f, 26.0f}, middleOfLamp{7.0f, 8.0f}, cornerOfFace{6.0f, 6.0f};
    PedalDesign design{
        .body = PedalPicture{{reverbbody_jpg, reverbbody_jpgSize}, {reverbbodymask_png, reverbbodymask_pngSize}},
        .cap = PedalPicture{{reverbcapupright_png, reverbcapupright_pngSize}, juce::Point{18.0f, 18.06f}},
        .switchUp = PedalPicture{{reverbswitchup_png, reverbswitchup_pngSize}, middleOfSwitch},
        .switchPressed = PedalPicture{{reverbswitchpressed_png, reverbswitchpressed_pngSize}, middleOfSwitch},
        .lampOn = PedalPicture{{reverblampon_png, reverblampon_pngSize}, middleOfLamp},
        .lampOff = PedalPicture{{reverblampoff_png, reverblampoff_pngSize}, middleOfLamp},
        .buttonOn = PedalPicture{{reverbbuttonon_png, reverbbuttonon_pngSize}, cornerOfFace},
        .buttonOff = PedalPicture{{reverbbuttonoff_png, reverbbuttonoff_pngSize}, cornerOfFace},
        .litLetters = PedalLetters{.colour = juce::Colour{0xff06222b}, .edge = juce::Colour{0x60ffffff}},
        .place = {52, 121, 34, 16},
        .kind = {86, 121, 80, 16}, // Up to the screw. It moves on when the name of the place is longer.
        .remove = {567, 28, 24, 24},
        .onField = {60, 64, 78, 46},
        .onWord = {108, 86, 24, 16},
        .footSwitch = {83, 88},
        .lamp = {115, 77.5f},
        .buttons = {{{200, 115, 56, 32}, {203, 119.75f, 50, 22.5f}},
                    // Pale as ice when it is on, so that nobody takes it for Sync.
                    {{262, 115, 56, 32},
                     {265, 119.75f, 50, 22.5f},
                     PedalPicture{{reverbfreezeon_png, reverbfreezeon_pngSize}, cornerOfFace},
                     PedalPicture{{reverbfreezeoff_png, reverbfreezeoff_pngSize}, cornerOfFace}}},
    };
    constexpr int fieldWidth = 60;
    for (int x = 138; x < 558; x += fieldWidth) {
        const juce::Rectangle field{x, 0, fieldWidth, 107};
        const auto middle = static_cast<float>(field.getCentreX());
        design.sliders.push_back({.field = field,
                                  .lowest = {middle, 65.43f},
                                  .highest = {middle, 17.94f},
                                  .name = field.withY(75).withHeight(14),
                                  .value = field.withY(88).withHeight(17)});
    }

    design.screen = {56, 6, 502, 68}; // All open water. The dial lies in it, and the words of the sliders below.
    const PedalPicture hub{{reverbhub_png, reverbhub_pngSize}, juce::Point{7.0f, 7.05f}};
    const PedalPicture darkness{{reverbdark_png, reverbdark_pngSize}};
    design.paintScreen = [hub, darkness, corner = design.screen.getPosition().toFloat(),
                          water = lineFrom({reverbwater_svg, reverbwater_svgSize})](
                             juce::Graphics& g, const Effect& effect, const SoundNow& sound) {
        if (isSwitchedOn(effect))
            drawOceanLife(g, water, sound.swum);
        else
            darkness.draw(g, corner);
        gaugeInOcean.drawNeedle(g, sound.needle);
        hub.draw(g, gaugeInOcean.middle);
    };
    design.gauge = oceanGauge;
    design.glass.addEllipse(65.0f, 8.0f, 62.0f, 52.6f); // The dial.
    const PedalPicture name{{reverbname_png, reverbname_pngSize}};
    design.paintName = [name](juce::Graphics& g) { name.draw(g, {406, 120}); };

    const auto kept = std::make_shared<const PedalDesign>(std::move(design));
    inUse = kept;
    return kept;
}

} // namespace iconsequence::mixer
