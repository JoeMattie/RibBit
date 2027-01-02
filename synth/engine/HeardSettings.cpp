#include "synth/engine/HeardSettings.h"

#include "core/model/Racks.h"
#include "core/playback/SilentTracks.h"
#include "core/playback/Timing.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace iconsequence {

namespace {

const auto vinylStop = findEffectControl("vinyl", "stop").value();

using automated::Setting;
using automated::TrackControl;

constexpr bool isOfInstrument(std::size_t control)
{
    return control < automated::firstOfTracks;
}

/// The wave and its width are written together, because they share a table.
constexpr bool isOfWave(std::size_t control)
{
    const Control setting = Setting::from(control).control;
    return isOfInstrument(control) && (setting == Control::waveform || setting == Control::width);
}

std::optional<float> valueInSong(std::size_t control, const PlayableSong& song)
{
    return valueInSong(control, song.song(), song.instruments());
}

std::size_t indexOf(const Pattern& pattern, const PlayableSong& song)
{
    return static_cast<std::size_t>(&pattern - song.song().patterns.data());
}

/// When a step begins, counted from the start of the song. It needs a place.
std::int64_t tickOf(
    const PlayableSong& song, const PlayPosition& position, PlayDirection direction = PlayDirection::forwards)
{
    return song.automation().startTickOf(*position.place)
        + tickOfEntry(position.step, song.song().shuffle, direction);
}

/// Where the playhead comes into this step backwards. Empty in a column that the song does not have any more.
std::optional<std::int64_t> tickOfReturn(const PlayableSong& song, const PlayPosition& position)
{
    return position.place ? std::optional(tickOf(song, position, PlayDirection::backwards)) : std::nullopt;
}

} // namespace

HeardSettings::HeardSettings()
    : changes(automated::count)
    , slideStarts(automated::count)
    , ways(automated::count - automated::firstOfTracks)
    , standing(automated::count)
    , heardMix(1)
    , comingMix(1)
{
    sounds.reserve(InstrumentNumber::highest);
    writes.reserve(automated::count);
}

void HeardSettings::follow(const PlayableSong& song)
{
    if (followed == song.identity())
        return;
    followed = song.identity();
    for (int place = 0; hasChanges() && place < allEffectPlaceCount; ++place) {
        const auto control = automated::freezeOf(place);
        if (!changes[control].holds || changes[control].value.now == 0)
            continue;
        const auto* room = std::get_if<Reverb>(&effectAt(song.song(), place));
        if (!room || !room->isOn)
            end(control);
    }
    followEffects(effects, song.song().effectIdentities, [this](int one, int other) { exchangeEffects(one, other); });
    const auto own = song.instruments();
    const auto hasAnotherSound = [&](std::size_t control) {
        const std::size_t index = Setting::from(control).instrument;
        return isOfInstrument(control) && index < sounds.size()
            && (index >= own.size() || sounds[index].identity() != own[index].identity());
    };
    // An oscillator that is off has no value. What happened to it meanwhile is heard when it is switched on.
    const auto isChangedByHand = [&](std::size_t control) {
        const auto inSong = valueInSong(control, song);
        const auto before = changes[control].inSong;
        return hasAnotherSound(control) || (inSong && before && *inSong != *before);
    };
    for (std::size_t control = 0; changesThatHold > 0 && control < changes.size(); ++control) {
        Change& change = changes[control];
        if (!change.holds)
            continue;
        if (isChangedByHand(control))
            endByHand(control);
        else if (change.isFreezeByHand() && !valueInSong(control, song))
            end(control); // The effect is gone, and another one there later has nothing to hold.
        else if (!change.inSong)
            change.inSong = valueInSong(control, song);
    }
    takeOver(song);
}

/// Among FX 1 to 8, the amounts of the tracks go along.
void HeardSettings::exchangeEffects(int one, int other)
{
    // The rack moves the settings but leaves the held sound behind.
    for (const int place : {one, other}) {
        const auto control = automated::freezeOf(place);
        if (changes[control].holds)
            end(control);
    }
    const auto exchange = [this](std::size_t first, std::size_t second) {
        std::swap(changes[first], changes[second]);
        std::swap(slideStarts[first], slideStarts[second]);
        std::swap(ways[first - automated::firstOfTracks], ways[second - automated::firstOfTracks]);
        show(first);
        show(second);
    };
    const auto setting = [](int place, std::size_t control) {
        return automated::EffectSetting{static_cast<std::size_t>(place), control}.number();
    };
    for (std::size_t control = 0; control < effectControlCount; ++control)
        exchange(setting(one, control), setting(other, control));
    if (rackOf(one) != Rack::tracks || rackOf(other) != Rack::tracks)
        return;
    const auto send = [](int track, int place) {
        const auto control = static_cast<TrackControl>(static_cast<int>(TrackControl::firstSend) + place);
        return automated::StripSetting{false, static_cast<std::size_t>(track), control}.number();
    };
    for (int track = 0; track < trackCount; ++track)
        exchange(send(track, one), send(track, other));
}

