#include "CouchCoOp.h"

#include <PedalData.h>

#include <cmath>

namespace iconsequence::mixer {

namespace {
const juce::Rectangle<int> display{37, 14, 92, 45};

void drawRider(juce::Graphics& g, float x, float feet, float pixel)
{
    const auto block = [&](int left, int top, int width, int height) {
        g.fillRect(x + static_cast<float>(left - 4) * pixel, feet + static_cast<float>(top - 7) * pixel,
                   static_cast<float>(width) * pixel, static_cast<float>(height) * pixel);
    };
    g.setColour(juce::Colour{0xff46fa8f});
    block(0, 0, 3, 2);
    block(5, 0, 3, 2);
    block(0, 2, 8, 5);
    g.setColour(juce::Colour{0xff113d2d});
    block(1, 1, 1, 1);
    block(6, 1, 1, 1);
    block(1, 3, 6, 2);
    g.setColour(juce::Colour{0xffff5f9d});
    block(2, 4, 4, 2);
    g.setColour(juce::Colour{0xffdfffd2});
    block(1, 6, 6, 1);
}

void drawWave(juce::Graphics& g, float height, float amplitude, double phase, float rider, float pixel)
{
    const auto crest = [&](float x) {
        return std::round(height + amplitude * static_cast<float>(std::sin(phase + x * 0.085)));
    };
    for (int x = display.getX(); x < display.getRight(); x += 2) {
        const float y = crest(static_cast<float>(x));
        g.setColour(juce::Colour{0xffffffad});
        g.fillRect(static_cast<float>(x), y, 2.0f, 2.0f);
        g.setColour(juce::Colour{0xffdc96ff});
        g.fillRect(static_cast<float>(x), y + 2, 2.0f, 2.0f);
        g.setColour(juce::Colour{0xff885de5});
        g.fillRect(static_cast<float>(x), y + 4, 2.0f, 2.0f);
    }
    drawRider(g, rider, crest(rider), pixel);
}

void paintWaves(juce::Graphics& g, const Effect& effect, const SoundNow& sound)
{
    const auto& chorus = std::get<Chorus>(effect);
    if (!chorus.isOn || sound.chorus.lift <= 0)
        return;

    juce::Graphics::ScopedSaveState saved{g};
    juce::Path chorusGlass;
    chorusGlass.addRoundedRectangle(display.toFloat(), 4.5f);
    g.reduceClipRegion(chorusGlass);
    g.setGradientFill(juce::ColourGradient{juce::Colour{0xff362377}, 0, 29, juce::Colour{0xff543eb1}, 0, 58, false});
    g.fillRect(display);
    const float spread = 10 + 0.15f * static_cast<float>(chorus.stereo.value());
    const float depth = 0.05f * static_cast<float>(chorus.depth.value());
    const float lift = 6 * sound.chorus.lift;
    drawWave(g, 35 - lift, depth, sound.chorus.phase, 83 - spread, 1.25f);
    drawWave(g, 48 - lift, depth, -sound.chorus.phase, 83 + spread, 2.5f);
}
} // namespace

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
        .remove = {460, 31, 24, 24},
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
        .screen = display,
        .paintScreen = paintWaves,
        .paintName = [name](juce::Graphics& g) { name.draw(g, {310.88f, 109.5f}); },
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
    design.body.omitColumn(401, 60);
    design.shadow->omitColumn(401, 60);
    const auto kept = std::make_shared<const PedalDesign>(std::move(design));
    inUse = kept;
    return kept;
}

} // namespace iconsequence::mixer
