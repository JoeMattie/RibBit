#include "WizardDistortion.h"

#include <PedalData.h>

namespace iconsequence::mixer {

namespace {
using WizardPoint = juce::Point<float>;

WizardPoint positionOf(BallPosition ball)
{
    constexpr std::array<WizardPoint, 3> contacts{{{76, 43}, {103, 39}, {92, 46}}};
    const float u = static_cast<float>(ball.progress) / 65535.0f;
    const WizardPoint target = contacts[ball.destination];
    const WizardPoint previous = contacts[(ball.destination + 2u) % contacts.size()];
    if (ball.leg == BallPosition::Leg::rail) {
        if (u < 0.8f)
            return {562 - 495 * u, 7 + 12 * std::pow(1 - u / 0.8f, 12.0f)};
        const float t = (u - 0.8f) * 5;
        return WizardPoint{166, 7} * (1 - t) + target * t + WizardPoint{0, 28 * t * (1 - t)};
    }
    if (ball.leg == BallPosition::Leg::drain)
        return previous * (1 - u) + WizardPoint{138, 94} * u;
    return previous * (1 - u) + target * u + WizardPoint{0, -36 * u * (1 - u)};
}

void drawSteelBall(juce::Graphics& g, WizardPoint centre)
{
    const juce::Rectangle<float> disc{centre.x - 5, centre.y - 5, 10, 10};
    g.setColour(juce::Colour{0x99060918});
    g.fillEllipse(disc.translated(0.7f, 1.4f).expanded(0.5f));
    juce::ColourGradient steel{juce::Colours::white, centre.translated(-1.6f, -2.2f),
        juce::Colour{0xff192338}, centre.translated(3, 3), true};
    steel.addColour(0.38, juce::Colour{0xffd7f1ff});
    steel.addColour(0.66, juce::Colour{0xff455574});
    steel.addColour(0.87, juce::Colour{0xff97adbe});
    g.setGradientFill(steel);
    g.fillEllipse(disc);
    g.setColour(juce::Colour{0xffe2f3ff});
    g.drawEllipse(disc, 0.65f);
}
} // namespace

std::shared_ptr<const PedalDesign> wizardDistortion()
{
    // The mixer keeps it while it is open, and the pictures go with it.
    static std::weak_ptr<const PedalDesign> inUse;
    if (auto design = inUse.lock())
        return design;

    using namespace PedalData;
    const juce::Point middleOfSwitch{26.0f, 26.03f}, middleOfLamp{7.0f, 7.88f};
    const juce::Point cornerOfFace{6.25f, 6.0f};
    PedalDesign design{
        .body = PedalPicture{{wizardbody_jpg, wizardbody_jpgSize}, {wizardbodymask_png, wizardbodymask_pngSize}},
        .cap = PedalPicture{{wizardcapupright_png, wizardcapupright_pngSize}, juce::Point{18.0f, 17.99f}},
        .switchUp = PedalPicture{{wizardswitchup_png, wizardswitchup_pngSize}, middleOfSwitch},
        .switchPressed = PedalPicture{{wizardswitchpressed_png, wizardswitchpressed_pngSize}, middleOfSwitch},
        .lampOn = PedalPicture{{wizardlampon_png, wizardlampon_pngSize}, middleOfLamp},
        .lampOff = PedalPicture{{wizardlampoff_png, wizardlampoff_pngSize}, middleOfLamp},
        .litLetters = PedalLetters{.colour = juce::Colour{0xff18181c}, .edge = juce::Colours::transparentBlack},
        .hasBoldLitButtons = true,
        .place = {12, 130, 34, 17},
        .kind = {46, 130, 92, 17},
        .remove = {573, 33, 24, 24},
        .onField = {26, 87, 72, 40},
        .onWord = {68, 108, 24, 16},
        .onWordAt = juce::Justification::centred,
        .footSwitch = {50.0f, 105.53f},
        .lamp = {80.0f, 106.38f},
        .saysWholeName = true,
        .buttons =
            {
                {.field = {146, 128, 50, 20},
                 .face = {148.25f, 131.0f, 45.5f, 14.0f},
                 .on = PedalPicture{{wizardrollon_png, wizardrollon_pngSize}, cornerOfFace},
                 .off = PedalPicture{{wizardrolloff_png, wizardrolloff_pngSize}, cornerOfFace}},
                {.field = {196, 128, 56, 20},
                 .face = {198.25f, 131.0f, 51.5f, 14.0f},
                 .on = PedalPicture{{wizardshooton_png, wizardshooton_pngSize}, cornerOfFace},
                 .off = PedalPicture{{wizardshootoff_png, wizardshootoff_pngSize}, cornerOfFace}},
                {.field = {260, 128, 50, 20},
                 .face = {262.25f, 131.0f, 45.5f, 14.0f},
                 .on = PedalPicture{{wizardsyncon_png, wizardsyncon_pngSize}, cornerOfFace},
                 .off = PedalPicture{{wizardsyncoff_png, wizardsyncoff_pngSize}, cornerOfFace}},
            },
    };
    constexpr int sliderCount = 7, fieldWidth = 57;
    for (int slider = 0; slider < sliderCount; ++slider) {
        const juce::Rectangle field{174 + slider * fieldWidth, 0, fieldWidth, 112};
        const float middle = 203.0f + static_cast<float>(slider * fieldWidth);
        design.sliders.push_back({.field = field,
                                  .lowest = {middle, 76.7f},
                                  .highest = {middle, 32.6f},
                                  .name = field.withY(80).withHeight(14),
                                  .value = field.withY(92).withHeight(16)});
    }

    design.screen = {40, 0, 530, 101};
    const PedalPicture red{{wizardbumperredlit_png, wizardbumperredlit_pngSize}};
    const PedalPicture blue{{wizardbumperbluelit_png, wizardbumperbluelit_pngSize}};
    const PedalPicture yellow{{wizardbumperyellowlit_png, wizardbumperyellowlit_pngSize}};
    design.paintScreen = [red, blue, yellow](juce::Graphics& g, const Effect& effect, const SoundNow& sound) {
        const auto* distortion = std::get_if<Distortion>(&effect);
        if (distortion == nullptr || !distortion->isOn || distortion->ball != Distortion::Ball::shoot)
            return;
        if (sound.bumpers[0] > 0.0f)
            red.draw(g, {44.0f, 11.0f}, sound.bumpers[0]);
        if (sound.bumpers[1] > 0.0f)
            blue.draw(g, {88.0f, 5.0f}, sound.bumpers[1]);
        if (sound.bumpers[2] > 0.0f)
            yellow.draw(g, {70.0f, 36.0f}, sound.bumpers[2]);
        for (auto it = sound.balls.begin(); it != sound.balls.end(); ++it) {
            if (it->leg == BallPosition::Leg::absent)
                continue;
            auto centre = positionOf(*it);
            // Chord notes share a clock. Spread them on the rail, meeting again at the collision.
            const bool onRail = it->leg == BallPosition::Leg::rail;
            const auto together = std::count_if(sound.balls.begin(), it, [&](BallPosition other) {
                return other.leg == it->leg && other.progress == it->progress
                    && (onRail || other.destination == it->destination);
            });
            const float u = static_cast<float>(it->progress) / 65535.0f;
            const float spacing = onRail ? 9.0f : 3.0f;
            centre.x += spacing * static_cast<float>(together) * (4 * u * (1 - u));
            drawSteelBall(g, centre);
        }
    };
    const PedalPicture name{{wizardname_png, wizardname_pngSize}};
    design.paintName = [name](juce::Graphics& g) { name.draw(g, {330.75f, 126.05f}); };

    design.body.omitColumn(516, 57);
    const auto kept = std::make_shared<const PedalDesign>(std::move(design));
    inUse = kept;
    return kept;
}

} // namespace iconsequence::mixer
