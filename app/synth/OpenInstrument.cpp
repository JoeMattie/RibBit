#include "OpenInstrument.h"
#include "../files/SynthRules.h"
#include "ToText.h"
#include "songfile/format/SongText.h"

#include <algorithm>
#include <utility>

namespace iconsequence {

namespace {

// Empty when the song holds something that only a newer version of the app can use.
std::optional<double> readableValue(const Instrument* sound, const ControlInfo& info)
{
    if (sound == nullptr)
        return info.defaultValue;
    const auto stored = sound->controls.find(std::string{info.id});
    return stored == sound->controls.end() ? info.defaultValue : valueFrom(info, stored->second);
}

bool hasUnknownSetting(const Instrument& sound, std::span<const ControlInfo> controls)
{
    return std::ranges::any_of(sound.controls, [&](const auto& setting) {
        return std::ranges::find(controls, setting.first, &ControlInfo::id) == controls.end();
    });
}

} // namespace

OpenInstrument::OpenInstrument(AppContext& context, std::span<const ControlInfo> controls, PresetList& presets)
    : editor(context.editor),
      workspace(context.workspace),
      allControls(controls),
      allPresets(presets),
      emptySlotIsOpen(isEmptySlot())
{
}

InstrumentNumber OpenInstrument::number() const
{
    return workspace.instrument();
}

const Instrument* OpenInstrument::sound() const
{
    return editor.song().findInstrument(number());
}

int OpenInstrument::slotCount() const
{
    return std::min(instrumentCount() + 1, InstrumentNumber::highest);
}

juce::String OpenInstrument::nameOf(int slotNumber) const
{
    const auto* found = editor.song().findInstrument(InstrumentNumber::clamped(slotNumber));
    return found != nullptr ? toText(found->name) : juce::String{};
}

void OpenInstrument::open(int slotNumber)
{
    const auto wanted = std::clamp(slotNumber, InstrumentNumber::lowest, slotCount());
    emptySlotIsOpen = wanted > instrumentCount();
    workspace.setInstrument(InstrumentNumber{wanted});
}

void OpenInstrument::addCopy()
{
    if (const auto* original = sound(); original != nullptr && workspace.change(addInstrument(*original)))
        open(instrumentCount());
}

void OpenInstrument::followSong()
{
    if (isEmptySlot())
        open(emptySlotIsOpen ? slotCount() : instrumentCount());
    emptySlotIsOpen = isEmptySlot();
}

double OpenInstrument::value(const ControlInfo& info) const
{
    return readableValue(sound(), info).value_or(info.defaultValue);
}

bool OpenInstrument::isReadable(const ControlInfo& info) const
{
    return readableValue(sound(), info).has_value();
}

double OpenInstrument::presetValue(const ControlInfo& info) const
{
    const auto from = preset();
    return readableValue(from ? from->sound : nullptr, info).value_or(info.defaultValue);
}

void OpenInstrument::set(const ControlInfo& info, double newValue)
{
    if (!isEmptySlot() && newValue != readableValue(sound(), info))
        workspace.change(setInstrumentControl(number(), std::string{info.id}, toStore(info, newValue)),
                         turns > 0 ? &turnedControls : nullptr);
}

void OpenInstrument::beginTurn()
{
    ++turns;
}

void OpenInstrument::endTurn()
{
    if (--turns == 0)
        workspace.letGoOfSlider(&turnedControls);
}

bool OpenInstrument::isShown(const ControlInfo& info) const
{
    if (!info.shownWhen)
        return true;
    const auto other = std::ranges::find(allControls, info.shownWhen->control, &ControlInfo::control);
    return other == allControls.end() || value(*other) == info.shownWhen->value;
}

bool OpenInstrument::isDrum() const
{
    return sound() != nullptr && sound()->isDrum;
}

void OpenInstrument::setDrum(bool shouldBeDrum)
{
    if (!isEmptySlot())
        workspace.change(setInstrumentDrum(number(), shouldBeDrum));
}

std::optional<PresetList::Entry> OpenInstrument::preset() const
{
    return sound() != nullptr ? allPresets.find(sound()->name) : std::nullopt;
}

bool OpenInstrument::differsFromPreset() const
{
    const auto from = preset();
    if (!from)
        return false;
    return from->sound->isDrum != isDrum() || std::ranges::any_of(allControls, [&](const ControlInfo& info) {
               return readableValue(sound(), info) != readableValue(from->sound, info);
           });
}

void OpenInstrument::load(const Instrument& preset)
{
    auto command = isEmptySlot() ? addInstrument(preset) : replaceInstrument(number(), preset);
    if (hasUnknownSetting(preset, allControls)) // Only those can make a song too big to be saved.
        command.change = [change = command.change, rules = soundRulesOf(allControls)](Song& song) -> Status {
            const auto changed = change(song);
            return changed ? checkSongFits(song, rules) : changed;
        };
    workspace.change(command);
    emptySlotIsOpen = isEmptySlot();
}

void OpenInstrument::loadNext(int direction)
{
    const auto entries = allPresets.all();
    if (entries.empty())
        return;
    const auto current = preset();
    const auto found = std::ranges::find_if(
        entries, [&](const PresetList::Entry& entry) { return current && entry.sound == current->sound; });
    const auto count = static_cast<int>(entries.size());
    // Without a preset to go on from, forwards starts at the first one and backwards at the last.
    const auto from = found != entries.end() ? static_cast<int>(found - entries.begin()) : (direction > 0 ? -1 : 0);
    load(*entries[static_cast<size_t>(juce::negativeAwareModulo(from + direction, count))].sound);
}

Status OpenInstrument::saveAs(const juce::String& name)
{
    if (const auto problem = allPresets.problemWithName(name))
        return Error{ErrorKind::refused, problem->toStdString()};
    if (isEmptySlot())
        return Error{ErrorKind::refused, "Choose a sound first."};

    auto own = *sound();
    own.name = name.trim().toStdString();
    const auto newName = own.name;
    if (const auto saved = allPresets.own().save(std::move(own)); !saved)
        return saved;
    workspace.change(renameInstrument(number(), newName));
    return Done{};
}

Status OpenInstrument::renamePreset(const juce::String& name)
{
    const auto from = preset();
    if (!from || !from->isOwn)
        return Error{ErrorKind::refused, "Only your own sounds can be renamed."};
    const auto oldName = from->sound->name;
    const auto newName = name.trim().toStdString();
    if (const auto problem = allPresets.problemWithName(name))
        return Error{ErrorKind::refused, problem->toStdString()};
    if (!isSameName(oldName, newName) && allPresets.find(newName))
        return Error{ErrorKind::refused, "You already have a sound with this name."};
    if (const auto renamed = allPresets.own().rename(oldName, newName); !renamed)
        return renamed;
    workspace.change(renameInstrument(number(), newName));
    return Done{};
}

} // namespace iconsequence
