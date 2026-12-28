#include "synth/voices/Tails.h"

#include "core/playback/Timing.h"
#include "synth/voices/NoteLoudness.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <variant>

namespace iconsequence {

namespace {

constexpr float tenth = 0.1f;
constexpr float faded = 0.001f; // 60 dB down.

bool isLoud(float level)
{
    return level >= tenth;
}

std::int64_t ticksIn(int step, Shuffle shuffle)
{
    return stepStartTick(step + 1, shuffle) - stepStartTick(step, shuffle);
}

double placeOf(std::int64_t tick, Shuffle shuffle)
{
    auto step = static_cast<int>(tick / ticksPerStep);
    if (tick < stepStartTick(step, shuffle)) // The shuffle makes it late, so the step before still plays.
        --step;
    const auto passed = static_cast<double>(tick - stepStartTick(step, shuffle));
    return step + passed / static_cast<double>(ticksIn(step, shuffle));
}

std::int64_t tickAt(double place, Shuffle shuffle)
{
    constexpr double roundingError = 1e-6; // Of placeOf(), in ticks.
    const auto step = static_cast<int>(std::floor(place));
    const double passed = (place - step) * static_cast<double>(ticksIn(step, shuffle));
    return stepStartTick(step, shuffle) + static_cast<std::int64_t>(std::floor(passed + roundingError));
}

/// What a note on this step cannot ring across.
struct Limit {
    int step;
    TailEnd kind;
};

Limit limitAfter(int noteStep, const TrackSlots& track, const EndSteps& ends)
{
    for (int step = noteStep + 1; step < stepCount; ++step) {
        const Slot& slot = track[static_cast<std::size_t>(step)];
        if (ends[static_cast<std::size_t>(step)])
            return {step, TailEnd::endOfPattern};
        if (std::holds_alternative<Note>(slot))
            return {step, TailEnd::nextNote};
        if (std::holds_alternative<Stop>(slot))
            return {step, TailEnd::stop};
    }
    return {stepCount, TailEnd::endOfPattern};
}

const InstrumentSound* soundOf(const Note& note, std::span<const InstrumentSound> instruments)
{
    const auto index = static_cast<std::size_t>(note.instrument.value() - InstrumentNumber::lowest);
    return index < instruments.size() ? &instruments[index] : nullptr;
}

/// A sound that plays, and the note where it began. Glide notes after that go on with it.
struct Sounding {
    NoteLoudness sound;
    const InstrumentSound* instrument;
    std::int64_t firstTick;
    Tempo tempo;

    double msAt(std::int64_t tick) const { return exactFrame(static_cast<double>(tick - firstTick), tempo, 1000); }
};

Tail tailOf(const Sounding& playing, int step, const Limit& limit, Shuffle shuffle)
{
    const std::int64_t first = stepStartTick(step, shuffle);
    const std::int64_t last = stepStartTick(limit.step, shuffle);
    Tail tail{.step = step, .endedBy = limit.kind, .shuffle = shuffle};
    tail.loudness.reserve(static_cast<std::size_t>(last - first));
    for (std::int64_t tick = first; tick < last; ++tick) {
        const double ms = playing.msAt(tick);
        const float level = playing.sound.at(ms);
        if (level < faded && playing.sound.isDyingAwayAt(ms)) {
            tail.endedBy = TailEnd::faded;
            break;
        }
        tail.loudness.push_back(level);
    }

    const auto placeIn = [&](auto level) { return placeOf(first + (level - tail.loudness.begin()), shuffle); };
    const auto loud = std::ranges::find_if(tail.loudness, isLoud);
    tail.end = placeIn(tail.loudness.end());
    tail.loudFrom = placeIn(loud);
    tail.loudTo = placeIn(std::find_if_not(loud, tail.loudness.end(), isLoud));
    return tail;
}

/// Calls use(step, playing, limit) for each note from left to right. `playing` is null for a note without an
/// instrument.
template <typename Use>
void forEachNote(const TrackSlots& track, const EndSteps& ends, std::span<const InstrumentSound> instruments,
    Tempo tempo, Shuffle shuffle, Use use)
{
    const auto start = [&](const Note& note, std::int64_t tick) -> std::optional<Sounding> {
        const InstrumentSound* sound = soundOf(note, instruments);
        if (!sound)
            return std::nullopt;
        return Sounding{NoteLoudness(*sound, note, framesPerStep(tempo, 1000)), sound, tick, tempo};
    };

    std::optional<Sounding> playing; // What a glide note could take over.
    for (int step = 0; step < stepCount; ++step) {
        const Slot& slot = track[static_cast<std::size_t>(step)];
        if (ends[static_cast<std::size_t>(step)] || std::holds_alternative<Stop>(slot))
            playing.reset();
        const auto* note = std::get_if<Note>(&slot);
        if (!note)
            continue;
        const std::int64_t tick = stepStartTick(step, shuffle);
        if (!note->glide || !playing || !playing->sound.glideTo(*note, *playing->instrument, playing->msAt(tick)))
            playing = start(*note, tick);
        use(step, playing ? &*playing : nullptr, limitAfter(step, track, ends));
    }
}

} // namespace

float Tail::loudnessAt(double place) const
{
    if (place < step || place >= end)
        return 0;
    const auto tick = static_cast<std::size_t>(tickAt(place, shuffle) - stepStartTick(step, shuffle));
    return loudness[std::min(tick, loudness.size() - 1)];
}

bool Tail::fills(int slot) const
{
    const double middle = slot + 0.5;
    return slot == step || (middle >= loudFrom && middle < loudTo);
}

EndSteps endSteps(std::span<const TrackSlots> tracks)
{
    EndSteps ends;
    for (const TrackSlots& track : tracks)
        for (int step = 0; step < stepCount; ++step)
            if (std::holds_alternative<PatternBreak>(track[static_cast<std::size_t>(step)]))
                ends.set(static_cast<std::size_t>(step));
    return ends;
}

std::vector<Tail> tailsOf(const TrackSlots& track, const EndSteps& ends, std::span<const InstrumentSound> instruments,
    Tempo tempo, Shuffle shuffle)
{
    std::vector<Tail> tails;
    const auto addTail = [&](int step, const Sounding* playing, const Limit& limit) {
        const auto place = static_cast<double>(step);
        tails.push_back(playing ? tailOf(*playing, step, limit, shuffle)
                                : Tail{.step = step, .end = place, .loudFrom = place, .loudTo = place});
    };
    forEachNote(track, ends, instruments, tempo, shuffle, addTail);
    return tails;
}

FilledSlots filledSlotsOn(const TrackSlots& track, const EndSteps& ends, std::span<const InstrumentSound> instruments,
    Tempo tempo, Shuffle shuffle)
{
    FilledSlots filled;
    const auto fill = [&](int step, const Sounding* playing, const Limit& limit) {
        filled[static_cast<std::size_t>(step)] = step;
        for (int slot = step + 1; playing && slot < limit.step; ++slot)
            if (isLoud(playing->sound.at(playing->msAt(tickAt(slot + 0.5, shuffle)))))
                filled[static_cast<std::size_t>(slot)] = step;
    };
    forEachNote(track, ends, instruments, tempo, shuffle, fill);
    return filled;
}

} // namespace iconsequence
