#include "synth/instruments/OldChords.h"

#include "synth/instruments/Chords.h"
#include "synth/instruments/ControlTable.h"

#include <algorithm>
#include <array>
#include <bitset>
#include <cmath>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace iconsequence {

namespace {

/// Nothing when only a newer version can use it.
std::optional<double> valueIn(const ControlValues& settings, Control control)
{
    const ControlInfo& info = controlInfo(control);
    const auto stored = settings.find(std::string(info.id));
    return stored == settings.end() ? info.defaultValue : valueFrom(info, stored->second);
}

void put(ControlValues& settings, Control control, double value)
{
    const ControlInfo& info = controlInfo(control);
    settings[std::string(info.id)] = toStore(info, value);
}

/// The levels with which the same chord comes from oscillators of their own. The sub plays only once, with the first.
struct Levels {
    double firstVolume;
    double otherVolume;
    double sub; ///< In percent.
};

/// All notes and the sub share the loudness of one, and in an oscillator of its own each shares it only with its sub.
Levels levelsFor(double volume, double sub, std::size_t notes)
{
    const double each = std::sqrt(static_cast<double>(notes));
    const double share = sub / 100;
    const double shareOfOne = share * each;
    const double wave = volume / (each * std::sqrt(1 + share * share));
    return {wave * std::sqrt(1 + shareOfOne * shareOfOne), wave, 100 * shareOfOne};
}

/// Noise makes no chord.
bool canMakeChord(double wave)
{
    return waveOf(static_cast<Waveform>(static_cast<int>(wave))).table.has_value();
}

/// What Roll plays in turn, and nothing without a chord. Nothing at all comes back for a sound without Roll and for one of
/// a newer version.
std::optional<std::span<const int>> notesOfRoll(const Instrument& sound)
{
    const auto speed = valueIn(sound.controls, Control::roll);
    const auto kind = valueIn(sound.controls, Control::chord);
    if (!speed || !kind || *speed == 0)
        return std::nullopt;
    const auto chord = static_cast<Chord>(static_cast<int>(*kind));
    return chord == Chord::off ? std::span<const int>() : chordNotes(chord);
}

bool hasTone(const Instrument& sound)
{
    return canMakeChord(valueIn(sound.controls, Control::waveform).value_or(0));
}

/// A chord that oscillators can take over.
struct OldChord {
    std::span<const int> notes;
    double tune;
    double volume;
    double sub;
};

/// The levels of its oscillators, or nothing when the sub would go over its limit.
std::optional<Levels> levelsOf(const OldChord& chord, double volume, double sub)
{
    const Levels levels = levelsFor(volume, sub, chord.notes.size());
    return levels.sub > controlInfo(Control::subLevel).highest ? std::nullopt : std::optional(levels);
}

bool fits(const OldChord& chord, double tune)
{
    return tune + std::ranges::max(chord.notes) <= controlInfo(Control::tune).highest;
}

/// The arpeggiator then plays its pitches in place of a chord, but each oscillator would play all of them.
bool playsAllAtOnce(const Instrument& sound)
{
    const auto speed = valueIn(sound.controls, Control::arpeggioSpeed);
    return speed && controlInfo(Control::arpeggioSpeed).choices[static_cast<std::size_t>(*speed)].amount == 0;
}

/// Empty for a sound without one, and for one that has to stay as it is.
std::optional<OldChord> chordToReplace(const Instrument& sound)
{
    const auto kind = valueIn(sound.controls, Control::chord);
    const auto roll = valueIn(sound.controls, Control::roll);
    const auto wave = valueIn(sound.controls, Control::waveform);
    if (!kind || !roll || !wave || *kind == 0 || *roll != 0 || hasOtherOscillators(sound) || !canMakeChord(*wave)
        || playsAllAtOnce(sound))
        return std::nullopt;
    const OldChord chord{.notes = chordNotes(static_cast<Chord>(static_cast<int>(*kind))),
                         .tune = valueIn(sound.controls, Control::tune).value_or(0),
                         .volume = valueIn(sound.controls, Control::volume).value_or(1),
                         .sub = valueIn(sound.controls, Control::subLevel).value_or(0)};
    return fits(chord, chord.tune) && levelsOf(chord, chord.volume, chord.sub) ? std::optional(chord) : std::nullopt;
}

bool changesSound(const ControlChanges& changes, const ControlName& sound)
{
    const std::string start = sound.text();
    const auto first = changes.lower_bound(start);
    return first != changes.end() && first->first.starts_with(start);
}

/// The changes of an automation note, with those of the other oscillators beside the ones that it makes in this sound.
/// Empty when they cannot follow. When only one of Volume and Sub changes, the other one counts as the sound itself has it.
std::optional<ControlChanges> forAllOscillators(const ControlChanges& changes, const ControlName& sound,
                                                const OldChord& chord)
{
    ControlChanges all = changes;
    const auto put = [&](Control control, std::size_t note, const ControlValue& value) {
        ControlName name = sound;
        name.setting = controlInfo(control).id;
        name.oscillator = static_cast<int>(note) + 1;
        all[name.text()] = value;
    };
    std::optional<double> volume;
    std::optional<double> sub;
    const std::string start = sound.text();
    for (auto change = changes.lower_bound(start); change != changes.end() && change->first.starts_with(start); ++change) {
        const auto name = ControlName::from(change->first);
        const auto control = name && name->oscillator == 1 ? findControl(name->setting) : std::nullopt;
        if (!control || controlInfo(*control).ofWholeSound)
            continue;
        const auto value = valueFrom(controlInfo(*control), change->second);
        if (control == Control::volume)
            volume = value;
        else if (control == Control::subLevel)
            sub = value;
        else if (value && ((control == Control::waveform && !canMakeChord(*value))
                           || (control == Control::tune && !fits(chord, *value))))
            return std::nullopt;
        else
            for (std::size_t note = 1; note < chord.notes.size(); ++note)
                put(*control, note,
                    value && control == Control::tune ? ControlValue(*value + chord.notes[note]) : change->second);
    }
    if (!volume && !sub)
        return all;
    const auto levels = levelsOf(chord, volume.value_or(chord.volume), sub.value_or(chord.sub));
    if (!levels)
        return std::nullopt;
    if (sub)
        put(Control::subLevel, 0, levels->sub);
    put(Control::volume, 0, levels->firstVolume);
    for (std::size_t note = 1; note < chord.notes.size(); ++note)
        put(Control::volume, note, levels->otherVolume);
    return all;
}

/// The levels of the oscillators depend on Volume and Sub together. So a note that changes only one of them would also
/// need the other one as an earlier note has left it, and nobody knows which note that will be.
class LoudnessChanges {
public:
    void add(const ControlChanges& changes, ControlName sound)
    {
        const auto isChanged = [&](Control control) {
            sound.setting = controlInfo(control).id;
            return changes.contains(sound.text());
        };
        const bool volume = isChanged(Control::volume);
        const bool sub = isChanged(Control::subLevel);
        anyVolume = anyVolume || volume;
        anySub = anySub || sub;
        anyAlone = anyAlone || volume != sub;
    }
    bool canBeFollowed() const { return !(anyVolume && anySub && anyAlone); }

private:
    bool anyVolume = false;
    bool anySub = false;
    bool anyAlone = false;
};

/// The rows in which a pattern stands.
std::bitset<rowCount> rowsOf(const Song& song, PatternId pattern)
{
    std::bitset<rowCount> rows;
    for (const Column& column : song.order)
        for (int row = 0; row < rowCount; ++row)
            if (column.at(row) == pattern)
                rows.set(static_cast<std::size_t>(row));
    return rows;
}

/// Whether an automation note gives this control of the instrument such a value. It is asked about nothing when only a
/// newer app can use the value.
template <typename IsSuch>
bool getsFromAutomation(const Song& song, int instrument, Control control, IsSuch isSuch)
{
    const int row = (instrument - 1) / tracksInPattern;
    const ControlName byNumber{ControlName::Owner::instrument, instrument, std::string(controlInfo(control).id)};
    const auto isChanged = [&](const ControlChanges& changes, const ControlName& name) {
        const auto change = changes.find(name.text());
        return change != changes.end() && isSuch(valueFrom(controlInfo(control), change->second));
    };
    return std::ranges::any_of(song.patterns, [&](const Pattern& pattern) {
        if (pattern.automation.empty())
            return false;
        const bool isInRow = row < rowCount && rowsOf(song, pattern.id).test(static_cast<std::size_t>(row));
        return std::ranges::any_of(pattern.automation, [&](const auto& place) {
            const ControlChanges& changes = place.second.changes;
            return isChanged(changes, byNumber) || (isInRow && isChanged(changes, byNumber.ownOf(row)));
        });
    });
}

/// The same, or whether the sound itself has such a value. The number is 0 for a saved sound.
template <typename IsSuch>
bool everHas(const Instrument& sound, const Song& song, int number, Control control, IsSuch isSuch)
{
    return isSuch(valueIn(sound.controls, control))
        || (number > 0 && getsFromAutomation(song, number, control, isSuch));
}

/// Whether one gives it a wave that plays the chord, or one that only a newer app has.
bool getsToneFromAutomation(const Song& song, int instrument)
{
    return getsFromAutomation(song, instrument, Control::waveform,
                              [](std::optional<double> wave) { return !wave || canMakeChord(*wave); });
}

/// Lets all automation notes change the other oscillators of this instrument too. If one of them cannot, nothing changes.
bool letAutomationFollow(Song& song, int instrument, const OldChord& chord)
{
    const int row = (instrument - 1) / tracksInPattern;
    const ControlName byNumber{ControlName::Owner::instrument, instrument, {}};
    const ControlName byTrack = byNumber.ownOf(row);
    std::vector<std::pair<AutomationNote*, ControlChanges>> next;
    std::size_t total = 0;
    LoudnessChanges loudness;
    for (Pattern& pattern : song.patterns) {
        if (pattern.automation.empty())
            continue;
        const std::bitset<rowCount> rows = row < rowCount ? rowsOf(song, pattern.id) : std::bitset<rowCount>();
        const bool isInRow = row < rowCount && rows.test(static_cast<std::size_t>(row));
        for (auto& [position, note] : pattern.automation) {
            const bool byItsTrack = isInRow && changesSound(note.changes, byTrack);
            if (!byItsTrack && !changesSound(note.changes, byNumber)) {
                total += note.changes.size();
                continue;
            }
            if (byItsTrack && rows.count() > 1)
                return false; // In another row, the same names belong to another sound.
            loudness.add(note.changes, byNumber);
            if (byItsTrack)
                loudness.add(note.changes, byTrack);
            auto changes = forAllOscillators(note.changes, byNumber, chord);
            if (changes && byItsTrack)
                changes = forAllOscillators(*changes, byTrack, chord);
            if (!changes || changes->size() > static_cast<std::size_t>(mostChangesInNote))
                return false;
            total += changes->size();
            next.emplace_back(&note, std::move(*changes));
        }
    }
    if (total > static_cast<std::size_t>(mostAutomationChanges) || !loudness.canBeFollowed())
        return false;
    for (auto& [note, changes] : next)
        note->changes = std::move(changes);
    return true;
}

/// In place of Chord and Roll. It stays off where Roll was not heard, but it keeps the notes.
Instrument withArpeggiator(Instrument sound, std::span<const int> notes, bool isHeard)
{
    ControlValues& settings = sound.controls;
    if (!notes.empty()) {
        constexpr std::array boxes{
            Control::arpeggio1, Control::arpeggio2, Control::arpeggio3, Control::arpeggio4, Control::arpeggio5};
        static_assert(boxes.size() >= mostChordNotes);
        for (std::size_t index = 0; index < boxes.size(); ++index)
            put(settings, boxes[index], index < notes.size() ? notes[index] : controlInfo(boxes[index]).lowest); // Off.
        const ControlValue speed = settings.at(std::string(controlInfo(Control::roll).id)); // Both have the same ones.
        settings[std::string(controlInfo(Control::arpeggioSpeed).id)] = speed;
        put(settings, Control::arpeggio, isHeard ? 1 : 0);
    }
    put(settings, Control::chord, 0);
    put(settings, Control::roll, 0);
    return sound;
}

/// The first pitch of the arpeggiator in the files.
constexpr Control oldRoot = Control::arpeggio1;

Instrument withNoteAsRoot(Instrument sound)
{
    const auto root = sound.controls.find(std::string(controlInfo(oldRoot).id));
    if (root != sound.controls.end())
        root->second = toStore(controlInfo(oldRoot), 0);
    return sound;
}

bool changesOldRoot(std::string_view control)
{
    const std::string_view id = controlInfo(oldRoot).id;
    if (!control.ends_with(id))
        return false;
    const auto name = ControlName::from(control);
    return name && name->setting == id
        && (name->owner == ControlName::Owner::instrument || name->owner == ControlName::Owner::ownInstrument);
}

Song withNoteAsRoot(Song song)
{
    for (auto* sounds : {&song.instruments, &song.savedSounds})
        for (Instrument& sound : *sounds)
            sound = withNoteAsRoot(std::move(sound));
    for (Pattern& pattern : song.patterns) {
        for (TrackSlots& track : pattern.slots)
            for (Slot& slot : track)
                if (Note* note = std::get_if<Note>(&slot); note && note->arp)
                    note->arp->set(0, 0);
        for (auto& [position, note] : pattern.automation)
            std::erase_if(note.changes, [](const auto& change) { return changesOldRoot(change.first); });
    }
    return song;
}

/// A chord whose first pitch is not the note. With all of them off, the note was heard.
bool isWithoutRoot(const ArpPitches& chord)
{
    ArpPitches allOff;
    allOff.set(0, std::nullopt);
    return chord.at(0) != 0 && chord != allOff;
}

bool hasArpNoteWithoutRoot(const Song& song, int instrument)
{
    const auto isSuch = [](const Slot& slot) {
        const Note* note = std::get_if<Note>(&slot);
        return note && note->arp && isWithoutRoot(*note->arp);
    };
    const auto namesIt = [&](const Slot& slot) {
        return isSuch(slot) && std::get<Note>(slot).instrument.value() == instrument;
    };
    // With Track Lock, a note names only the instrument of the first row in which its pattern stands.
    const int track = instrument - 1;
    const bool ownsTrack = song.trackLock && track >= 0 && track < trackCount;
    const auto isOnItsTrack = [&](const Pattern& pattern) {
        const auto row = static_cast<std::size_t>(rowOf(track));
        return std::ranges::any_of(pattern.slots.at(static_cast<std::size_t>(track % tracksInPattern)), isSuch)
            && rowsOf(song, pattern.id).test(row);
    };
    return std::ranges::any_of(song.patterns, [&](const Pattern& pattern) {
        return std::ranges::any_of(pattern.slots,
                                   [&](const TrackSlots& slots) { return std::ranges::any_of(slots, namesIt); })
            || (ownsTrack && isOnItsTrack(pattern));
    });
}

/// The same for the boxes of a sound, as far as its arpeggiator is ever on.
bool boxesLeftOutRoot(const Instrument& sound, const Song& song, int number)
{
    const auto isOnAt = [](Control box) {
        return [box](std::optional<double> value) { return value && !isOff(controlInfo(box), *value); };
    };
    if (!everHas(sound, song, number, Control::arpeggio, [](std::optional<double> on) { return on.value_or(0) != 0; }))
        return false;
    if (everHas(sound, song, number, oldRoot, [&](std::optional<double> v) { return isOnAt(oldRoot)(v) && *v != 0; }))
        return true;
    return everHas(sound, song, number, oldRoot, [](auto value) { return value && isOff(controlInfo(oldRoot), *value); })
        && std::ranges::any_of(
               std::array{Control::arpeggio2, Control::arpeggio3, Control::arpeggio4, Control::arpeggio5},
               [&](Control box) { return everHas(sound, song, number, box, isOnAt(box)); });
}

} // namespace

