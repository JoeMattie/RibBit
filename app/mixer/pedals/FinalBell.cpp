#include "FinalBell.h"

#include <PedalData.h>

namespace iconsequence::mixer {

namespace {
void paintFight(juce::Graphics& g, const Effect& effect, const SoundNow& sound)
{
    if (!isSwitchedOn(effect)) {
        // The curved glass, including the bright rim at the top, is printed on the body.
        juce::Path glass;
        glass.startNewSubPath(31, 51);
        glass.quadraticTo(33, 35, 68, 36);
        glass.lineTo(112, 36);
        glass.quadraticTo(147, 35, 149, 51);
        glass.lineTo(149, 77);
        glass.quadraticTo(149, 94, 125, 94);
        glass.lineTo(55, 94);
        glass.quadraticTo(31, 94, 31, 77);
        glass.closeSubPath();
        g.setColour(juce::Colours::black);
        g.fillPath(glass);
        return;
    }

    const auto frame = sound.fight;
    if (frame.glow > 0 && g.clipRegionIntersects(bellMarquee)) {
        juce::ColourGradient glow{juce::Colour{0xffffdf68}.withAlpha(0.055f * static_cast<float>(frame.glow)),
                                  284, 26, juce::Colours::transparentBlack, 284, 4, false};
        g.setGradientFill(glow);
        g.fillRect(bellMarquee);
    }
    if (frame.punch == 0 || !g.clipRegionIntersects(bellRing))
        return;

    // Move the point where the gloves meet. Each sleeve stretches from its own shoulder.
    const auto design = finalBell();
    const auto sleeve = [&](int left, int right, int from, int to) {
        const juce::Graphics::ScopedSaveState save{g};
        g.reduceClipRegion(left, 60, right - left, 12);
        const auto scale = static_cast<float>(right - left) / static_cast<float>(to - from);
        g.addTransform(juce::AffineTransform::scale(scale, 1).translated(
            static_cast<float>(left) - scale * static_cast<float>(from), 0));
        design->body.draw(g, {});
    };
    sleeve(66, 84 + frame.punch, 66, 84);
    sleeve(84 + frame.punch, 96 + frame.punch, 84, 96);
    sleeve(96 + frame.punch, 111, 96, 111);
    if (frame.jump > 0) {
        const juce::Graphics::ScopedSaveState save{g};
        g.reduceClipRegion(82, 45 - frame.jump, 16, 14 + frame.jump);
        // Reveal the striped shirt below the referee's head as it rises.
        g.setColour(juce::Colour{0xff442351});
        g.fillRect(82, 59 - frame.jump, 16, frame.jump);
        g.setColour(juce::Colour{0xfffff3b9});
        for (int x = 84; x < 96; x += 4)
            g.fillRect(x, 59 - frame.jump, 2, frame.jump);
        g.reduceClipRegion(82, 45 - frame.jump, 16, 14);
        design->body.draw(g, {0, -static_cast<float>(frame.jump)});
    }
}
} // namespace

FightFrame Fight::follow(float level, Clock::time_point now)
{
    using namespace std::chrono_literals;
    constexpr float audible = 0.001f, punchLevel = 0.005f, jumpLevel = 0.1f;
    constexpr auto punchTime = 150ms;
    if (level > audible)
        litUntil = now + 450ms;
    if (level > punchLevel && level > previous * 1.6f && (!lastHit || now - *lastHit >= punchTime)) {
        lastHit = now;
        direction = -direction;
        jumps = level >= jumpLevel;
    }
    previous = level;
    FightFrame frame;
    if (now < litUntil)
        frame.glow = std::min(5, 1 + static_cast<int>((litUntil - now) / 20ms));
    if (lastHit && now - *lastHit < punchTime) {
        frame.punch = direction * 6;
        if (jumps)
            frame.jump = now - *lastHit < 100ms ? 5 : 3;
    }
    return frame;
}

std::shared_ptr<const PedalDesign> finalBell()
{
    static std::weak_ptr<const PedalDesign> inUse;
    if (auto design = inUse.lock())
        return design;

    using namespace PedalData;
    const juce::Point switchPoint{26.0f, 25.98f}, lampPoint{7.0f, 8.08f}, keyPoint{6.25f, 6.5f};
    PedalDesign design{
        .body = PedalPicture{{ringbody_png, ringbody_pngSize}},
        .shadow = PedalPicture{{ringshadow_png, ringshadow_pngSize}},
        .cap = PedalPicture{{ringcapupright_png, ringcapupright_pngSize}, juce::Point{18.0f, 17.89f}},
        .switchUp = PedalPicture{{ringswitchup_png, ringswitchup_pngSize}, switchPoint},
        .switchPressed = PedalPicture{{ringswitchpressed_png, ringswitchpressed_pngSize}, switchPoint},
        .lampOn = PedalPicture{{ringlampon_png, ringlampon_pngSize}, lampPoint},
        .lampOff = PedalPicture{{ringlampoff_png, ringlampoff_pngSize}, lampPoint},
        .litLetters = PedalLetters{.colour = juce::Colour{0xff18181c}, .edge = juce::Colours::transparentBlack},
        .hasBoldLitButtons = true,
        .place = {22, 127, 34, 15},
        .kind = {56, 127, 84, 15},
        .remove = {458, 54, 24, 24},
        .onField = {26, 83, 84, 44},
        .onWord = {87, 98, 22, 16},
        .switchTarget = juce::Rectangle<int>{28, 91, 70, 36},
        .footSwitch = {52.0f, 109.48f},
        .lamp = {82.0f, 106.83f},
        .saysWholeName = true,
        .buttons = {
            {.field = {206, 122, 54, 20},
             .face = {208.25f, 124.5f, 49.5f, 14.0f},
             .on = PedalPicture{{ringsyncon_png, ringsyncon_pngSize}, keyPoint},
             .off = PedalPicture{{ringsyncoff_png, ringsyncoff_pngSize}, keyPoint}},
            {.field = {268, 122, 86, 20},
             .face = {270.25f, 124.5f, 81.5f, 14.0f},
             .on = PedalPicture{{ringfollowon_png, ringfollowon_pngSize}, keyPoint},
             .off = PedalPicture{{ringfollowoff_png, ringfollowoff_pngSize}, keyPoint}},
        },
        .screen = bellRing.getUnion(bellMarquee),
        .paintScreen = paintFight,
        .paintName = [](juce::Graphics&) {}, // The marquee is part of the body.
    };
    for (int x = 201; x <= 441; x += 60) {
        const float middle = static_cast<float>(x);
        design.sliders.push_back({.field = {x - 30, 0, std::min(60, design.remove.getX() - x + 30), 108},
                                  .lowest = {middle, 86.69f},
                                  .highest = {middle, 47.68f},
                                  .name = {x - 28, 101, 56, 13},
                                  .value = {x - 28, 113, 56, 14}});
    }
    design.body.omitColumn(414, 60, 32, 397);
    design.shadow->omitColumn(457, 60);
    const auto kept = std::make_shared<const PedalDesign>(std::move(design));
    inUse = kept;
    return kept;
}

} // namespace iconsequence::mixer
