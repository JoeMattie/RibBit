#include "Speaker.h"

#include <PedalData.h>

namespace iconsequence::mixer {

namespace {
const juce::Rectangle<int> speakerLcd{50, 20, 84, 46};

void paintSpeaker(juce::Graphics& g, const Effect& effect, const SoundNow& sound)
{
    const auto& speaker = std::get<TinySpeaker>(effect);
    const int height = speaker.isOn ? sound.speakerBars : 0;
    // The original picture has open mouths and full bars. Cover only the unused parts of the glass.
    if (height == 0) {
        g.setColour(juce::Colour{0xff5e8f3a});
        g.fillRect(66.0f, 34.75f, 12.5f, 5.0f);
        g.fillRect(104.5f, 33.0f, 12.5f, 5.0f);
        g.setColour(juce::Colour{0xffb0d51e});
        g.fillRect(66.5f, 36.0f, 11.5f, 1.0f);
        g.fillRect(105.0f, 34.25f, 11.5f, 1.0f);
    }
    if (height < 16) {
        constexpr int lengths[]{7, 9, 12, 13, 11, 7, 11, 15, 15, 12, 7, 11, 13, 13, 10, 7, 9, 9, 9, 8};
        g.setColour(juce::Colour{0xffb3db1d});
        int left = 54;
        float edge = 54.25f;
        for (int length : lengths) {
            const int visible = (length * height + 8) / 16;
            edge += 3.75f;
            const int right = juce::roundToInt(edge);
            g.fillRect(left, 49, right - left, 16 - visible);
            left = right;
        }
    }
    const int fade = (100 - speaker.battery.value()) / 2 + (height > 0 ? sound.speakerSag : 0);
    if (fade > 0) {
        const auto shade = juce::Colour{0xff60664c}.withAlpha(static_cast<float>(fade) / 100);
        g.setGradientFill(juce::ColourGradient{shade, 0, 56, shade.withAlpha(0.0f), 0, 66, false});
        g.fillRoundedRectangle(speakerLcd.toFloat(), 1.5f);
    }
}
} // namespace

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
        .remove = {462, 31, 24, 24},
        .onField = {22, 67, 85, 53},
        .onWord = {85, 82, 22, 16},
        .switchTarget = juce::Rectangle<int>{24, 75, 70, 36},
        .footSwitch = {48.0f, 93.37f},
        .lamp = {80.0f, 92.52f},
        .saysWholeName = true,
        .screen = speakerLcd,
        .paintScreen = paintSpeaker,
        .paintName = [name](juce::Graphics& g) { name.draw(g, {232.25f, 103.6f}); },
    };
    for (int x = 202; x <= 442; x += 60) {
        const float middle = static_cast<float>(x);
        design.sliders.push_back({.field = {x - 30, 0, std::min(60, design.remove.getX() - x + 30), 108},
                                  .lowest = {middle, 73.02f},
                                  .highest = {middle, 25.52f},
                                  .name = {x - 28, 79, 56, 13},
                                  .value = {x - 28, 90, 56, 14},
                                  .fitValue = x == 202});
    }
    design.body.omitColumn(410, 60);
    design.shadow->omitColumn(410, 60);
    const auto kept = std::make_shared<const PedalDesign>(std::move(design));
    inUse = kept;
    return kept;
}

} // namespace iconsequence::mixer
