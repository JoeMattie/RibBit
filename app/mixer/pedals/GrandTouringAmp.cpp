#include "GrandTouringAmp.h"
#include "PedalNeedle.h"

#include <PedalData.h>

namespace iconsequence::mixer {

std::shared_ptr<const PedalDesign> grandTouringAmp()
{
    // The mixer keeps it while it is open, and the pictures go with it.
    static std::weak_ptr<const PedalDesign> inUse;
    if (auto design = inUse.lock())
        return design;

    using namespace PedalData;
    const juce::Point middleOfStick{26.0f, 26.0f}, middleOfLamp{7.0f, 8.0f};
    PedalDesign design{
        .body = PedalPicture{{ampbody_jpg, ampbody_jpgSize}, {ampbodymask_png, ampbodymask_pngSize}},
        .cap = PedalPicture{{ampcapupright_png, ampcapupright_pngSize}, juce::Point{18.0f, 17.93f}},
        .switchUp = PedalPicture{{ampswitchup_png, ampswitchup_pngSize}, middleOfStick},
        .switchPressed = PedalPicture{{ampswitchpressed_png, ampswitchpressed_pngSize}, middleOfStick},
        .lampOn = PedalPicture{{amplampon_png, amplampon_pngSize}, middleOfLamp},
        .lampOff = PedalPicture{{amplampoff_png, amplampoff_pngSize}, middleOfLamp},
        .panelLetters = PedalLetters{.colour = juce::Colour{0xff101214}, .edge = juce::Colour{0x90ffffff}},
        .remove = {402, 28, 24, 24},
        .onField = {28, 63, 63, 44},
        .onWord = {68, 84, 22, 16},
        .footSwitch = {49, 85},
        .lamp = {78, 76},
    };
    constexpr int fieldWidth = 60;
    for (int x = 96; x < 396; x += fieldWidth) {
        const juce::Rectangle field{x, 0, fieldWidth, 107};
        const auto middle = static_cast<float>(field.getCentreX());
        design.sliders.push_back({.field = field,
                                  .lowest = {middle, 65.43f},
                                  .highest = {middle, 17.94f},
                                  .name = {x + 2, 75, 56, 14},
                                  .value = {x + 2, 88, 56, 17}});
    }

    design.gauge = {36, 11, 44, 31}; // All that the needle can reach.
    design.screen = design.gauge;
    const PedalNeedle needle{
        .middle = {58, 29.75f}, .heightOfDial = 0.84f, .tip = 20, .colour = juce::Colour{0xffd61820}};
    const PedalPicture hub{{amphub_png, amphub_pngSize}, juce::Point{7.0f, 7.0f}};
    design.paintScreen = [needle, hub](juce::Graphics& g, const Effect&, const SoundNow& sound) {
        drawNeedle(g, needle, needleAngle(ampDial, sound.needle));
        hub.draw(g, needle.middle);
    };
    // It has some of the leather around its letters, so it fits only here.
    design.paintName = [name = PedalPicture{{ampname_png, ampname_pngSize}}](juce::Graphics& g) {
        name.draw(g, {158, 114});
    };

    const auto kept = std::make_shared<const PedalDesign>(std::move(design));
    inUse = kept;
    return kept;
}

} // namespace iconsequence::mixer