void HeardSettings::setGesture(std::uint64_t gesture)
{
    if (std::exchange(currentGesture, gesture) != gesture)
        writes.clear();
}

void HeardSettings::record(const WriteControl& writeNow)
{
    const auto found = std::ranges::find_if(writes, [&](const auto& previous) {
        return previous.movement.control == writeNow.movement.control;
    });
    if (found == writes.end())
        writes.push_back(writeNow);
    else
        *found = writeNow;
}

void HeardSettings::hearWrites(const PlayableSong& song)
{
    for (const auto& writeNow : writes) {
        const auto& movement = writeNow.movement;
        const auto& now = changes[movement.control];
        if (!now.holds || now.value.now != movement.value)
            change(movement.control, {movement.value}, song);
    }
    // A release can arrive in the same block as the last movement. Hear that movement once.
    std::erase_if(writes, [this](const auto& item) { return item.gesture != currentGesture; });
}

void HeardSettings::keepByHand(std::size_t control)
{
    if (!changes[control].holds)
        return;
    endByHand(control);
    followed.reset(); // The next follow() brings back what the song has.
}

void HeardSettings::freezeByHand(int place, const Song& song, bool isStutter)
{
    const std::size_t control = isStutter ? automated::holdOf(place) : automated::freezeOf(place);
    if (!valueInSong(control, song, {}))
        return;
    if (!changes[control].holds)
        ++changesThatHold;
    changes[control] = {.holds = true, .value = {1}, .inSong = 0.0f, .isByHand = true};
    show(control);
    followed.reset(); // The next follow() lets it be heard.
}

void HeardSettings::endFreezes()
{
    for (int place = 0; hasChanges() && place < allEffectPlaceCount; ++place) {
        const auto stop = automated::EffectSetting{static_cast<std::size_t>(place), vinylStop}.number();
        for (const auto control : {automated::freezeOf(place), automated::holdOf(place), stop})
            if (changes[control].holds) {
                end(control);
                heardMix.front().write(control, {0});
            }
    }
}

bool HeardSettings::hasChangesOfNotes() const
{
    const auto byHand = std::ranges::count_if(changes, &Change::isFreezeByHand);
    return changesThatHold > static_cast<std::size_t>(byHand);
}

/// What the control had is still in the mix.
void HeardSettings::end(std::size_t control)
{
    changes[control] = {};
    --changesThatHold;
    setWay(control, std::nullopt);
    show(control);
}

void HeardSettings::endByHand(std::size_t control)
{
    changes[control] = {.isByHand = true};
    setWay(control, std::nullopt);
    isAnyByHand = true;
    --changesThatHold;
    show(control);
}

void HeardSettings::show(std::size_t control)
{
    if (!screen)
        return;
    if (const Change& change = changes[control]; change.holds)
        screen->set(control, change.value.now);
    else
        screen->setAsInSong(control);
}

/// Everything as the song has it, with the changes that hold over it.
void HeardSettings::takeOver(const PlayableSong& song)
{
    const auto own = song.instruments();
    for (std::size_t index = 0; index < own.size(); ++index) {
        if (index == sounds.size()) {
            sounds.push_back(own[index]);
            continue;
        }
        // The wave of a change that holds may be gone from the song, together with its automation note.
        const InstrumentSound before = sounds[index];
        sounds[index] = own[index];
        for (std::size_t oscillator = 0; oscillator < mostOscillators; ++oscillator) {
            const OscillatorSound* waveBefore = before.oscillator(oscillator);
            OscillatorSound* now = sounds[index].oscillator(oscillator);
            if (waveBefore && now && hasOtherWave(index, oscillator))
                now->takeWaveFrom(*waveBefore);
        }
    }
    sounds.erase(sounds.begin() + static_cast<std::ptrdiff_t>(own.size()), sounds.end());
    heardMix.front().takeOver(song.song());

    for (std::size_t control = 0; changesThatHold > 0 && control < changes.size(); ++control)
        if (changes[control].holds) {
            if (const auto [instrument, oscillator, setting] = Setting::from(control); isOfWave(control))
                writeWave(instrument, oscillator, song);
            else
                write(control, changes[control].value);
        }
}

