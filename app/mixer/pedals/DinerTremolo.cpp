#include "DinerTremolo.h"
#include "synth/mix/TremoloEffect.h"

#include <PedalData.h>

#include <algorithm>

namespace iconsequence::mixer {

namespace diner_tremolo {
const juce::Rectangle<float> roomForWaves{44, 23.5f, 72, 21}; // The highest place is loud, and the lowest silent.
const juce::Rectangle<float> roomForSteps{44, 22.5f, 72, 21.5f};
constexpr int cornerOfScreenX = 35, cornerOfScreenY = 15;
const juce::Colour neonPink{0xffff6fd0};
const juce::Colour neonMint{0xff7df5c8};

juce::Path edgeOfGlass()
{
    juce::Path edge;
    edge.addRoundedRectangle(36.0f, 15.5f, 88.0f, 34.75f, 21.0f, 17.375f);
    return edge;
}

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

void drawStepBars(juce::Graphics& g, const Tremolo& tremolo, std::optional<int> playheadStep)
{
    const auto bars = stepBarsOf(tremolo);
    for (size_t index = 0; index < bars.size(); ++index) {
        const auto& step = bars[index];
        const bool isPlayhead = playheadStep && *playheadStep == static_cast<int>(index);
        const float corner = std::min(1.2f, step.bar.getWidth() * 0.35f);
        if (step.level == 0) {
            if (isPlayhead) {
                g.setColour(neonMint.withAlpha(0.28f));
                g.fillRoundedRectangle(step.bar.expanded(1.2f, 1.0f), corner + 0.8f);
                g.setColour(neonMint);
                g.fillRoundedRectangle(step.bar, corner);
            } else {
                g.setColour(neonPink.withAlpha(0.25f));
                g.fillRoundedRectangle(step.bar, corner);
            }
            continue;
        }
        const auto colour = isPlayhead ? neonMint : neonPink;
        g.setColour(colour.withAlpha(isPlayhead ? 0.20f : 0.14f));
        g.fillRoundedRectangle(step.bar.expanded(1.6f), corner + 1.2f);
        g.setColour(colour.withAlpha(isPlayhead ? 0.38f : 0.26f));
        g.fillRoundedRectangle(step.bar.expanded(0.75f), corner + 0.5f);
        g.setColour(colour);
        g.fillRoundedRectangle(step.bar, corner);
        g.setColour(juce::Colours::white.withAlpha(isPlayhead ? 0.50f : 0.35f));
        g.fillRoundedRectangle(step.bar.withHeight(std::min(1.5f, step.bar.getHeight())), corner);
    }
}
} // namespace diner_tremolo

WavesOfTremolo wavesOf(const Tremolo& tremolo)
{
    using namespace diner_tremolo;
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

std::vector<StepBarOfTremolo> stepBarsOf(const Tremolo& tremolo)
{
    using namespace diner_tremolo;
    const int count = stepCountOf(tremolo.patternLength);
    const float slotWidth = roomForSteps.getWidth() / static_cast<float>(count);
    const float widthOfBar = std::min(11.0f, slotWidth * 0.68f);
    std::vector<StepBarOfTremolo> all;
    all.reserve(static_cast<size_t>(count));
    for (int index = 0; index < count; ++index) {
        const int level = tremolo.stepLevels[static_cast<size_t>(index)].value();
        const float centreX = roomForSteps.getX() + (static_cast<float>(index) + 0.5f) * slotWidth;
        const float height = level == 0
                                 ? 1.4f
                                 : std::max(2.0f, roomForSteps.getHeight() * static_cast<float>(level) / 100.0f);
        all.push_back({{centreX - widthOfBar / 2.0f, roomForSteps.getBottom() - height, widthOfBar, height}, level});
    }
    return all;
}

std::shared_ptr<const PedalDesign> dinerTremolo()
{
    using namespace diner_tremolo;
    // The mixer keeps it while it is open, and the pictures go with it.
    static std::weak_ptr<const PedalDesign> inUse;
    if (auto design = inUse.lock())
        return design;

    using namespace PedalData;
    const juce::Point middleOfSwitch{26.0f, 26.0f}, middleOfLamp{7.0f, 8.0f};
    const juce::Point keyInItsPicture{7.0f, 7.5f}; // Where the room for its word begins.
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
        .buttons = {{{187, 120, 52, 29}, {190, 124.5f, 46, 20}},
                    {{240, 120, 52, 29},
                     {243, 124.5f, 46, 20},
                     PedalPicture{{tremolostepson_png, tremolostepson_pngSize}, keyInItsPicture},
                     PedalPicture{{tremolostepsoff_png, tremolostepsoff_pngSize}, keyInItsPicture}}},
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

    design.screen = {cornerOfScreenX, cornerOfScreenY, 89, 36};
    design.glass = edgeOfGlass();
    const PedalPicture lit{{tremoloscreenlit_png, tremoloscreenlit_pngSize}};
    const PedalPicture shine{{tremoloscreenshine_png, tremoloscreenshine_pngSize}};
    design.paintScreen = [lit, shine](juce::Graphics& g, const Effect& effect, const SoundNow& sound) {
        if (const auto* tremolo = std::get_if<Tremolo>(&effect); tremolo != nullptr && tremolo->isOn) {
            lit.draw(g, {cornerOfScreenX, cornerOfScreenY});
            if (tremolo->useSteps) {
                const juce::Graphics::ScopedSaveState withoutClip{g};
                g.reduceClipRegion(edgeOfGlass());
                drawStepBars(g, *tremolo, sound.tremoloStep);
            } else {
                const auto waves = wavesOf(*tremolo);
                drawWave(g, waves.right, juce::Colour{0xff6fe9ee});
                drawWave(g, waves.left, neonPink);
            }
        }
        shine.draw(g, {cornerOfScreenX, cornerOfScreenY});
    };
    design.paintName = [](juce::Graphics&) {}; // It is a neon tube too, and has the pictures of the pedal.

    const auto kept = std::make_shared<const PedalDesign>(std::move(design));
    inUse = kept;
    return kept;
}

} // namespace iconsequence::mixer
