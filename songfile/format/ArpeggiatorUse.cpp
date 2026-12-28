#include "songfile/format/ArpeggiatorUse.h"

#include <string>
#include <string_view>
#include <variant>

namespace iconsequence {

namespace {

constexpr std::string_view arpeggiatorSwitch = "arpeggio";

/// Also for a value that only a newer app has.
bool isOnValue(const ControlValue& value)
{
    return value != ControlValue(std::string(settingIsOff));
}

bool isArpOn(const ControlValues& settings)
{
    const auto setting = settings.find(std::string(arpeggiatorSwitch));
    return setting != settings.end() && isOnValue(setting->second);
}

} // namespace

ArpeggiatorUse::ArpeggiatorUse(const Song& song)
{
    const auto add = [&](int instrument) { instruments.set(static_cast<std::size_t>(instrument)); };
    for (const Pattern& pattern : song.patterns) {
        for (const TrackSlots& track : pattern.slots)
            for (const Slot& slot : track)
                if (const Note* note = std::get_if<Note>(&slot); note && note->arp) {
                    add(note->instrument.value());
                    isAnywhere = isAnywhere || song.trackLock; // Then its row decides, and a pattern can be in several.
                }
        for (const auto& [position, note] : pattern.automation)
            for (const auto& [control, value] : note.changes) {
                const auto name = control.ends_with(arpeggiatorSwitch) ? ControlName::from(control) : std::nullopt;
                if (!name || name->setting != arpeggiatorSwitch || !isOnValue(value))
                    continue;
                if (name->owner == ControlName::Owner::instrument)
                    add(name->number);
                isAnywhere = isAnywhere || name->owner == ControlName::Owner::ownInstrument;
            }
    }
}

void fillArpeggiator(ControlValues& settings, const SoundRules& rules, bool isPlayed)
{
    const bool isInUse = isPlayed || isArpOn(settings);
    for (const SettingRule& rule : rules.settings)
        if (rule.ofArpeggiator)
            settings.try_emplace(rule.id, valueWhenLeftOut(rule, isInUse));
}

} // namespace iconsequence
