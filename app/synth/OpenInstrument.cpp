#include "OpenInstrument.h"
#include "../files/SynthRules.h"
#include "../keyboard/PianoLayout.h"
#include "InstrumentKnobs.h"
#include "ToText.h"
#include "ValueText.h"
#include "core/edit/AutomationCommands.h"
#include "core/playback/Timing.h"
#include "songfile/format/SongText.h"
#include "songfile/format/SoundText.h"
#include "songfile/storage/SoundState.h"

#include <algorithm>
#include <array>
#include <set>
#include <utility>

namespace iconsequence {

namespace {
// Empty when the song holds something that only a newer version of the app can use.
std::optional<double> readableValue(const ControlValues& settings, const ControlInfo& info)
{
    const auto stored = settings.find(std::string{info.id});
    const auto value = stored == settings.end() ? info.defaultValue : valueFrom(info, stored->second);
    const auto isDrawn = info.control == Control::waveform && value == static_cast<double>(Waveform::drawn);
    return isDrawn && drawnWaveIn(settings) == nullptr ? std::nullopt : value; // Then only a newer version knows it.
}

// Whether another value makes it another sound. Width does not for Hiss and Clap, and then no file keeps it.
bool matters(const ControlInfo& info, const ControlValues& settings)
{
    const auto& wave = controlInfo(Control::waveform);
    return info.control != Control::width
        || hasWidth(static_cast<Waveform>(static_cast<int>(readableValue(settings, wave).value_or(wave.defaultValue))));
}

bool hasUnknownSetting(const Instrument& sound, std::span<const ControlInfo> controls)
{
    const auto isUnknown = [&](const auto& setting) {
        return setting.first != oscillatorSwitch
            && std::ranges::find(controls, setting.first, &ControlInfo::id) == controls.end();
    };
    return std::ranges::any_of(sound.controls, isUnknown)
        || std::ranges::any_of(sound.otherOscillators, [&](const ControlValues& oscillator) {
               return std::ranges::any_of(oscillator, isUnknown);
           });
}

constexpr int firstDrawn = static_cast<int>(Waveform::drawn); // In the list of waves, where it comes last.

// It has the one that somebody gave it, once it is saved.
juce::String nameOfDrawn(const std::string& name)
{
    return name.empty() ? valueText(controlInfo(Control::waveform), firstDrawn) : toText(name);
}

/// What the notes of a pattern call a control of the song. In Instrument Track Lock Mode that depends on the row.
class NamesInPatterns {
public:
    explicit NamesInPatterns(const ControlName& control) : inSong(control.text())
    {
        for (int row = 0; row < rowCount; ++row)
            own.at(static_cast<size_t>(row)) = control.ownOf(row).text();
    }

    /// Null when the note does not change the control.
    const ControlValue* findIn(const ControlChanges& changes, int row) const
    {
        for (const auto* name : {&own.at(static_cast<size_t>(row)), &inSong}) // If a note has both, the own one counts.
            if (const auto found = changes.find(*name); found != changes.end())
                return &found->second;
        return nullptr;
    }

private:
    std::string inSong;
    std::array<std::string, rowCount> own;
};

/// Whether this is so for one automation note of the song. `isSo` gets what the note changes, and the row.
/// Looks through each pattern once for every row in which it plays. A song can have hundreds of columns.
template <typename IsSo>
bool anyNote(const Song& song, const IsSo& isSo)
{
    std::set<std::pair<PatternId, int>> seen;
    const auto isSoIn = [&](const Pattern& pattern, int row) {
        return std::ranges::any_of(pattern.automation, [&](const auto& at) { return isSo(at.second.changes, row); });
    };
    for (const Column& column : song.order)
        for (int row = 0; row < rowCount; ++row) {
            const auto pattern = column.at(row);
            if (pattern && seen.emplace(*pattern, row).second && isSoIn(*song.findPattern(*pattern), row))
                return true;
        }
    return false;
}

std::optional<ControlValue> stored(const ControlValues& settings, std::string_view id)
{
    const auto setting = settings.find(std::string{id});
    return setting == settings.end() ? std::nullopt : std::optional{setting->second};
}

OpenInstrument::Setting settingIn(const ControlValues& settings, const ControlInfo& info)
{
    const auto isWave = info.control == Control::waveform;
    return {stored(settings, info.id), isWave ? stored(settings, drawnWaveSetting) : std::nullopt};
}

void store(ControlValues& settings, std::string_view id, const std::optional<ControlValue>& value)
{
    if (value)
        settings[std::string{id}] = *value;
    else
        settings.erase(std::string{id});
}

void store(ControlValues& settings, const ControlInfo& info, const OpenInstrument::Setting& setting)
{
    store(settings, info.id, setting.value);
    if (info.control == Control::waveform)
        store(settings, drawnWaveSetting, setting.drawnWave);
}

// The chord that held keys make with the instrument whose controls are shown. After another one was opened, the keys go
// on with theirs.
std::optional<Note> heldOnControls(const Workspace& workspace)
{
    const auto held = workspace.heldArpNote();
    return held && held->instrument == workspace.instrument() ? held : std::nullopt;
}

// Whose chord the pitches of the arpeggiator show, if any. What somebody plays goes before what is chosen in the grid.
std::optional<Note> shownArpNote(const Workspace& workspace)
{
    const auto held = heldOnControls(workspace);
    return held ? held : workspace.chosenArpNote();
}

// For the texts of a pitch in a note, which can be further away than the control goes.
ControlInfo withPitchesOfNotes(ControlInfo info)
{
    info.offBelow = -ArpPitches::furthest;
    info.lowest = -ArpPitches::furthest - 1;
    info.highest = ArpPitches::furthest;
    return info;
}

// The words that a song has for it, but without a list of the parts. Their names mean nothing to a musician.
juce::String messageAbout(const ReadReport& ofFile)
{
    ReadReport report;
    report.newer = ofFile.newer;
    if (!report.newer) // Or else the first words say it already.
        report.differentSounds = ofFile.differentSounds;
    return toText(openingMessage(report, soundFile));
}

} // namespace

std::optional<size_t> arpPitchOf(const ControlInfo& info)
{
    if (info.control < Control::arpeggio2 || info.control > Control::arpeggio5)
        return std::nullopt;
    return static_cast<size_t>(info.control) - static_cast<size_t>(Control::arpeggio1);
}

// To the workspace, each turn is a slider of its own.
class OpenInstrument::Turn {
public:
    Turn(Workspace& changedWorkspace, const ControlAt& turned) : control(turned), workspace(changedWorkspace)
    {
        workspace.hold(&slider);
    }
    ~Turn() { workspace.letGoOfSlider(&slider); }

    const ControlAt control;
    const juce::Component slider;

private:
    Workspace& workspace;

