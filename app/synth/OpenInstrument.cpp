#include "OpenInstrument.h"
#include "../files/SynthRules.h"
#include "ToText.h"
#include "core/playback/Timing.h"
#include "songfile/format/SongText.h"
#include "songfile/format/SoundText.h"

#include <algorithm>
#include <utility>

namespace iconsequence {

namespace {
const juce::String lastFolderSetting = "synth.lastFolder";

// Empty when the song holds something that only a newer version of the app can use.
std::optional<double> readableValue(const Instrument* sound, const ControlInfo& info)
{
    if (sound == nullptr)
        return info.defaultValue;
    const auto stored = sound->controls.find(std::string{info.id});
    return stored == sound->controls.end() ? info.defaultValue : valueFrom(info, stored->second);
}

// Whether another value makes it another sound. Width does not for Hiss and Clap, and then no file keeps it.
bool matters(const ControlInfo& info, const Instrument& sound)
{
    const auto& wave = controlInfo(Control::waveform);
    return info.control != Control::width
        || hasWidth(static_cast<Waveform>(static_cast<int>(readableValue(&sound, wave).value_or(wave.defaultValue))));
}

bool hasUnknownSetting(const Instrument& sound, std::span<const ControlInfo> controls)
{
    return std::ranges::any_of(sound.controls, [&](const auto& setting) {
        return std::ranges::find(controls, setting.first, &ControlInfo::id) == controls.end();
    });
}

// The words that a song has for it, but without a list of the parts. Their names mean nothing to a musician.
juce::String newerSoundMessage()
{
    ReadReport report;
    report.newer = true;
    return toText(openingMessage(report, soundFile));
}

} // namespace

// To the workspace, each turn is a slider of its own.
class OpenInstrument::Turn {
public:
    Turn(Workspace& changedWorkspace, const SoundAt& turnedSound) : sound(turnedSound), workspace(changedWorkspace)
    {
        workspace.hold(&slider);
    }
    ~Turn() { workspace.letGoOfSlider(&slider); }

    const SoundAt sound;
    const juce::Component slider;

private:
    Workspace& workspace;

