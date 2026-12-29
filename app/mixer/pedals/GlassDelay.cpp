#include "GlassDelay.h"
#include "../EchoesOfDelay.h"

#include <PedalData.h>

#include <cmath>

namespace iconsequence::mixer {

namespace {
constexpr int cornerOfTubeX = 39, cornerOfTubeY = 23;
constexpr float middleOfTube = 48.32f;
constexpr float tubeBegin = 57.75f, tubeEnd = 118.5f; // Between these, a filament can be seen as a whole.
constexpr float perStep = 2.875f;
constexpr float shortest = 1; // A lower one could not be seen.
static_assert(tubeBegin + stepsInTube * perStep <= tubeEnd && tubeBegin + (stepsInTube + 1) * perStep > tubeEnd);

// Light gets weaker towards the outside, in rings that overlap. The widest comes first.
template <typename Function>
void forEachRing(float farthest, const Function& function)
{
    constexpr int rings = 5;
    for (int ring = rings; ring > 0; --ring)
        function(farthest * static_cast<float>(ring) / rings);
}

// How bright each filament of one side is, and in which colour.
struct Shine {
    juce::Colour bright, weak;
    const std::vector<float>* lights; // Null where nothing says how brightly each one shines, so all of them do.

    float lightOf(size_t echo) const
    {
        return lights == nullptr ? 1 : echo < lights->size() ? (*lights)[echo] : 0;
    }
    juce::Colour colourOf(const Filament& filament, float light) const
    {
        constexpr float weakest = 0.25f, inTheDark = 0.3f;
        return weak.interpolatedWith(bright, std::max(0.0f, (filament.strength - weakest) / (1 - weakest)))
            .withAlpha(inTheDark + (1 - inTheDark) * light);
    }
};

// For echoes that follow each other so quickly that nobody could see one beside the other.
void drawAsOneShape(juce::Graphics& g, const std::vector<Filament>& all, bool standUp, const Shine& shine)
{
    const float begin = all.front().x, end = all.back().x;
    const float halfOfGap = (all[1].x - begin) / 2;
    juce::ColourGradient colours{shine.colourOf(all.front(), shine.lightOf(0)), begin, 0,
                                 shine.colourOf(all.back(), shine.lightOf(all.size() - 1)), end, 0, false};
    juce::Path shape;
    shape.startNewSubPath(begin - halfOfGap, middleOfTube);
    for (size_t echo = 0; echo < all.size(); ++echo) {
        const auto& each = all[echo];
        shape.lineTo(each.x, middleOfTube + (standUp ? -each.height : each.height));
        if (echo > 0 && echo + 1 < all.size())
            colours.addColour((each.x - begin) / (end - begin), shine.colourOf(each, shine.lightOf(echo)));
    }
    shape.lineTo(end + halfOfGap, middleOfTube);
    shape.closeSubPath();
    g.setGradientFill(colours);
    g.fillPath(shape);
}

void drawFilaments(juce::Graphics& g, const std::vector<Filament>& all, bool standUp, const Shine& shine)
{
    constexpr float leastGlow = 0.05f, leastGap = 2;
    const juce::Colour glow{0xffffc83c};
    // Where echoes follow each other quickly, thinner ones still stand apart.
    const float gap = all.size() > 1 ? all[1].x - all[0].x : tubeEnd - tubeBegin;
    if (gap < leastGap)
        return drawAsOneShape(g, all, standUp, shine);
    const float width = std::min(4.0f, gap * 0.7f);
    for (size_t echo = 0; echo < all.size(); ++echo) {
        const auto& each = all[echo];
        const float light = shine.lightOf(echo);
        const juce::Rectangle<float> wire{each.x - width / 2, middleOfTube - (standUp ? each.height : 0), width,
                                          each.height};
        if (light > leastGlow) {
            g.setColour(glow.withAlpha(0.04f * light));
            forEachRing(3.0f, [&](float wider) {
                g.fillRoundedRectangle(wire.expanded(wider), width / 2 + wider);
            });
        }
        g.setColour(shine.colourOf(each, light));
        g.fillRoundedRectangle(wire, std::min(width, each.height) / 2);
    }
}

void drawEchoes(juce::Graphics& g, const Delay& delay, const std::optional<EchoLights>& lights)
{
    drawFilaments(g, filaments(delay, true), true,
                  {juce::Colour{0xffffff6e}, juce::Colour{0xffffad41}, lights ? &lights->left : nullptr});
    drawFilaments(g, filaments(delay, false), false,
                  {juce::Colour{0xffffffde}, juce::Colour{0xffffd682}, lights ? &lights->right : nullptr});
}
} // namespace

std::vector<Filament> filaments(const Delay& delay, bool isLeft)
{
    constexpr float tallestLeft = 20, tallestRight = 18;
    const float first = (isLeft ? tallestLeft : tallestRight) *
                        std::sqrt(static_cast<float>(delay.volume.value()) / 100);
    std::vector<Filament> all;
    for (int count = 1;; ++count) {
        const auto echo = echoOf(delay, isLeft, count);
        const float strength = std::sqrt(shareOfFirst(delay, echo.number));
        const Filament next{echo.steps, tubeBegin + static_cast<float>(echo.steps) * perStep, first * strength,
                            strength};
        if (next.x > tubeEnd || next.height < shortest)
            return all;
        all.push_back(next);
    }
}

std::shared_ptr<const PedalDesign> glassDelay()
{
    // The mixer keeps it while it is open, and the pictures go with it.
    static std::weak_ptr<const PedalDesign> inUse;
    if (auto design = inUse.lock())
        return design;

    using namespace PedalData;
    const juce::Point middleOfSwitch{26.0f, 25.99f}, middleOfLamp{7.0f, 7.99f}, cornerOfFace{6.0f, 4.4f};
    PedalDesign design{
        .body = PedalPicture{{delaybody_jpg, delaybody_jpgSize}, {delaybodymask_png, delaybodymask_pngSize}},
        .cap = PedalPicture{{delaycapupright_png, delaycapupright_pngSize}, juce::Point{18.0f, 17.91f}},
        .switchUp = PedalPicture{{delayswitchup_png, delayswitchup_pngSize}, middleOfSwitch},
        .switchPressed = PedalPicture{{delayswitchpressed_png, delayswitchpressed_pngSize}, middleOfSwitch},
        .lampOn = PedalPicture{{delaylampon_png, delaylampon_pngSize}, middleOfLamp},
        .lampOff = PedalPicture{{delaylampoff_png, delaylampoff_pngSize}, middleOfLamp},
        .buttonOn = PedalPicture{{delaypingon_png, delaypingon_pngSize}, cornerOfFace},
        .buttonOff = PedalPicture{{delaypingoff_png, delaypingoff_pngSize}, cornerOfFace},
        .litLetters = PedalLetters{.colour = juce::Colour{0xff281404}, .edge = juce::Colours::transparentBlack},
        .hasBoldLitButtons = true,
        .place = {66, 6, 34, 16},
        .kind = {100, 6, 74, 16}, // It moves on when the name of the place is longer.
        .remove = {470, 1, 36, 20},
        .onField = {46, 82, 82, 46},
        .onWord = {110, 94, 18, 16},
        .footSwitch = {72, 102.49f},
        .lamp = {101, 102.49f},
        .buttons = {{{395, 1, 66, 20}, {399, 7.4f, 58, 14}}}, // Ping-pong. The body has the chrome around it.
    };
    constexpr int fieldWidth = 60;
    for (int x = 128; x < 548; x += fieldWidth) {
        const juce::Rectangle field{x, 21, fieldWidth, 99};
        const auto middle = static_cast<float>(field.getCentreX());
        design.sliders.push_back({.field = field,
                                  .lowest = {middle, 81.28f},
                                  .highest = {middle, 33.79f},
                                  .name = field.withY(89).withHeight(14),
                                  .value = field.withY(102).withHeight(17)});
    }

    design.screen = {cornerOfTubeX, cornerOfTubeY, 100, 61};
    const PedalPicture frontOfTube{{delaytubefront_png, delaytubefront_pngSize}};
    design.paintScreen = [frontOfTube](juce::Graphics& g, const Effect& effect, const SoundNow& sound) {
        if (const auto* delay = std::get_if<Delay>(&effect); delay != nullptr && delay->isOn)
            drawEchoes(g, *delay, sound.echoes);
        frontOfTube.draw(g, {cornerOfTubeX, cornerOfTubeY});
    };

    design.glass.addRoundedRectangle(57.0f, 28.5f, 62.0f, 40.0f, 3.0f);

    const auto wider = [line = lineFrom({delayname_svg, delayname_svgSize})](float by) {
        constexpr float width = 1.3f;
        return outlineOf(line, {width + 2 * by, juce::PathStrokeType::curved, juce::PathStrokeType::rounded});
    };
    std::vector<juce::Path> light;
    forEachRing(3.2f, [&](float by) { light.push_back(wider(by)); });
    design.paintName = [light, line = wider(0)](juce::Graphics& g) {
        if (!g.clipRegionIntersects(light.front().getBounds().getSmallestIntegerContainer()))
            return;
        g.setColour(juce::Colour{0xff4fe8cc}.withAlpha(0.1f));
        for (const auto& ring : light)
            g.fillPath(ring);
        g.setColour(juce::Colour{0xffe9fffa});
        g.fillPath(line);
    };

    const auto kept = std::make_shared<const PedalDesign>(std::move(design));
    inUse = kept;
    return kept;
}

} // namespace iconsequence::mixer