    JUCE_DECLARE_NON_COPYABLE(Turn)
};

OpenInstrument::OpenInstrument(AppContext& context, std::span<const ControlInfo> controls, PresetList& presets)
    : editor(context.editor),
      desk(context.desk),
      workspace(context.workspace),
      engine(context.engine),
      allControls(controls),
      soundRules(soundRulesOf(controls)),
      allPresets(presets),
      allWaves(PresetList::ofWaves(presets.own())),
      emptySlotIsOpen(isEmptySlot())
{
    midiKnobs = std::make_unique<InstrumentKnobs>(context, *this);
    desk.asWritten = [this](const SongState& song) { return withOrigins(song); };
}

OpenInstrument::~OpenInstrument()
{
    desk.asWritten = nullptr;
}

InstrumentNumber OpenInstrument::number() const
{
    return workspace.instrumentForEditing();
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

/// The one that a hand on them changes. What is only heard is not in it.
const Instrument* OpenInstrument::soundWithNote() const
{
    return workspace.songWithNote().findInstrument(number());
}

/// Among those that automation notes know.
ControlName OpenInstrument::nameOf(const ControlInfo& info, int index) const
{
    return {.owner = ControlName::Owner::instrument,
            .number = number().value(),
            .setting = std::string{info.id},
            .oscillator = info.ofWholeSound ? 1 : index + 1};
}

std::optional<OpenInstrument::SoundAt> OpenInstrument::soundHere() const
{
    const auto* open = sound();
    if (open == nullptr)
        return std::nullopt;
    return SoundAt{number(), open->sound, workspace.armings(), workspace.songsShown()};
}

bool OpenInstrument::isStillOn(const std::optional<SoundAt>& sound) const
{
    return sound && soundHere() == sound;
}

int OpenInstrument::oscillator() const
{
    const auto here = soundHere();
    return here && chosenOscillator && here->isSameSound(chosenOscillator->sound) ? chosenOscillator->oscillator : 0;
}

void OpenInstrument::openOscillator(int wanted)
{
    if (const auto here = soundHere())
        chosenOscillator = OscillatorAt{*here, wanted};
    followSolo();
}

bool OpenInstrument::isSolo() const
{
    const auto here = soundHere();
    return here && soloSound && here->isSameSound(*soloSound);
}

void OpenInstrument::setSolo(bool isOn)
{
    soloSound = isOn ? soundHere() : std::nullopt;
    followSolo();
}

void OpenInstrument::followSolo()
{
    if (!isSolo())
        soloSound.reset();
    engine.setSolo(soloSound ? std::optional{OscillatorSolo{soloSound->sound.tag(), static_cast<size_t>(oscillator())}}
                             : std::nullopt);
}

std::optional<OpenInstrument::OscillatorAt> OpenInstrument::oscillatorHere() const
{
    const auto here = soundHere();
    return here ? std::optional{OscillatorAt{*here, oscillator()}} : std::nullopt;
}

bool OpenInstrument::isStillOn(const std::optional<OscillatorAt>& place) const
{
    return place && oscillatorHere() == place;
}

std::optional<OpenInstrument::ArpNoteAt> OpenInstrument::arpNoteHere() const
{
    if (!shownArpNote(workspace))
        return std::nullopt;
    return ArpNoteAt{workspace.shownColumn().identity, workspace.cursor(), heldOnControls(workspace).has_value()};
}

juce::String OpenInstrument::arpNoteName() const
{
    const auto note = shownArpNote(workspace);
    return note ? piano::nameOf(note->pitch) : juce::String{};
}

bool OpenInstrument::showsArpNote(const ControlInfo& info) const
{
    return pitchOfNote(info).has_value();
}

bool OpenInstrument::showsHeldKeys(const ControlInfo& info) const
{
    return arpPitchOf(info) && heldOnControls(workspace);
}

std::optional<OpenInstrument::PitchOfNote> OpenInstrument::pitchOfNote(const ControlInfo& info) const
{
    const auto which = arpPitchOf(info);
    const auto note = which ? shownArpNote(workspace) : std::nullopt;
    return note ? std::optional{PitchOfNote{note->arp->at(*which)}} : std::nullopt;
}

std::optional<OpenInstrument::ControlAt> OpenInstrument::controlHere(const ControlInfo& info) const
{
    const auto here = oscillatorHere();
    if (!here)
        return std::nullopt;
    return ControlAt{*here, &info, arpPitchOf(info) ? arpNoteHere() : std::nullopt, workspace.noteFor(nameOf(info))};
}

bool OpenInstrument::isStillOn(const std::optional<ControlAt>& control) const
{
    if (!control)
        return false;
    return control->info ? controlHere(*control->info) == control : oscillatorHere() == control->oscillator;
}

bool OpenInstrument::isOscillatorOn(int index) const
{
    return !isEmptySlot() && (index == 0 || isOn(settingsOf(*sound(), static_cast<size_t>(index))));
}

void OpenInstrument::switchOscillator(int index, bool on)
{
    if (isEmptySlot() || index == 0 || on == isOscillatorOn(index) || workspace.refusesWhileArmed())
        return;
    auto settings = settingsOf(*sound(), static_cast<size_t>(index));
    if (settings.empty())
        settings = settingsOfOneOscillator(sound()->controls, allControls);
    settings[std::string{oscillatorSwitch}] = std::string{on ? oscillatorIsOn : oscillatorIsOff};
    changeOscillator(index, std::move(settings));
}

void OpenInstrument::copyFromOscillator(int from)
{
    if (!isOscillatorOn(from) || !isOscillatorOn(oscillator()) || from == oscillator() || workspace.refusesWhileArmed())
        return;
    auto settings = settingsOf(*sound(), static_cast<size_t>(oscillator()));
    for (const auto& info : allControls)
        if (!info.ofWholeSound)
            settings.erase(std::string{info.id});
    settings.erase(std::string{drawnWaveSetting}); // It is no control.
    settings.merge(settingsOfOneOscillator(settingsOf(*sound(), static_cast<size_t>(from)), allControls));
    changeOscillator(oscillator(), std::move(settings));
}

const ControlValues& OpenInstrument::settingsIn(int index) const
{
    static const ControlValues none;
    if (isEmptySlot())
        return none;
    const auto& own = settingsOf(*shownSound(), static_cast<size_t>(index));
    return own.empty() ? shownSound()->controls : own;
}

WaveLook OpenInstrument::waveIn(int index) const
{
    const auto waveform = static_cast<Waveform>(juce::roundToInt(valueIn(index, controlInfo(Control::waveform))));
    WaveLook look{waveform, hasWidth(waveform) ? valueIn(index, controlInfo(Control::width)) : 50};
    if (const auto* drawn = drawnWaveIn(settingsIn(index)); drawn != nullptr && waveform == Waveform::drawn)
        look.points = drawn->points;
    return look;
}

juce::String OpenInstrument::nameOfWave(int index) const
{
    const auto& info = controlInfo(Control::waveform);
    const auto waveform = juce::roundToInt(valueIn(index, info));
    const auto* drawn = waveform == firstDrawn ? drawnWaveIn(settingsIn(index)) : nullptr;
    return drawn != nullptr ? nameOfDrawn(drawn->name) : valueText(info, waveform);
}

std::optional<OpenInstrument::Setting> OpenInstrument::waveOf(const OscillatorAt& place) const
{
    const auto* found = find(place.sound);
    if (found == nullptr)
        return std::nullopt;
    return settingIn(settingsOf(*found, static_cast<size_t>(place.oscillator)), controlInfo(Control::waveform));
}

void OpenInstrument::putWave(const OscillatorAt& place, const Setting& wave)
{
    if (!workspace.refusesWhileArmed())
        restoreWave(place, wave);
}

void OpenInstrument::restoreWave(const OscillatorAt& place, const Setting& wave, std::span<const size_t> strokes)
{
    const auto* found = find(place.sound);
    if (found == nullptr)
        return;
    auto settings = settingsOf(*found, static_cast<size_t>(place.oscillator));
    store(settings, controlInfo(Control::waveform), wave);
    const auto step = editor.undoStepNumber();
    changeOscillator(place, std::move(settings));
    if (step && !strokes.empty() && editor.undoStepNumber() != step) {
        editor.foldCancellationInto(*step, strokes, [&](Song& song) {
            auto& sound = song.instruments.at(static_cast<size_t>(place.sound.number.value() - 1));
            const auto index = static_cast<size_t>(place.oscillator);
            auto& controls = index == 0 ? sound.controls : sound.otherOscillators.at(index - 1);
            store(controls, controlInfo(Control::waveform), wave);
        });
    }
    auto name = nameOf(controlInfo(Control::waveform), place.oscillator);
    name.number = place.sound.number.value();
    workspace.keepByHand(name); // Every drawn wave has the same number, so the engine sees no change.
}

// Those of the first when this oscillator was never on, because it would start as a copy of that.
const ControlValues& OpenInstrument::settingsWith(const ControlInfo& info, const Instrument& of, int index) const
{
    const auto& own = settingsOf(of, info.ofWholeSound ? 0 : static_cast<size_t>(index));
    return own.empty() ? of.controls : own;
}

Instrument OpenInstrument::oscillatorAlone() const
{
    Instrument alone;
    alone.controls = settingsIn(oscillator());
    return alone;
}

std::optional<double> OpenInstrument::storedValue(const ControlInfo& info, const Instrument* of) const
{
    return of == nullptr ? info.defaultValue : readableValue(settingsWith(info, *of, oscillator()), info);
}

const Instrument* OpenInstrument::find(const SoundAt& wanted) const
{
    const auto* found = editor.song().findInstrument(wanted.number);
    return found != nullptr && found->sound == wanted.sound ? found : nullptr;
}

void OpenInstrument::changeOscillator(int index, ControlValues settings, const Turn* turn)
{
    if (workspace.refusesWhileArmed())
        return;
    changeOscillator(OscillatorAt{*soundHere(), index}, std::move(settings), turn);
}

void OpenInstrument::changeOscillator(const OscillatorAt& place, ControlValues settings, const Turn* turn)
{
    const auto& changed = *find(place.sound);
    const auto index = static_cast<size_t>(place.oscillator);
    if (settings == settingsOf(changed, index))
        return;
    rememberPresetOf(changed); // Afterwards the settings do not tell any more.
    workspace.change(setOscillator(place.sound.number, index, std::move(settings)),
                     turn != nullptr ? &turn->slider : nullptr);
    lastSeen = seenNow(); // A number that was typed for an oscillator does not open that one again.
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
    const auto copied = *sound();
    if (workspace.change(addInstrument(copied))) {
        open(instrumentCount());
        takeOver(copied);
    }
}

void OpenInstrument::followSong()
{
    if (isEmptySlot())
        open(emptySlotIsOpen ? slotCount() : instrumentCount());
    emptySlotIsOpen = isEmptySlot();
    lookAtInstruments();
    openWhatChanged();
    followSolo();
    if (const auto here = soundHere(); toldAbout && !(here && here->isSameSound(toldAbout->sound)))
        workspace.takeBack(std::exchange(toldAbout, std::nullopt)->message);
}

std::optional<OpenInstrument::Seen> OpenInstrument::seenNow() const
{
    const auto here = soundHere();
    if (!here)
        return std::nullopt;
    Seen now{*here, workspace.noteOnControls(), {}};
    for (size_t index = 0; index < mostOscillators; ++index)
        now.oscillators.at(index) = settingsOf(*soundWithNote(), index);
    for (const auto& info : allControls)
        if (info.ofWholeSound) // They are in view whichever one is open.
            now.oscillators.front().erase(std::string{info.id});
    return now;
}

// Undo and Redo can change another oscillator than the open one, and then no control on the page would move.
void OpenInstrument::openWhatChanged()
{
    const auto before = std::exchange(lastSeen, seenNow());
    if (chosenOscillator && (!lastSeen || !lastSeen->sound.isSameSound(chosenOscillator->sound)))
        chosenOscillator.reset();
    if (lastSeen && (before ? before->note : std::nullopt) != lastSeen->note)
        return openWhatIsInNote();
    if (!before || !lastSeen || before->sound != lastSeen->sound)
        return;
    const auto hasChanged = [&](int index) {
        return before->oscillators.at(static_cast<size_t>(index)) != lastSeen->oscillators.at(static_cast<size_t>(index));
    };
    if (hasChanged(oscillator()))
        return;
    for (int index = 0; index < static_cast<int>(mostOscillators); ++index)
        if (hasChanged(index))
            return openOscillator(index);
}

void OpenInstrument::openWhatIsInNote()
{
    if (std::ranges::any_of(allControls, [&](const ControlInfo& info) { return isInNote(info); }))
        return;
    for (int index = 0; index < static_cast<int>(mostOscillators); ++index)
        if (isOscillatorInNote(index))
            return openOscillator(index);
}

double OpenInstrument::value(const ControlInfo& info) const
{
    if (const auto pitch = pitchOfNote(info))
        return pitch->semitones ? std::clamp<double>(*pitch->semitones, lowestNumber(info), highestNumber(info))
                                : info.lowest;
    return storedValue(info, shownSound()).value_or(info.defaultValue);
}

double OpenInstrument::valueIn(int index, const ControlInfo& info) const
{
    if (isEmptySlot())
        return info.defaultValue;
    return readableValue(settingsWith(info, *shownSound(), index), info).value_or(info.defaultValue);
}

bool OpenInstrument::isReadable(const ControlInfo& info) const
{
    return showsArpNote(info) || storedValue(info, shownSound()).has_value();
}

juce::String OpenInstrument::text(const ControlInfo& info) const
{
    if (const auto pitch = pitchOfNote(info)) {
        const auto wide = withPitchesOfNotes(info);
        return valueText(wide, pitch->semitones ? *pitch->semitones : wide.lowest);
    }
    return isReadable(info) ? valueText(info, value(info)) : juce::String{};
}

void OpenInstrument::setText(const ControlInfo& info, const juce::String& typed)
{
    if (!showsArpNote(info)) {
        if (const auto wanted = valueFromText(info, typed, value(info)))
            set(info, *wanted);
        return;
    }
    const auto wide = withPitchesOfNotes(info);
    if (const auto wanted = valueFromText(wide, typed, value(info)))
        put(info, {toStore(wide, *wanted)});
}

double OpenInstrument::presetValue(const ControlInfo& info) const
{
    if (showsArpNote(info))
        return value(info);
    const auto from = preset();
    return storedValue(info, from ? from->sound : nullptr).value_or(info.defaultValue);
}

void OpenInstrument::set(const ControlInfo& info, double newValue, const Setting* before)
{
    if (showsArpNote(info)) {
        if (newValue != value(info))
            put(info, {toStore(info, newValue)});
        return;
    }
    const auto now = storedValue(info, soundWithNote());
    if (goesIntoNote(info) || !now || newValue != placeOf(info, *now))
        put(info, settingAt(info, newValue, before != nullptr ? *before : setting(info)));
    else
        workspace.keepByHand(nameOf(info));
}

bool OpenInstrument::isOnlyHeard(const ControlInfo& info) const
{
    return !showsArpNote(info) && storedValue(info, shownSound()) != storedValue(info, soundWithNote());
}

bool OpenInstrument::isInNote(const ControlInfo& info) const
{
    return workspace.valueInNote(nameOf(info)).has_value();
}

bool OpenInstrument::takeOutOfNote(const ControlInfo& info)
{
    if (!isInNote(info))
        return false;
    const auto turn = beginTurn(false, &info); // For one undo step.
    const HeldSlider slider = turn ? &turn->slider : nullptr;
    workspace.takeOutOfNote(nameOf(info), slider);
    for (const auto* other : switchedBy(info))
        if (!countsWithoutNote(*other, info))
            workspace.takeOutOfNote(nameOf(*other), slider);
    lastSeen = seenNow();
    return true;
}

bool OpenInstrument::isOscillatorInNote(int index) const
{
    return std::ranges::any_of(allControls, [&](const ControlInfo& info) {
        return !info.ofWholeSound && workspace.valueInNote(nameOf(info, index)).has_value();
    });
}

bool OpenInstrument::takeOscillatorOutOfNote(int index)
{
    std::vector<ControlName> names;
    for (const auto& info : allControls)
        if (!info.ofWholeSound)
            names.push_back(nameOf(info, index));
    if (!workspace.takeOutOfNote(names))
        return false;
    lastSeen = seenNow();
    return true;
}

bool OpenInstrument::refusesDrawing()
{
    return workspace.refusesInNote(nameOf(controlInfo(Control::waveform)));
}

OpenInstrument::Setting OpenInstrument::setting(const ControlInfo& info) const
{
    if (isEmptySlot())
        return {};
    if (const auto pitch = pitchOfNote(info))
        return {pitch->semitones ? ControlValue{static_cast<double>(*pitch->semitones)} : toStore(info, info.lowest)};
    auto stored = settingIn(settingsWith(info, *sound(), oscillator()), info);
    if (goesIntoNote(info)) {
        stored.value = workspace.valueInNote(nameOf(info));
        for (const auto* other : switchedBy(info))
            if (const auto value = workspace.valueInNote(nameOf(*other)))
                stored.switched.emplace(other->id, *value);
    }
    return stored;
}

std::vector<const ControlInfo*> OpenInstrument::switchedBy(const ControlInfo& info) const
{
    std::vector<const ControlInfo*> found;
    for (const auto& other : allControls)
        if (other.shownWhen && other.shownWhen->control == info.control)
            found.push_back(&other);
    return found;
}

void OpenInstrument::put(const ControlInfo& info, const Setting& wanted, const Turn* turn)
{
    if (!canPlay(info))
        return;
    // A typed pitch can match the cursor and still change other selected arp notes.
    if (wanted == setting(info) && !(turn == nullptr && showsArpNote(info))) {
        const auto isOfSong = !showsArpNote(info) && !goesIntoNote(info);
        if (isOfSong && workspace.isChangedInPlay(nameOf(info))) // The song has it already, but nobody hears it.
            workspace.keepByHand(nameOf(info));
        return;
    }
    const HeldSlider slider = turn != nullptr ? &turn->slider : nullptr;
    if (showsHeldKeys(info))
        return;
    if (showsArpNote(info)) {
        std::optional<int> semitones; // Nothing for "off".
        if (const auto* number = wanted.value ? std::get_if<double>(&*wanted.value) : nullptr)
            semitones = juce::roundToInt(*number);
        workspace.setArpPitch(*arpPitchOf(info), semitones, slider);
        return;
    }
    if (goesIntoNote(info)) {
        const bool isMoreThanOne = wanted.switched != setting(info).switched;
        const auto own = turn == nullptr && isMoreThanOne ? beginTurn(false, &info) : nullptr; // For one undo step.
        putIntoNote(info, wanted, own ? &own->slider : slider);
        return;
    }
    const auto index = info.ofWholeSound ? 0 : oscillator();
    const auto before = storedValue(info, sound());
    auto settings = settingsOf(*sound(), static_cast<size_t>(index));
    store(settings, info, wanted);
    if (index > 0) // Without any setting it would count as one that was never on.
        settings.try_emplace(std::string{oscillatorSwitch}, std::string{oscillatorIsOn});
    changeOscillator(index, std::move(settings), turn);
    if (storedValue(info, sound()) == before) // As in putWave().
        workspace.keepByHand(nameOf(info));
}

void OpenInstrument::putIntoNote(const ControlInfo& info, const Setting& wanted, HeldSlider slider)
{
    const auto before = setting(info);
    const auto slot = workspace.cursor();
    if (wanted.drawnWave != before.drawnWave)
        refusesDrawing();
    else if (!wanted.value)
        workspace.takeOutOfNote(nameOf(info), slider);
    else if (wanted.value != before.value && !workspace.moveControl(nameOf(info), *wanted.value, slider))
        return; // The note is full, and nothing of it may go.

    // What comes back goes straight into the note. If that is only selected, it has just lost this control, and
    // moveControl() would change the song.
    for (const auto* other : switchedBy(info)) {
        const auto value = stored(wanted.switched, other->id);
        if (value == stored(before.switched, other->id))
            continue;
        if (value && workspace.isArmed())
            workspace.moveControl(nameOf(*other), *value, slider);
        else if (value)
            workspace.change(setInAutomationNote(workspace.shownPlace(), slot, nameOf(*other), *value), slider);
        else if (!canCountAgain(*other, info))
            workspace.takeOutOfNote(nameOf(*other), slider);
    }
    lastSeen = seenNow();
}

/// Whether a note in the song switches back to this control and has no value for it. Then the last one before that is
/// heard again. Any note can be the next one, because of loops and jumps.
bool OpenInstrument::canCountAgain(const ControlInfo& info, const ControlInfo& itsSwitch) const
{
    constexpr bool onlyWithoutValue = true;
    return anyNoteSwitchesTo(info, itsSwitch, onlyWithoutValue);
}

/// Whether this control counts where nothing but the song or another note has set its switch.
bool OpenInstrument::countsWithoutNote(const ControlInfo& info, const ControlInfo& itsSwitch) const
{
    constexpr bool onlyWithoutValue = false;
    const auto inSong = storedValue(itsSwitch, sound()).value_or(itsSwitch.defaultValue);
    return inSong == info.shownWhen->value || anyNoteSwitchesTo(info, itsSwitch, onlyWithoutValue);
}

bool OpenInstrument::anyNoteSwitchesTo(const ControlInfo& info, const ControlInfo& itsSwitch,
                                       bool onlyWithoutValue) const
{
    const auto wanted = toStore(itsSwitch, info.shownWhen->value);
    const NamesInPatterns ofSwitch{nameOf(itsSwitch)}, ofControl{nameOf(info)};
    return anyNote(editor.song(), [&](const ControlChanges& changes, int row) {
        const auto* value = ofSwitch.findIn(changes, row);
        return value && *value == wanted && !(onlyWithoutValue && ofControl.findIn(changes, row));
    });
}

void OpenInstrument::takeBack(const ControlInfo& info, const Setting& before, const Turn& turn)
{
    if (showsArpNote(info) || workspace.isArmed()) // One turn can change several notes.
        workspace.takeBackSlider(&turn.slider);
    else
        put(info, before, &turn);
}

std::shared_ptr<const OpenInstrument::Turn> OpenInstrument::beginTurn(bool byFinger, const ControlInfo* info)
{
    const auto oscillatorNow = oscillatorHere();
    if (!oscillatorNow)
        return nullptr;
    const auto here = info != nullptr ? controlHere(*info) : std::optional{ControlAt{*oscillatorNow}};
    if (auto other = turnByFinger.lock(); byFinger && other && isOpen(*other))
        return other;
    auto turn = std::make_shared<const Turn>(workspace, *here);
    if (byFinger)
        turnByFinger = turn;
    return turn;
}

bool OpenInstrument::isOpen(const Turn& turn) const
{
    return workspace.isHeld(&turn.slider) && isStillOn(std::optional{turn.control});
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
    if (info.hidden)
        return false;
    if (!info.shownWhen)
        return true;
    const auto other = std::ranges::find(allControls, info.shownWhen->control, &ControlInfo::control);
    return other == allControls.end() || value(*other) == info.shownWhen->value;
}

std::vector<OpenInstrument::DrawnChoice> OpenInstrument::drawnChoices() const
{
    std::vector<DrawnChoice> choices;
    for (const auto& wave : allWaves.all())
        if (wave.isOwn())
            choices.push_back(
                {wave.sound->name, &drawnWaveIn(wave.sound->controls)->points, std::get<OwnPresetNumber>(wave.id)});
    const auto* here = drawnWaveIn(settingsIn(oscillator()));
    if (here != nullptr && std::ranges::none_of(choices, [&](const auto& choice) { return choice.isSameAs(*here); }))
        choices.push_back({here->name, &here->points});
    return choices;
}

std::optional<int> OpenInstrument::placeOf(const DrawnWave& wave) const
{
    const auto choices = drawnChoices();
    const auto found = std::ranges::find_if(choices, [&](const auto& choice) { return choice.isSameAs(wave); });
    return found == choices.end() ? std::nullopt : std::optional{firstDrawn + static_cast<int>(found - choices.begin())};
}

int OpenInstrument::choicesNow(const ControlInfo& info) const
{
    return info.control == Control::waveform ? firstDrawn + static_cast<int>(drawnChoices().size())
                                             : static_cast<int>(info.choices.size());
}

// Automation leaves the drawn wave as it is.
double OpenInstrument::placeOf(const ControlInfo& info, double stored) const
{
    const auto* drawn = drawnWaveIn(settingsIn(oscillator()));
    const auto isDrawn = info.control == Control::waveform && stored == firstDrawn && drawn != nullptr;
    return isDrawn ? placeOf(*drawn).value_or(firstDrawn) : stored;
}

std::optional<int> OpenInstrument::placeInPreset(const ControlInfo& info) const
{
    const auto inPreset = juce::roundToInt(presetValue(info));
    const auto from = info.control == Control::waveform && inPreset == firstDrawn ? preset() : std::nullopt;
    const auto* drawn = from ? drawnWaveIn(settingsWith(info, *from->sound, oscillator())) : nullptr;
    return drawn != nullptr ? placeOf(*drawn) : inPreset;
}

juce::String OpenInstrument::nameOfChoice(const ControlInfo& info, int place) const
{
    if (info.control != Control::waveform || place < firstDrawn)
        return valueText(info, place);
    const auto choices = drawnChoices();
    const auto& wave = choices.at(static_cast<size_t>(place - firstDrawn));
    const auto name = nameOfDrawn(wave.name);
    const auto sameName = [&](const DrawnChoice& other) { return other.number > 0 && isSameName(wave.name, other.name); };
    return wave.number == 0 && std::ranges::any_of(choices, sameName) ? name + " (in sound)" : name;
}

WaveLook OpenInstrument::lookOfWave(int place) const
{
    WaveLook look{static_cast<Waveform>(std::min(place, firstDrawn)), value(controlInfo(Control::width))};
    if (place >= firstDrawn)
        look.points = *drawnChoices().at(static_cast<size_t>(place - firstDrawn)).points;
    return look;
}

OpenInstrument::Setting OpenInstrument::settingAt(const ControlInfo& info, double place, const Setting& before) const
{
    if (info.control != Control::waveform) {
        Setting chosen{toStore(info, place)};
        for (const auto* other : switchedBy(info))
            if (const auto value = stored(before.switched, other->id); value && other->shownWhen->value == place)
                chosen.switched.emplace(other->id, *value);
        return chosen;
    }
    const auto choices = drawnChoices();
    if (const auto drawn = juce::roundToInt(place) - firstDrawn; drawn >= 0 && !choices.empty()) {
        const auto& chosen = choices[std::min(static_cast<size_t>(drawn), choices.size() - 1)];
        const auto* current = before.drawnWave ? std::get_if<DrawnWave>(&*before.drawnWave) : nullptr;
        if (current && chosen.isSameAs(*current))
            return {std::string{drawnWaveform}, before.drawnWave};
        return {std::string{drawnWaveform}, DrawnWave{chosen.name, *chosen.points}};
    }
    return {toStore(info, place), before.drawnWave};
}

std::optional<OwnPresetNumber> OpenInstrument::ownWaveHere() const
{
    const auto place = juce::roundToInt(placeNow(controlInfo(Control::waveform))) - firstDrawn;
    const auto choices = drawnChoices();
    if (isEmptySlot() || !juce::isPositiveAndBelow(place, static_cast<int>(choices.size())))
        return std::nullopt;
    const auto number = choices[static_cast<size_t>(place)].number;
    return number > 0 ? std::optional{number} : std::nullopt;
}

Status OpenInstrument::saveWave(const DrawnWave& wave, OwnPresetNumber toReplace)
{
    const auto id = idOfOwnWave(wave.name);
    if (const auto problem = allWaves.problemWith(id))
        return Error{ErrorKind::refused, problem->toStdString()};
    if (allWaves.ownNumber(id) != toReplace)
        return Error{ErrorKind::refused, "Your waves have changed just now. Look at the name again."};
    auto& own = allPresets.own();
    if (toReplace > 0)
        return own.replace(toReplace, asOwnWave(wave));
    const auto isFree = own.mayTake(id, 0);
    return isFree ? own.save(asOwnWave(wave)) : isFree;
}

Status OpenInstrument::deleteWave(OwnPresetNumber number)
{
    for (const auto& entry : allWaves.all()) {
        if (!entry.isOwn() || entry.id != SoundId{number})
            continue;
        const auto removed = allPresets.own().remove(entry.ownId());
        if (removed)
            allPresets.own().changes.sendChangeMessage(); // The song stays as it is, so nothing else tells the page.
        return removed;
    }
    return Error{ErrorKind::refused, "That wave is not there any more."};
}

bool OpenInstrument::canChange(const ControlInfo& info) const
{
    if (showsArpNote(info))
        return !isEmptySlot() && !workspace.isHalfDone();
    // The panel shows the sound with one note alone. In the song, what earlier notes changed counts as well.
    const auto canComeFromEarlierNote = [&](Control control) {
        return goesIntoNote(info) && !isInNote(controlInfo(control));
    };
    // While Arp is off, nobody hears the pitches of the arpeggiator. They still count as a part of the sound.
    const auto isIdle = arpPitchOf(info) && !isArpeggiatorOn() && !canComeFromEarlierNote(Control::arpeggio);
    if (isIdle || !canPlay(info))
        return false;
    return canComeFromEarlierNote(Control::waveform) || matters(info, settingsWith(info, *shownSound(), oscillator()));
}

bool OpenInstrument::canPlay(const ControlInfo& info) const
{
    return info.ofWholeSound ? !isEmptySlot() : isOscillatorOn(oscillator());
}

bool OpenInstrument::isArpeggiatorOn() const
{
    return value(controlInfo(Control::arpeggio)) != 0;
}

void OpenInstrument::setArpeggiator(bool shouldBeOn)
{
    set(controlInfo(Control::arpeggio), shouldBeOn ? 1 : 0);
}

bool OpenInstrument::hasOnlyRootInArp() const
{
    return isArpeggiatorOn() && !arpNoteHere() && std::ranges::none_of(allControls, [&](const ControlInfo& info) {
               return arpPitchOf(info) && !isOff(info, value(info));
           });
}

bool OpenInstrument::isArpPitchInNotes() const
{
    return std::ranges::any_of(allControls, [&](const ControlInfo& info) {
        if (!arpPitchOf(info))
            return false;
        const NamesInPatterns names{nameOf(info)};
        return anyNote(editor.song(), [&](const ControlChanges& changes, int row) {
            const auto* inNote = names.findIn(changes, row);
            const auto semitones = inNote ? valueFrom(info, *inNote) : std::nullopt;
            return semitones && !isOff(info, *semitones);
        });
    });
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

juce::String OpenInstrument::soundLabel() const
{
    if (isEmptySlot())
        return "Choose a sound";
    return shownName() + (differsFromPreset() ? " (changed)" : "");
}

// Of those that the song keeps, only the one with exactly this name. A song from elsewhere can have others that differ
// from it only in capitals.
std::vector<PresetList::Entry> OpenInstrument::allNamedLike(const Instrument& instrument) const
{
    auto entries = allPresets.allNamed(instrument.name);
    std::erase_if(entries, [&](const PresetList::Entry& entry) {
        return entry.folder.kind == SoundFolder::Kind::song && entry.sound->name != instrument.name;
    });
    return entries;
}

std::optional<PresetList::Entry> OpenInstrument::presetOf(const Instrument& instrument) const
{
    const auto sameName = allNamedLike(instrument);
    const auto* known = originOf(instrument);
    if (known == nullptr && sameName.size() == 1)
        return sameName.front();
    if (known != nullptr) // It can have another name by now, unless it is a built-in one.
        for (const auto& entry : known->sound == SoundId{} ? sameName : allPresets.all())
            if (entry.id == known->sound)
                return entry;
    if (known != nullptr && known->isSure) // Another sound with the same name is still another one.
        return std::nullopt;
    for (const auto& entry : sameName) // An opened song names every setting, a sound only the ones that somebody chose.
        if (haveSameSettings(instrument, *entry.sound))
            return entry;
    if (known == nullptr && !sameName.empty() && sameName.front().folder.kind == SoundFolder::Kind::song)
        return sameName.front();
    return std::nullopt;
}

std::optional<PresetList::Entry> OpenInstrument::keptWithItsName() const
{
    if (isSureOfOrigin())
        return std::nullopt;
    const auto named = allNamedLike(*sound());
    const auto kept = std::ranges::find_if(named, [](const PresetList::Entry& entry) { return !entry.isBuiltIn(); });
    return kept == named.end() ? std::nullopt : std::optional{*kept};
}

bool OpenInstrument::haveSameSettings(const Instrument& one, const Instrument& other) const
{
    const auto haveSameWave = [](const DrawnWave* drawn, const DrawnWave* otherDrawn) {
        return drawn == nullptr || otherDrawn == nullptr ? drawn == otherDrawn : *drawn == *otherDrawn;
    };
    const auto areSame = [&](const ControlValues& settings, const ControlValues& others) {
        return haveSameWave(drawnWaveIn(settings), drawnWaveIn(others)) && std::ranges::all_of(allControls, [&](const ControlInfo& info) {
            return !matters(info, settings) || readableValue(settings, info) == readableValue(others, info);
        });
    };
    // An oscillator that is off counts too, because its settings come back when somebody switches it on.
    const auto areSameOscillators = [&](const ControlValues& settings, const ControlValues& others) {
        return settings.empty() == others.empty() && isOn(settings) == isOn(others) && areSame(settings, others);
    };
    return one.isDrum == other.isDrum && areSame(one.controls, other.controls)
        && std::ranges::equal(one.otherOscillators, other.otherOscillators, areSameOscillators);
}

bool OpenInstrument::differsFromPreset() const
{
    const auto from = preset();
    if (!from)
        return !isEmptySlot() && !allNamedLike(*sound()).empty();
    return !haveSameSettings(*sound(), *from->sound);
}

bool OpenInstrument::hasStartingSound() const
{
    return !isEmptySlot() && !preset() && haveSameSettings(*sound(), Instrument{});
}

bool OpenInstrument::hasAlready(const Instrument& chosen, const SoundId& from) const
{
    const auto now = preset();
    return now && *now->sound == chosen && now->id == from && sound()->name == chosen.name && !differsFromPreset();
}

void OpenInstrument::load(const Instrument& preset, const SoundId& from)
{
    if (hasAlready(preset, from)) {
        // Undo has to take the choice back only when Save can write over that sound from now on, and could not before.
        const auto isNewChoice = from != SoundId{} && !mayWriteOver(from);
        if (isNewChoice && !workspace.change(nameCommand(preset.name, from)))
            return;
        remember(from);
        addVersion(preset);
        return;
    }
    if (putSound(preset)) {
        remember(isDeleted(from) ? SoundId{} : from);
        lookAtInstruments();
        tellAboutFile(from);
    }
}

bool OpenInstrument::hasSoundOf(InstrumentNumber other) const
{
    const auto* theirs = editor.song().findInstrument(other);
    if (isEmptySlot() || theirs == nullptr)
        return false;
    auto same = *theirs;
    same.colour = sound()->colour; // It belongs to the number.
    const auto from = presetOf(*theirs), mine = preset();
    return same == *sound() &&
           (from ? std::optional{from->id} : std::nullopt) == (mine ? std::optional{mine->id} : std::nullopt);
}

void OpenInstrument::loadFrom(InstrumentNumber other)
{
    const auto* theirs = editor.song().findInstrument(other);
    if (theirs == nullptr || hasSoundOf(other))
        return;
    rememberPresetOf(*theirs);
    const auto copied = *theirs;
    if (putSound(copied))
        takeOver(copied);
}

// The song keeps the old one when this one does not fit in.
bool OpenInstrument::putSound(const Instrument& preset)
{
    if (workspace.refusesWhileArmed())
        return false;
    auto command = isEmptySlot() ? addInstrument(preset) : replaceInstrument(number(), preset);
    if (const auto checkSize = checkOfSizeWith(preset))
        command.change = [change = command.change, checkSize](Song& song) -> Status {
            const auto changed = change(song);
            return changed ? checkSize(song) : changed;
        };
    if (!isEmptySlot())
        rememberPresetOf(*sound()); // Undo can bring it back when its name stands for another sound.
    const auto isIn = workspace.change(command);
    emptySlotIsOpen = isEmptySlot();
    return isIn;
}

// Only a setting that this version does not know can make a song too big to be saved.
SongSounds::Also OpenInstrument::checkOfSizeWith(const Instrument& added) const
{
    if (!hasUnknownSetting(added, allControls))
        return {};
    return [rules = soundRules](Song& song) { return checkSongFits(song, rules); };
}

// In a message that goes away by itself, so that going through the list stays quick.
void OpenInstrument::tellAboutFile(const SoundId& loaded)
{
    const auto& own = allPresets.own().all();
    const auto found =
        std::ranges::find_if(own, [&](const OwnPreset& preset) { return SoundId{preset.number} == loaded; });
    const auto message = found == own.end() ? juce::String{} : messageAbout(found->report);
    const auto here = soundHere();
    if (message.isEmpty() || !here)
        return;
    toldAbout = Told{*here, message};
    workspace.say(message);
}

std::optional<PresetList::Entry> OpenInstrument::nextPreset(int direction) const
{
    const auto entries = allPresets.all();
    if (entries.empty())
        return std::nullopt;
    const auto current = preset();
    const auto found = std::ranges::find_if(
        entries, [&](const PresetList::Entry& entry) { return current && entry.sound == current->sound; });
    const auto count = static_cast<int>(entries.size());
    // Without a preset to go on from, forwards starts at the first one and backwards at the last.
    const auto from = found != entries.end() ? static_cast<int>(found - entries.begin()) : (direction > 0 ? -1 : 0);
    return entries[static_cast<size_t>(juce::negativeAwareModulo(from + direction, count))];
}

void OpenInstrument::loadNext(int direction)
{
    if (const auto next = nextPreset(direction))
        load(*next->sound, next->id);
}

const OpenInstrument::Origin* OpenInstrument::originOf(const Instrument& instrument) const
{
    const auto found = origins.find(linkOf(instrument));
    return found == origins.end() ? nullptr : &found->second;
}

bool OpenInstrument::isSureOfOrigin() const
{
    const auto* known = isEmptySlot() ? nullptr : originOf(*sound());
    return known != nullptr && known->isSure;
}

/// Somebody has said so, by choosing the sound or by saving it.
void OpenInstrument::remember(const SoundId& from)
{
    if (!isEmptySlot())
        origins.insert_or_assign(linkOf(*sound()), Origin{.sound = from, .isSure = true, .chosenHere = true});
}

void OpenInstrument::takeOver(const Instrument& copied)
{
    if (const auto* known = originOf(copied))
        origins.insert_or_assign(linkOf(*sound()), Origin{*known});
    if (const auto known = versions.find(linkOf(copied)); known != versions.end())
        versions.insert_or_assign(linkOf(*sound()), std::vector<Instrument>{known->second});
}

bool OpenInstrument::isDeleted(const SoundId& id) const
{
    if (const auto* identity = std::get_if<Identity>(&id))
        return std::ranges::count(allPresets.inSong().all(), *identity, &Instrument::sound) == 0;
    const auto number = std::get<OwnPresetNumber>(id);
    return number > 0 && std::ranges::count(allPresets.own().all(), number, &OwnPreset::number) == 0;
}

// Not when the two only have the same name. The instrument can come from an older sound that was called that.
void OpenInstrument::rememberPresetOf(const Instrument& instrument)
{
    lookAtInstruments();
    const auto* known = originOf(instrument);
    if (known != nullptr && known->isSure)
        return;
    const auto from = presetOf(instrument);
    const auto isKnown = from && known != nullptr && known->sound == from->id; // With what its file says.
    if (from && !isKnown && haveSameSettings(instrument, *from->sound))
        origins.insert_or_assign(linkOf(instrument), Origin{from->id, false});
}

/// When the sound gets another name together with the open instrument, because the old name is gone then.
void OpenInstrument::rememberAsBest(const SoundId& from)
{
    if (!isSureOfOrigin())
        origins.insert_or_assign(linkOf(*sound()), Origin{from, false});
}

void OpenInstrument::takeName(const std::string& name)
{
    workspace.change(renameInstrument(number(), name));
}

// Before the person's own sounds change, because afterwards a name can stand for another sound.
void OpenInstrument::rememberAllPresets()
{
    for (const auto& instrument : editor.song().instruments)
        rememberPresetOf(instrument);
    for (auto& [instrument, origin] : origins)
        origin.canStillCome = false;
}

void OpenInstrument::lookAtInstruments()
{
    for (const auto& instrument : editor.song().instruments)
        if (auto& known = versions[linkOf(instrument)]; known.empty())
            known.push_back(instrument);
    lookAtOriginsIn(editor.song());
    if (const auto other = desk.songNotInView()) // The sounds can get other names before anybody looks at it.
        lookAtOriginsIn(*other);
}

void OpenInstrument::lookAtOriginsIn(const Song& song)
{
    for (const auto& instrument : song.instruments) {
        const auto* known = originOf(instrument);
        if (known != nullptr && !known->canStillCome)
            continue;
        const auto inFile = known != nullptr ? *known->asRead : song.originOf(instrument);
        if (inFile.place == SoundOrigin::Place::unknown)
            continue;
        origins.insert_or_assign(linkOf(instrument), originFrom(inFile, instrument, song));
        lookAtStateOf(instrument, inFile, song);
    }
}

// Somebody can have changed the instrument and saved only the song. Its file then notes the state of the kept sound,
// and otherwise the instrument has the settings of that state itself.
void OpenInstrument::lookAtStateOf(const Instrument& instrument, const SoundOrigin& inFile, const Song& song)
{
    const auto* known = originOf(instrument);
    const auto* kept = known->isSure ? keptSound(known->sound, song) : nullptr;
    if (kept == nullptr)
        return;
    auto& own = versions[linkOf(instrument)];
    if (own.empty())
        own.push_back(instrument);
    // The app can read the sounds a moment later than the song, so the instrument may have changed already.
    if (stateOf(*kept, soundRules) == (inFile.state.empty() ? stateOf(own.front(), soundRules) : inFile.state))
        knowAsVersion(instrument, *kept);
}

const Instrument* OpenInstrument::keptSound(const SoundId& id, const Song& song) const
{
    if (const auto* identity = std::get_if<Identity>(&id)) {
        const auto kept = std::ranges::find(song.savedSounds, *identity, &Instrument::sound);
        return kept == song.savedSounds.end() ? nullptr : &*kept;
    }
    const auto own = allPresets.numbered(std::get<OwnPresetNumber>(id));
    return own ? own->sound : nullptr;
}

std::vector<PresetList::Entry> OpenInstrument::ownNamed(const std::string& name) const
{
    auto named = allPresets.allNamed(name);
    std::erase_if(named, [](const PresetList::Entry& entry) { return !entry.isOwn(); });
    return named;
}

OpenInstrument::Origin OpenInstrument::originFrom(const SoundOrigin& inFile, const Instrument& instrument,
                                                  const Song& song) const
{
    if (inFile.place == SoundOrigin::Place::none)
        return {.sound = SoundId{}, .isSure = true};
    Origin missing{.sound = Identity(), .isSure = true, .asRead = inFile};
    if (inFile.place == SoundOrigin::Place::song) {
        const auto kept = std::ranges::find(song.savedSounds, inFile.name, &Instrument::name);
        return kept == song.savedSounds.end() ? missing : Origin{.sound = kept->sound, .isSure = true};
    }
    const auto named = ownNamed(inFile.name);
    if (named.empty()) {
        missing.canStillCome = true; // The app reads the person's sounds while a song is opened.
        return missing;
    }
    // The file names no folder, because people give songs to others. So of several with the name, none is sure, and
    // neither is the last one that is left of them. The one with these settings can be another one, when the right one
    // has changed since.
    const auto fits = [&](const PresetList::Entry& entry) { return haveSameSettings(instrument, *entry.sound); };
    const auto best = std::ranges::find_if(named, fits);
    const auto id = (best == named.end() ? named.front() : *best).id;
    return named.size() == 1 && inFile.state != oneOfSeveral ? Origin{.sound = id, .isSure = true}
                                                             : Origin{.sound = id, .isSure = false, .asRead = inFile};
}

SoundOrigin OpenInstrument::originForFile(const Instrument& instrument, const Song& song) const
{
    const auto* known = originOf(instrument);
    if (known == nullptr) // Nobody has looked at it, so what its file said still counts.
        return song.originOf(instrument);
    SoundOrigin now{.sound = instrument.sound, .origin = instrument.origin};
    const auto* kept = keptSound(known->sound, song);
    if (known->asRead) {
        // While several have the name, that is only good as long as the one that looks right is there and still has it.
        if (!known->isSure && (kept == nullptr || !isSameName(kept->name, known->asRead->name)))
            return now;
        now.place = known->asRead->place;
        now.name = known->asRead->name;
        now.state = known->isSure ? stateAsRead(instrument, known->asRead->state) : std::string{oneOfSeveral};
        return now;
    }
    if (!known->isSure)
        return now;
    now.place = SoundOrigin::Place::none;
    if (kept == nullptr)
        return now;
    now.place = std::holds_alternative<Identity>(known->sound) ? SoundOrigin::Place::song : SoundOrigin::Place::own;
    now.name = kept->name;
    if (now.place == SoundOrigin::Place::own && ownNamed(now.name).size() > 1)
        now.state = oneOfSeveral;
    else if (isVersionOf(instrument, *kept)) // Or somebody else has changed the sound, and Save has to ask later too.
        now.state = stateForFile(instrument, *kept);
    return now;
}

std::string OpenInstrument::stateForFile(const Instrument& instrument, const Instrument& kept) const
{
    return isSameVersion(instrument, kept) ? std::string{} : stateForFile(instrument, stateOf(kept, soundRules));
}

std::string OpenInstrument::stateForFile(const Instrument& instrument, const std::string& state) const
{
    return state == stateOf(instrument, soundRules) ? std::string{} : state;
}

// Without a state in the file, the instrument had the settings of the kept sound when the song was opened.
std::string OpenInstrument::stateAsRead(const Instrument& instrument, const std::string& state) const
{
    if (!state.empty())
        return stateForFile(instrument, state);
    const auto opened = versions.find(linkOf(instrument));
    return opened == versions.end() ? std::string{} : stateForFile(instrument, opened->second.front());
}

SongState OpenInstrument::withOrigins(const SongState& song) const
{
    std::vector<SoundOrigin> now;
    for (const auto& instrument : song->instruments)
        now.push_back(originForFile(instrument, *song));
    if (std::ranges::none_of(now, &SoundOrigin::isKept) && song->origins.value.empty())
        return song;
    auto written = *song;
    written.origins = now;
    return std::make_shared<const Song>(std::move(written));
}

// Settings that only a newer version of the app can use count as they are written.
bool OpenInstrument::isSameVersion(const Instrument& one, const Instrument& other) const
{
    const auto isNewer = hasUnknownSetting(one, allControls) || hasUnknownSetting(other, allControls);
    return haveSameSettings(one, other) &&
           (!isNewer || (one.controls == other.controls && one.otherOscillators == other.otherOscillators));
}

bool OpenInstrument::isVersionOf(const Instrument& instrument, const Instrument& kept) const
{
    const auto known = versions.find(linkOf(instrument));
    return known != versions.end() &&
           std::ranges::any_of(known->second, [&](const Instrument& version) { return isSameVersion(version, kept); });
}

void OpenInstrument::addVersion(const Instrument& saved)
{
    knowAsVersion(*sound(), saved);
}

void OpenInstrument::knowAsVersion(const Instrument& instrument, const Instrument& kept)
{
    if (!isVersionOf(instrument, kept))
        versions[linkOf(instrument)].push_back(kept);
}

bool OpenInstrument::mayWriteOver(const SoundId& kept) const
{
    const auto now = preset();
    if (!now || now->id != kept || now->isBuiltIn())
        return false;
    const auto* known = originOf(*sound());
    return known && known->isSure && (!now->isOwn() || known->chosenHere) && isVersionOfOpen(*now->sound);
}

// Undo brings back the sound that the instrument belonged to before, also when that was only the best guess or none. It
// takes the choice back too, so Save asks again. When Save could write over that sound before, nobody has chosen
// anything, and with the same name there is no Undo step.
Command OpenInstrument::nameCommand(const std::string& name, const std::optional<SoundId>& from) const
{
    auto command = renameInstrument(number(), name);
    if (from && mayWriteOver(*from))
        return command;
    command.change = [rename = command.change, index = static_cast<size_t>(number().value() - 1),
                      origin = Identity()](Song& song) -> Status {
        const auto renamed = rename(song);
        if (renamed)
            song.instruments.at(index).origin = origin;
        return renamed;
    };
    return command;
}

juce::String OpenInstrument::suggestName(const SoundFolder& folder) const
{
    // A sound that somebody else has made is as good as an own one, only that no folder has it yet.
    const PresetList::Entry fromElsewhere{.sound = sound(), .purpose = {}, .folder = {SoundFolder::Kind::own}};
    return allPresets.suggestName(preset().value_or(fromElsewhere), folder);
}

Status OpenInstrument::checkCanBeSaved() const
{
    if (isEmptySlot())
        return Error{ErrorKind::refused, "Choose a sound first."};
    if (isNoteArmed()) // The page shows the values of the note, and not those of the sound.
        return Error{ErrorKind::refused, "An automation note is armed. Switch that off first."};
    return Done{};
}

bool OpenInstrument::canSave() const
{
    return !isEmptySlot() && !hasStartingSound() && (!preset() || differsFromPreset());
}

void OpenInstrument::save(const std::function<void(const SaveAnswer&)>& then)
{
    if (const auto allowed = checkCanBeSaved(); !allowed)
        return then({.whyNot = toText(allowed.error().message)});
    if (!canSave())
        return;
    rememberAllPresets();
    auto from = preset();
    if (!from)
        from = keptWithItsName();
    if (from && !from->isBuiltIn() && !mayWriteOver(from->id))
        return then(
            onlyWhenAsked({from->folder, from->sound->name},
                          nameWithFolder(shownName(), from->folder.shownName()) +
                              (isSureOfOrigin() ? " has changed, or is another sound." : " may be another sound.")));
    if (from && from->isOwn())
        return saveOverOwn(*from, then);
    const SoundFolder song{SoundFolder::Kind::song};
    const auto saved = from && !from->isBuiltIn() ? saveOverInSong(*from) : saveAs(suggestName(song), song);
    then(saved ? SaveAnswer{.whereItIs = nameWithFolder(shownName(), thisSong)}
               : SaveAnswer{.whyNot = toText(saved.error().message)});
}

OpenInstrument::SaveAnswer OpenInstrument::onlyWhenAsked(const SaveAnswer::Sound& kept, const juce::String& why)
{
    return {.whyNot = why + " Choose a name for yours.", .onlyWhenAsked = kept};
}

void OpenInstrument::saveOverOwn(const PresetList::Entry& old, const std::function<void(const SaveAnswer&)>& then)
{
    const auto id = old.ownId();
    const auto folder = old.folder;
    const auto number = std::get<OwnPresetNumber>(old.id);
    auto own = ownPresetFrom(*sound(), id);
    if (!own)
        return then({.whyNot = toText(own.error().message)});
    takeName(id.name); // Undo can have given it another one.
    addVersion(*sound());
    allPresets.own().saveOver(number, std::move(own).value(), [then, id, folder](const SavedOver& answer) {
        if (answer.end == SavedOver::End::refused)
            return then(onlyWhenAsked({folder, id.name, answer.isFileGone}, toText(answer.why)));
        then(answer.end == SavedOver::End::saved ? SaveAnswer{.whereItIs = nameWithFolder(id)} : SaveAnswer{});
    });
}

Status OpenInstrument::saveOverInSong(const PresetList::Entry& old)
{
    const auto saved = allPresets.inSong().saveOver(number(), std::string{old.sound->name});
    if (saved)
        addVersion(*sound());
    return saved;
}

Status OpenInstrument::saveAs(const juce::String& name, const SoundFolder& folder,
                              const std::optional<SoundId>& toReplace)
{
    if (folder.kind == SoundFolder::Kind::defaults)
        return Error{ErrorKind::refused, "Choose This song or a folder of your own."};
    if (const auto problem = PresetList::problemWithName(name))
        return Error{ErrorKind::refused, problem->toStdString()};
    if (const auto allowed = checkCanBeSaved(); !allowed)
        return allowed;
    if (allPresets.soundNamed(name, folder) != toReplace)
        return Error{ErrorKind::refused, "Your sounds have changed just now. Look at the name again."};
    return folder.kind == SoundFolder::Kind::song ? saveInSong(name) : saveInFolder(name, folder.name);
}

void OpenInstrument::whenSaved(const std::function<void(const juce::String&)>& then)
{
    const auto kept = preset();
    if (!kept || kept->isBuiltIn())
        return;
    if (!kept->isOwn())
        return then(nameWithFolder(toText(kept->sound->name), kept->folder.shownName()));
    allPresets.own().whenSaved(std::get<OwnPresetNumber>(kept->id),
                               [then](const OwnPresetId& id) { then(nameWithFolder(id)); });
}

Status OpenInstrument::saveInSong(const juce::String& name)
{
    auto& inSong = allPresets.inSong();
    const auto newName = name.trim().toStdString();
    const auto* old = inSong.find(name);
    const auto toReplace = old != nullptr ? std::optional{old->name} : std::nullopt;
    const auto from = old != nullptr ? std::optional{SoundId{old->sound}} : std::nullopt;
    rememberAllPresets();
    const auto saved = inSong.save(number(), name, toReplace, nameCommand(newName, from).change);
    if (saved) {
        remember(inSong.find(name)->sound);
        addVersion(*sound());
    }
    return saved;
}

Status OpenInstrument::saveInFolder(const juce::String& name, const std::string& folder)
{
    const OwnPresetId id{name.trim().toStdString(), folder};
    if (const auto problem = allPresets.problemWith(id))
        return Error{ErrorKind::refused, problem->toStdString()};
    auto preset = ownPresetFrom(*sound(), id);
    if (!preset)
        return preset.error();
    rememberAllPresets();
    const auto toReplace = allPresets.ownNumber(id);
    const auto belongToIt = nameCommand(id.name, toReplace > 0 ? std::optional{SoundId{toReplace}} : std::nullopt);
    if (toReplace > 0) {
        if (const auto saved = allPresets.own().replace(toReplace, std::move(preset).value()); !saved)
            return saved;
    } else {
        if (const auto isFree = allPresets.own().mayTake(id, 0); !isFree)
            return isFree;
        if (const auto saved = allPresets.own().save(std::move(preset).value()); !saved)
            return saved;
    }
    if (workspace.change(belongToIt))
        remember(allPresets.ownNumber(id));
    addVersion(*sound());
    return Done{};
}

Result<OwnPreset> OpenInstrument::ownPresetFrom(const Instrument& from, const OwnPresetId& id) const
{
    auto own = from;
    own.colour.reset(); // It belongs to the number.
    own.name = id.name;
    OwnPreset preset{own, id.folder, reportOnceSaved(own, soundRules)};
    if (ownWaveIn(preset) != nullptr)
        return Error{ErrorKind::refused, "This folder is for your waves. Choose another folder."};
    return preset;
}

Status OpenInstrument::renamePreset(const juce::String& name)
{
    const auto from = preset();
    if (!from || from->isBuiltIn())
        return Error{ErrorKind::refused, "Only your own sounds can be renamed."};
    const auto old = from->ownId();
    const auto newName = name.trim().toStdString();
    if (const auto problem = PresetList::problemWithName(name))
        return Error{ErrorKind::refused, problem->toStdString()};
    if (!from->isOwn()) {
        rememberAllPresets();
        rememberAsBest(from->id);
        return allPresets.inSong().rename(old.name, name, renameInstrument(number(), newName).change);
    }
    const auto number = std::get<OwnPresetNumber>(from->id);
    const OwnPresetId id{newName, old.folder};
    if (const auto problem = allPresets.problemWith(id))
        return Error{ErrorKind::refused, problem->toStdString()};
    if (const auto other = allPresets.ownNumber(id); other != 0 && other != number)
        return Error{ErrorKind::refused, "This folder already has a sound with this name."};
    if (const auto isFree = allPresets.own().mayTake(id, number); !isFree)
        return isFree;
    rememberAllPresets();
    rememberAsBest(from->id);
    if (const auto renamed = allPresets.own().rename(old, newName); !renamed)
        return renamed;
    takeName(newName);
    return Done{};
}

Status OpenInstrument::deletePreset()
{
    const auto from = preset();
    if (!from || from->isBuiltIn())
        return Error{ErrorKind::refused, "Only your own sounds can be deleted."};
    rememberAllPresets();
    if (!from->isOwn())
        return allPresets.inSong().remove(from->sound->name);
    const auto removed = allPresets.own().remove(from->ownId());
    if (removed) // The song stays as it is, so nothing else tells the page and the strip that the name has changed.
        allPresets.own().changes.sendChangeMessage();
    return removed;
}

Status OpenInstrument::movePreset(OwnPresetNumber number, const OwnPresetId& to)
{
    const auto moved = allPresets.numbered(number);
    if (!moved)
        return Error{ErrorKind::refused, "That sound is not there any more."};
    if (const auto problem = allPresets.problemWith(to))
        return Error{ErrorKind::refused, problem->toStdString()};
    if (const auto other = allPresets.ownNumber(to); other != 0 && other != number)
        return Error{ErrorKind::refused, "This folder already has a sound with this name."};
    if (ownWaveIn({*moved->sound, to.folder}) != nullptr)
        return Error{ErrorKind::refused, "This folder is for your waves. Choose another folder."};
    if (const auto isFree = allPresets.own().mayTake(to, number); !isFree)
        return isFree;
    const auto from = preset();
    const auto getsName = from && from->id == SoundId{number} && moved->sound->name != to.name;
    rememberAllPresets();
    if (const auto isMoved = allPresets.own().move(number, to); !isMoved)
        return isMoved;
    if (getsName) {
        rememberAsBest(number);
        takeName(to.name);
    }
    allPresets.own().changes.sendChangeMessage(); // The song can stay as it is, as for deletePreset().
    return Done{};
}

std::optional<PresetList::Entry> OpenInstrument::entryOf(const AnySound& which) const
{
    if (const auto* theirs = std::get_if<InstrumentNumber>(&which)) {
        const auto* found = editor.song().findInstrument(*theirs);
        if (found == nullptr)
            return std::nullopt;
        const auto from = presetOf(*found);
        // Without the id of that one, because a copy beside it needs another name.
        return PresetList::Entry{found, {}, from ? from->folder : SoundFolder{SoundFolder::Kind::own}};
    }
    const auto entries = allPresets.all();
    const auto found = std::ranges::find(entries, std::get<SoundId>(which), &PresetList::Entry::id);
    return found == entries.end() ? std::nullopt : std::optional{*found};
}

// In a song from before, the file does not say which sound an instrument belongs to. After opening, only names and
// settings tell. So a copy may not have the name of an instrument, or Save would offer the copy instead of the first
// sound. A copy of a sound that the song keeps may, because an instrument with exactly that name belongs to the one in
// the song first.
std::string OpenInstrument::nameOfCopy(const Instrument& copy, const PresetList::Entry& from,
                                       const SoundFolder& to) const
{
    const auto isKeptBySong = from.folder.kind == SoundFolder::Kind::song && from.id != SoundId{};
    const auto couldGetAnInstrument = [&](const std::string& name) {
        return std::ranges::any_of(editor.song().instruments, [&](const Instrument& instrument) {
            return isSameName(instrument.name, name) && !(isKeptBySong && instrument.name == from.sound->name);
        });
    };
    auto named = copy;
    named.name = allPresets.suggestName({.sound = &copy, .purpose = {}, .folder = from.folder}, to).toStdString();
    while (couldGetAnInstrument(named.name)) {
        named.name = nextFreeName(toText(named.name), [](const juce::String&) { return false; }).toStdString();
        named.name = allPresets.suggestName({.sound = &named, .purpose = {}, .folder = to}, to).toStdString();
    }
    return named.name;
}

Result<std::optional<std::string>> OpenInstrument::copySound(const AnySound& which, const SoundFolder& to)
{
    const auto from = entryOf(which);
    if (!from)
        return Error{ErrorKind::refused, "That sound is not there any more."};
    auto copy = *from->sound;
    if (const auto* theirs = std::get_if<InstrumentNumber>(&which))
        copy.name = nameOf(theirs->value()).toStdString();
    const auto oldName = copy.name;
    copy.name = nameOfCopy(copy, *from, to);
    rememberAllPresets();
    const auto isCopied = to.kind == SoundFolder::Kind::song ? copyIntoSong(copy) : copyIntoFolder(copy, to.name);
    if (!isCopied)
        return isCopied.error();
    return copy.name == oldName ? std::nullopt : std::optional{copy.name};
}

Status OpenInstrument::copyIntoSong(const Instrument& copy)
{
    return allPresets.inSong().add(copy, checkOfSizeWith(copy));
}

Status OpenInstrument::copyIntoFolder(const Instrument& copy, const std::string& folder)
{
    const OwnPresetId id{copy.name, folder};
    if (const auto problem = allPresets.problemWith(id))
        return Error{ErrorKind::refused, problem->toStdString()};
    auto own = ownPresetFrom(copy, id);
    if (!own)
        return own.error();
    if (const auto isFree = allPresets.own().mayTake(id, 0); !isFree)
        return isFree;
    const auto saved = allPresets.own().save(std::move(own).value());
    if (saved)
        allPresets.own().changes.sendChangeMessage(); // The song stays as it is, as for deletePreset().
    return saved;
}

Status OpenInstrument::renameFolder(const std::string& folder, const juce::String& newName)
{
    if (const auto problem = allPresets.problemWithFolderName(newName, folder))
        return Error{ErrorKind::refused, problem->toStdString()};
    const auto name = newName.trim().toStdString();
    rememberAllPresets();
    if (const auto renamed = allPresets.own().renameFolder(folder, name); !renamed)
        return renamed;
    allPresets.own().changes.sendChangeMessage();
    return Done{};
}

Status OpenInstrument::deleteFolder(const std::string& folder)
{
    rememberAllPresets();
    const auto removed = allPresets.own().removeFolder(folder);
    allPresets.own().changes.sendChangeMessage(); // Some of its sounds can have gone when it is refused.
    return removed;
}

} // namespace iconsequence
