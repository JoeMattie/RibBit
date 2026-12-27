#include "synth/engine/SongAutomation.h"

#include <algorithm>
#include <bitset>
#include <cmath>
#include <limits>
#include <map>
#include <set>
#include <string>
#include <utility>

namespace iconsequence {

namespace {

static_assert(automated::count <= std::numeric_limits<std::uint16_t>::max());

constexpr float asInSong = std::numeric_limits<float>::quiet_NaN();

/// Every width but 50% takes a table of its own, of almost half a megabyte. So a wave with more widths than this in one
/// song gets whole percents, which are 46.
constexpr std::size_t mostExactWidths = 64;

using Owner = ControlName::Owner;

std::optional<PreparedChange> changeOfInstrument(const ControlName& name, const ControlValue& stored)
{
    if (name.oscillator > 1)
        return std::nullopt; // The synth does not play these yet.
    const auto control = findControl(name.setting);
    const auto value = control ? valueFrom(controlInfo(*control), stored) : std::nullopt;
    if (!value)
        return std::nullopt;
    const std::size_t number =
        static_cast<std::size_t>(name.number - 1) * controlCount + static_cast<std::size_t>(*control);
    const std::size_t perRow = name.owner == Owner::ownInstrument ? tracksInPattern * controlCount : 0;
    return PreparedChange{
        static_cast<std::uint16_t>(number), static_cast<std::uint16_t>(perRow), static_cast<float>(*value)};
}

std::optional<float> volumeFrom(const ControlValue& stored)
{
    const auto* number = std::get_if<double>(&stored);
    if (!number || !std::isfinite(*number))
        return std::nullopt;
    return static_cast<float>(std::clamp<double>(std::round(*number), Volume::lowest, Volume::highest));
}

std::optional<float> switchFrom(const ControlValue& stored)
{
    if (stored == ControlValue(std::string("on")))
        return 1.0f;
    return stored == ControlValue(std::string("off")) ? std::optional(0.0f) : std::nullopt;
}

std::optional<PreparedChange> changeOfTrack(const ControlName& name, const ControlValue& stored)
{
    using automated::TrackControl;
    const bool isVolume = name.setting == "volume";
    if (!isVolume && name.setting != "mute" && name.setting != "solo")
        return std::nullopt;
    const auto value = isVolume ? volumeFrom(stored) : switchFrom(stored);
    if (!value)
        return std::nullopt;
    const TrackControl control =
        isVolume ? TrackControl::volume : name.setting == "mute" ? TrackControl::mute : TrackControl::solo;
    const std::size_t number = automated::firstOfTracks
        + static_cast<std::size_t>(name.number - 1) * automated::controlsOfTrack + static_cast<std::size_t>(control);
    const std::size_t perRow = name.owner == Owner::ownTrack ? tracksInPattern * automated::controlsOfTrack : 0;
    return PreparedChange{static_cast<std::uint16_t>(number), static_cast<std::uint16_t>(perRow), *value};
}

/// Empty for a control or a value that only a newer app has. The song keeps it, and whoever opened it was told.
std::optional<PreparedChange> prepared(const std::string& control, const ControlValue& stored)
{
    const auto name = ControlName::from(control);
    if (!name)
        return std::nullopt;
    switch (name->owner) {
    case Owner::instrument:
    case Owner::ownInstrument:
        return changeOfInstrument(*name, stored);
    case Owner::track:
    case Owner::ownTrack:
        return changeOfTrack(*name, stored);
    case Owner::master:
        break;
    }
    const auto value = name->setting == "volume" ? volumeFrom(stored) : std::nullopt;
    return value ? std::optional(PreparedChange{automated::masterVolume, 0, *value}) : std::nullopt;
}

/// For Hiss and Clap, all widths are the same.
float usedWidth(Waveform waveform, float width)
{
    return hasWidth(waveform) ? width : 50.0f;
}

InstrumentSound soundOf(Waveform waveform, float width)
{
    Instrument instrument;
    for (const auto& [control, value] :
         {std::pair(Control::waveform, static_cast<double>(waveform)), std::pair(Control::width, static_cast<double>(width))})
        instrument.controls[std::string(controlInfo(control).id)] = toStore(controlInfo(control), value);
    return InstrumentSound(instrument);
}

std::pair<Waveform, float> waveAndWidth(const InstrumentSound& sound)
{
    return {sound.choice<Waveform>(Control::waveform), sound[Control::width]};
}

} // namespace

SongAutomation::SongAutomation(
    const Song& song, std::span<const InstrumentSound> sounds, std::span<const Column> playedBefore)
{
    for (const Pattern& pattern : song.patterns)
        if (!pattern.automation.empty()) {
            numberOfPattern.resize(song.patterns.size(), -1);
            numberOfPattern[static_cast<std::size_t>(&pattern - song.patterns.data())] = static_cast<int>(patterns.size());
            addPattern(pattern);
        }
    if (isEmpty())
        return;
    findControls(song, playedBefore);
    workOutColumns(song, playedBefore);
    prepareWaves(sounds);
}

void SongAutomation::addPattern(const Pattern& pattern)
{
    StepsOfPattern& steps = patterns.emplace_back();
    auto note = pattern.automation.begin();
    for (int step = 0; step < stepCount; ++step) {
        steps.first[static_cast<std::size_t>(step)] = static_cast<std::uint32_t>(changes.size());
        for (; note != pattern.automation.end() && note->first.step == step; ++note)
            addNote(note->second);
    }
    steps.first.back() = static_cast<std::uint32_t>(changes.size());
}

/// One note can name a control by its number and as the own one of the row. Then the own name counts, so it comes last.
void SongAutomation::addNote(const AutomationNote& note)
{
    for (const bool isOwn : {false, true})
        for (const auto& [control, value] : note.changes)
            if (const auto change = prepared(control, value); change && (change->perRow > 0) == isOwn)
                changes.push_back(*change);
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
/// step from the top row down.
template <typename Action>
void SongAutomation::forEachChange(const Song& song, const Column& column, int steps, Action action) const
{
    std::array<std::optional<std::size_t>, rowCount> inRow;
    for (int row = 0; row < rowCount; ++row)
        if (const auto& id = column.at(row))
            if (const Pattern* pattern = song.findPattern(*id); pattern && !pattern->automation.empty())
                inRow[static_cast<std::size_t>(row)] = static_cast<std::size_t>(pattern - song.patterns.data());
    if (std::ranges::none_of(inRow, [](const auto& pattern) { return pattern.has_value(); }))
        return;
    for (int step = 0; step < steps; ++step)
        for (int row = 0; row < rowCount; ++row)
            if (const auto& pattern = inRow[static_cast<std::size_t>(row)])
                for (const PreparedChange& change : changesOn(*pattern, step))
                    action(change.controlIn(row), change.value);
}

void SongAutomation::findControls(const Song& song, std::span<const Column> playedBefore)
{
    std::bitset<automated::count> found;
    for (const std::span<const Column> columns : {playedBefore, std::span<const Column>(song.order)})
        for (const Column& column : columns)
            forEachChange(song, column, playedStepCount(song, column), [&](std::size_t control, float) { found.set(control); });
    for (std::size_t control = 0; control < found.size(); ++control)
        if (found[control])
            changed.push_back(static_cast<std::uint16_t>(control));
}

void SongAutomation::workOutColumns(const Song& song, std::span<const Column> playedBefore)
{
    std::vector<float> now(automated::count, asInSong);
    const auto play = [&](const Column& column) {
        forEachChange(song, column, playedStepCount(song, column),
                      [&](std::size_t control, float value) { now[control] = value; });
    };
    std::ranges::for_each(playedBefore, play);
    values.reserve(song.order.size() * changed.size());
    for (const Column& column : song.order) {
        for (const std::uint16_t control : changed)
            values.push_back(now[control]);
        play(column);
    }
}

std::span<const float> SongAutomation::valuesBefore(int place) const
{
    return std::span(values).subspan(static_cast<std::size_t>(place) * changed.size(), changed.size());
}

/// Every wave that an instrument can come to have, at every width. Wherever the pattern stands or is moved to.
void SongAutomation::prepareWaves(std::span<const InstrumentSound> sounds)
{
    constexpr auto waveform = static_cast<std::size_t>(Control::waveform);
    constexpr auto width = static_cast<std::size_t>(Control::width);
    struct Reached {
        std::set<Waveform> waveforms;
        std::set<float> widths;
    };
    std::map<std::size_t, Reached> byInstrument;
    for (const PreparedChange& change : changes) {
        const std::size_t control = change.control % controlCount;
        if (change.control >= automated::firstOfTracks || (control != waveform && control != width))
            continue;
        for (int row = 0; row < (change.perRow > 0 ? rowCount : 1); ++row) {
            Reached& reached = byInstrument[change.controlIn(row) / controlCount];
            if (control == waveform)
                reached.waveforms.insert(static_cast<Waveform>(static_cast<int>(change.value)));
            else
                reached.widths.insert(change.value);
        }
    }

    std::map<Waveform, std::set<float>> widthsOf;
    for (auto& [index, reached] : byInstrument) {
        if (index >= sounds.size())
            continue;
        const auto [ownWaveform, ownWidth] = waveAndWidth(sounds[index]);
        reached.waveforms.insert(ownWaveform);
        reached.widths.insert(ownWidth);
        for (const Waveform each : reached.waveforms)
            for (const float one : reached.widths)
                widthsOf[each].insert(usedWidth(each, one));
    }
    for (const auto& [each, exact] : widthsOf) {
        std::set<float> made = exact;
        if (exact.size() > mostExactWidths) {
            made.clear();
            for (const float one : exact)
                made.insert(std::round(one));
        }
        for (const float one : made)
            waves.push_back(soundOf(each, one));
    }
}

const InstrumentSound* SongAutomation::soundWithWave(Waveform waveform, float width) const
{
    const auto same = std::ranges::equal_range(
        waves, waveform, {}, [](const InstrumentSound& sound) { return waveAndWidth(sound).first; });
    if (same.empty())
        return nullptr;
    const float wanted = usedWidth(waveform, width);
    return &*std::ranges::min_element(
        same, {}, [&](const InstrumentSound& sound) { return std::abs(sound[Control::width] - wanted); });
}

} // namespace iconsequence