void HeardSettings::forgetChangesOfNotes()
{
    if (!hasChanges() && !isAnyByHand)
        return;
    changesThatHold = 0;
    for (std::size_t control = 0; control < changes.size(); ++control)
        if (changes[control].isFreezeByHand())
            ++changesThatHold;
        else if (std::exchange(changes[control], Change{}).holds)
            show(control);
    std::ranges::fill(ways, std::nullopt);
    isAnyByHand = false;
    followed.reset();
}

HeardSettings::Patterns HeardSettings::playingPatterns(const PlayableSong& song, const Sequencer& sequencer)
{
    Patterns patterns;
    for (int row = 0; row < rowCount; ++row)
        patterns[static_cast<std::size_t>(row)] = sequencer.playingPattern(row, song.song());
    return patterns;
}

HeardSettings::Patterns HeardSettings::patternsAfter(
    const PlayableSong& song, const Sequencer& sequencer, const Sequencer::StepAfter& after)
{
    if (after.isInSameColumn)
        return playingPatterns(song, sequencer);
    Patterns patterns{};
    for (int row = 0; row < rowCount; ++row)
        if (const auto& id = song.song().order[static_cast<std::size_t>(*after.position.place)].at(row))
            patterns[static_cast<std::size_t>(row)] = song.song().findPattern(*id);
    return patterns;
}

void HeardSettings::beginStep(const PlayableSong& song, const Sequencer& sequencer)
{
    const PlayPosition& position = sequencer.position();
    if (sequencer.direction() == PlayDirection::backwards && !sequencer.startedAnew())
        return goBack(song, sequencer);
    if (sequencer.startedAnew()) {
        forgetChangesOfNotes();
        follow(song);
        if (position.place) {
            const auto controls = song.automation().controls();
            const auto values = song.automation().valuesBefore(*position.place);
            for (std::size_t index = 0; index < controls.size(); ++index)
                if (!std::isnan(values[index]) && !changes[controls[index]].isFreezeByHand())
                    change(controls[index], {values[index]}, song);
        }
        for (int step = 0; step < position.step; ++step)
            changeOnStep(song, sequencer, step);
    }
    changeOnStep(song, sequencer, position.step);
    if (position.step == 0 || sequencer.startedAnew())
        beginColumn(song, sequencer);
    lastPlace = position.place;
}

/// Everything as it is on this step forwards. A slide goes back along its way from there.
void HeardSettings::goBack(const PlayableSong& song, const Sequencer& sequencer)
{
    const PlayPosition& position = sequencer.position();
    const auto tick = tickOfReturn(song, position);
    workOutStanding(song, playingPatterns(song, sequencer), position);
    for (const std::uint16_t control : song.automation().controls()) {
        const auto& [value, hasNote] = standing[control];
        const Change& now = changes[control];
        if (staysByHand(control) || (now.holds && now.value.now == value))
            continue;
        if (std::isnan(value))
            endChange(control, song);
        else
            change(control, {value, hasSlidBackTo(control, value, tick)}, song);
    }
    if (columnsBegun > 0) { // Nothing from the last rounds of a loop counts any more.
        std::ranges::fill(slideStarts, ColumnStart{});
        columnsBegun = 0;
    }
    lastPlace = position.place;
}

/// In a column that the song does not have any more, nobody knows what came before it. So what is heard stays there.
void HeardSettings::workOutStanding(
    const PlayableSong& song, const Patterns& patterns, const PlayPosition& position)
{
    const WhereItStands wanted{song.identity(), position, patterns};
    if (position.place && whereItStands == wanted)
        return;
    whereItStands = wanted;
    const SongAutomation& automation = song.automation();
    const auto controls = automation.controls();
    for (std::size_t index = 0; index < controls.size(); ++index) {
        const Change& now = changes[controls[index]];
        const float heard = now.holds ? now.value.now : std::numeric_limits<float>::quiet_NaN();
        standing[controls[index]] = {position.place ? automation.valuesBefore(*position.place)[index] : heard};
    }
    for (int step = 0; step <= position.step; ++step)
        for (int row = 0; row < rowCount; ++row)
            if (const Pattern* pattern = patterns[static_cast<std::size_t>(row)])
                for (const PreparedChange& next : automation.changesOn(indexOf(*pattern, song), step))
                    standing[next.controlIn(row)] = {next.value, step == position.step};
    const auto tick = tickOfReturn(song, position);
    if (!tick)
        return;
    const auto now = static_cast<double>(*tick);
    for (const std::uint32_t number : automation.slidesIn(*position.place))
        if (const Slide& slide = automation.allSlides()[number]; slide.isUnderWay(now, PlayDirection::backwards))
            standing[slide.control].value = slide.valueAt(now);
}

