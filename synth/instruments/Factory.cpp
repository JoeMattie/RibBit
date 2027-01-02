#include "synth/instruments/Factory.h"

#include <algorithm>
#include <array>
#include <initializer_list>
#include <utility>

namespace iconsequence {
namespace {

// FactoryOrderTest renders the recipes offline and prints the new indices if their order changes.
constexpr std::size_t kickOrder[]{
    9, 10, 12, 8, 29, 24, 7, 31, 3, 22, 13, 20, 28, 1, 32, 5, 26, 21, 6, 23, 27, 11, 18, 16, 4, 0, 15, 14, 2, 17,
    19, 25, 30};
constexpr std::size_t snareOrder[]{
    13, 31, 4, 1, 9, 23, 15, 24, 21, 17, 12, 26, 14, 22, 28, 8, 2, 5, 3, 29, 11, 33, 18, 6, 7, 20, 19, 30, 16, 25,
    0, 32, 10, 27};
constexpr std::size_t hatOrder[]{
    31, 13, 16, 21, 28, 2, 17, 4, 32, 12, 1, 0, 23, 5, 27, 19, 3, 22, 10, 24, 11, 15, 26, 18, 25, 29, 20, 9, 8,
    30, 6, 7, 14};
constexpr std::size_t crashOrder[]{
    36, 44, 34, 43, 35, 32, 37, 23, 31, 45, 46, 33, 8, 26, 12, 47, 7, 19, 25, 10, 1, 29, 16, 18, 4, 41, 11, 9, 0,
    3, 6, 38, 2, 5, 27, 13, 42, 22, 21, 28, 48, 17, 14, 30, 20, 24, 39, 15, 40};
constexpr std::size_t bassOrder[]{
    1, 72, 65, 78, 75, 39, 49, 47, 15, 67, 38, 40, 103, 64, 53, 25, 41, 102, 71, 99, 73, 74, 66, 83, 96, 3, 22,
    54, 68, 0, 51, 95, 70, 87, 86, 100, 97, 21, 2, 4, 34, 77, 20, 88, 63, 43, 85, 79, 69, 52, 48, 18, 82, 50, 84,
    32, 101, 61, 19, 104, 6, 98, 28, 29, 62, 59, 76, 31, 92, 30, 80, 45, 46, 89, 26, 55, 13, 93, 81, 8, 23, 24,
    58, 33, 10, 44, 9, 90, 105, 5, 16, 42, 91, 7, 27, 57, 12, 14, 60, 37, 36, 94, 17, 106, 11, 35, 56};
constexpr std::size_t leadOrder[]{
    98, 96, 21, 99, 91, 25, 93, 77, 16, 68, 24, 92, 69, 28, 103, 27, 41, 61, 64, 65, 42, 95, 50, 52, 6, 94, 9, 79,
    87, 17, 53, 66, 1, 76, 4, 15, 97, 67, 81, 23, 102, 35, 72, 33, 80, 71, 82, 110, 111, 105, 89, 74, 3, 100, 70,
    29, 37, 108, 75, 104, 60, 22, 101, 38, 32, 73, 2, 90, 13, 55, 86, 88, 26, 30, 78, 12, 34, 0, 44, 36, 5, 48,
    58, 57, 14, 83, 49, 109, 106, 45, 31, 84, 40, 10, 11, 63, 62, 43, 39, 46, 19, 47, 20, 18, 85, 107, 54, 7, 59,
    56, 51, 8, 112};
constexpr std::size_t padOrder[]{
    60, 65, 61, 69, 54, 57, 71, 8, 67, 3, 68, 45, 10, 2, 62, 56, 25, 15, 58, 27, 28, 51, 6, 64, 63, 53, 0, 18, 5,
    16, 59, 22, 70, 36, 39, 43, 33, 41, 52, 49, 44, 35, 23, 48, 37, 47, 30, 31, 9, 29, 17, 40, 72, 55, 42, 32, 21,
    66, 13, 20, 50, 14, 7, 46, 26, 34, 4, 74, 75, 11, 19, 38, 1, 12, 24, 73};

constexpr std::span<const std::size_t> orders[]{kickOrder, snareOrder, hatOrder, crashOrder, bassOrder, leadOrder, padOrder};

FactoryFolder folder(Family family, const char* name, std::vector<Preset> recipes,
                     std::initializer_list<std::string_view> additions)
{
    for (const auto& preset : builtInPresets())
        if (std::ranges::find(additions, preset.sound.name) != additions.end())
            recipes.push_back(preset);

    FactoryFolder result{name, {}};
    result.presets.reserve(recipes.size());
    for (auto index : orders[static_cast<std::size_t>(family)])
        result.presets.push_back(std::move(recipes.at(index)));
    return result;
}

} // namespace

std::span<const FactoryFolder> factoryFolders()
{
    static const std::array folders{
        folder(Family::kick, "Kick", factory::kick(), {"Kick"}),
        folder(Family::snare, "Snare", factory::snare(), {"Snare", "Clap"}),
        folder(Family::hat, "Hat", factory::hat(), {"Hat"}),
        folder(Family::crash, "Crash", factory::crash(), {"Cymbal"}),
        folder(Family::bass, "Bass", factory::bass(), {"Round Bass", "Buzz Bass", "Wobble Bass"}),
        folder(Family::lead, "Lead", factory::lead(),
               {"New Sound", "Square Lead", "Thin Lead", "Slide Lead", "Pluck", "Toy Bell", "Arcade Major",
                "Arcade Minor", "Laser"}),
        folder(Family::pad, "Pad", factory::pad(), {"Small Organ", "Slow Choir", "Major Pad", "Minor Pad"}),
    };
    return folders;
}

const std::vector<Preset>& factoryPresets(Family family)
{
    return factoryFolders()[static_cast<std::size_t>(family)].presets;
}

const Instrument& factoryDefault(Family family)
{
    const auto order = orders[static_cast<std::size_t>(family)];
    const auto position = std::ranges::find(order, 0) - order.begin();
    return factoryPresets(family).at(static_cast<std::size_t>(position)).sound;
}

} // namespace iconsequence
