#include "TheBlack.h"

#include <PedalData.h>

namespace iconsequence::mixer {

namespace {
const juce::Rectangle window{24, 9, 112, 48};

struct Doors {
    PedalPicture light, left, right, shade;

    // From 0 for shut to 1. Then a little of each door can still be seen.
    void draw(juce::Graphics& g, float opened) const
    {
        constexpr float widest = 46;
        const auto aside = widest * opened;
        const auto corner = window.getPosition().toFloat();
        const juce::Graphics::ScopedSaveState asBefore{g};
        g.reduceClipRegion(window);
        if (aside > 0) // Or it would shine through where the doors meet, on a screen that is set to 125%.
            light.draw(g, corner);
        left.draw(g, corner.translated(-aside, 0));
        right.draw(g, corner.translated(window.toFloat().getWidth() / 2 + aside, 0));
        shade.draw(g, corner);
    }
};
} // namespace

std::shared_ptr<const PedalDesign> theBlack()
{
    // The mixer keeps it while it is open, and the pictures go with it.
    static std::weak_ptr<const PedalDesign> inUse;
    if (auto design = inUse.lock())
        return design;

    using namespace PedalData;
    const juce::Point middleOfSwitch{26.0f, 26.0f}, middleOfLamp{7.0f, 8.0f};
    PedalDesign design{
        .body = PedalPicture{{gatebody_jpg, gatebody_jpgSize}, {gatebodymask_png, gatebodymask_pngSize}},
        .cap = PedalPicture{{gatecapupright_png, gatecapupright_pngSize}, juce::Point{18.0f, 17.93f}},
        .switchUp = PedalPicture{{gateswitchup_png, gateswitchup_pngSize}, middleOfSwitch},
        .switchPressed = PedalPicture{{gateswitchpressed_png, gateswitchpressed_pngSize}, middleOfSwitch},
        .lampOn = PedalPicture{{gatelampon_png, gatelampon_pngSize}, middleOfLamp},
        .lampOff = PedalPicture{{gatelampoff_png, gatelampoff_pngSize}, middleOfLamp},
        .letters = {.colour = juce::Colour{0xffc9ccd1}},
        .place = {24, 111, 34, 12},
        .kind = {58, 111, 76, 12},
        .remove = {401, 28, 24, 24},
        .onField = {20, 64, 96, 43},
        .onWord = {89, 76, 24, 16},
        .footSwitch = {44, 85},
        .lamp = {80, 84},
    };
    for (const int slot : {184, 244, 304, 364}) {
        const auto middle = static_cast<float>(slot);
        design.sliders.push_back({.field = {slot - 30, 0, 60, 107},
                                  .lowest = {middle, 65.43f},
                                  .highest = {middle, 17.94f},
                                  .name = {slot - 28, 75, 56, 14},
                                  .value = {slot - 28, 88, 56, 17}});
    }

    design.screen = window;
    const Doors doors{PedalPicture{{gatelight_png, gatelight_pngSize}},
                      PedalPicture{{gatedoorleft_png, gatedoorleft_pngSize}},
                      PedalPicture{{gatedoorright_png, gatedoorright_pngSize}},
                      PedalPicture{{gatewindowshade_png, gatewindowshade_pngSize}}};
    design.paintScreen = [doors](juce::Graphics& g, const Effect& effect, const SoundNow& sound) {
        const auto* gate = std::get_if<Gate>(&effect);
        doors.draw(g, gate != nullptr && gate->isOn ? sound.opened : 0);
    };
    design.paintName = [name = PedalPicture{{gatename_png, gatename_pngSize}}](juce::Graphics& g) {
        name.draw(g, {208.5f, 109.5f});
    };

    const auto kept = std::make_shared<const PedalDesign>(std::move(design));
    inUse = kept;
    return kept;
}

} // namespace iconsequence::mixer