void HeardSettings::beginColumn(const PlayableSong& song, const Sequencer& sequencer)
{
    const std::optional<int> place = sequencer.position().place;
    if (sequencer.startedAnew()) {
        std::ranges::fill(slideStarts, ColumnStart{});
        columnsBegun = 0;
    } else if (place) {
        ++columnsBegun;
        const bool isBackInLoop = lastPlace != *place - 1;
        for (const std::uint32_t number : song.automation().slidesIn(*place)) {
            const Slide& slide = song.automation().allSlides()[number];
            if (!isBackInLoop && slide.begins != song.automation().startTickOf(*place))
                continue;
            const Change& change = changes[slide.control];
            slideStarts[slide.control] = {columnsBegun,
                change.holds ? change.value.now : valueInSong(slide.control, song).value_or(slide.from)};
        }
    }
}

void HeardSettings::slide(const PlayableSong& song, const Sequencer& sequencer, double tick)
{
    ++slideCalls;
    const auto& place = sequencer.position().place;
    const SongAutomation& automation = song.automation();
    if (!place || automation.allSlides().empty())
        return;
    const double now = static_cast<double>(automation.startTickOf(*place)) + tick;
    for (const std::uint32_t number : automation.slidesIn(*place)) {
        Slide slide = automation.allSlides()[number];
        if (!slide.isUnderWay(now, sequencer.direction()) || changes[slide.control].isByHand)
            continue;
        const bool goesOn = wayOf(slide.control) == wayAlong(slide, slideCalls - 1);
        const Way way = wayAlong(slide, slideCalls);
        if (const ColumnStart& start = slideStarts[slide.control]; start.column > 0) {
            const int placeOfStart = std::max(*place - (columnsBegun - start.column), 0);
            if (const std::int64_t began = automation.startTickOf(placeOfStart); slide.begins <= began) {
                slide.begins = began;
                slide.from = start.value;
            }
        }
        // Its first value may be far from where the control stands, unless another slide has brought it there.
        const HeardValue next{slide.valueAt(now), true};
        const Change& last = changes[slide.control];
        const bool isSmallStep = goesOn || (last.holds && last.value == next);
        change(slide.control, {next.now, isSmallStep}, song);
        setWay(slide.control, way);
    }
}

void HeardSettings::changeOnStep(const PlayableSong& song, const Sequencer& sequencer, int step)
{
    for (int row = 0; row < rowCount; ++row)
        if (const Pattern* pattern = sequencer.playingPattern(row, song.song())) {
            const auto& place = sequencer.position().place;
            for (const PreparedChange& next : song.automation().changesOn(indexOf(*pattern, song), step)) {
                const std::size_t control = next.controlIn(row);
                if (step < sequencer.position().step && changes[control].isFreezeByHand())
                    continue;
                const bool isEndOfSlide = place && hasSlidTo(control, next.value, tickOf(song, {place, step}));
                change(control, {next.value, isEndOfSlide}, song);
            }
        }
}

/// As beginStep() and slide() will do it.
const HeardSettings::Mix& HeardSettings::mixOfNextStep(const PlayableSong& song, const Sequencer& sequencer)
{
    MixWithSwitches& next = comingMix.front();
    const auto withWrites = [&]() -> const Mix& {
        for (const auto& item : writes)
            next.write(item.movement.control, {item.movement.value});
        return next.mix;
    };
    next = heardMix.front();
    const auto after = sequencer.stepAfter(song.song());
    if (!after)
        return next.mix;
    const Patterns patterns = patternsAfter(song, sequencer, *after);
    if (after->startsAnew) {
        startComingMixAnew(song, after->position);
    } else if (sequencer.direction() == PlayDirection::backwards) {
        takeComingMixBack(song, patterns, after->position);
        return withWrites();
    }
    const std::optional<int> place = after->position.place;
    for (int step = after->startsAnew ? 0 : after->position.step; step <= after->position.step; ++step)
        for (int row = 0; row < rowCount; ++row)
            if (const Pattern* pattern = patterns[static_cast<std::size_t>(row)])
                for (const PreparedChange& coming : song.automation().changesOn(indexOf(*pattern, song), step)) {
                    const std::size_t control = coming.controlIn(row);
                    if (step < after->position.step && changes[control].isFreezeByHand())
                        continue;
                    const bool isOnItsWay = !after->startsAnew && place
                        && hasSlidTo(control, coming.value, tickOf(song, {place, step}));
                    next.write(control, isOnItsWay ? changes[control].value : HeardValue{coming.value});
                }
    if (after->startsAnew)
        slideComingMix(song, after->position, sequencer.direction());
    return withWrites();
}

