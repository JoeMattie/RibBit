#include "FrySwitch.h"

#include <PedalData.h>

namespace iconsequence::mixer {

namespace {
const juce::Rectangle<int> sliceDisplay{25, 20, 112, 42};

void drawSlice(juce::Graphics& g, const Effect& effect, const SoundNow& sound)
{
    if (!sound.stutter || !std::get<Stutter>(effect).isOn)
        return;
    const auto& slice = *sound.stutter;
    g.setColour(juce::Colour{0xff251006});
    g.fillRoundedRectangle(sliceDisplay.toFloat(), 2.0f);
    const float scale = 18.0f / std::ranges::max(slice.peaks);
    for (int i = 0; i < StutterPicture::columns; ++i) {
        const int offset = slice.reverse ? StutterPicture::columns - 1 - i : i;
        if (slice.chop && offset >= StutterPicture::columns * StutterPicture::chopAt)
            continue;
        const int x = sliceDisplay.getX() + 2 * i;
        const int height = juce::roundToInt(slice.peaks[static_cast<std::size_t>(i)] * scale);
        g.setColour(juce::Colour{0xffad500b});
        g.fillRect(x, 41 - height, 2, 2 * height + 1);
        g.setColour(juce::Colour{0xffffb552});
        g.fillRect(x, 41 - height, 2, 1);
    }
    // Continue the fine grid printed on the glass at rest.
    g.setColour(juce::Colour{0x6b200b02});
    for (int x = sliceDisplay.getX(); x < sliceDisplay.getRight(); ++x)
        g.fillRect(static_cast<float>(x), 20.0f, 0.35f, 42.0f);
    for (int y = sliceDisplay.getY(); y < sliceDisplay.getBottom(); ++y)
        g.fillRect(25.0f, static_cast<float>(y), 112.0f, 0.35f);

    if (slice.head) {
        const int x = sliceDisplay.getX() + 2 + juce::roundToInt(107 * *slice.head);
        g.setColour(juce::Colour{0x66ffaf36});
        g.fillRect(x - 2, 22, 5, 38);
        g.setColour(juce::Colour{0xfffff5bc});
        g.fillRect(x, 22, 1, 38);
    }
}
} // namespace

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
        .onField = {22, 59, 88, 46},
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
        .screen = sliceDisplay,
        .paintScreen = drawSlice,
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
