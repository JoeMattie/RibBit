#include "synth/instruments/Factory.h"

#include <algorithm>
#include <array>
#include <initializer_list>
#include <utility>

namespace iconsequence {
namespace {

// FactoryOrderTest renders the recipes offline and prints the new indices if their order changes.
constexpr std::size_t kickOrder[]{
    9, 42, 59, 54, 10, 12, 8, 29, 24, 44, 37, 7, 35, 49, 48, 31, 52, 3, 22, 36, 32, 13, 34, 62, 20, 46, 28, 50,
    51, 1, 63, 5, 26, 21, 6, 23, 39, 27, 57, 11, 33, 18, 43, 16, 4, 61, 0, 15, 58, 45, 14, 60, 40, 47, 56, 2,
    55, 41, 17, 19, 25, 38, 53, 30};
constexpr std::size_t snareOrder[]{
    44, 41, 53, 13, 32, 37, 31, 4, 47, 34, 48, 50, 1, 57, 9, 58, 23, 59, 15, 24, 52, 21, 17, 12, 38, 26, 14,
    60, 43, 54, 22, 36, 51, 28, 8, 45, 2, 46, 40, 5, 3, 29, 39, 11, 63, 55, 18, 35, 6, 7, 42, 33, 20, 56, 19,
    30, 49, 16, 25, 0, 61, 62, 10, 27};
constexpr std::size_t hatOrder[]{
    31, 13, 16, 21, 28, 2, 17, 4, 63, 12, 33, 1, 0, 23, 5, 32, 57, 37, 61, 27, 47, 19, 50, 3, 22, 34, 51, 10,
    41, 24, 53, 11, 15, 39, 26, 44, 18, 25, 35, 29, 52, 43, 42, 55, 59, 20, 9, 56, 45, 54, 46, 58, 38, 8, 40,
    30, 60, 48, 6, 7, 36, 14, 62, 49};
constexpr std::size_t crashOrder[]{
    36, 44, 34, 43, 35, 32, 61, 58, 37, 53, 23, 31, 45, 46, 55, 50, 33, 8, 26, 12, 47, 7, 19, 25, 62, 10, 1,
    29, 51, 16, 18, 4, 41, 11, 9, 0, 59, 3, 6, 38, 2, 5, 27, 49, 13, 42, 54, 22, 21, 28, 63, 17, 56, 14, 30,
    52, 20, 24, 48, 39, 15, 57, 60, 40};
constexpr std::size_t bassOrder[]{
    1, 71, 64, 77, 74, 39, 49, 47, 15, 66, 38, 40, 63, 53, 25, 102, 41, 101, 70, 98, 72, 73, 121, 65, 108, 120, 82,
    95, 133, 3, 22, 54, 135, 103, 67, 104, 0, 114, 51, 94, 69, 86, 115, 141, 85, 148, 99, 96, 21, 2, 4, 146, 132,
    34, 76, 20, 87, 62, 43, 84, 78, 109, 134, 131, 68, 52, 48, 155, 18, 81, 50, 83, 140, 32, 106, 100, 60, 113,
    145, 19, 157, 6, 110, 97, 28, 142, 130, 29, 119, 61, 150, 143, 58, 75, 31, 91, 123, 30, 105, 79, 45, 153, 46,
    88, 26, 129, 55, 13, 92, 136, 80, 8, 23, 138, 137, 127, 128, 24, 33, 147, 10, 44, 9, 107, 89, 139, 158, 112,
    117, 126, 5, 124, 16, 111, 149, 42, 151, 90, 152, 7, 116, 122, 27, 156, 154, 144, 57, 12, 14, 59, 37, 118, 36,
    93, 17, 125, 159, 11, 35, 56};
constexpr std::size_t leadOrder[]{
    95, 93, 21, 96, 88, 25, 90, 74, 16, 65, 24, 89, 66, 28, 99, 27, 38, 58, 61, 62, 39, 92, 47, 100, 49, 6,
    107, 91, 9, 76, 84, 104, 17, 109, 50, 63, 1, 73, 4, 15, 94, 64, 78, 115, 23, 69, 111, 33, 77, 68, 79, 122,
    86, 117, 71, 3, 97, 67, 29, 125, 72, 121, 57, 22, 105, 98, 35, 32, 70, 116, 2, 119, 87, 13, 52, 83, 85,
    110, 26, 30, 75, 12, 34, 108, 0, 41, 5, 45, 55, 54, 14, 80, 46, 126, 123, 106, 42, 102, 120, 101, 31, 81,
    37, 10, 11, 103, 60, 59, 40, 36, 43, 113, 19, 118, 44, 20, 18, 82, 124, 114, 51, 7, 56, 53, 48, 8, 112, 127};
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
