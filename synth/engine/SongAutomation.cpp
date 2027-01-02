#include "synth/engine/SongAutomation.h"

#include "core/playback/Timing.h"

#include <algorithm>
#include <bitset>
#include <cmath>
#include <limits>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <utility>

namespace iconsequence {

namespace {

static_assert(automated::count <= std::numeric_limits<std::uint16_t>::max());

constexpr float asInSong = std::numeric_limits<float>::quiet_NaN();

const std::size_t stutterHold = findEffectControl("stutter", "hold").value();
const std::size_t freeze = findEffectControl("reverb", "freeze").value();

/// Every width but 50% takes a table of its own, of almost half a megabyte. So a wave with more widths than this in one
/// song gets whole percents, which are 46.
constexpr std::size_t mostExactWidths = 64;

using Owner = ControlName::Owner;

constexpr auto firstSend = static_cast<std::size_t>(automated::TrackControl::firstSend);
/// As in TrackControl, up to the sends.
constexpr std::array<std::string_view, automated::controlsOfGroup> othersOfTrack{"volume", "mute", "solo"};

std::optional<PreparedChange> changeOfInstrument(const ControlName& name, const ControlValue& stored)
{
    const auto number = automated::numberOf(name);
    const auto control = findControl(name.setting);
    const auto value = control ? valueFrom(controlInfo(*control), stored) : std::nullopt;
    if (!number || !value)
        return std::nullopt;
    const std::size_t perRow = name.owner == Owner::ownInstrument ? tracksInPattern * automated::controlsOfInstrument : 0;
    return PreparedChange{static_cast<std::uint16_t>(*number), static_cast<std::uint16_t>(perRow),
        static_cast<float>(*value)};
}

std::optional<float> wholeFrom(const ControlValue& stored, int lowest, int highest)
{
    const auto* number = std::get_if<double>(&stored);
    if (!number || !std::isfinite(*number))
        return std::nullopt;
    return static_cast<float>(std::clamp<double>(std::round(*number), lowest, highest));
}

/// For a send, too.
std::optional<float> volumeFrom(const ControlValue& stored)
{
    return wholeFrom(stored, Volume::lowest, Volume::highest);
}

std::optional<float> switchFrom(const ControlValue& stored)
{
    if (stored == ControlValue(std::string("on")))
        return 1.0f;
    return stored == ControlValue(std::string("off")) ? std::optional(0.0f) : std::nullopt;
}

/// How much further on the same control of the next row is.
std::size_t controlsPerRow(Owner owner)
{
    if (owner == Owner::ownGroupEffect)
        return groupPlaceCount * effectControlCount;
    if (owner == Owner::ownTrackGroup)
        return automated::controlsOfGroup;
    return owner == Owner::ownTrack ? tracksInPattern * automated::controlsOfTrack : 0;
}

/// Also of four tracks together.
std::optional<PreparedChange> changeOfTrack(const ControlName& name, const ControlValue& stored)
{
    const auto number = automated::numberOf(name);
    const bool isSwitch = name.setting == "mute" || name.setting == "solo";
    const auto value = isSwitch ? switchFrom(stored) : volumeFrom(stored);
    if (!number || !value)
        return std::nullopt;
    return PreparedChange{
        static_cast<std::uint16_t>(*number), static_cast<std::uint16_t>(controlsPerRow(name.owner)), *value};
}

std::optional<PreparedChange> changeOfEffect(const ControlName& name, const ControlValue& stored)
{
    const auto control = findEffectControl(name.kind, name.setting);
    if (!control)
        return std::nullopt;
    const auto value = effectControls()[*control].from(stored);
    if (!value)
        return std::nullopt;
    return PreparedChange{static_cast<std::uint16_t>(*automated::numberOf(name)),
        static_cast<std::uint16_t>(controlsPerRow(name.owner)), static_cast<float>(*value)};
}

/// Empty for a control or a value that only a newer app has. The song keeps it, and whoever opened it was told.
std::optional<PreparedChange> prepared(const std::string& control, const ControlValue& stored)
{
    const auto name = ControlName::from(control);
    if (!name)
        return std::nullopt;
    return PreparedChange::fromStored(*name, stored);
}

/// For Hiss and Clap, all widths are the same.
float usedWidth(Waveform waveform, float width)
{
    return hasWidth(waveform) ? width : 50.0f;
}

/// Whether a control has something between two of its values.
bool canSlide(std::size_t control)
{
    if (control < automated::firstOfTracks) {
        const ControlInfo& info = controlInfo(automated::Setting::from(control).control);
        const bool isSwitch = info.scale == ControlScale::whole && info.highest - info.lowest <= 1; // Sub octave.
        return info.scale != ControlScale::choice && !isSwitch && !isOfArpeggiator(info.control);
    }
    if (control >= automated::firstOfEffects)
        return effectControls()[automated::EffectSetting::from(control).control].slides != SlideBy::jump;
    return control == automated::masterVolume || !automated::StripSetting::from(control).isSwitch();
}

float ofTrack(const TrackSettings& track, automated::TrackControl control)
{
    using automated::TrackControl;
    switch (control) {
    case TrackControl::mute:
        return track.mute ? 1.0f : 0.0f;
    case TrackControl::solo:
        return track.solo ? 1.0f : 0.0f;
    case TrackControl::volume:
        return static_cast<float>(track.volume.value());
    default:
        return static_cast<float>(track.sends[automated::placeOf(control)].value());
    }
}

/// The settings are those of the oscillator, which has the drawn wave.
OscillatorSound soundOf(Waveform waveform, float width, const ControlValues& own)
{
    ControlValues settings;
    if (const DrawnWave* drawn = drawnWaveIn(own); drawn && waveform == Waveform::drawn)
        settings[std::string(drawnWaveSetting)] = *drawn;
    for (const auto& [control, value] :
         {std::pair(Control::waveform, static_cast<double>(waveform)), std::pair(Control::width, static_cast<double>(width))})
        settings[std::string(controlInfo(control).id)] = toStore(controlInfo(control), value);
    return {settings, Identity{}};
}

std::pair<Waveform, float> waveAndWidth(const OscillatorSound& sound)
{
    return {sound.choice<Waveform>(Control::waveform), sound[Control::width]};
}

} // namespace

std::optional<PreparedChange> PreparedChange::fromStored(const ControlName& name, const ControlValue& stored)
{
    switch (name.owner) {
    case Owner::instrument:
    case Owner::ownInstrument:
        return changeOfInstrument(name, stored);
    case Owner::track:
    case Owner::ownTrack:
    case Owner::trackGroup:
    case Owner::ownTrackGroup:
        return changeOfTrack(name, stored);
    case Owner::effect:
    case Owner::masterEffect:
    case Owner::groupEffect:
    case Owner::ownGroupEffect:
        return changeOfEffect(name, stored);
    case Owner::master:
        break;
    }
    const auto value = name.setting == "volume" ? volumeFrom(stored) : std::nullopt;
    return value ? std::optional(PreparedChange{automated::masterVolume, 0, *value}) : std::nullopt;
}

std::optional<std::size_t> automated::numberOf(const ControlName& name)
{
    if (name.isOwn())
        return numberOf(name.inRow(0));
    const std::size_t owner = static_cast<std::size_t>(name.number) - 1;
    if (name.owner == Owner::master)
        return name.setting == "volume" ? std::optional(masterVolume) : std::nullopt;
    if (name.isOfEffect()) {
        const auto control = findEffectControl(name.kind, name.setting);
        const auto place = static_cast<std::size_t>(name.placeOfEffect().value());
        return control ? std::optional(EffectSetting{place, *control}.number()) : std::nullopt;
    }
    if (name.owner == Owner::instrument) {
        const auto control = findControl(name.setting);
        if (!control || (name.oscillator > 1 && controlInfo(*control).ofWholeSound))
            return std::nullopt;
        return Setting{owner, static_cast<std::size_t>(name.oscillator - 1), *control}.number();
    }
    const bool isOfGroup = name.owner == Owner::trackGroup;
    const auto send = placeOfSend(name.setting);
    const auto other = std::ranges::find(othersOfTrack, name.setting);
    if (other == othersOfTrack.end() && (!send || isOfGroup))
        return std::nullopt;
    const std::size_t inStrip =
        send ? firstSend + static_cast<std::size_t>(*send) : static_cast<std::size_t>(other - othersOfTrack.begin());
    return StripSetting{isOfGroup, owner, static_cast<TrackControl>(inStrip)}.number();
}

ControlName automated::nameOf(std::size_t number)
{
    if (number == masterVolume)
        return {.owner = Owner::master, .setting = "volume"};
    if (number >= firstOfEffects) {
        const auto setting = EffectSetting::from(number);
        const EffectControl& info = effectControls()[setting.control];
        return ControlName::ofEffect(static_cast<int>(setting.place), info.kind, info.setting);
    }
    if (number >= firstOfTracks) {
        const auto [isOfGroup, index, control] = StripSetting::from(number);
        const auto inStrip = static_cast<std::size_t>(control);
        return {.owner = isOfGroup ? Owner::trackGroup : Owner::track,
            .number = static_cast<int>(index) + 1,
            .setting = inStrip < firstSend ? std::string(othersOfTrack[inStrip])
                                           : nameOfSend(static_cast<int>(inStrip - firstSend))};
    }
    const auto [instrument, oscillator, control] = Setting::from(number);
    return {.owner = Owner::instrument,
        .number = static_cast<int>(instrument) + 1,
        .setting = std::string(controlInfo(control).id),
        .oscillator = static_cast<int>(oscillator) + 1};
}

std::size_t automated::holdOf(int place)
{
    return EffectSetting{static_cast<std::size_t>(place), stutterHold}.number();
}

std::size_t automated::freezeOf(int place)
{
    return EffectSetting{static_cast<std::size_t>(place), freeze}.number();
}

TrackSettings automated::StripSetting::allIn(const Song& song) const
{
    if (!isOfGroup)
        return song.tracks[index];
    const TrackGroupSettings& group = song.trackGroups[index];
    return {.volume = group.volume, .mute = group.mute, .solo = group.solo};
}

ControlValue automated::toStore(std::size_t number, float value)
{
    if (number < firstOfTracks)
        return iconsequence::toStore(controlInfo(Setting::from(number).control), value);
    if (number >= firstOfEffects)
        return effectControls()[EffectSetting::from(number).control].stored(static_cast<int>(std::lround(value)));
    if (number != masterVolume && StripSetting::from(number).isSwitch())
        return std::string(value != 0 ? "on" : "off");
    return std::round(double{value});
}

std::optional<float> valueInSong(std::size_t control, const Song& song, std::span<const InstrumentSound> sounds)
{
    if (control == automated::masterVolume)
        return static_cast<float>(song.masterVolume.value());
    if (control >= automated::firstOfEffects) {
        const auto setting = automated::EffectSetting::from(control);
        const auto value = effectControls()[setting.control].valueIn(effectAt(song, static_cast<int>(setting.place)));
        return value ? std::optional(static_cast<float>(*value)) : std::nullopt;
    }
    if (control >= automated::firstOfTracks) {
        const auto setting = automated::StripSetting::from(control);
        return ofTrack(setting.allIn(song), setting.control);
    }
    const auto [instrument, index, setting] = automated::Setting::from(control);
    const OscillatorSound* oscillator = instrument < sounds.size() ? sounds[instrument].oscillator(index) : nullptr;
    return oscillator ? std::optional((*oscillator)[setting]) : std::nullopt;
}

float Slide::valueAt(double tick) const
{
    const double share = (tick - static_cast<double>(begins)) / static_cast<double>(ends - begins);
    if (share <= 0)
        return from;
    if (control < automated::firstOfTracks) {
        const ControlInfo& info = controlInfo(automated::Setting::from(control).control);
        if (info.scale != ControlScale::stops) // Between two stops, it goes on evenly.
            return static_cast<float>(
                iconsequence::valueAt(info, std::lerp(positionOf(info, from), positionOf(info, to), share)));
    }
    const bool goesInOctaves = control >= automated::firstOfEffects
        && effectControls()[automated::EffectSetting::from(control).control].slides == SlideBy::octaves;
    if (goesInOctaves) {
        if (share >= 1 || from == to)
            return share >= 1 ? to : from;
        const EffectControl& info = effectControls()[automated::EffectSetting::from(control).control];
        const double floor = std::max(info.lowest, info.lowestActive);
        const double start = from > 0 ? double{from} : floor;
        const double end = to > 0 ? double{to} : floor;
        return static_cast<float>(start * std::pow(end / start, share));
    }
    return static_cast<float>(std::lerp(double{from}, double{to}, share));
}

SongAutomation::SongAutomation(
    const Song& song, std::span<const InstrumentSound> sounds, const Surroundings& surroundings)
{
    addPatterns(song);
    if (isEmpty())
        return;
    findControls(song, surroundings);
    workOutColumns(song, sounds, surroundings);
    prepareWaves(song, sounds);
}

std::vector<Slide> SongAutomation::slidesOf(const Song& song, std::span<const InstrumentSound> sounds)
{
    SongAutomation automation;
    automation.addPatterns(song);
    if (!automation.isEmpty())
        automation.workOutColumns(song, sounds, {});
    return std::move(automation.slides);
}

void SongAutomation::addPatterns(const Song& song)
{
    for (const Pattern& pattern : song.patterns)
        if (!pattern.automation.empty()) {
            numberOfPattern.resize(song.patterns.size(), -1);
            numberOfPattern[static_cast<std::size_t>(&pattern - song.patterns.data())] = static_cast<int>(patterns.size());
            addPattern(pattern);
        }
}

void SongAutomation::addPattern(const Pattern& pattern)
{
    StepsOfPattern& steps = patterns.emplace_back();
    auto note = pattern.automation.begin();
    for (int step = 0; step < stepCount; ++step) {
        steps.first[static_cast<std::size_t>(step)] = static_cast<std::uint32_t>(changes.size());
        for (; note != pattern.automation.end() && note->first.step == step; ++note)
            addNote(note->second, note->first.track);
    }
    steps.first.back() = static_cast<std::uint32_t>(changes.size());
}

/// One note can name a control by its number and as the own one of the row. Then the own name counts, so it comes last.
void SongAutomation::addNote(const AutomationNote& note, int track)
{
    for (const bool isOwn : {false, true})
        for (const auto& [control, value] : note.changes)
            if (auto change = prepared(control, value); change && (change->perRow > 0) == isOwn) {
                change->slides = note.glide && canSlide(change->control);
                change->track = static_cast<std::uint8_t>(track);
                changes.push_back(*change);
            }
}

std::span<const PreparedChange> SongAutomation::changesOn(std::size_t pattern, int step) const
{
    if (pattern >= numberOfPattern.size() || numberOfPattern[pattern] < 0)
        return {};
    const auto& first = patterns[static_cast<std::size_t>(numberOfPattern[pattern])].first;
    const auto index = static_cast<std::size_t>(step);
    return std::span(changes).subspan(first[index], first[index + 1] - first[index]);
}

/// Everything that the first steps of a column change, in the order in which it counts: step by step, and on the same
/// step from the top row down. `endOfStep` comes after the changes of each step.
template <typename Action, typename EndOfStep>
void SongAutomation::forEachChange(
    const Song& song, const Column& column, int steps, Action action, EndOfStep endOfStep) const
{
    std::array<std::optional<std::size_t>, rowCount> inRow;
    for (int row = 0; row < rowCount; ++row)
        if (const auto& id = column.at(row))
            if (const Pattern* pattern = song.findPattern(*id); pattern && !pattern->automation.empty())
                inRow[static_cast<std::size_t>(row)] = static_cast<std::size_t>(pattern - song.patterns.data());
    if (std::ranges::none_of(inRow, [](const auto& pattern) { return pattern.has_value(); }))
        return;
    for (int step = 0; step < steps; ++step) {
        for (int row = 0; row < rowCount; ++row)
            if (const auto& pattern = inRow[static_cast<std::size_t>(row)])
                for (const PreparedChange& change : changesOn(*pattern, step))
                    action(change.controlIn(row), change, SlotPosition{row * tracksInPattern + change.track, step});
        endOfStep(step);
    }
}

void SongAutomation::findControls(const Song& song, const Surroundings& surroundings)
{
    std::bitset<automated::count> found;
    for (const std::span<const Column> columns : {surroundings.before, std::span<const Column>(song.order)})
        for (const Column& column : columns)
            forEachChange(
                song, column, playedStepCount(song, column),
                [&](std::size_t control, const PreparedChange&, SlotPosition) { found.set(control); }, [](int) {});
    for (std::size_t control = 0; control < found.size(); ++control)
        if (found[control])
            changed.push_back(static_cast<std::uint16_t>(control));
}

/// Goes through the song as it plays from its beginning, and notes what holds at the start of each column and which
/// slides are under way in it.
void SongAutomation::workOutColumns(
    const Song& song, std::span<const InstrumentSound> sounds, const Surroundings& surroundings)
{
    struct LastChange {
        float value = asInSong;
        std::int64_t tick = 0;
        Slide::NoteAt note = {};
    };
    struct ChangeOnStep {
        PreparedChange change;
        SlotPosition slot;
    };
    std::vector<LastChange> last(automated::count);
    std::map<std::size_t, ChangeOnStep> onStep; // Of several changes of a control on a step, only the last one counts.
    std::vector<std::pair<std::ptrdiff_t, std::uint32_t>> underWay; // A column and the number of a slide.
    const auto columnCount = std::ssize(song.order);
    std::ptrdiff_t place = -std::ssize(surroundings.before);
    std::int64_t startTick = 0;

    const auto addSlide = [&](std::size_t control, float to, std::int64_t ends, SlotPosition slot) {
        const LastChange& start = last[control];
        const bool beginsInSong = std::isnan(start.value);
        const auto inSong = valueInSong(control, song, sounds);
        const std::int64_t begins = beginsInSong ? startTick : start.tick;
        if (!inSong || begins >= ends) // Nobody hears an oscillator that is off.
            return;
        const auto first = std::max<std::ptrdiff_t>(beginsInSong ? place : start.note.place, 0);
        for (auto each = first; each <= std::min(place, columnCount - 1); ++each)
            underWay.emplace_back(each, static_cast<std::uint32_t>(slides.size()));
        slides.push_back({static_cast<std::uint16_t>(control), beginsInSong ? *inSong : start.value, to, begins, ends,
            beginsInSong ? std::nullopt : std::optional(start.note), {place, slot}});
    };
    const auto play = [&](const Column& column) {
        const int steps = playedStepCount(song, column);
        forEachChange(
            song, column, steps,
            [&](std::size_t control, const PreparedChange& change, SlotPosition slot) {
                onStep.insert_or_assign(control, ChangeOnStep{change, slot});
            },
            [&](int step) {
                const std::int64_t tick = startTick + stepStartTick(step, song.shuffle);
                for (const auto& [control, now] : onStep) {
                    if (now.change.slides)
                        addSlide(control, now.change.value, tick, now.slot);
                    last[control] = {now.change.value, tick, {place, now.slot}};
                }
                onStep.clear();
            });
        startTick += stepStartTick(steps, song.shuffle);
        ++place;
    };

    std::ranges::for_each(surroundings.before, play);
    values.reserve(song.order.size() * changed.size());
    for (const Column& column : song.order) {
        startTicks.push_back(startTick);
        for (const std::uint16_t control : changed)
            values.push_back(last[control].value);
        play(column);
    }
    std::ranges::for_each(surroundings.after, play);

    std::ranges::stable_sort(underWay, {}, &std::pair<std::ptrdiff_t, std::uint32_t>::first);
    for (const auto& [column, slide] : underWay) {
        firstSlideOf.resize(static_cast<std::size_t>(column) + 1, static_cast<std::uint32_t>(slidesOfColumns.size()));
        slidesOfColumns.push_back(slide);
    }
    firstSlideOf.resize(song.order.size() + 1, static_cast<std::uint32_t>(slidesOfColumns.size()));
}

std::span<const std::uint32_t> SongAutomation::slidesIn(int place) const
{
    if (slides.empty())
        return {};
    const auto index = static_cast<std::size_t>(place);
    return std::span(slidesOfColumns).subspan(firstSlideOf[index], firstSlideOf[index + 1] - firstSlideOf[index]);
}

std::span<const float> SongAutomation::valuesBefore(int place) const
{
    return std::span(values).subspan(static_cast<std::size_t>(place) * changed.size(), changed.size());
}

SongAutomation::WaveOf SongAutomation::waveOfOscillator(
    std::size_t instrument, std::size_t oscillator, Waveform waveform)
{
    return {waveform == Waveform::drawn ? instrument * mostOscillators + oscillator : 0, waveform};
}

/// Every wave that an oscillator can come to have, at every width. Wherever the pattern stands or is moved to.
void SongAutomation::prepareWaves(const Song& song, std::span<const InstrumentSound> sounds)
{
    struct Reached {
        std::set<Waveform> waveforms;
        std::set<float> widths;
    };
    using Oscillator = std::pair<std::size_t, std::size_t>; // The instrument, and which of its oscillators.
    std::map<Oscillator, Reached> byOscillator;
    const auto inSong = [&](const Oscillator& oscillator) {
        const auto& [instrument, index] = oscillator;
        return instrument < sounds.size() ? sounds[instrument].oscillator(index) : nullptr;
    };
    for (const PreparedChange& change : changes) {
        const Control control = automated::Setting::from(change.control).control;
        if (change.control >= automated::firstOfTracks || (control != Control::waveform && control != Control::width))
            continue;
        for (int row = 0; row < (change.perRow > 0 ? rowCount : 1); ++row) {
            const auto setting = automated::Setting::from(change.controlIn(row));
            Reached& reached = byOscillator[{setting.instrument, setting.oscillator}];
            if (control == Control::waveform)
                reached.waveforms.insert(static_cast<Waveform>(static_cast<int>(change.value)));
            else
                reached.widths.insert(change.value);
        }
    }

    // On its way, a width goes through whole percents. When a loop begins on the way, it can come from any width.
    for (const Slide& slide : slides) {
        const auto [instrument, index, control] = automated::Setting::from(slide.control);
        if (slide.control >= automated::firstOfTracks || control != Control::width || !inSong({instrument, index}))
            continue;
        std::set<float>& widths = byOscillator[{instrument, index}].widths;
        widths.insert({slide.from, slide.to, (*inSong({instrument, index}))[Control::width]});
        const bool canBeginInLoop = std::ranges::any_of(
            startTicks, [&](std::int64_t start) { return slide.isUnderWay(static_cast<double>(start)); });
        const float lowest = canBeginInLoop ? *widths.begin() : std::min(slide.from, slide.to);
        const float highest = canBeginInLoop ? *widths.rbegin() : std::max(slide.from, slide.to);
        for (float one = std::ceil(lowest); one <= highest; ++one)
            widths.insert(one);
    }

    std::map<WaveOf, std::set<float>> widthsOf;
    for (auto& [oscillator, reached] : byOscillator) {
        const auto& [instrument, index] = oscillator;
        const OscillatorSound* own = inSong(oscillator);
        if (!own)
            continue;
        const auto [ownWaveform, ownWidth] = waveAndWidth(*own);
        reached.waveforms.insert(ownWaveform);
        reached.widths.insert(ownWidth);
        for (const Waveform each : reached.waveforms)
            for (const float one : reached.widths)
                if (each != Waveform::drawn || drawnWaveIn(settingsOf(song.instruments[instrument], index)))
                    widthsOf[waveOfOscillator(instrument, index, each)].insert(usedWidth(each, one));
    }
    for (const auto& [each, exact] : widthsOf) {
        std::set<float> made = exact;
        if (exact.size() > mostExactWidths) {
            made.clear();
            for (const float one : exact)
                made.insert(std::round(one));
        }
        const Instrument& owner = song.instruments[each.oscillator / mostOscillators];
        for (const float one : made)
            waves.push_back({each, soundOf(each.waveform, one, settingsOf(owner, each.oscillator % mostOscillators))});
    }
}

const OscillatorSound* SongAutomation::soundWithWave(
    std::size_t instrument, std::size_t oscillator, Waveform waveform, float width) const
{
    const auto same =
        std::ranges::equal_range(waves, waveOfOscillator(instrument, oscillator, waveform), {}, &PreparedWave::wave);
    if (same.empty())
        return nullptr;
    const float wanted = usedWidth(waveform, width);
    const auto nearest = std::ranges::min_element(same, {}, [&](const PreparedWave& each) {
        return std::abs(each.sound[Control::width] - wanted);
    });
    return &nearest->sound;
}

} // namespace iconsequence
