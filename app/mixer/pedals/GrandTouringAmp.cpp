#include "GrandTouringAmp.h"
#include "PedalGauge.h"

#include <PedalData.h>

namespace iconsequence::mixer {

namespace {
// Letters of light on black glass. With the effect off, they are dim and do not glow.
void drawOnGlass(juce::Graphics& g, const juce::String& words, juce::Rectangle<int> glass, bool isOn)
{
    constexpr float size = 9.75f;
    constexpr int inOneLine = 1;
    const auto place = glass.toFloat();
    juce::GlyphArrangement letters;
    letters.addFittedText(look::font::heading().withPointHeight(size), words, place.getX(), place.getY(),
                          place.getWidth(), place.getHeight(), juce::Justification::centred, inOneLine);
    const juce::Colour lit{0xffffba58}, dim{0xff70522a};
    if (isOn) {
        juce::Path outline;
        letters.createPath(outline);
        for (const auto& [strength, width] : {std::pair{0.10f, 3.5f}, {0.14f, 2.2f}, {0.20f, 1.0f}}) {
            g.setColour(lit.withAlpha(strength));
            g.fillPath(outlineOf(outline, {width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded}));
        }
    }
    g.setColour(isOn ? lit : dim);
    letters.draw(g);
}
} // namespace

std::shared_ptr<const PedalDesign> grandTouringAmp()
{
    // The mixer keeps it while it is open, and the pictures go with it.
    static std::weak_ptr<const PedalDesign> inUse;
    if (auto design = inUse.lock())
        return design;

    using namespace PedalData;
    using File = PedalPicture::File;
    PedalDesign design{
        .body = PedalPicture{{ampbody_jpg, ampbody_jpgSize}, {ampbodymask_png, ampbodymask_pngSize}},
        .cap = PedalPicture{{ampcapupright_png, ampcapupright_pngSize}, juce::Point{18.0f, 18.06f}},
        .lampOn = PedalPicture{{amplampon_png, amplampon_pngSize}},
        .lampOff = PedalPicture{{amplampoff_png, amplampoff_pngSize}},
        .letters = {.colour = juce::Colour{0xff0a0b0d}, .edge = juce::Colour{0x90ffffff}}, // On the steel.
        .titleLetters = PedalLetters{},
        .switchLetters = PedalLetters{},
        .remove = {488, 15, 24, 24},
        .onField = {487, 42, 34, 74},
        .onWord = {99, 34, 29, 16},
        .onWordAt = juce::Justification::centred,
        .lamp = {99, 11},
        .light = {99, 11, 29, 39},
    };
    constexpr int fieldWidth = 57;
    for (int i = 0; i < 6; ++i) {
        const int x = 144 + i * fieldWidth;
        const auto slot = static_cast<float>(x + 29);
        // Sweet spot needs extra width so the automation edge stays clear of its letters.
        const int left = i == 3 ? x - 4 : i == 4 ? x + 5 : x;
        const int right = i == 2 ? x + fieldWidth - 4 : i == 3 ? x + fieldWidth + 5 : x + fieldWidth;
        const juce::Rectangle field{left, 0, right - left, 107};
        const int labelHalf = i == 3 ? 33 : i == 2 || i == 4 ? 23 : 28;
        const int labelLeft = juce::roundToInt(slot) - labelHalf;
        design.sliders.push_back({.field = field,
                                  .lowest = {slot, 65.43f},
                                  .highest = {slot, 17.94f},
                                  .name = {labelLeft, 75, 2 * labelHalf, 14},
                                  .value = {labelLeft, 88, 2 * labelHalf, 17}});
    }

    PedalDesign::Lever lever{.corner = {486, 33}, .plate = {487, 44, 25, 72}, .way = 27};
    for (const File& png : {File{amplever0_png, amplever0_pngSize}, File{amplever1_png, amplever1_pngSize},
                            File{amplever2_png, amplever2_pngSize}, File{amplever3_png, amplever3_pngSize},
                            File{amplever4_png, amplever4_pngSize}})
        lever.pictures.emplace_back(png);
    design.lever = std::move(lever);

    const juce::Rectangle glass{47, 66, 78, 26};
    const PedalPicture shine{{ampscreenshine_png, ampscreenshine_pngSize}};
    design.list = PedalDesign::ListScreen{
        .field = {27, 58, 117, 37},
        .glass = glass,
        .back = {.up = PedalPicture{{amparrowupleft_png, amparrowupleft_pngSize}},
                 .pressed = PedalPicture{{amparrowpressedleft_png, amparrowpressedleft_pngSize}},
                 .corner = {26, 56},
                 .field = {27, 58, 20, 37}},
        .next = {.up = PedalPicture{{amparrowupright_png, amparrowupright_pngSize}},
                 .pressed = PedalPicture{{amparrowpressedright_png, amparrowpressedright_pngSize}},
                 .corner = {119, 56},
                 .field = {125, 58, 19, 37}},
        .paintName =
            [glass, shine](juce::Graphics& g, const juce::String& name, bool isOn) {
                drawOnGlass(g, name, glass, isOn);
                shine.draw(g, glass.getPosition().toFloat());
            },
    };

    design.gauge = {38, 11, 45, 31}; // All that the needle can reach.
    design.screen = design.gauge;
    const PedalGauge gauge{.middle = {60.5f, 29.75f}, .height = 0.84f, .toTip = 20, .dial = ampDial};
    const PedalPicture hub{{amphub_png, amphub_pngSize}, juce::Point{7.0f, 7.0f}};
    design.paintScreen = [gauge, hub](juce::Graphics& g, const Effect&, const SoundNow& sound) {
        gauge.drawNeedle(g, sound.needle);
        hub.draw(g, gauge.middle);
    };
    // It has some of the leather around its letters, so it fits only here.
    design.paintName = [name = PedalPicture{{ampname_png, ampname_pngSize}}](juce::Graphics& g) {
        name.draw(g, {219, 112});
        g.setFont(look::font::label());
        drawOnPedal(g, PedalLetters{}, "Amp", {30, 120, 60, 16}, juce::Justification::centredLeft);
    };

    const auto kept = std::make_shared<const PedalDesign>(std::move(design));
    inUse = kept;
    return kept;
}

} // namespace iconsequence::mixer
