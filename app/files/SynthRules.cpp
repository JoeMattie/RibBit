#include "SynthRules.h"

namespace iconsequence {

SoundRules soundRulesOf(std::span<const ControlInfo> controls)
{
    SoundRules rules;
    for (const auto& info : controls) {
        SettingRule rule{.id = std::string{info.id},
                         .lowest = info.lowest,
                         .highest = info.offAbove.value_or(info.highest),
                         .whole = info.scale == ControlScale::whole,
                         .canBeOff = info.offAbove.has_value(),
                         .choices = {},
                         .startingValue = toStore(info, info.defaultValue),
                         // Every control so far has been there from the start. One that comes later may need a value
                         // of its own here, so that older songs sound as they did.
                         .whenMissing = toStore(info, info.defaultValue)};
        for (const auto& choice : info.choices)
            rule.choices.emplace_back(choice.id);
        rules.settings.push_back(std::move(rule));
    }
    return rules;
}

} // namespace iconsequence