/// With what the song has changed up to this column.
void HeardSettings::startComingMixAnew(const PlayableSong& song, const PlayPosition& position)
{
    comingMix.front().takeOver(song.song());
    for (int place = 0; place < allEffectPlaceCount; ++place)
        for (const auto control : {automated::freezeOf(place), automated::holdOf(place)})
            if (changes[control].isFreezeByHand())
                comingMix.front().write(control, {1});
    const auto controls = song.automation().controls();
    const auto values = song.automation().valuesBefore(*position.place);
    for (std::size_t index = 0; index < controls.size(); ++index)
        if (!std::isnan(values[index]) && !changes[controls[index]].isFreezeByHand())
            comingMix.front().write(controls[index], {values[index]});
}

void HeardSettings::slideComingMix(const PlayableSong& song, const PlayPosition& position, PlayDirection direction)
{
    const auto tick = static_cast<double>(tickOf(song, position, direction));
    for (const std::uint32_t number : song.automation().slidesIn(*position.place))
        if (const Slide& slide = song.automation().allSlides()[number]; slide.isUnderWay(tick, direction))
            comingMix.front().write(slide.control, {slide.valueAt(tick)});
}

/// As goBack() will do it.
void HeardSettings::takeComingMixBack(
    const PlayableSong& song, const Patterns& patterns, const PlayPosition& position)
{
    const auto tick = tickOfReturn(song, position);
    workOutStanding(song, patterns, position);
    for (const std::uint16_t control : song.automation().controls()) {
        const float value = standing[control].value;
        const Change& now = changes[control];
        const bool isThere = now.holds ? now.value.now == value : std::isnan(value);
        if (isOfInstrument(control) || isThere || staysByHand(control) || hasSlidBackTo(control, value, tick))
            continue;
        if (const auto coming = std::isnan(value) ? valueInSong(control, song) : value)
            comingMix.front().write(control, {*coming});
    }
}

/// Whether a slide that ends there has moved the control up to now.
bool HeardSettings::hasSlidTo(std::size_t control, float value, std::int64_t tick) const
{
    const auto way = wayOf(control);
    return way && way->call == slideCalls && way->to == value && way->ends == tick;
}

/// The same for one that ends where it began, because the song goes backwards.
bool HeardSettings::hasSlidBackTo(
    std::size_t control, float value, const std::optional<std::int64_t>& tick) const
{
    const auto way = wayOf(control);
    return way && way->call == slideCalls && way->from == value && way->begins == tick;
}

HeardSettings::Way HeardSettings::wayAlong(const Slide& slide, std::uint64_t call)
{
    return {slide.from, slide.to, slide.begins, slide.ends, call};
}

std::optional<HeardSettings::Way> HeardSettings::wayOf(std::size_t control) const
{
    return isOfInstrument(control) ? std::nullopt : ways[control - automated::firstOfTracks];
}

void HeardSettings::setWay(std::size_t control, const std::optional<Way>& way)
{
    if (!isOfInstrument(control))
        ways[control - automated::firstOfTracks] = way;
}

void HeardSettings::change(std::size_t control, HeardValue value, const PlayableSong& song)
{
    if (isOfInstrument(control) && Setting::from(control).instrument >= sounds.size())
        return;
    const auto inSong = valueInSong(control, song);
    changesThatHold += changes[control].holds ? 0 : 1;
    changes[control] = {.holds = true, .value = value, .inSong = inSong};
    setWay(control, std::nullopt);
    show(control);
    if (const auto [instrument, oscillator, setting] = Setting::from(control); isOfWave(control))
        writeWave(instrument, oscillator, song);
    else
        write(control, value);
}

