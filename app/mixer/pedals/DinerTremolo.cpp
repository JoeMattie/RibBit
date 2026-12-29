#include "DinerTremolo.h"
#include "synth/mix/TremoloEffect.h"

#include <PedalData.h>

namespace iconsequence::mixer {

namespace {
const juce::Rectangle<float> roomForWaves{44, 23.5f, 72, 21}; // The highest place is loud, and the lowest silent.
constexpr int cornerOfScreenX = 35, cornerOfScreenY = 15;

void drawWave(juce::Graphics& g, const std::vector<juce::Point<float>>& points, juce::Colour colour)
{
    juce::Path line;
    line.startNewSubPath(points.front());
    for (size_t next = 1; next < points.size(); ++next)
        line.lineTo(points[next]);
    for (const auto& [strength, width] : {std::pair{0.12f, 4.5f}, {0.25f, 2.4f}, {1.0f, 1.0f}}) { // It glows.
        g.setColour(colour.withAlpha(strength));
        g.fillPath(outlineOf(line, {width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded}));
    }
}
} // namespace

WavesOfTremolo wavesOf(const Tremolo& tremolo)
{
    constexpr int wavesInScreen = 2, pointsPerUnit = 4;
    constexpr double shortestTurn = 0.02; // Of a wave. The line of a hard one still has a slope that can be seen.
    const TremoloWave wave{.depth = tremolo.depth.value() / 100.0,
                           .shape = tremolo.shape.value() / 100.0,
                           .stereo = tremolo.stereo.value() / 100.0};
    const int steps = juce::roundToInt(roomForWaves.getWidth()) * pointsPerUnit;
    WavesOfTremolo all;
    for (int step = 0; step <= steps; ++step) {
        const auto across = static_cast<float>(step) / static_cast<float>(steps);
        const auto gains = gainsInWave(wave, wavesInScreen * static_cast<double>(across), shortestTurn);
        const auto pointAt = [&](float gain) { return roomForWaves.getRelativePoint(across, 1 - gain); };
        all.left.push_back(pointAt(gains.left));
        all.right.push_back(pointAt(gains.right));
    }
    return all;
}

std::shared_ptr<const PedalDesign> dinerTremolo()
{
    // The mixer keeps it while it is open, and the pictures go with it.
    static std::weak_ptr<const PedalDesign> inUse;
    if (auto design = inUse.lock())
        return design;

    using namespace PedalData;
    const juce::Point middleOfSwitch{26.0f, 26.0f}, middleOfLamp{7.0f, 8.0f};
    const juce::Point keyInItsPicture{7.0f, 7.0f}; // Where the room for its word begins.
    const juce::Colour lightEdge{0x80ffffff};
    PedalDesign design{
        .body = PedalPicture{{tremolobody_jpg, tremolobody_jpgSize}, {tremolobodymask_png, tremolobodymask_pngSize}},
        .cap = PedalPicture{{tremolocapupright_png, tremolocapupright_pngSize}, juce::Point{18.0f, 18.06f}},
        .switchUp = PedalPicture{{tremoloswitchup_png, tremoloswitchup_pngSize}, middleOfSwitch},
        .switchPressed = PedalPicture{{tremoloswitchpressed_png, tremoloswitchpressed_pngSize}, middleOfSwitch},
        .lampOn = PedalPicture{{tremololampon_png, tremololampon_pngSize}, middleOfLamp},
        .lampOff = PedalPicture{{tremololampoff_png, tremololampoff_pngSize}, middleOfLamp},
        .buttonOn = PedalPicture{{tremolosyncon_png, tremolosyncon_pngSize}, keyInItsPicture},
        .buttonOff = PedalPicture{{tremolosyncoff_png, tremolosyncoff_pngSize}, keyInItsPicture},
        .crossLetters = PedalLetters{.colour = juce::Colour{0xff10302a}, .edge = lightEdge},
        .sliderLetters = PedalLetters{.colour = juce::Colour{0xff10302a}, .edge = lightEdge},
        .litLetters = PedalLetters{.colour = juce::Colour{0xff3a0a2c}, .edge = juce::Colours::transparentBlack},
        .litWordHigher = 2.3f,
        .place = {66, 127, 34, 16}, // Not at the round end of its plate.
        .kind = {100, 127, 76, 16}, // Up to the other end. It moves on when the name of the place is longer.
        .remove = {430, 31, 24, 24},
        .onField = {20, 65, 106, 50},
        .onWord = {95, 83, 24, 16},
        .footSwitch = {47, 91},
        .lamp = {85, 91},
        .buttons = {{{187, 118, 56, 32}, {191, 124.5f, 48, 20}}},
    };
    for (const int slot : {215, 275, 335, 395}) {
        const auto middle = static_cast<float>(slot);
        design.sliders.push_back({.field = {slot - 30, 0, 60, 109},
                                  .lowest = {middle, 67.43f},
                                  .highest = {middle, 19.94f},
                                  .name = {slot - 28, 74, 56, 14},
                                  .value = {slot - 28, 88, 56, 17}});
    }

    design.neon = {PedalPicture{{tremoloneon_jpg, tremoloneon_jpgSize}, {tremoloneonmask_png, tremoloneonmask_pngSize}},
                   {4, 1, 472, 147},
                   {104, 1, 372, 147}};

    design.screen = {cornerOfScreenX, cornerOfScreenY, 90, 36};
    const PedalPicture lit{{tremoloscreenlit_png, tremoloscreenlit_pngSize}};
    const PedalPicture shine{{tremoloscreenshine_png, tremoloscreenshine_pngSize}};
    design.paintScreen = [lit, shine](juce::Graphics& g, const Effect& effect, const SoundNow&) {
        if (const auto* tremolo = std::get_if<Tremolo>(&effect); tremolo != nullptr && tremolo->isOn) {
            lit.draw(g, {cornerOfScreenX, cornerOfScreenY});
            const auto waves = wavesOf(*tremolo);
            drawWave(g, waves.right, juce::Colour{0xff6fe9ee});
            drawWave(g, waves.left, juce::Colour{0xffff6fd0});
        }
        shine.draw(g, {cornerOfScreenX, cornerOfScreenY});
    };
    design.paintName = [](juce::Graphics&) {}; // It is a neon tube too, and has the pictures of the pedal.

    const auto kept = std::make_shared<const PedalDesign>(std::move(design));
    inUse = kept;
    return kept;
}

} // namespace iconsequence::mixer