    JUCE_DECLARE_NON_COPYABLE(Turn)
};

OpenInstrument::OpenInstrument(AppContext& context, std::span<const ControlInfo> controls, PresetList& presets)
    : editor(context.editor),
      workspace(context.workspace),
      settings(context.settings),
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

/// The one that the controls show.
const Instrument* OpenInstrument::shownSound() const
{
    return workspace.songOnControls().findInstrument(number());
}

/// Among those that automation notes know.
ControlName OpenInstrument::nameOf(const ControlInfo& info) const
{
    return {.owner = ControlName::Owner::instrument, .number = number().value(), .setting = std::string{info.id}};
}

std::optional<OpenInstrument::SoundAt> OpenInstrument::soundHere() const
{
    const auto* open = sound();
    if (open == nullptr)
        return std::nullopt;
    return SoundAt{number(), open->sound, workspace.armings()};
}

bool OpenInstrument::isStillOn(const std::optional<SoundAt>& sound) const
{
    return sound && soundHere() == sound;
}

int OpenInstrument::slotCount() const
{
    return belongsToTrack() ? trackCount : std::min(instrumentCount() + 1, InstrumentNumber::highest);
}

juce::String OpenInstrument::nameOf(int slotNumber) const
{
    const auto* found = editor.song().findInstrument(InstrumentNumber::clamped(slotNumber));
    if (found == nullptr)
        return {};
    const auto from = presetOf(*found);
    return toText(from ? from->sound->name : found->name);
}

void OpenInstrument::open(int slotNumber)
{
    const auto wanted = std::clamp(slotNumber, InstrumentNumber::lowest, slotCount());
    emptySlotIsOpen = wanted > instrumentCount();
    workspace.setInstrument(InstrumentNumber{wanted});
}

void OpenInstrument::addCopy()
{
    if (isEmptySlot() || belongsToTrack() || workspace.refusesWhileArmed()) // The page shows another sound then.
        return;
    rememberPresetOf(*sound());
    const auto from = cameFrom.find({sound()->sound, sound()->name});
    if (workspace.change(addInstrument(*sound()))) {
        open(instrumentCount());
        if (from != cameFrom.end())
            remember(from->second);
    }
}

void OpenInstrument::followSong()
{
    if (isEmptySlot())
        open(emptySlotIsOpen ? slotCount() : instrumentCount());
    emptySlotIsOpen = isEmptySlot();
    if (const auto here = soundHere(); toldIsNewer && !(here && here->isSameSound(*toldIsNewer))) {
        toldIsNewer.reset();
        workspace.takeBack(newerSoundMessage());
    }
}

double OpenInstrument::value(const ControlInfo& info) const
{
    return readableValue(shownSound(), info).value_or(info.defaultValue);
}

bool OpenInstrument::isReadable(const ControlInfo& info) const
{
    return readableValue(shownSound(), info).has_value();
}

double OpenInstrument::presetValue(const ControlInfo& info) const
{
    const auto from = preset();
    return readableValue(from ? from->sound : nullptr, info).value_or(info.defaultValue);
}

void OpenInstrument::set(const ControlInfo& info, double newValue)
{
    if (isNoteArmed() || newValue != readableValue(sound(), info))
        put(info, toStore(info, newValue));
    else
        workspace.keepByHand(nameOf(info));
}

bool OpenInstrument::isInNote(const ControlInfo& info) const
{
    return workspace.valueInNote(nameOf(info)).has_value();
}

std::optional<ControlValue> OpenInstrument::setting(const ControlInfo& info) const
{
    if (isEmptySlot())
        return std::nullopt;
    if (isNoteArmed())
        return workspace.valueInNote(nameOf(info));
    const auto stored = sound()->controls.find(std::string{info.id});
    return stored == sound()->controls.end() ? std::nullopt : std::optional{stored->second};
}

void OpenInstrument::put(const ControlInfo& info, const std::optional<ControlValue>& wanted, const Turn* turn)
{
    if (isEmptySlot() || wanted == setting(info))
        return;
    const HeldSlider slider = turn != nullptr ? &turn->slider : nullptr;
    if (isNoteArmed()) {
        if (wanted)
            workspace.moveControl(nameOf(info), *wanted, slider);
        else
            workspace.takeOutOfNote(nameOf(info), slider);
        return;
    }
    rememberPresetOf(*sound()); // Afterwards the settings do not tell any more.
    const std::string id{info.id};
    auto command = setInstrumentControl(number(), id, wanted.value_or(info.defaultValue));
    if (!wanted)
        command.change = [index = static_cast<size_t>(number().value() - 1), id](Song& song) -> Status {
            song.instruments.at(index).controls.erase(id);
            return Done{};
        };
    workspace.change(command, slider);
}

std::shared_ptr<const OpenInstrument::Turn> OpenInstrument::beginTurn(bool byFinger)
{
    const auto here = soundHere();
    if (!here)
        return nullptr;
    if (auto other = turnByFinger.lock(); byFinger && other && isOpen(*other))
        return other;
    auto turn = std::make_shared<const Turn>(workspace, *here);
    if (byFinger)
        turnByFinger = turn;
    return turn;
}

bool OpenInstrument::isOpen(const Turn& turn) const
{
    return workspace.isHeld(&turn.slider) && isStillOn(turn.sound);
}

juce::Colour OpenInstrument::colour() const
{
    return look::instrumentColour(editor.song(), number());
}

std::optional<juce::Colour> OpenInstrument::chosenColour() const
{
    return isEmptySlot() || !sound()->colour ? std::nullopt : std::optional{colour()};
}

void OpenInstrument::setColour(std::optional<juce::Colour> wanted, const Turn* turn)
{
    if (isEmptySlot() || wanted == chosenColour())
        return;
    std::optional<OwnColour> chosen;
    if (wanted)
        chosen = OwnColour{wanted->getRed(), wanted->getGreen(), wanted->getBlue()};
    workspace.change(setInstrumentColour(number(), chosen), turn != nullptr ? &turn->slider : nullptr);
}

bool OpenInstrument::isShown(const ControlInfo& info) const
{
    if (!info.shownWhen)
        return true;
    const auto other = std::ranges::find(allControls, info.shownWhen->control, &ControlInfo::control);
    return other == allControls.end() || value(*other) == info.shownWhen->value;
}

bool OpenInstrument::canChange(const ControlInfo& info) const
{
    return !isEmptySlot() && matters(info, *shownSound());
}

bool OpenInstrument::isDrum() const
{
    return sound() != nullptr && sound()->isDrum;
}

double OpenInstrument::msPerStep() const
{
    return framesPerStep(editor.song().tempo, 1000);
}

void OpenInstrument::setDrum(bool shouldBeDrum)
{
    if (isEmptySlot() || workspace.refusesWhileArmed())
        return;
    rememberPresetOf(*sound());
    workspace.change(setInstrumentDrum(number(), shouldBeDrum));
}

std::optional<PresetList::Entry> OpenInstrument::preset() const
{
    return isEmptySlot() ? std::nullopt : presetOf(*sound());
}

juce::String OpenInstrument::shownName() const
{
    return nameOf(number().value());
}

std::optional<PresetList::Entry> OpenInstrument::presetOf(const Instrument& instrument) const
{
    const auto sameName = allPresets.allNamed(instrument.name);
    const auto known = cameFrom.find({instrument.sound, instrument.name});
    if (known == cameFrom.end() && sameName.size() == 1)
        return sameName.front();
    if (known != cameFrom.end())
        for (const auto& entry : known->second > 0 ? allPresets.all() : sameName) // It can have another name by now.
            if (entry.number == known->second)
                return entry;
    for (const auto& entry : sameName) {
        auto same = *entry.sound;
        same.name = instrument.name; // Its letters may be in another case.
        same.colour = instrument.colour;
        if (same == instrument)
            return entry;
    }
    return std::nullopt;
}

bool OpenInstrument::haveSameSettings(const Instrument& one, const Instrument& other) const
{
    return one.isDrum == other.isDrum && std::ranges::all_of(allControls, [&](const ControlInfo& info) {
               return !matters(info, one) || readableValue(&one, info) == readableValue(&other, info);
           });
}

bool OpenInstrument::differsFromPreset() const
{
    const auto from = preset();
    if (!from)
        return !isEmptySlot() && !allPresets.allNamed(sound()->name).empty();
    return !haveSameSettings(*sound(), *from->sound);
}

bool OpenInstrument::hasAlready(const Instrument& chosen, OwnPresetNumber from) const
{
    const auto now = preset();
    return now && *now->sound == chosen && now->number == from && sound()->name == chosen.name && !differsFromPreset();
}

void OpenInstrument::load(const Instrument& preset, OwnPresetNumber from)
{
    if (hasAlready(preset, from)) // Or else there would be an Undo step in which nothing changes.
        return;
    if (workspace.refusesWhileArmed())
        return;

    auto command = isEmptySlot() ? addInstrument(preset) : replaceInstrument(number(), preset);
    if (hasUnknownSetting(preset, allControls)) // Only those can make a song too big to be saved.
        command.change = [change = command.change, rules = soundRulesOf(allControls)](Song& song) -> Status {
            const auto changed = change(song);
            return changed ? checkSongFits(song, rules) : changed;
        };
    if (!isEmptySlot())
        rememberPresetOf(*sound()); // Undo can bring it back when its name stands for another sound.
    if (workspace.change(command)) {
        remember(isDeleted(from) ? 0 : from);
        tellIfNewer(from);
    }
    emptySlotIsOpen = isEmptySlot();
}

// In a message that goes away by itself, so that going through the list stays quick.
void OpenInstrument::tellIfNewer(OwnPresetNumber loaded)
{
    const auto& own = allPresets.own().all();
    const auto found = std::ranges::find(own, loaded, &OwnPreset::number);
    if (found == own.end() || !found->report.newer)
        return;
    toldIsNewer = soundHere();
    workspace.say(newerSoundMessage());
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
    const auto& next = entries[static_cast<size_t>(juce::negativeAwareModulo(from + direction, count))];
    load(*next.sound, next.number);
}

void OpenInstrument::remember(OwnPresetNumber from)
{
    if (!isEmptySlot())
        cameFrom[{sound()->sound, sound()->name}] = from;
}

bool OpenInstrument::isDeleted(OwnPresetNumber number) const
{
    return number > 0 && std::ranges::count(allPresets.own().all(), number, &OwnPreset::number) == 0;
}

// Not when the two only have the same name. The instrument can come from an older sound that was called that.
void OpenInstrument::rememberPresetOf(const Instrument& instrument)
{
    if (const auto from = presetOf(instrument); from && haveSameSettings(instrument, *from->sound))
        cameFrom[{instrument.sound, instrument.name}] = from->number;
}

// Before the person's own sounds change, because afterwards a name can stand for another sound.
void OpenInstrument::rememberAllPresets()
{
    for (const auto& instrument : editor.song().instruments)
        rememberPresetOf(instrument);
}

// When the instrument had this name before as another of the person's sounds, it gets a new identity. Or else Undo
// would bring it back as this one.
void OpenInstrument::giveName(const std::string& name, OwnPresetNumber from)
{
    auto command = renameInstrument(number(), name);
    const auto before = cameFrom.find({sound()->sound, name});
    if (before != cameFrom.end() && before->second != from && !isDeleted(before->second))
        command.change = [rename = command.change, index = static_cast<size_t>(number().value() - 1),
                          identity = Identity()](Song& song) -> Status {
            const auto renamed = rename(song);
            if (renamed)
                song.instruments.at(index).sound = identity;
            return renamed;
        };
    if (workspace.change(command))
        remember(from);
}

std::string OpenInstrument::folderToSaveIn() const
{
    if (const auto from = preset(); from && from->isOwn)
        return from->folder;
    const auto last = settings.getValue(lastFolderSetting).toStdString();
    return allPresets.hasOwnFolder(last) ? last : std::string{};
}

void OpenInstrument::useFolder(const std::string& own)
{
    settings.setValue(lastFolderSetting, toText(own));
}

juce::String OpenInstrument::suggestName(const std::string& folder) const
{
    // A sound that somebody else has made is as good as an own one, only that no folder has it yet.
    const PresetList::Entry fromElsewhere{
        .sound = sound(), .purpose = {}, .isOwn = true, .folder = {}, .isNewer = false};
    return allPresets.suggestName(preset().value_or(fromElsewhere), folder);
}

Status OpenInstrument::saveAs(const juce::String& name, const std::string& folder, OwnPresetNumber toReplace)
{
    if (const auto problem = PresetList::problemWithName(name))
        return Error{ErrorKind::refused, problem->toStdString()};
    if (isEmptySlot())
        return Error{ErrorKind::refused, "Choose a sound first."};
    if (isNoteArmed()) // The page shows the values of the note, and not those of the sound.
        return Error{ErrorKind::refused, "An automation note is armed. Switch that off first."};

    auto own = *sound();
    own.colour.reset(); // It belongs to the number.
    own.name = name.trim().toStdString();
    const auto newName = own.name;
    const OwnPresetId id{newName, folder};
    if (allPresets.ownNumber(id) != toReplace)
        return Error{ErrorKind::refused, "Your sounds have changed just now. Look at the name again."};
    OwnPreset preset{own, folder, reportOnceSaved(own, soundRulesOf(allControls))};
    rememberAllPresets();
    if (toReplace > 0) {
        if (const auto saved = allPresets.own().replace(toReplace, std::move(preset)); !saved)
            return saved;
    } else {
        if (const auto isFree = allPresets.own().mayTake(id, 0); !isFree)
            return isFree;
        if (const auto saved = allPresets.own().save(std::move(preset)); !saved)
            return saved;
    }
    useFolder(folder);
    giveName(newName, allPresets.ownNumber(id));
    return Done{};
}

Status OpenInstrument::renamePreset(const juce::String& name)
{
    const auto from = preset();
    if (!from || !from->isOwn)
        return Error{ErrorKind::refused, "Only your own sounds can be renamed."};
    const auto old = from->id();
    const auto newName = name.trim().toStdString();
    if (const auto problem = PresetList::problemWithName(name))
        return Error{ErrorKind::refused, problem->toStdString()};
    const OwnPresetId id{newName, old.folder};
    if (const auto other = allPresets.ownNumber(id); other != 0 && other != from->number)
        return Error{ErrorKind::refused, "This folder already has a sound with this name."};
    if (const auto isFree = allPresets.own().mayTake(id, from->number); !isFree)
        return isFree;
    rememberAllPresets();
    remember(from->number); // The person says so by renaming it here.
    if (const auto renamed = allPresets.own().rename(old, newName); !renamed)
        return renamed;
    giveName(newName, from->number);
    return Done{};
}

Status OpenInstrument::deletePreset()
{
    const auto from = preset();
    if (!from || !from->isOwn)
        return Error{ErrorKind::refused, "Only your own sounds can be deleted."};
    rememberAllPresets();
    const auto removed = allPresets.own().remove(from->id());
    if (removed) // The song stays as it is, so nothing else tells the page and the strip that the name has changed.
        allPresets.own().changes.sendChangeMessage();
    return removed;
}

} // namespace iconsequence