/// The control is as the song has it again.
void HeardSettings::endChange(std::size_t control, const PlayableSong& song)
{
    if (!changes[control].holds)
        return;
    end(control);
    if (const auto [instrument, oscillator, setting] = Setting::from(control); isOfWave(control))
        writeWave(instrument, oscillator, song);
    else if (const auto inSong = valueInSong(control, song))
        write(control, {*inSong});
}

void HeardSettings::write(std::size_t control, HeardValue value)
{
    if (isOfInstrument(control))
        writeSetting(Setting::from(control), value.now);
    else
        heardMix.front().write(control, value);
}

/// All oscillators hold the settings of the whole sound. One that is off has none.
void HeardSettings::writeSetting(const Setting& setting, float value)
{
    InstrumentSound& sound = sounds[setting.instrument];
    const bool isOfAll = controlInfo(setting.control).ofWholeSound;
    for (std::size_t index = 0; index < mostOscillators; ++index)
        if (OscillatorSound* oscillator = sound.oscillator(index); oscillator && (isOfAll || index == setting.oscillator))
            oscillator->set(setting.control, value);
}

void HeardSettings::MixWithSwitches::takeOver(const Song& song)
{
    switches = song.tracks;
    switchesOfGroups = song.trackGroups;
    mix = {.faders = fadersOf(song),
        .rack = rackOf(song),
        .groupEffects = groupEffectsOf(song),
        .masterEffects = chainOf(song.masterEffects)};
}

void HeardSettings::MixWithSwitches::write(std::size_t control, HeardValue value)
{
    if (isOfInstrument(control))
        return;
    if (control == automated::masterVolume) {
        mix.faders.master = placeOfFader(value.now);
        return;
    }
    if (control >= automated::firstOfEffects) {
        const auto setting = automated::EffectSetting::from(control);
        writeToEffect(effectAt(static_cast<int>(setting.place)), setting.control, value);
        return;
    }
    const auto [isOfGroup, index, ofStrip] = automated::StripSetting::from(control);
    switch (ofStrip) {
    case TrackControl::mute:
        (isOfGroup ? switchesOfGroups[index].mute : switches[index].mute) = value.now != 0;
        break;
    case TrackControl::solo:
        (isOfGroup ? switchesOfGroups[index].solo : switches[index].solo) = value.now != 0;
        break;
    case TrackControl::volume:
        (isOfGroup ? mix.faders.groups[index] : mix.faders.tracks[index]) = placeOfFader(value.now);
        return;
    default:
        mix.rack.sends[index][automated::placeOf(ofStrip)] = value;
        return;
    }
    mix.faders.isSilent = silentTracks(switches, switchesOfGroups);
    std::ranges::transform(switchesOfGroups, mix.rack.mutedGroups.begin(), &TrackGroupSettings::mute);
}

HeardEffect& HeardSettings::MixWithSwitches::effectAt(int place)
{
    const auto index = static_cast<std::size_t>(numberInRack(place) - 1);
    const Rack rack = rackOf(place);
    if (const auto row = rowOfGroup(rack))
        return mix.groupEffects[static_cast<std::size_t>(*row)][index];
    return rack == Rack::master ? mix.masterEffects[index] : mix.rack.effects[index];
}

bool HeardSettings::hasOtherWave(std::size_t instrument, std::size_t oscillator) const
{
    return changes[Setting{instrument, oscillator, Control::waveform}.number()].holds
        || changes[Setting{instrument, oscillator, Control::width}.number()].holds;
}

void HeardSettings::writeWave(std::size_t instrument, std::size_t oscillator, const PlayableSong& song)
{
    OscillatorSound* heard = sounds[instrument].oscillator(oscillator);
    if (!heard)
        return;
    if (!hasOtherWave(instrument, oscillator))
        return heard->takeWaveFrom(*song.instruments()[instrument].oscillator(oscillator));
    const auto valueOf = [&](Control control) {
        const Change& change = changes[Setting{instrument, oscillator, control}.number()];
        return change.holds ? change.value.now : (*song.instruments()[instrument].oscillator(oscillator))[control];
    };
    const auto waveform = static_cast<Waveform>(static_cast<int>(valueOf(Control::waveform)));
    if (const OscillatorSound* found =
            song.automation().soundWithWave(instrument, oscillator, waveform, valueOf(Control::width)))
        heard->takeWaveFrom(*found);
}

} // namespace iconsequence
