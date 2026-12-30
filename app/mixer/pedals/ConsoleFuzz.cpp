#include "ConsoleFuzz.h"

#include <PedalData.h>

#include <array>

namespace iconsequence::mixer {

namespace {
// Six horizontal sliders sit in two columns of three rows inside the glossy oval: Drive, Fuzz, Octave on the left,
// then Tone, Starve, Volume on the right. Each field spans its name, slot and value.
std::vector<PedalDesign::Slider> rowsOfConsole()
{
    struct Column {
        int fieldX, fieldWidth, nameX, valueX, valueWidth;
        float lowestX, highestX;
    };
    struct Row {
        int fieldY, fieldHeight, nameY, nameHeight, valueY, valueHeight;
        float slotY;
    };
    constexpr std::array<Column, 2> columns{{
        {.fieldX = 150, .fieldWidth = 174, .nameX = 150, .valueX = 279, .valueWidth = 45, .lowestX = 206.5f, .highestX = 265.5f},
        {.fieldX = 326, .fieldWidth = 184, .nameX = 326, .valueX = 455, .valueWidth = 54, .lowestX = 382.5f, .highestX = 441.5f},
    }};
    constexpr std::array<Row, 3> rows{{
        {.fieldY = 23, .fieldHeight = 22, .nameY = 27, .nameHeight = 14, .valueY = 25, .valueHeight = 18, .slotY = 34.0f},
        {.fieldY = 45, .fieldHeight = 23, .nameY = 50, .nameHeight = 13, .valueY = 48, .valueHeight = 17, .slotY = 56.5f},
        {.fieldY = 68, .fieldHeight = 22, .nameY = 72, .nameHeight = 14, .valueY = 70, .valueHeight = 18, .slotY = 79.0f},
    }};
    constexpr int nameWidth = 43;

    std::vector<PedalDesign::Slider> sliders;
    sliders.reserve(columns.size() * rows.size());
    for (const auto& column : columns)
        for (const auto& row : rows)
            sliders.push_back({.field = {column.fieldX, row.fieldY, column.fieldWidth, row.fieldHeight},
                               .lowest = {column.lowestX, row.slotY},
                               .highest = {column.highestX, row.slotY},
                               .name = {column.nameX, row.nameY, nameWidth, row.nameHeight},
                               .value = {column.valueX, row.valueY, column.valueWidth, row.valueHeight},
                               .nameAt = juce::Justification::centredRight,
                               .valueAt = juce::Justification::centredLeft});
    return sliders;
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
        .lyingCap = PedalPicture{{fuzzcaplying_png, fuzzcaplying_pngSize}, juce::Point{18.08f, 18.0f}},
        .place = {14, 131, 34, 16},
        .kind = {48, 131, 76, 16},
        .remove = {524, 16, 24, 24},
        .onField = {8, 84, 94, 44},
        .lamp = {312.0f, 120.4f},
        .slideSwitch = PedalDesign::SlideSwitch{.on = PedalPicture{{fuzzswitchon_png, fuzzswitchon_pngSize}},
                                                .off = PedalPicture{{fuzzswitchoff_png, fuzzswitchoff_pngSize}},
                                                .corner = {25, 85},
                                                .onWord = {12, 90, 17, 16},
                                                .offWord = {80, 90, 18, 16},
                                                .lampField = {305, 112, 14, 15},
                                                .wordOfLamp = {321, 114, 20, 13}},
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
        name.draw(g, {272.75f, 99.0f});
    };

    const auto kept = std::make_shared<const PedalDesign>(std::move(design));
    inUse = kept;
    return kept;
}

} // namespace iconsequence::mixer
