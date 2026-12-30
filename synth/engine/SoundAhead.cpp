#include "synth/engine/SoundAhead.h"

#include "core/playback/Timing.h"
#include "synth/engine/SongPlayer.h"
#include "synth/engine/StepTimes.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <tuple>
#include <utility>

namespace iconsequence {

namespace {

constexpr double secondsAhead = 10;
constexpr std::size_t fewestAhead = 2;
constexpr std::size_t mostAhead = 6; // The shelf also has room for what is played now and for what fades out.
constexpr double marginSeconds = 0.015; // Of the column before, for a fade. It is shorter than any step.
constexpr int framesAtOnce = 512;
constexpr int framesToBegin = 32; // So that a step has begun. No step is shorter.

double secondsOf(const Song& song, const Column& column, bool isAtHalfSpeed)
{
    return playedStepCount(song, column) * framesPerStep(song.tempo, 1) * (isAtHalfSpeed ? 2 : 1);
}

/// What the song plays before this place, forwards. Nothing comes before the beginning of the whole song.
std::optional<int> placeBefore(const Song& song, int place, const PlayOptions& options)
{
    const auto before = nextPlayableAfter(song, place, options, PlayDirection::backwards);
    if (!before || (!options.loopPattern && *before->place >= place))
        return std::nullopt;
    return before->place;
}

} // namespace

bool soundTheSame(const Song& one, const Song& other)
{
    const auto parts = [](const Song& song) {
        return std::tie(song.tempo, song.shuffle, song.tracks, song.trackGroups, song.effects, song.effectGoals,
            song.effectsTurnedAround, song.masterEffects, song.masterVolume, song.instruments, song.patterns,
            song.trackLock);
    };
    const auto haveSamePatterns = [](const Column& first, const Column& second) {
        return first.patterns == second.patterns && first.identity == second.identity;
    };
    return parts(one) == parts(other) && std::ranges::equal(one.order, other.order, haveSamePatterns);
}

void SoundAhead::setSong(int song, std::shared_ptr<const Song> newest, std::uint64_t sound)
{
    const std::scoped_lock lock(shared);
    PlayedSong& played = songs.at(static_cast<std::size_t>(song));
    played.song = std::move(newest);
    if (std::exchange(played.sound, sound) != sound)
        noteChange();
}

void SoundAhead::setOptions(int song, const PlayOptions& options)
{
    const std::scoped_lock lock(shared);
    if (std::exchange(songs.at(static_cast<std::size_t>(song)).options, options) != options)
        noteChange();
}

void SoundAhead::setSolo(const std::optional<OscillatorSolo>& solo)
{
    const std::scoped_lock lock(shared);
    onlyOscillator = solo;
    noteChange();
}

void SoundAhead::setEqSolo(const std::optional<EqBandSolo>& solo)
{
    const std::scoped_lock lock(shared);
    onlyEqBand = solo;
    noteChange();
}

void SoundAhead::setMaximizerCompare(const std::optional<MaximizerCompare>& compare)
{
    const std::scoped_lock lock(shared);
    compareMaximizer = compare;
    noteChange();
}

void SoundAhead::begin(bool isAtHalfSpeed)
{
    const std::scoped_lock lock(shared);
    if (std::exchange(isOn, true))
        return;
    hasHalfSpeed = isAtHalfSpeed;
}

void SoundAhead::end()
{
    const std::scoped_lock lock(shared);
    isOn = false;
    noteChange();
}

void SoundAhead::prepare(double sampleRate)
{
    const std::scoped_lock lock(shared);
    rate = sampleRate;
    columns.clear();
    noteChange();
}

/// The columns that the song comes to, from the first step on that is missing.
std::vector<SoundAhead::Part> SoundAhead::partsAhead(const KeptSound::Missing& from) const
{
    std::vector<Part> parts;
    const PlayedSong& played = songs.at(static_cast<std::size_t>(from.song));
    if (!played.song)
        return parts;
    const Song& song = *played.song;
    const auto isColumn = [&](const Column& column) { return column.identity.tag() == from.step.column; };
    const auto found = std::ranges::find_if(song.order, isColumn);
    if (found == song.order.end())
        return parts;
    double seconds = 0;
    const auto add = [&](int place, int lastStep) {
        const Column& column = song.order[static_cast<std::size_t>(place)];
        parts.push_back({place, {column.identity.tag(), lastStep, played.sound}});
        seconds += secondsOf(song, column, hasHalfSpeed) * (lastStep + 1) / stepCount;
    };
    int place = static_cast<int>(std::distance(song.order.begin(), found));
    if (from.step.number >= 0)
        add(place, std::min(from.step.number, playedStepCount(song, *found) - 1));
    while (parts.size() < mostAhead && (parts.size() < fewestAhead || seconds < secondsAhead)) {
        const auto next = nextPlayableAfter(song, place, played.options, PlayDirection::backwards);
        if (!next)
            break;
        place = *next->place;
        add(place, next->step);
    }
    return parts;
}

std::optional<SoundAhead::Work> SoundAhead::nextWork(const std::optional<KeptSound::Missing>& from)
{
    const std::scoped_lock lock(shared);
    const std::vector<Part> parts = isOn && from ? partsAhead(*from) : std::vector<Part>();
    columns.tidy([&](const WorkedOutColumn& column) {
        return std::ranges::any_of(parts, [&](const Part& part) {
            return part.lastStep.column == column.lastStep.column && part.lastStep.sound == column.lastStep.sound;
        });
    });
    const auto isMissing = [&](const Part& part) { return part.lastStep.number >= 0 && !columns.has(part.lastStep); };
    const auto next = std::ranges::find_if(parts, isMissing);
    if (next == parts.end() || !columns.hasRoom())
        return std::nullopt;
    const PlayedSong& played = songs.at(static_cast<std::size_t>(from->song));
    return Work{.song = played.song,
        .options = played.options,
        .solo = onlyOscillator,
        .eqSolo = onlyEqBand,
        .maximizerCompare = compareMaximizer,
        .sampleRate = rate,
        .isAtHalfSpeed = hasHalfSpeed,
        .part = *next,
        .change = changes.load(std::memory_order_relaxed)};
}

bool SoundAhead::workOutNext(const std::optional<KeptSound::Missing>& from)
{
    const auto work = nextWork(from);
    if (!work) {
        playable.reset();
        return false;
    }
    auto column = workOut(*work);
    const std::scoped_lock lock(shared);
    if (column && isStillNeeded(*work))
        columns.put(std::move(column));
    return true;
}

/// Null when it is not needed any more.
std::unique_ptr<const WorkedOutColumn> SoundAhead::workOut(const Work& work)
{
    if (!playable || &playable->song() != work.song.get())
        playable.emplace(work.song);
    const Song& song = *work.song;
    const auto before = placeBefore(song, work.part.place, work.options);
    const int stepsBefore = before ? playedStepCount(song, song.order[static_cast<std::size_t>(*before)]) : 0;

    SongPlayer player(work.sampleRate, work.options, Limiting::byCaller);
    player.makeRoomFor(song);
    player.setSolo(work.solo);
    player.setEqSolo(work.eqSolo);
    player.setMaximizerCompare(work.maximizerCompare);
    player.add(SetHalfSpeed{work.isAtHalfSpeed});
    player.play({before.value_or(work.part.place), 0});

    const auto ticks = static_cast<double>(stepStartTick(work.part.lastStep.number + 1, song.shuffle));
    const double stepFrames = framesPerStep(song.tempo, work.sampleRate) * (work.isAtHalfSpeed ? 2 : 1);
    const double frames = stepFrames * ticks / ticksPerStep;
    KeptSound sound(static_cast<std::size_t>(std::ceil(frames + marginSeconds * work.sampleRate)), 2 * stepCount + 2);
    sound.prepare(work.sampleRate);
    sound.setSound(0, work.part.lastStep.sound);
    StepTimes times;
    times.prepare(work.sampleRate);
    times.tell(&sound, 0);

    std::vector<float> left(framesAtOnce), right(framesAtOnce);
    const int late = player.delayFrames(song);
    const auto render = [&](std::int64_t count) {
        const auto length = static_cast<int>(std::min<std::int64_t>(count, framesAtOnce));
        const StereoBlock part = StereoBlock{left, right}.part(0, length);
        player.render(*playable, part, &times);
        sound.process(part, late);
    };
    for (int step = 0; step < stepsBefore + work.part.lastStep.number + 1; ++step) {
        render(framesToBegin);
        for (auto rest = player.framesUntilNextStep(*playable); rest && *rest > 0;
             rest = player.framesUntilNextStep(*playable)) {
            if (!isStillNeeded(work))
                return nullptr;
            render(*rest);
        }
    }
    for (int rest = late; rest > 0; rest -= framesAtOnce)
        render(rest);
    return std::make_unique<const WorkedOutColumn>(
        WorkedOutColumn{std::move(sound).takeRecording(), work.part.lastStep});
}

} // namespace iconsequence
