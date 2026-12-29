#include "songfile/storage/KindOfOwnFile.h"

#include "songfile/format/SoundText.h"

#include <utility>

namespace iconsequence {

Result<std::string> KindOfOwnFile<Instrument>::toText(const Instrument& sound, const Rules& rules)
{
    return soundToText(sound, rules);
}

Status KindOfOwnFile<Instrument>::fromText(
    std::string_view text, const Rules& rules, Instrument& sound, ReadReport& report)
{
    auto opened = soundFromText(text, rules);
    if (!opened)
        return opened.error();
    OpenedSound read = std::move(opened).value();
    sound = std::move(read.sound);
    report = std::move(read.report);
    return Done{};
}

Instrument KindOfOwnFile<Instrument>::finished(Instrument sound, const Rules& rules)
{
    return finishedSound(std::move(sound), rules);
}

Result<std::string> KindOfOwnFile<NamedEffect>::toText(const NamedEffect& preset, const Rules& rules)
{
    if (preset.settings.index() != rules.kind)
        return Error{ErrorKind::refused, "This preset is for another effect."};
    return effectToText(preset);
}

Status KindOfOwnFile<NamedEffect>::fromText(
    std::string_view text, const Rules& rules, NamedEffect& preset, ReadReport& report)
{
    auto opened = effectFromText(text);
    if (!opened)
        return opened.error();
    OpenedEffect read = std::move(opened).value();
    if (read.preset.settings.index() != rules.kind)
        return Error{ErrorKind::refused, "This preset is for another effect."};
    preset = std::move(read.preset);
    report = std::move(read.report);
    return Done{};
}

NamedEffect KindOfOwnFile<NamedEffect>::finished(NamedEffect preset, const Rules&)
{
    return finishedEffect(std::move(preset));
}

} // namespace iconsequence