Instrument withOscillatorsForChord(Instrument sound)
{
    ControlValues& settings = sound.controls;
    if (const auto wave = valueIn(settings, Control::waveform);
        wave && !canMakeChord(*wave) && valueIn(settings, Control::roll) == 0.0 && !hasOtherOscillators(sound)
        && valueIn(settings, Control::chord).value_or(0) != 0) {
        put(settings, Control::chord, 0);
        return sound;
    }
    const auto chord = chordToReplace(sound);
    if (!chord)
        return sound;

    const Levels levels = *levelsOf(*chord, chord->volume, chord->sub);
    put(settings, Control::chord, 0);
    ControlValues other = settingsOfOneOscillator(settings);
    other[std::string(oscillatorSwitch)] = std::string(oscillatorIsOn);
    put(other, Control::subLevel, 0);
    put(other, Control::volume, levels.otherVolume);
    for (std::size_t note = 1; note < chord->notes.size(); ++note) {
        put(other, Control::tune, chord->tune + chord->notes[note]);
        put(other, Control::waveStart, 100 * static_cast<double>(note) / mostChordNotes); // As the chord did.
        sound.otherOscillators[note - 1] = other;
    }
    put(settings, Control::subLevel, levels.sub);
    put(settings, Control::volume, levels.firstVolume);
    return sound;
}

