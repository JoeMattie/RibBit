#include "SongSounds.h"
#include "ToText.h"
#include "core/edit/SavedSoundCommands.h"
#include "songfile/storage/FileNames.h"

#include <algorithm>

namespace iconsequence {

namespace {
// The comparison for file names knows the capitals of every language.
bool haveSameName(const Instrument& sound, std::string_view name)
{
    return isSameFileName(sound.name, name);
}
} // namespace

SongSounds::SongSounds(AppContext& context) : editor(context.editor), workspace(context.workspace) {}

const Instrument* SongSounds::find(const juce::String& name) const
{
    const auto wanted = name.trim().toStdString();
    auto found = std::ranges::find(all(), wanted, &Instrument::name);
    if (found == all().end())
        found = std::ranges::find_if(all(), [&](const Instrument& sound) { return haveSameName(sound, wanted); });
    return found == all().end() ? nullptr : &*found;
}

juce::String SongSounds::suggestName(const std::string& sound, bool isFromDefaults) const
{
    const auto isTaken = [this](const juce::String& name) { return find(name) != nullptr; };
    const auto name = toText(sound);
    const auto first = isFromDefaults ? name + " 1" : name;
    return isTaken(first) ? nextFreeName(first, isTaken) : first;
}

Status SongSounds::save(InstrumentNumber number, const juce::String& name, const std::optional<std::string>& toReplace,
                        const Also& also)
{
    const auto newName = name.trim().toStdString();
    const auto* old = find(name);
    if ((old != nullptr ? std::optional{old->name} : std::nullopt) != toReplace)
        return Error{ErrorKind::refused, "The sounds of this song have changed just now. Look at the name again."};
    return change(toReplace ? saveSoundOver(*toReplace, number, newName) : saveSound(number, newName), also);
}

Status SongSounds::saveOver(InstrumentNumber number, const std::string& name, const Also& also)
{
    return change(saveSoundOver(name, number, name), also);
}

Status SongSounds::add(const Instrument& sound, const Also& also)
{
    return change(addSavedSound(sound), also);
}

Status SongSounds::rename(const std::string& oldName, const juce::String& name, const Also& also)
{
    const auto newName = name.trim().toStdString();
    const auto isTaken = std::ranges::any_of(
        all(), [&](const Instrument& sound) { return sound.name != oldName && haveSameName(sound, newName); });
    if (isTaken && newName != oldName) // A song from elsewhere can have both already.
        return Error{ErrorKind::refused, "This song already has a saved sound with this name."};
    return change(renameSavedSound(oldName, newName), also);
}

Status SongSounds::remove(const std::string& name)
{
    return change(removeSavedSound(name));
}

// Asks first, because the workspace would tell the person in the status line, and whoever calls shows it elsewhere.
Status SongSounds::change(Command command, const Also& also)
{
    if (also)
        command.change = [first = std::move(command.change), also](Song& song) -> Status {
            const auto changed = first(song);
            return changed ? also(song) : changed;
        };
    if (auto allowed = editor.check(command); !allowed)
        return allowed;
    workspace.change(command);
    return Done{};
}

} // namespace iconsequence
