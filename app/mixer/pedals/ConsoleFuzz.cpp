#include "ConsoleFuzz.h"

#include <PedalData.h>

namespace iconsequence::mixer {

namespace {
// Four rows have no room for fields as high as those of other pedals. Each is as wide as its name, its slot and its
// amount together, and the first one reaches up over the ring.
std::vector<PedalDesign::Slider> rowsOfConsole()
{
    constexpr int top = 41, height = 19, higherAtTop = 14, rowCount = 4;
    constexpr float slotInRow = 10.4f;
    std::vector<PedalDesign::Slider> rows;
    for (int row = 0; row < rowCount; ++row) {
        const juce::Rectangle<int> field{160, top + (row - 1) * height, 228, height};
        const float slot = static_cast<float>(field.getY()) + slotInRow;
        rows.push_back({.field = row == 0 ? field.withTop(field.getY() - higherAtTop) : field,
                        .lowest = {219.5f, slot},
                        .highest = {318.5f, slot},
                        .name = {160, field.getY() + 3, 46, 13},
                        .value = {331, field.getY() + 1, 53, 17},
                        .nameAt = juce::Justification::centredRight,
                        .valueAt = juce::Justification::centredLeft});
    }
    return rows;
}
} // namespace

std::shared_ptr<const PedalDesign> consoleFuzz()
{
    // The mixer keeps it while it is open, and the pictures go with it.
    static std::weak_ptr<const PedalDesign> inUse;
    if (auto design = inUse.lock())
        return design;

    using namespace PedalData;
    const juce::Point middleOfLamp{7.0f, 7.9f};
    PedalDesign design{
        .body = PedalPicture{{fuzzbody_jpg, fuzzbody_jpgSize}, {fuzzbodymask_png, fuzzbodymask_pngSize}},
        .lampOn = PedalPicture{{fuzzlampon_png, fuzzlampon_pngSize}, middleOfLamp},
        .lampOff = PedalPicture{{fuzzlampoff_png, fuzzlampoff_pngSize}, middleOfLamp},
        .lyingCap = PedalPicture{{fuzzcaplying_png, fuzzcaplying_pngSize}, juce::Point{17.9f, 17.9f}},
        .place = {14, 131, 34, 16},
        .kind = {48, 131, 76, 16},
        .remove = {431, 28, 24, 24},
        .onField = {8, 84, 94, 44},
        .lamp = {260, 120.4f},
        .slideSwitch = PedalDesign::SlideSwitch{.on = PedalPicture{{fuzzswitchon_png, fuzzswitchon_pngSize}},
                                                .off = PedalPicture{{fuzzswitchoff_png, fuzzswitchoff_pngSize}},
                                                .corner = {25, 85},
                                                .onWord = {12, 90, 17, 16},
                                                .offWord = {80, 90, 18, 16},
                                                .lampField = {253, 112, 14, 15},
                                                .wordOfLamp = {265, 114, 20, 13}},
        .sliders = rowsOfConsole(),
    };

    design.screen = {10, 37, 91, 49};
    design.paintScreen = [lit = PedalPicture{{fuzzscreenon_png, fuzzscreenon_pngSize}},
                          dark = PedalPicture{{fuzzscreenoff_png, fuzzscreenoff_pngSize}},
                          corner = design.screen.getPosition().toFloat()](juce::Graphics& g, const Effect& effect,
                                                                          const SoundNow&) {
        (isSwitchedOn(effect) ? lit : dark).draw(g, corner);
    };
    design.paintName = [name = PedalPicture{{fuzzname_png, fuzzname_pngSize}}](juce::Graphics& g) {
        name.draw(g, {220.75f, 99});
    };

    const auto kept = std::make_shared<const PedalDesign>(std::move(design));
    inUse = kept;
    return kept;
}

} // namespace iconsequence::mixer