Song withOscillatorsForChords(Song song)
{
    for (std::size_t index = 0; index < song.instruments.size(); ++index) {
        Instrument& sound = song.instruments[index];
        const int number = static_cast<int>(index) + 1;
        const auto chord = chordToReplace(sound);
        if (chord ? letAutomationFollow(song, number, *chord) : !getsToneFromAutomation(song, number))
            sound = withOscillatorsForChord(std::move(sound));
    }
    for (Instrument& sound : song.savedSounds)
        sound = withOscillatorsForChord(std::move(sound));
    return song;
}

Instrument withArpeggiatorForRoll(Instrument sound)
{
    const auto notes = notesOfRoll(sound);
    const bool isHeard = hasTone(sound);
    return notes ? withArpeggiator(std::move(sound), *notes, isHeard) : sound;
}

bool movesMoreThanRoll(const Instrument& oldSound, const Song& song, int number)
{
    const auto notes = notesOfRoll(oldSound);
    if (!notes || notes->empty() || !(hasTone(oldSound) || (number > 0 && getsToneFromAutomation(song, number))))
        return false;
    return std::ranges::any_of(oldSound.otherOscillators, isOn)
        || everHas(oldSound, song, number, Control::subLevel,
                   [](std::optional<double> level) { return level.value_or(0) > 0; })
        || everHas(oldSound, song, number, Control::waveform,
                   [](std::optional<double> wave) { return wave == static_cast<double>(Waveform::crunch); });
}

Instrument broughtUpToDate(Instrument sound)
{
    return withOscillatorsForChord(withArpeggiatorForRoll(withNoteAsRoot(std::move(sound))));
}

Song broughtUpToDate(Song song)
{
    song = withNoteAsRoot(std::move(song));
    for (std::size_t index = 0; index < song.instruments.size(); ++index) {
        Instrument& sound = song.instruments[index];
        if (const auto notes = notesOfRoll(sound)) {
            const bool isHeard = hasTone(sound) || getsToneFromAutomation(song, static_cast<int>(index) + 1);
            sound = withArpeggiator(std::move(sound), *notes, isHeard);
        }
    }
    for (Instrument& sound : song.savedSounds)
        sound = withArpeggiatorForRoll(std::move(sound));
    return withOscillatorsForChords(std::move(song));
}

bool soundsDifferentNow(const Instrument& oldSound, const Song& song, int number)
{
    return movesMoreThanRoll(oldSound, song, number) || hasArpNoteWithoutRoot(song, number)
        || boxesLeftOutRoot(oldSound, song, number);
}

} // namespace iconsequence
