#include "Bubbler.h"

#include <PedalData.h>

#include <cmath>
#include <numbers>

namespace iconsequence::mixer {

namespace {
void neonTubes(juce::Graphics& g, float glow)
{
    juce::Path tubes;
    for (float radius : {38.0f, 44.0f, 50.0f}) {
        tubes.startNewSubPath(163, 57 - radius);
        tubes.lineTo(77, 57 - radius);
        tubes.addCentredArc(77, 57, radius + 7, radius, 0, 0, -std::numbers::pi_v<float>);
        tubes.lineTo(163, 57 + radius);
    }
    g.setColour(juce::Colour{0xfffff5bc}.withAlpha(0.22f * glow));
    g.strokePath(tubes, juce::PathStrokeType{7});
    g.setColour(juce::Colours::white.withAlpha(0.8f * glow));
    g.strokePath(tubes, juce::PathStrokeType{1.6f});
}

void turntable(juce::Graphics& g, const Effect& effect, const SoundNow& sound)
{
    const auto& vinyl = std::get<Vinyl>(effect);
    const auto& record = sound.record;
    if (!vinyl.isOn || record.glow <= 0)
        return;

    neonTubes(g, record.glow);
    const float angle = static_cast<float>(record.angle);
    const float warp = static_cast<float>(vinyl.warp.value()) / 100;
    const float y = 55.5f + 2.5f * warp * std::sin(angle);
    const float scale = 0.87f + 0.08f * warp * std::cos(angle);

    // Keep the reflections under the pickup and arm.
    const juce::Graphics::ScopedSaveState save{g};
    g.excludeClipRegion({100, 65, 12, 9});
    g.excludeClipRegion({109, 61, 12, 7});
    juce::Path grooves;
    for (float radius = 13; radius <= 30; radius += 2) {
        const float start = angle + radius * 0.018f;
        grooves.addCentredArc(86, y, radius, radius * scale, 0, start, start + 0.55f, true);
        grooves.addCentredArc(86, y, radius, radius * scale, 0, start + 3, start + 3.25f, true);
    }
    g.setColour(juce::Colour{0xffbafaff}.withAlpha(0.7f * record.glow));
    g.strokePath(grooves, juce::PathStrokeType{1});
    g.setColour(juce::Colour{0xffffe7aa}.withAlpha(record.glow));
    g.fillEllipse(84.5f + 6 * std::sin(angle), y - 1.5f - 6 * scale * std::cos(angle), 3, 3);
}
} // namespace

std::shared_ptr<const PedalDesign> bubbler()
{
    static std::weak_ptr<const PedalDesign> inUse;
    if (auto design = inUse.lock())
        return design;

    using namespace PedalData;
    const PedalPicture name{{vinylname_png, vinylname_pngSize}};
    const PedalLetters ink{juce::Colour{0xff18181c}, juce::Colours::transparentBlack};
    PedalDesign design{
        .body = PedalPicture{{vinylbody_png, vinylbody_pngSize}},
        .shadow = PedalPicture{{vinylshadow_png, vinylshadow_pngSize}},
        .cap = PedalPicture{{vinylcapupright_png, vinylcapupright_pngSize}, {18.0f, 17.94f}},
        .letters = ink,
        .titleLetters = PedalLetters{},
        .crossLetters = ink,
        .switchLetters = PedalLetters{},
        .hasBoldLitButtons = true,
        .place = {84, 120, 30, 17},
        .kind = {114, 120, 70, 17},
        .remove = {474, 31, 24, 24},
        .onField = {184, 105, 58, 27},
        .onWord = {190, 111, 46, 15},
        .switchTarget = juce::Rectangle<int>{188, 109, 50, 20},
        .powerKey = PedalDesign::PicturesOfButton{PedalPicture{{vinylonon_png, vinylonon_pngSize}},
                                                  PedalPicture{{vinylonoff_png, vinylonoff_pngSize}}},
        .buttons = {
            {.field = {244, 109, 60, 20},
             .face = {246.25f, 111.75f, 55.5f, 13.75f},
             .on = PedalPicture{{vinylstopon_png, vinylstopon_pngSize}, {6.25f, 6.75f}},
             .off = PedalPicture{{vinylstopoff_png, vinylstopoff_pngSize}, {6.25f, 6.75f}}},
        },
        .screen = {10, 2, 157, 116},
        .paintScreen = turntable,
        .paintName = [name](juce::Graphics& g) { name.draw(g, {327.38f, 111.88f}); },
    };
    for (int x = 214; x <= 454; x += 60) {
        const float middle = static_cast<float>(x);
        design.sliders.push_back({.field = {x - 30, 0, std::min(60, design.remove.getX() - x + 30), 108},
                                  .lowest = {middle, 67.19f},
                                  .highest = {middle, 19.7f},
                                  .name = {x - 28, 76, 56, 13},
                                  .value = {x - 28, 88, 56, 14}});
    }
    design.body.omitColumn(414, 60);
    design.shadow->omitColumn(414, 60);
    const auto kept = std::make_shared<const PedalDesign>(std::move(design));
    inUse = kept;
    return kept;
}

} // namespace iconsequence::mixer
