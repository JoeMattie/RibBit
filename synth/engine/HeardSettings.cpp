#include "synth/engine/HeardSettings.h"

#include "core/playback/SilentTracks.h"
#include "core/playback/Timing.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace iconsequence {

namespace {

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

} // namespace

HeardSettings::HeardSettings()
    : changes(automated::count), slideStarts(automated::count), ways(automated::count - automated::firstOfTracks)
{
    sounds.reserve(InstrumentNumber::highest);
}

void HeardSettings::follow(const PlayableSong& song)
{
    if (followed == song.identity())
        return;
    followed = song.identity();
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
        else if (!change.inSong)
            change.inSong = valueInSong(control, song);
    }
    takeOver(song);
}

void HeardSettings::keepByHand(std::size_t control)
{
    if (!changes[control].holds)
        return;
    endByHand(control);
    followed.reset(); // The next follow() brings back what the song has.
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
    switches = song.song().tracks;
    switchesOfGroups = song.song().trackGroups;
    faderPlaces = fadersOf(song.song());
    heardRack = rackOf(song.song());
    heardGroupEffects = groupEffectsOf(song.song());
    heardMasterEffects = chainOf(song.song().masterEffects);

    for (std::size_t control = 0; changesThatHold > 0 && control < changes.size(); ++control)
        if (changes[control].holds) {
            if (const auto [instrument, oscillator, setting] = Setting::from(control); isOfWave(control))
                writeWave(instrument, oscillator, song);
            else
                write(control, changes[control].value);
        }
}

void HeardSettings::forgetChanges()
{
    if (!hasChanges() && !isAnyByHand)
        return;
    for (std::size_t control = 0; control < changes.size(); ++control)
        if (std::exchange(changes[control], Change{}).holds)
            show(control);
    std::ranges::fill(ways, std::nullopt);
    changesThatHold = 0;
    isAnyByHand = false;
    followed.reset();
}

void HeardSettings::beginStep(const PlayableSong& song, const Sequencer& sequencer)
{
    const PlayPosition& position = sequencer.position();
    if (sequencer.startedAnew()) {
        forgetChanges();
        follow(song);
        if (position.place) {
            const auto controls = song.automation().controls();
            const auto values = song.automation().valuesBefore(*position.place);
            for (std::size_t index = 0; index < controls.size(); ++index)
                if (!std::isnan(values[index]))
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
        if (!slide.isUnderWay(now) || changes[slide.control].isByHand)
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
            const auto index = static_cast<std::size_t>(pattern - song.song().patterns.data());
            const auto& place = sequencer.position().place;
            const std::int64_t inColumn = stepStartTick(step, song.song().shuffle);
            for (const PreparedChange& next : song.automation().changesOn(index, step)) {
                const std::size_t control = next.controlIn(row);
                const bool isEndOfSlide = place
                    && hasSlidTo(control, next.value, song.automation().startTickOf(*place) + inColumn);
                change(control, {next.value, isEndOfSlide}, song);
            }
        }
}

/// Whether a slide that ends there has moved the control up to now.
bool HeardSettings::hasSlidTo(std::size_t control, float value, std::int64_t tick) const
{
    const auto way = wayOf(control);
    return way && way->call == slideCalls && way->to == value && way->ends == tick;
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

void HeardSettings::write(std::size_t control, HeardValue value)
{
    if (control == automated::masterVolume) {
        faderPlaces.master = placeOfFader(value.now);
    } else if (isOfInstrument(control)) {
        writeSetting(Setting::from(control), value.now);
    } else if (control >= automated::firstOfEffects) {
        const auto setting = automated::EffectSetting::from(control);
        writeToEffect(heardEffectAt(static_cast<int>(setting.place)), setting.control, value);
    } else {
        writeToStrip(automated::StripSetting::from(control), value);
    }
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

HeardEffect& HeardSettings::heardEffectAt(int place)
{
    const auto index = static_cast<std::size_t>(numberInRack(place) - 1);
    const Rack rack = rackOf(place);
    if (const auto row = rowOfGroup(rack))
        return heardGroupEffects[static_cast<std::size_t>(*row)][index];
    return rack == Rack::master ? heardMasterEffects[index] : heardRack.effects[index];
}

void HeardSettings::writeToStrip(const automated::StripSetting& setting, HeardValue value)
{
    const auto [isOfGroup, index, control] = setting;
    switch (control) {
    case TrackControl::mute:
        (isOfGroup ? switchesOfGroups[index].mute : switches[index].mute) = value.now != 0;
        break;
    case TrackControl::solo:
        (isOfGroup ? switchesOfGroups[index].solo : switches[index].solo) = value.now != 0;
        break;
    case TrackControl::volume:
        (isOfGroup ? faderPlaces.groups[index] : faderPlaces.tracks[index]) = placeOfFader(value.now);
        return;
    default:
        heardRack.sends[index][automated::placeOf(control)] = value;
        return;
    }
    faderPlaces.isSilent = silentTracks(switches, switchesOfGroups);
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
