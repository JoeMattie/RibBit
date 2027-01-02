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
    1, 71, 64, 77, 74, 39, 49, 47, 15, 66, 38, 40, 63, 53, 25, 41, 101, 70, 98, 72, 73, 65, 82, 95, 3, 22, 54, 67,
    0, 51, 94, 69, 86, 85, 99, 96, 21, 2, 4, 34, 76, 20, 87, 62, 43, 84, 78, 68, 52, 48, 18, 81, 50, 83, 32, 100,
    60, 19, 102, 6, 97, 28, 29, 61, 58, 75, 31, 91, 30, 79, 45, 46, 88, 26, 55, 13, 92, 80, 8, 23, 24, 33, 10, 44,
    9, 89, 103, 5, 16, 42, 90, 7, 27, 57, 12, 14, 59, 37, 36, 93, 17, 104, 11, 35, 56};
constexpr std::size_t leadOrder[]{
    95, 93, 21, 96, 88, 25, 90, 74, 16, 65, 24, 89, 66, 28, 99, 27, 38, 58, 61, 62, 39, 92, 47, 49, 6, 91, 9, 76,
    84, 17, 50, 63, 1, 73, 4, 15, 94, 64, 78, 23, 69, 33, 77, 68, 79, 101, 86, 71, 3, 97, 67, 29, 104, 72, 100,
    57, 22, 98, 35, 32, 70, 2, 87, 13, 52, 83, 85, 26, 30, 75, 12, 34, 0, 41, 5, 45, 55, 54, 14, 80, 46, 105, 102,
    42, 31, 81, 37, 10, 11, 60, 59, 40, 36, 43, 19, 44, 20, 18, 82, 103, 51, 7, 56, 53, 48, 8, 106};
constexpr std::size_t padOrder[]{
    8, 3, 10, 2, 25, 15, 27, 28, 6, 0, 18, 5, 16, 22, 23, 30, 31, 9, 29, 17, 32, 21, 13, 20, 14, 7, 26, 4, 34, 35,
    11, 19, 1, 12, 24, 33};
constexpr std::size_t arpOrder[]{
    34, 60, 51, 39, 35, 43, 28, 31, 47, 57, 1, 53, 45, 41, 50, 42, 19, 49, 36, 30, 32, 25, 59, 52, 38, 37, 58, 27,
    5, 2, 54, 62, 63, 33, 44, 10, 13, 17, 7, 15, 48, 26, 23, 4, 18, 46, 9, 22, 11, 21, 14, 61, 29, 16, 0, 6, 40,
    3, 56, 24, 20, 8, 55, 12};

constexpr std::span<const std::size_t> orders[]{
    kickOrder, snareOrder, hatOrder, crashOrder, bassOrder, leadOrder, padOrder, arpOrder};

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
               {"New Sound", "Square Lead", "Thin Lead", "Slide Lead", "Pluck", "Toy Bell", "Laser"}),
        folder(Family::pad, "Pad", factory::pad(), {"Small Organ", "Slow Choir", "Major Pad", "Minor Pad"}),
        folder(Family::arp, "Arp", factory::arp(), {"Arcade Major", "Arcade Minor"}),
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
