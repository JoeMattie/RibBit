#include "core/edit/AutomationCommands.h"

#include "core/edit/InstrumentCommands.h"
#include "core/edit/NewPattern.h"
#include "core/edit/Refused.h"
#include "core/edit/RenamedChanges.h"
#include "core/edit/SongCommands.h"
#include "core/model/EffectControls.h"
#include "core/model/Racks.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <optional>
#include <string>
#include <utility>

namespace iconsequence {

namespace {

using BackChange = std::function<Status(Automation&)>;

Error outsideGrid()
{
    return refused("That is outside the grid.");
}

SlotPosition moved(SlotPosition position, SlotDistance distance)
{
    return {position.track + distance.tracks, position.step + distance.steps};
}

AutomationNote asWritten(AutomationNote note, int row, const Song& song)
{
    if (song.trackLock)
        note.changes = renamed(note.changes, [row](const ControlName& name) { return name.ownOf(row); });
    return note;
}

/// Passes on what differs, so a pattern that stands in two rows gets each change once.
Status writeChanges(Song& song, int place, const Automation& before, const Automation& after)
{
    for (const auto& [position, note] : before)
        if (!after.contains(position))
            song.findPattern(*song.order.at(place).at(rowOf(position.track)))->automation.erase(inPattern(position));
    for (const auto& [position, note] : after) {
        const auto old = before.find(position);
        if (old != before.end() && old->second == note)
            continue;
        const int row = rowOf(position.track);
        auto& slot = song.order.at(place).at(row);
        if (!slot)
            if (const Status status = putEmptyPattern(song, slot); !status)
                return status;
        song.findPattern(*slot)->automation.insert_or_assign(inPattern(position), asWritten(note, row, song));
    }
    return Done{};
}

Status changeBack(Song& song, int place, const BackChange& change)
{
    if (place < 0 || place >= static_cast<int>(song.order.size()))
        return refused("That position is no longer in the song.");
    const Automation before = automationOf(song, song.order.at(place));
    Automation after = before;
    if (const Status status = change(after); !status)
        return status;
    return writeChanges(song, place, before, after);
}

Command changeColumn(std::string label, int place, BackChange change)
{
    return {std::move(label), place,
        [place, change = std::move(change)](Song& song) { return changeBack(song, place, change); }};
}

Command changeRect(std::string label, int place, const SlotRect& rect, std::function<void(Automation&)> change)
{
    return changeColumn(std::move(label), place, [rect, change = std::move(change)](Automation& back) -> Status {
        if (!isInGrid(rect))
            return outsideGrid();
        change(back);
        return Done{};
    });
}

void empty(Automation& back, const SlotRect& rect)
{
    std::erase_if(back, [&](const auto& entry) { return rect.contains(entry.first); });
}

/// Notes that would land outside the grid are left out.
void lay(Automation& back, SlotPosition topLeft, const AutomationBlock& block, Gaps gaps)
{
    if (gaps == Gaps::erase)
        empty(back, {topLeft.track, topLeft.step, block.tracks, block.steps, block.holes});
    for (const auto& [position, note] : block.notes)
        if (const SlotPosition target = moved(position, {topLeft.track, topLeft.step}); isInGrid(target))
            back.insert_or_assign(target, note);
}

std::optional<bool> asSwitch(const ControlValue& value)
{
    if (value == ControlValue(std::string("on")))
        return true;
    return value == ControlValue(std::string("off")) ? std::optional(false) : std::nullopt;
}

bool isOfInstrument(const ControlName& control)
{
    return control.owner == ControlName::Owner::instrument || control.owner == ControlName::Owner::ownInstrument;
}

const EffectControl* effectControlFor(const ControlName& control)
{
    const auto found = control.isOfEffect() ? findEffectControl(control.kind, control.setting) : std::nullopt;
    return found ? &effectControls()[*found] : nullptr;
}

/// A volume or a send. Both go from 0 to 100.
bool isAmount(const ControlName& control)
{
    using Owner = ControlName::Owner;
    const bool isOfTrack = control.owner == Owner::track || control.owner == Owner::ownTrack;
    return (!isOfInstrument(control) && !control.isOfEffect() && control.setting == "volume")
        || (isOfTrack && placeOfSend(control.setting));
}

std::optional<Volume> asVolume(const ControlValue& value)
{
    const auto* number = std::get_if<double>(&value);
    const bool fits = number && *number >= Volume::lowest && *number <= Volume::highest;
    return fits ? std::optional(Volume(static_cast<int>(std::lround(*number)))) : std::nullopt;
}

/// As a note holds it. A setting in the Mixer has no numbers in between.
ControlValue rounded(const ControlName& control, const ControlValue& value)
{
    if (const EffectControl* ofEffect = effectControlFor(control))
        return ofEffect->stored(ofEffect->from(value).value());
    return isAmount(control) ? static_cast<double>(asVolume(value).value().value()) : value;
}

bool canHave(const ControlName& control, const ControlValue& value)
{
    if (isOfInstrument(control))
        return !std::holds_alternative<UnknownValue>(value);
    if (isAmount(control))
        return asVolume(value).has_value();
    if (const EffectControl* ofEffect = effectControlFor(control))
        return ofEffect->from(value).has_value();
    const bool isSwitch = control.setting == "mute" || control.setting == "solo";
    return isSwitch && control.owner != ControlName::Owner::master && asSwitch(value).has_value();
}

Command setOfTrackGroup(const ControlName& control, const ControlValue& value)
{
    const int row = control.number - 1;
    if (control.setting == "volume")
        return setTrackGroupVolume(row, *asVolume(value));
    const bool isOn = *asSwitch(value);
    return control.setting == "mute" ? setTrackGroupMuted(row, isOn) : setTrackGroupSolo(row, isOn);
}

Error notForThisControl()
{
    return refused("This control cannot be set to that.");
}

Command setEffectControl(const ControlName& name, const EffectControl& control, int value)
{
    return {"Effect", std::nullopt, [place = name.placeOfEffect().value(), &control, value](Song& song) -> Status {
                Effect& effect = effectAt(song, place);
                if (!control.valueIn(effect))
                    return refused("There is another effect in this place now.");
                control.write(effect, value);
                if (auto* pumper = std::get_if<Pumper>(&effect))
                    if (control.setting == "attack" || control.setting == "hold" || control.setting == "release"
                        || control.setting == "shape")
                        pumper->customCurve.reset();
                return Done{};
            }};
}

/// As the notes of a column call it, which is with the number that it has in the song.
ControlName inColumn(const ControlName& control, SlotPosition position)
{
    return control.inRow(position.track / tracksInPattern);
}

Status setValue(ControlChanges& changes, const ControlName& control, const ControlValue& value)
{
    const std::string name = control.text();
    if (!ControlName::from(name))
        return refused("An automation note cannot change this.");
    if (!canHave(control, value))
        return notForThisControl();
    changes.insert_or_assign(name, rounded(control, value));
    return Done{};
}

Command changeNote(int place, SlotPosition position, std::function<Status(ControlChanges&)> change)
{
    return changeColumn("Automation note", place, [position, change = std::move(change)](Automation& back) -> Status {
        const auto note = back.find(position);
        if (note == back.end())
            return refused("There is no automation note here any more.");
        return change(note->second.changes);
    });
}

enum class Originals { remove, keep };

Command dragAutomation(std::string label, int place, const SlotRect& rect, SlotDistance distance, Originals originals)
{
    return {std::move(label), place, [=](Song& song) -> Status {
                AutomationBlock block;
                const Status lifted = changeBack(song, place, [&](Automation& back) -> Status {
                    if (!isInGrid(rect))
                        return outsideGrid();
                    block = copyAutomation(back, rect);
                    if (originals == Originals::remove)
                        empty(back, rect);
                    return Done{};
                });
                if (!lifted)
                    return lifted;
                // A step of its own: when a pattern stands in two rows, a note can land on the slot it came from.
                return changeBack(song, place, [&](Automation& back) -> Status {
                    lay(back, moved({rect.track, rect.step}, limitToGrid(rect, distance)), block, Gaps::keep);
                    return Done{};
                });
            }};
}

} // namespace

Automation automationOf(const Song& song, const Column& column)
{
    Automation all;
    for (int row = 0; row < rowCount; ++row) {
        const Pattern* pattern = column.at(row) ? song.findPattern(*column.at(row)) : nullptr;
        if (pattern == nullptr)
            continue;
        for (const auto& [position, note] : pattern->automation)
            all.emplace(SlotPosition{row * tracksInPattern + position.track, position.step},
                AutomationNote{renamed(note.changes, [row](const ControlName& name) { return name.inRow(row); }),
                    note.glide});
    }
    return all;
}

AutomationBlock copyAutomation(const Automation& grid, const SlotRect& rect)
{
    AutomationBlock block{.tracks = rect.tracks, .steps = rect.steps, .notes = {}, .holes = rect.holes};
    for (const auto& [position, note] : grid)
        if (rect.contains(position))
            block.notes.emplace(moved(position, {-rect.track, -rect.step}), note);
    return block;
}

Command setAutomationNote(int place, SlotPosition position, AutomationNote note)
{
    return changeColumn("Automation note", place, [position, note = std::move(note)](Automation& back) -> Status {
        if (!isInGrid(position))
            return outsideGrid();
        back.insert_or_assign(position, note);
        return Done{};
    });
}

Command setInAutomationNote(int place, SlotPosition position, const ControlName& named, ControlValue value)
{
    const ControlName control = inColumn(named, position);
    return changeNote(place, position, [control, value = std::move(value)](ControlChanges& changes) -> Status {
        return setValue(changes, control, value);
    });
}

Command setAutomationPoint(int place, SlotPosition position, const ControlName& named, ControlValue value,
    std::optional<int> sourceStep)
{
    const ControlName control = inColumn(named, position);
    return changeColumn("Automation point", place, [=](Automation& back) -> Status {
        if (!isInGrid(position))
            return outsideGrid();
        if (sourceStep) {
            const auto source = back.find({position.track, *sourceStep});
            if (source == back.end() || !source->second.changes.contains(control.text()))
                return refused("There is no automation point here any more.");
            if (*sourceStep != position.step) {
                if (!back.contains(position))
                    back[position].glide = source->second.glide;
                source->second.changes.erase(control.text());
                if (source->second.changes.empty())
                    back.erase(source);
            }
        }
        return setValue(back[position].changes, control, value);
    });
}

Command takeOutOfAutomationNote(int place, SlotPosition position, const ControlName& control)
{
    return takeOutOfAutomationNote(place, position, std::vector{control});
}

Command takeOutOfAutomationNote(int place, SlotPosition position, const std::vector<ControlName>& controls)
{
    return changeNote(place, position, [position, controls](ControlChanges& changes) -> Status {
        for (const auto& control : controls)
            changes.erase(inColumn(control, position).text());
        return Done{};
    });
}

Command setControl(const ControlName& control, const ControlValue& value)
{
    using Owner = ControlName::Owner;
    if (canHave(control, value) && !control.isOwn()) { // In the song, there is no row that an own name could mean.
        const int track = control.number - 1;
        if (control.owner == Owner::instrument)
            if (const auto number = InstrumentNumber::from(control.number))
                return control.oscillator == 1
                    ? setInstrumentControl(*number, control.setting, value)
                    : setOscillatorControl(*number, control.oscillator, control.setting, value);
        if (control.owner == Owner::master)
            return setMasterVolume(*asVolume(value));
        if (control.owner == Owner::trackGroup)
            return setOfTrackGroup(control, value);
        if (const EffectControl* ofEffect = effectControlFor(control))
            return setEffectControl(control, *ofEffect, *ofEffect->from(value));
        if (control.owner == Owner::track && control.setting == "volume")
            return setTrackVolume(track, *asVolume(value));
        if (const auto place = placeOfSend(control.setting); place && control.owner == Owner::track)
            return setSend(track, *place, *asVolume(value));
        if (control.owner == Owner::track)
            return control.setting == "mute" ? setMuted(track, *asSwitch(value)) : setSolo(track, *asSwitch(value));
    }
    return {"Setting", std::nullopt, [](Song&) -> Status { return notForThisControl(); }};
}

Command clearAutomation(int place, const SlotRect& rect)
{
    return changeRect("Clear", place, rect, [rect](Automation& back) { empty(back, rect); });
}

Command cutAutomation(int place, const SlotRect& rect)
{
    return changeRect("Cut", place, rect, [rect](Automation& back) { empty(back, rect); });
}

Command pasteAutomation(int place, SlotPosition topLeft, AutomationBlock block, PasteOptions options)
{
    return changeColumn("Paste", place, [topLeft, block = std::move(block), options](Automation& back) -> Status {
        if (!isInGrid(topLeft))
            return outsideGrid();
        if (block.tracks < 1 || block.steps < 1)
            return refused("There is nothing to paste. Copy some automation notes first.");
        lay(back, topLeft, block, options.gaps);
        return Done{};
    });
}

Command moveAutomation(int place, const SlotRect& rect, SlotDistance distance)
{
    return dragAutomation("Move", place, rect, distance, Originals::remove);
}

Command copyAutomation(int place, const SlotRect& rect, SlotDistance distance)
{
    return dragAutomation("Copy", place, rect, distance, Originals::keep);
}

Command rotateAutomation(int place, const SlotRect& rect, int steps)
{
    return changeRect("Rotate", place, rect, [=](Automation& back) {
        AutomationBlock block = copyAutomation(back, rect);
        empty(back, rect);
        for (auto& [position, note] : block.notes) {
            const int step = ((position.step + steps % rect.steps) + rect.steps) % rect.steps;
            back.emplace(moved({position.track, step}, {rect.track, rect.step}), std::move(note));
        }
    });
}

Command setGlideOfAutomation(int place, const SlotRect& rect, bool glide)
{
    return changeRect("Glide", place, rect, [=](Automation& back) {
        for (auto& [position, note] : back)
            if (rect.contains(position))
                note.glide = glide;
    });
}

} // namespace iconsequence
