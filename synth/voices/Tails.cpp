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

Limit limitAfter(int noteStep, const TrackSlots& track, int playedSteps)
{
    for (int step = noteStep + 1; step < stepCount; ++step) {
        const Slot& slot = track[static_cast<std::size_t>(step)];
        if (step == playedSteps || std::holds_alternative<PatternBreak>(slot))
            return {step, TailEnd::endOfPattern};
        if (std::holds_alternative<Note>(slot))
            return {step, TailEnd::nextNote};
        if (std::holds_alternative<Stop>(slot))
            return {step, TailEnd::stop};
    }
    return {stepCount, TailEnd::endOfPattern};
}

/// Runs the sound on to the limit, because a glide note there can take it over long after the tail has ended.
Tail tailOf(NoteLoudness& sound, int step, const Limit& limit, Shuffle shuffle)
{
    const std::int64_t first = stepStartTick(step, shuffle);
    const std::int64_t last = stepStartTick(limit.step, shuffle);
    Tail tail{.step = step, .endedBy = limit.kind, .shuffle = shuffle};
    tail.loudness.reserve(static_cast<std::size_t>(last - first));
    for (std::int64_t tick = first; tick < last; ++tick) {
        const float level = sound.next();
        if (sound.hasFaded())
            tail.endedBy = TailEnd::faded;
        else
            tail.loudness.push_back(level);
    }

    const auto placeIn = [&](auto level) { return placeOf(first + (level - tail.loudness.begin()), shuffle); };
    const auto isLoud = [](float level) { return level >= tenth; };
    const auto loud = std::ranges::find_if(tail.loudness, isLoud);
    tail.end = placeIn(tail.loudness.end());
    tail.loudFrom = placeIn(loud);
    tail.loudTo = placeIn(std::find_if_not(loud, tail.loudness.end(), isLoud));
    return tail;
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
    int playedSteps = stepCount;
    for (int step = 0; step < stepCount; ++step)
        if (ends[static_cast<std::size_t>(step)]) {
            playedSteps = step;
            break;
        }

    const double ticksPerSecond = 1 / exactFrame(1, tempo, 1);
    const auto soundOf = [&](const Note& note) -> std::optional<NoteLoudness> {
        const auto index = static_cast<std::size_t>(note.instrument.value() - InstrumentNumber::lowest);
        if (index >= instruments.size())
            return std::nullopt;
        return NoteLoudness(instruments[index], ticksPerSecond, ticksPerStep);
    };

    std::vector<Tail> tails;
    std::optional<NoteLoudness> sound; // What a glide note could take over.
    for (int step = 0; step < stepCount; ++step) {
        const Slot& slot = track[static_cast<std::size_t>(step)];
        if (step == playedSteps || std::holds_alternative<Stop>(slot) || std::holds_alternative<PatternBreak>(slot))
            sound.reset();
        const auto* note = std::get_if<Note>(&slot);
        if (!note)
            continue;
        if (note->glide && sound && sound->isHeld())
            sound->glide();
        else
            sound = soundOf(*note);
        const auto start = static_cast<double>(step);
        tails.push_back(sound ? tailOf(*sound, step, limitAfter(step, track, playedSteps), shuffle)
                              : Tail{.step = step, .end = start, .loudFrom = start, .loudTo = start});
    }
    return tails;
}

} // namespace iconsequence
