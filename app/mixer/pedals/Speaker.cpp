#include "Speaker.h"

#include <PedalData.h>

namespace iconsequence::mixer {

std::shared_ptr<const PedalDesign> tinySpeaker()
{
    static std::weak_ptr<const PedalDesign> inUse;
    if (auto design = inUse.lock())
        return design;

    using namespace PedalData;
    const juce::Point switchPoint{26.0f, 26.12f}, lampPoint{7.0f, 8.02f};
    const PedalPicture name{{speakername_png, speakername_pngSize}};
    PedalDesign design{
        .body = PedalPicture{{speakerbody_png, speakerbody_pngSize}},
        .shadow = PedalPicture{{speakershadow_png, speakershadow_pngSize}},
        .cap = PedalPicture{{speakercapupright_png, speakercapupright_pngSize}, juce::Point{18.0f, 18.02f}},
        .switchUp = PedalPicture{{speakerswitchup_png, speakerswitchup_pngSize}, switchPoint},
        .switchPressed = PedalPicture{{speakerswitchpressed_png, speakerswitchpressed_pngSize}, switchPoint},
        .lampOn = PedalPicture{{speakerlampon_png, speakerlampon_pngSize}, lampPoint},
        .lampOff = PedalPicture{{speakerlampoff_png, speakerlampoff_pngSize}, lampPoint},
        .letters = PedalLetters{juce::Colour{0xff18181c}, juce::Colours::transparentBlack},
        .place = {14, 120, 28, 17},
        .kind = {42, 120, 130, 17},
        .remove = {522, 31, 24, 24},
        .onField = {22, 67, 85, 53},
        .onWord = {85, 82, 22, 16},
        .switchTarget = juce::Rectangle<int>{24, 75, 70, 36},
        .footSwitch = {48.0f, 93.37f},
        .lamp = {80.0f, 92.52f},
        .saysWholeName = true,
        .paintScreen = [](juce::Graphics&, const Effect&, const SoundNow&) {},
        .paintName = [name](juce::Graphics& g) { name.draw(g, {232.25f, 103.6f}); },
    };
    for (int x = 202; x <= 502; x += 60) {
        const float middle = static_cast<float>(x);
        design.sliders.push_back({.field = {x - 30, 0, 60, 108},
                                  .lowest = {middle, 73.02f},
                                  .highest = {middle, 25.52f},
                                  .name = {x - 28, 79, 56, 13},
                                  .value = {x - 28, 90, 56, 14},
                                  .fitValue = x == 202});
    }
    const auto kept = std::make_shared<const PedalDesign>(std::move(design));
    inUse = kept;
    return kept;
}

} // namespace iconsequence::mixer
