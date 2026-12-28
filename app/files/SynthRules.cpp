#include "SynthRules.h"

#include "synth/instruments/OldChords.h"

#include <utility>

namespace iconsequence {

SoundRules soundRulesOf(std::span<const ControlInfo> controls)
{
    SoundRules rules;
    for (const auto& info : controls) {
        SettingRule rule{.id = std::string{info.id},
                         .lowest = lowestNumber(info),
                         .highest = highestNumber(info),
                         .whole = info.scale == ControlScale::whole,
                         .canBeOff = canBeOff(info),
                         .ofWholeSound = info.ofWholeSound,
                         .leftOutUnlessChanged = info.cameLater,
                         .ofArpeggiator = isOfArpeggiator(info.control),
                         .choices = {},
                         .startingValue = toStore(info, info.defaultValue),
                         // With the default of every control so far, older songs sound as they did. One that comes
                         // later may need a value of its own here.
                         .whenMissing = toStore(info, info.defaultValue)};
        for (const auto& choice : info.choices)
            rule.choices.emplace_back(choice.id);
        rules.settings.push_back(std::move(rule));
        if (info.control == Control::waveform)
            for (std::size_t index = 0; index < info.choices.size(); ++index)
                (hasWidth(static_cast<Waveform>(index)) ? rules.wavesWithWidth : rules.wavesWithoutWidth)
                    .emplace_back(info.choices[index].id);
    }
    rules.bringSoundUpToDate = [](Instrument sound) { return broughtUpToDate(std::move(sound)); };
    rules.bringSongUpToDate = [](Song song) { return broughtUpToDate(std::move(song)); };
    rules.soundsDifferentNow = movesMoreThanRoll;
    return rules;
}

} // namespace iconsequence
