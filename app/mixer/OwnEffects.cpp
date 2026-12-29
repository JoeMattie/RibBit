#include "OwnEffects.h"
#include "../synth/ToText.h"
#include "core/model/EffectControls.h"

namespace iconsequence {

namespace {
template <size_t... kinds>
std::array<Effect, sizeof...(kinds)> oneOfEach(std::index_sequence<kinds...>)
{
    return {Effect{std::variant_alternative_t<kinds, Effect>{}}...};
}
} // namespace

std::unique_ptr<OwnEffects::List> OwnEffects::inMemory(const Effect&)
{
    return std::make_unique<OwnPresetsInMemoryOf<NamedEffect>>();
}

std::string OwnEffects::folderOf(const Effect& kind)
{
    const auto isOfIt = [&](const EffectControl& control) { return control.valueIn(kind).has_value(); };
    const auto found = std::ranges::find_if(effectControls(), isOfIt);
    if (found == effectControls().end())
        return {};
    const auto name = toText(std::string{found->kind}).replaceCharacter('_', ' '); // As in the song file.
    const auto isShort = name.length() <= 2;                                       // EQ
    return (isShort ? name.toUpperCase() : name.substring(0, 1).toUpperCase() + name.substring(1)).toStdString();
}

OwnEffects::OwnEffects(const ListFor& listFor)
{
    for (const auto& kind : oneOfEach(std::make_index_sequence<std::variant_size_v<Effect>>{}))
        lists.at(kind.index()) = std::holds_alternative<NoEffect>(kind) ? inMemory(kind) : listFor(kind);
}

} // namespace iconsequence
