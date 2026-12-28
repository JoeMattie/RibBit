#include "synth/engine/HeardSettings.h"

#include "core/playback/SilentTracks.h"

#include <algorithm>
#include <cmath>

namespace iconsequence {

namespace {

using automated::TrackControl;

constexpr bool isOfInstrument(std::size_t control)
{
    return control < automated::firstOfTracks;
}

/// The wave and its width are written together, because they share a table.
constexpr bool isOfWave(std::size_t control)
{
    const auto setting = static_cast<Control>(control % controlCount);
    return isOfInstrument(control) && (setting == Control::waveform || setting == Control::width);
}

constexpr std::size_t numberOf(std::size_t instrument, Control control)
{
    return instrument * controlCount + static_cast<std::size_t>(control);
}

std::optional<float> valueInSong(std::size_t control, const PlayableSong& song)
{
    return valueInSong(control, song.song(), song.instruments());
}

} // namespace

HeardSettings::HeardSettings() : changes(automated::count), slideStarts(automated::count)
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
        const std::size_t index = control / controlCount;
        return isOfInstrument(control) && index < std::min(sounds.size(), own.size())
            && sounds[index].identity() != own[index].identity();
    };
    for (std::size_t control = 0; changesThatHold > 0 && control < changes.size(); ++control) {
        const Change& change = changes[control];
        if (change.holds && (valueInSong(control, song) != change.inSong || hasAnotherSound(control)))
            endByHand(control);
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
    isAnyByHand = true;
    --changesThatHold;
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
        if (changes[numberOf(index, Control::waveform)].holds || changes[numberOf(index, Control::width)].holds)
            sounds[index].takeWaveFrom(before);
    }
    sounds.erase(sounds.begin() + static_cast<std::ptrdiff_t>(own.size()), sounds.end());
    switches = song.song().tracks;
    faderPlaces = fadersOf(switches, song.song().masterVolume);

    for (std::size_t control = 0; changesThatHold > 0 && control < changes.size(); ++control)
        if (changes[control].holds) {
            if (isOfWave(control))
                writeWave(control / controlCount, song);
            else
                write(control, changes[control].value);
        }
}

void HeardSettings::forgetChanges()
{
    if (!hasChanges() && !isAnyByHand)
        return;
    std::ranges::fill(changes, Change{});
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
                    change(controls[index], values[index], song);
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
                change.holds ? change.value : valueInSong(slide.control, song).value_or(slide.from)};
        }
    }
}

void HeardSettings::slide(const PlayableSong& song, const Sequencer& sequencer, double tick)
{
    const auto& place = sequencer.position().place;
    const SongAutomation& automation = song.automation();
    if (!place || automation.allSlides().empty())
        return;
    const double now = static_cast<double>(automation.startTickOf(*place)) + tick;
    for (const std::uint32_t number : automation.slidesIn(*place)) {
        Slide slide = automation.allSlides()[number];
        if (!slide.isUnderWay(now) || changes[slide.control].isByHand)
            continue;
        if (const ColumnStart& start = slideStarts[slide.control]; start.column > 0) {
            const int placeOfStart = std::max(*place - (columnsBegun - start.column), 0);
            if (const std::int64_t began = automation.startTickOf(placeOfStart); slide.begins <= began) {
                slide.begins = began;
                slide.from = start.value;
            }
        }
        change(slide.control, slide.valueAt(now), song);
    }
}

void HeardSettings::changeOnStep(const PlayableSong& song, const Sequencer& sequencer, int step)
{
    for (int row = 0; row < rowCount; ++row)
        if (const Pattern* pattern = sequencer.playingPattern(row, song.song())) {
            const auto index = static_cast<std::size_t>(pattern - song.song().patterns.data());
            for (const PreparedChange& next : song.automation().changesOn(index, step))
                change(next.controlIn(row), next.value, song);
        }
}

void HeardSettings::change(std::size_t control, float value, const PlayableSong& song)
{
    const auto inSong = valueInSong(control, song);
    if (!inSong)
        return;
    changesThatHold += changes[control].holds ? 0 : 1;
    changes[control] = {.holds = true, .value = value, .inSong = *inSong};
    if (isOfWave(control))
        writeWave(control / controlCount, song);
    else
        write(control, value);
}

void HeardSettings::write(std::size_t control, float value)
{
    if (control == automated::masterVolume)
        faderPlaces.master = placeOfFader(value);
    else if (isOfInstrument(control))
        sounds[control / controlCount].set(static_cast<Control>(control % controlCount), value);
    else
        writeToTrack(control - automated::firstOfTracks, value);
}

void HeardSettings::writeToTrack(std::size_t control, float value)
{
    const std::size_t track = control / automated::controlsOfTrack;
    switch (static_cast<TrackControl>(control % automated::controlsOfTrack)) {
    case TrackControl::mute:
        switches[track].mute = value != 0;
        break;
    case TrackControl::solo:
        switches[track].solo = value != 0;
        break;
    default:
        faderPlaces.tracks[track] = placeOfFader(value);
        return;
    }
    faderPlaces.isSilent = silentTracks(switches);
}

void HeardSettings::writeWave(std::size_t instrument, const PlayableSong& song)
{
    const auto valueOf = [&](Control control) {
        const Change& change = changes[numberOf(instrument, control)];
        return change.holds ? change.value : song.instruments()[instrument][control];
    };
    const auto waveform = static_cast<Waveform>(static_cast<int>(valueOf(Control::waveform)));
    if (const InstrumentSound* found = song.automation().soundWithWave(waveform, valueOf(Control::width)))
        sounds[instrument].takeWaveFrom(*found);
}

} // namespace iconsequence
