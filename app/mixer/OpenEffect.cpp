#include "OpenEffect.h"
#include "../synth/ToText.h"

namespace iconsequence::mixer {

OpenEffect::OpenEffect(AppContext& context, ShelfPositions& positionsToUse)
    : editor(context.editor),
      workspace(context.workspace),
      own(context.ownEffects),
      positions(positionsToUse)
{
}

int OpenEffect::place() const
{
    return firstPlaceOf(rack) + positions[editor.song().identity.value].racks[rack].lastTouched; // Each keeps its own.
}

const Effect& OpenEffect::effect() const
{
    return effectIn(editor.song(), place());
}

PresetInUse OpenEffect::inUse() const
{
    const auto& seen = positions[editor.song().identity.value].lastPresets.at(static_cast<size_t>(place()));
    const bool isForThisKind = seen && seen->kind == effect().index();
    return presets().inUse(editor.song(), place(), isForThisKind ? std::optional{seen->id} : std::nullopt);
}

void OpenEffect::rememberInUse()
{
    if (editor.song().effectPresets.value.at(static_cast<size_t>(place())))
        return; // Or Undo would leave the name of what somebody chose.
    if (const auto now = inUse(); now.preset)
        positions[editor.song().identity.value].lastPresets.at(static_cast<size_t>(place())) =
            LastPreset{effect().index(), now.preset->id};
}

void OpenEffect::choose(const EffectPreset& preset)
{
    const auto now = inUse();
    const bool isInUse = now.preset && now.preset->id == preset.id;
    // Undo has to take the choice of an own one back too when only this choice lets Save write over it.
    const bool isStillPicked = isInUse && (now.isSure || !preset.isOwn());
    if (isStillPicked && !now.isChanged)
        return; // Or there would be a step to undo in which nothing changes.
    // While a finger holds the grid, a second one must not change the song.
    if (workspace.isGridHeld() || workspace.refusesWhileArmed())
        return;
    const auto& before = editor.song().effectPresets.value.at(static_cast<size_t>(place()));
    const auto* number = std::get_if<OwnPresetNumber>(&preset.id);
    const auto picked = number == nullptr         ? std::get<Identity>(preset.id)
                        : isStillPicked && before ? *before
                                                  : own.pick(*number, preset.settings);
    if (workspace.change(chooseEffectPreset(place(), preset.settings, picked)))
        tellAboutFile(preset);
}

void OpenEffect::chooseNext(const SoundFolder& folder, int direction)
{
    if (const auto next = presets().next(inUse(), folder, direction))
        choose(*next);
}

void OpenEffect::tellAboutFile(const EffectPreset& preset)
{
    const auto& all = list().all();
    const auto found = std::ranges::find_if(
        all, [&](const OwnEffects::List::OwnPreset& each) { return SoundId{each.number} == preset.id; });
    if (found == all.end())
        return;
    ReadReport report; // Without a list of the parts. Their names mean nothing to a musician.
    report.newer = found->report.newer;
    if (const auto message = toText(openingMessage(report, effectFile)); message.isNotEmpty())
        workspace.say(message);
}

std::optional<OwnPresetNumber> OpenEffect::ownInUse() const
{
    const auto now = inUse();
    const auto* number = now.preset ? std::get_if<OwnPresetNumber>(&now.preset->id) : nullptr;
    return number != nullptr ? std::optional{*number} : std::nullopt;
}

std::optional<SoundId> OpenEffect::soundNamed(const juce::String& name, const SoundFolder& folder) const
{
    for (const auto& preset : presets().in(folder))
        if (preset.isOwn() && isSameName(preset.name, name.toStdString()))
            return preset.id;
    return std::nullopt;
}

// One of Defaults gets a number, so that people know their own version from it.
juce::String OpenEffect::suggestName(const SoundFolder& folder) const
{
    const auto now = inUse();
    const auto isOwn = now.preset && now.preset->isOwn();
    const auto name = toText(now.preset ? now.preset->name : OwnEffects::folderOf(effect())); // It goes into the file.
    const auto first = isOwn ? name : name + " 1";
    const auto isTaken = [&](const juce::String& wanted) { return soundNamed(wanted, folder).has_value(); };
    return isTaken(first) ? nextFreeName(first, isTaken) : first;
}

Status OpenEffect::checkCanBeSaved() const
{
    if (!isThere())
        return Error{ErrorKind::refused, "Choose an effect first."};
    if (workspace.isArmed()) // The mixer shows the values of the note, and not those of the effect.
        return Error{ErrorKind::refused, "An automation note is armed. Switch that off first."};
    return Done{};
}

bool OpenEffect::canSave() const
{
    const auto now = inUse();
    return isThere() && (!now.preset || now.isChanged);
}

void OpenEffect::save(const std::function<void(const SaveAnswer&)>& then)
{
    if (const auto allowed = checkCanBeSaved(); !allowed)
        return then({.whyNot = toText(allowed.error().message)});
    if (!canSave())
        return;
    const auto now = inUse();
    if (!now.preset || !now.preset->isOwn()) {
        const SoundFolder folder{SoundFolder::Kind::own};
        return then({.onlyWhenAsked = SaveAnswer::Sound{folder, suggestName(folder).toStdString()}});
    }
    if (now.isSure)
        return saveOver(*now.preset, then);
    const auto* picked = own.find(editor.song().effectPresets.value.at(static_cast<size_t>(place())));
    const bool wasPicked = picked != nullptr && SoundId{picked->preset} == now.preset->id;
    then({.whyNot = nameWithFolder({now.preset->name, now.preset->folder.name}, words()) +
                    (wasPicked ? " has changed." : " may be another preset.") + " Choose a name for yours.",
          .onlyWhenAsked = SaveAnswer::Sound{now.preset->folder, now.preset->name}});
}

OwnEffects::List::OwnPreset OpenEffect::presetFromHere(const OwnPresetId& id) const
{
    return {finishedEffect({id.name, effect()}), id.folder};
}

void OpenEffect::saveOver(const EffectPreset& old, const std::function<void(const SaveAnswer&)>& then)
{
    const OwnPresetId id{old.name, old.folder.name};
    own.addVersion(*editor.song().effectPresets.value.at(static_cast<size_t>(place())), effect());
    list().saveOver(std::get<OwnPresetNumber>(old.id), presetFromHere(id),
                    [then, id, folder = old.folder](const SavedOver& answer) {
                        if (answer.end == SavedOver::End::refused)
                            return then({.whyNot = toText(answer.why) + " Choose a name for yours.",
                                         .onlyWhenAsked = SaveAnswer::Sound{folder, id.name, answer.isFileGone}});
                        then(answer.end == SavedOver::End::saved
                                 ? SaveAnswer{.whereItIs = nameWithFolder(id, wordsForPresets)}
                                 : SaveAnswer{});
                    });
}

// In fewer words than the list has for it, because the row of the mixer has less room than that of the sounds.
Status OpenEffect::checkIsFree(const OwnPresetId& id, OwnPresetNumber number) const
{
    if (list().mayTake(id, number))
        return Done{};
    return Error{ErrorKind::refused,
                 "An earlier change still uses this name. Try again in a moment, or choose another name."};
}

Status OpenEffect::saveAs(const juce::String& name, const SoundFolder& folder, const std::optional<SoundId>& toReplace)
{
    if (const auto problem = problemWithName(name))
        return Error{ErrorKind::refused, problem->toStdString()};
    if (const auto allowed = checkCanBeSaved(); !allowed)
        return allowed;
    if (soundNamed(name, folder) != toReplace)
        return Error{ErrorKind::refused, "Your presets have changed just now. Look at the name again."};
    const OwnPresetId id{name.trim().toStdString(), folder.name};
    const auto now = inUse();
    const bool isStillPicked = toReplace && now.isSure && now.preset->id == *toReplace;
    if (toReplace) {
        if (const auto saved = list().replace(std::get<OwnPresetNumber>(*toReplace), presetFromHere(id)); !saved)
            return saved;
    } else {
        if (const auto isFree = checkIsFree(id); !isFree)
            return isFree;
        if (const auto saved = list().save(presetFromHere(id)); !saved)
            return saved;
    }
    if (isStillPicked) {
        own.addVersion(*editor.song().effectPresets.value.at(static_cast<size_t>(place())), effect());
        return Done{};
    }
    // Undo takes this back, and then Save asks again.
    if (const auto saved = soundNamed(name, folder))
        workspace.change(chooseEffectPreset(place(), effect(), own.pick(std::get<OwnPresetNumber>(*saved), effect())));
    return Done{};
}

void OpenEffect::whenSaved(const std::function<void(const juce::String&)>& then)
{
    if (const auto number = ownInUse())
        list().whenSaved(*number, [then](const OwnPresetId& id) { then(nameWithFolder(id, wordsForPresets)); });
}

Status OpenEffect::renamePreset(const juce::String& name)
{
    const auto number = ownInUse();
    if (!number)
        return Error{ErrorKind::refused, "Only your own presets can be renamed."};
    if (const auto problem = problemWithName(name))
        return Error{ErrorKind::refused, problem->toStdString()};
    const auto old = *inUse().preset;
    const OwnPresetId id{name.trim().toStdString(), old.folder.name};
    if (const auto other = soundNamed(name.trim(), old.folder); other && other != old.id)
        return Error{ErrorKind::refused, "This folder already has a preset with this name."};
    if (const auto isFree = checkIsFree(id, *number); !isFree)
        return isFree;
    return list().rename({old.name, old.folder.name}, id.name);
}

Status OpenEffect::deletePreset()
{
    if (!ownInUse())
        return Error{ErrorKind::refused, "Only your own presets can be deleted."};
    const auto old = *inUse().preset;
    return list().remove({old.name, old.folder.name});
}

Status OpenEffect::makeFolder(const juce::String& name)
{
    if (const auto problem = problemWithFolderName(name))
        return Error{ErrorKind::refused, problem->toStdString()};
    return list().makeFolder(name.trim().toStdString());
}

Status OpenEffect::renameFolder(const std::string& folder, const juce::String& newName)
{
    if (const auto problem = problemWithFolderName(newName, folder))
        return Error{ErrorKind::refused, problem->toStdString()};
    return list().renameFolder(folder, newName.trim().toStdString());
}

Status OpenEffect::deleteFolder(const std::string& folder)
{
    return list().removeFolder(folder);
}

} // namespace iconsequence::mixer
