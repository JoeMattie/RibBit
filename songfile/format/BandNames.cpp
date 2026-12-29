#include "songfile/format/BandNames.h"

#include "core/model/Automation.h"
#include "core/model/EffectControls.h"

#include <algorithm>
#include <array>
#include <string>

namespace iconsequence {

namespace {

using Type = EqBand::Type;

struct OldName {
    std::size_t band;
    Type type;
    std::string_view name;
};

constexpr std::array oldNames{
    OldName{0, Type::lowShelf, "shelf"},
    OldName{0, Type::highPass, "pass"},
    OldName{Eq::bandCount - 1, Type::highShelf, "shelf"},
    OldName{Eq::bandCount - 1, Type::lowPass, "pass"},
};

constexpr std::string_view newNameOf(Type type)
{
    switch (type) {
    case Type::off: return "off";
    case Type::bell: return "bell";
    case Type::lowPass: return "low_pass";
    case Type::highPass: return "high_pass";
    case Type::bandPass: return "band_pass";
    case Type::lowShelf: return "low_shelf";
    case Type::highShelf: return "high_shelf";
    }
    return {};
}

constexpr std::array allTypes{Type::off, Type::bell, Type::lowPass, Type::highPass, Type::bandPass, Type::lowShelf,
    Type::highShelf};

std::optional<Type> withNewName(std::string_view name)
{
    const auto found = std::ranges::find(allTypes, name, newNameOf);
    return found == allTypes.end() ? std::nullopt : std::optional(*found);
}

const OldName* oldNameOf(Type type, std::size_t band)
{
    const auto found = std::ranges::find_if(
        oldNames, [&](const OldName& old) { return old.type == type && old.band == band; });
    return found == oldNames.end() ? nullptr : &*found;
}

/// Empty for any control but the type of a band.
std::optional<std::size_t> bandWithType(std::string_view control)
{
    const auto name = ControlName::from(control);
    if (!name || !name->isOfEffect() || name->kind != "eq")
        return std::nullopt;
    for (std::size_t band = 0; band < Eq::bandCount; ++band)
        if (name->setting == "band." + std::to_string(band + 1) + ".type")
            return band;
    return std::nullopt;
}

} // namespace

std::string_view nameInFile(Type type, std::size_t band)
{
    const OldName* old = oldNameOf(type, band);
    return old ? old->name : newNameOf(type);
}

std::optional<Type> typeFromFile(std::string_view name, std::size_t band)
{
    const auto old = std::ranges::find_if(
        oldNames, [&](const OldName& each) { return each.name == name && each.band == band; });
    return old == oldNames.end() ? withNewName(name) : std::optional(old->type);
}

bool isLaterType(Type type, std::size_t band)
{
    return type != Type::bell && !oldNameOf(type, band);
}

std::string_view wordInFile(std::string_view control, std::string_view word)
{
    const auto type = withNewName(word);
    const auto band = type ? bandWithType(control) : std::nullopt;
    return band ? nameInFile(*type, *band) : word;
}

std::string_view wordFromFile(std::string_view control, std::string_view word)
{
    const auto band = bandWithType(control);
    const auto type = band ? typeFromFile(word, *band) : std::nullopt;
    return type ? newNameOf(*type) : word;
}

bool isLaterWord(std::string_view control, std::string_view word)
{
    const auto type = withNewName(word);
    const auto band = type ? bandWithType(control) : std::nullopt;
    return band && isLaterType(*type, *band);
}

} // namespace iconsequence
