#include "SharkCompressor.h"

#include <PedalData.h>

#include <cmath>

namespace iconsequence::mixer {

namespace {
const juce::Rectangle<float> radarGlass{147.5f, 12.68f, 55.0f, 46.64f}; // Not round, because the pedal leans back.
const juce::Colour radarGreen{0xff39e58a};
const juce::Colour cream{0xfff4ecd2}, onPaint{0xc0141a0c}; // Letters on the green paint, and their edge.

// All of the radar in this share of the way to its outermost ring.
juce::Rectangle<float> aroundMiddle(float litTo)
{
    constexpr float outermost = 0.92f; // Of the glass. The rim would hide a ring at its very edge.
    return radarGlass.withSizeKeepingCentre(radarGlass.getWidth() * outermost * litTo,
                                            radarGlass.getHeight() * outermost * litTo);
}

// It stands still, or it would draw the eye for no reason.
void drawSweep(juce::Graphics& g)
{
    constexpr int parts = 12;
    constexpr float widthOfPart = 0.1f; // As an angle.
    for (int part = 0; part < parts; ++part) {
        const auto end = -widthOfPart * static_cast<float>(part);
        juce::Path wedge;
        wedge.addPieSegment(aroundMiddle(1), end - widthOfPart, end, 0);
        g.setColour(radarGreen.withAlpha(0.2f * (1 - static_cast<float>(part) / parts)));
        g.fillPath(wedge);
    }
}

void drawLight(juce::Graphics& g, float litTo)
{
    const auto area = aroundMiddle(litTo);
    if (area.getWidth() < 1)
        return;
    const auto middle = area.getCentre();
    juce::FillType light{juce::ColourGradient{juce::Colour{0xf08dffc0}, middle, juce::Colour{0x9022c86a},
                                              middle.translated(area.getWidth() / 2, 0), true}};
    light.transform = juce::AffineTransform::scale(1, area.getHeight() / area.getWidth(), middle.x, middle.y);
    g.setFillType(light);
    g.fillEllipse(area);
    g.setColour(radarGreen.withAlpha(0.25f));
    g.drawEllipse(area, 2.4f);
}

void drawRadar(juce::Graphics& g, float litTo)
{
    g.setColour(juce::Colour{0xff06251a});
    g.fillEllipse(radarGlass);
    drawSweep(g);
    drawLight(g, litTo);

    constexpr float thin = 0.6f;
    const auto all = aroundMiddle(1);
    g.setColour(radarGreen.withAlpha(0.7f));
    for (const float decibels : {3.0f, 6.0f, 12.0f})
        g.drawEllipse(aroundMiddle(radarReach(decibels)), thin);
    g.setColour(radarGreen.withAlpha(0.45f));
    g.fillRect(all.withSizeKeepingCentre(all.getWidth(), thin));
    g.fillRect(all.withSizeKeepingCentre(thin, all.getHeight()));

    // What the light finds on its way out.
    for (const auto& dot : {juce::Point{-0.14f, -0.2f}, {0.36f, -0.36f}, {-0.52f, 0.4f}, {0.5f, 0.62f}}) {
        const bool isLit = litTo >= dot.getDistanceFromOrigin();
        const auto size = isLit ? 4.0f : 3.0f;
        g.setColour(isLit ? juce::Colour{0xfff2fff8} : radarGreen.withAlpha(0.4f));
        g.fillEllipse(juce::Rectangle{size, size}.withCentre(all.getRelativePoint(0.5f + dot.x / 2, 0.5f + dot.y / 2)));
    }
}
} // namespace

float radarReach(float squashedDecibels)
{
    constexpr float firstRing = 3;
    if (squashedDecibels < firstRing)
        return std::max(0.0f, squashedDecibels) / firstRing / 3;
    return std::min(1.0f, (1 + std::log2(squashedDecibels / firstRing)) / 3); // Each ring is twice the one before.
}

std::shared_ptr<const PedalDesign> sharkCompressor()
{
    // The mixer keeps it while it is open, and the pictures go with it.
    static std::weak_ptr<const PedalDesign> inUse;
    if (auto design = inUse.lock())
        return design;

    using namespace PedalData;
    const juce::Point middleOfSwitch{26.0f, 26.0f}, middleOfLamp{7.0f, 8.0f}, cornerOfFace{6.0f, 6.0f};
    PedalDesign design{
        .body = PedalPicture{{compressorbody_jpg, compressorbody_jpgSize},
                             {compressorbodymask_png, compressorbodymask_pngSize}},
        .cap = PedalPicture{{compressorcapupright_png, compressorcapupright_pngSize}, juce::Point{18.0f, 18.06f}},
        .switchUp = PedalPicture{{compressorswitchup_png, compressorswitchup_pngSize}, middleOfSwitch},
        .switchPressed = PedalPicture{{compressorswitchpressed_png, compressorswitchpressed_pngSize}, middleOfSwitch},
        .lampOn = PedalPicture{{compressorlampon_png, compressorlampon_pngSize}, middleOfLamp},
        .lampOff = PedalPicture{{compressorlampoff_png, compressorlampoff_pngSize}, middleOfLamp},
        .letters = {.colour = juce::Colour{0xff15191d}, .edge = juce::Colour{0x90ffffff}}, // On metal.
        .titleLetters = PedalLetters{.colour = cream, .edge = onPaint},
        .litLetters = PedalLetters{.colour = juce::Colour{0xff1e1202}, .edge = juce::Colours::transparentBlack},
        .litWordHigher = -0.8f,
        .place = {88, 26, 46, 16},
        .kind = {88, 41, 46, 15},
        .remove = {615, 24, 24, 22},
        .onField = {142, 65, 70, 41},
        .onWord = {190, 85, 22, 16},
        .footSwitch = {164, 87},
        .lamp = {202, 76.5f},
        .buttons = {{{443, 104, 80, 34},
                     {447.0f, 109.0f, 72.0f, 22.5f},
                     PedalPicture{{compressorautoon_png, compressorautoon_pngSize}, cornerOfFace},
                     PedalPicture{{compressorautooff_png, compressorautooff_pngSize}, cornerOfFace}}},
    };
    constexpr int sliderCount = 7, fieldWidth = 57;
    for (int slider = 0; slider < sliderCount; ++slider) {
        const juce::Rectangle field{213 + slider * fieldWidth, 5, fieldWidth, 99};
        const float middle = 241.0f + static_cast<float>(slider * fieldWidth);
        design.sliders.push_back({.field = field,
                                  .lowest = {middle, 65.43f},
                                  .highest = {middle, 17.94f},
                                  .name = field.withY(73).withHeight(14),
                                  .value = field.withY(86).withHeight(17)});
    }

    design.screen = {147, 12, 56, 48};
    const PedalPicture shine{{compressorscreenshine_png, compressorscreenshine_pngSize}};
    design.paintScreen = [shine](juce::Graphics& g, const Effect& effect, const SoundNow& sound) {
        if (const auto* compressor = std::get_if<Compressor>(&effect); compressor != nullptr && compressor->isOn)
            drawRadar(g, radarReach(sound.squashed));
        shine.draw(g, {147, 12});
    };

    design.glass.addEllipse(radarGlass);
    design.hatch =
        PedalDesign::Hatch{.up = PedalPicture{{compressoreditup_png, compressoreditup_pngSize}},
                           .pressed = PedalPicture{{compressoreditpressed_png, compressoreditpressed_pngSize}},
                           .corner = {538, 103},
                           .field = {536, 104, 66, 34},
                           .face = {544, 109, 50, 23}};

    const PedalPicture name{{compressorname_png, compressorname_pngSize}};
    design.paintName = [name](juce::Graphics& g) { name.draw(g, {302.75f, 110.0f}); };

    design.body.omitColumn(498, 57, 104, 323);
    const auto kept = std::make_shared<const PedalDesign>(std::move(design));
    inUse = kept;
    return kept;
}

} // namespace iconsequence::mixer
