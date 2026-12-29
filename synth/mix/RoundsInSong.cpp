#include "synth/mix/RoundsInSong.h"

#include <cmath>

namespace iconsequence {

namespace {

constexpr int twelfthsInStep = StepLength::twelfthsInStep;

/// How often it fits, and one less for what is left below 0.
constexpr int timesIn(int number, int size)
{
    return number >= 0 ? number / size : -((size - 1 - number) / size);
}

} // namespace

double tickOfTwelfth(int twelfth, Shuffle shuffle)
{
    const int step = timesIn(twelfth, twelfthsInStep);
    const auto begins = static_cast<double>(stepStartTick(step, shuffle));
    const double ticks = static_cast<double>(stepStartTick(step + 1, shuffle)) - begins;
    return begins + ticks * (twelfth - step * twelfthsInStep) / twelfthsInStep;
}

<<<<<<< HEAD
/// Without Sync, the place in a round is the time since the pattern or the song began. When Speed or the tempo changes
/// late in it, that would run through many rounds in a moment, and a slide would buzz. So the round goes on from where
/// it is. A new pattern, a jump, Play and a track that comes in after silence take it back to where the song has it. So
=======
/// Without Sync, the place in a round is the time since the pattern began. When Speed or the tempo changes late in a
/// pattern, that would run through many rounds in a moment, and a slide would buzz. So the round goes on from where it
/// is. A new pattern, a jump, Play and a track that comes in after silence take it back to where the song has it. So
>>>>>>> JoeMattie/filter-24-db
/// it is the same in every run.
void RoundsInSong::beginBlock(const std::optional<PlaceInPattern>& place)
{
    if (!place) {
        stretch.reset();
        return;
    }
    const double ticks = length.frames * place->ticks.perFrame();
    const double played = place->tickAt(0) + (length.isOfWholeSong ? static_cast<double>(place->start.ticks) : 0.0);
    if (length.sync || stretch != place->stretch)
        ahead = 0;
    else if (ticks != ticksBefore)
        ahead += played / ticksBefore - played / ticks;
    ticksBefore = ticks;
    stretch = place->stretch;
}

RoundsInSong::Place RoundsInSong::at(const PlaceInPattern& place, int frame) const
{
    const auto momentIn = [](const Round& round, double tick) {
        return Moment{(tick - round.begins) / round.ticks, round.ticks, round.number, round.toNext};
    };
    const double tick = place.tickAt(frame);
    const Moment now = momentIn(roundOf(place, place.start, place.step, tick, ahead), tick);
    const int exit = lineOfExit(place.step, place.direction);
    const bool isNextToIt = place.nextStep && lineOfEntry(*place.nextStep, place.direction) == exit;
    const bool staysInSong = !length.isOfWholeSong || place.start == place.nextStart;
    if (place.goesOn || (isNextToIt && ahead == 0 && staysInSong))
        return {.now = now, .next = now};
    auto begins = static_cast<double>(tickOfEntry(place.step, place.shuffle, place.direction));
    const auto ends = static_cast<double>(stepStartTick(exit, place.shuffle));
    if (length.framesOfJump > 0) {
        const double most = length.framesOfJump * place.ticks.perFrame();
        begins = ends + std::clamp(begins - ends, -most, most);
    }
    Place result{.now = now, .next = std::nullopt, .over = sCurve((tick - begins) / (ends - begins))};
    if (place.nextStep) {
        const auto entry = static_cast<double>(tickOfEntry(*place.nextStep, place.shuffle, place.direction));
        // A short jump goes straight to where the next step begins, not through a turn just before it.
        const double onItsWay = length.framesOfJump > 0 ? entry : entry + tick - ends;
        result.next = momentIn(roundOf(place, place.nextStart, *place.nextStep, onItsWay, 0), onItsWay);
    }
    return result;
}

RoundsInSong::Round RoundsInSong::roundOf(
    const PlaceInPattern& place, const PatternStart& start, int step, double tick, double roundsAhead) const
{
    if (length.isOfWholeSong)
        return roundOfWholeSong(place, start, tick, roundsAhead);
    if (!length.sync) {
        const double ticks = length.frames * place.ticks.perFrame();
        return {-roundsAhead * ticks, ticks}; // They are all alike, so the first one will do.
    }
    const auto stepBegins = static_cast<double>(stepStartTick(step, place.shuffle));
    const double stepTicks = static_cast<double>(stepStartTick(step + 1, place.shuffle)) - stepBegins;
    const double inStep = twelfthsInStep * (tick - stepBegins) / stepTicks;
    // On the line to another step, it is still this one.
    const int twelfth = step * twelfthsInStep + std::clamp(static_cast<int>(inStep), 0, twelfthsInStep - 1);
    const int ofFirstBeat = lineOfEntry(0, place.direction) * twelfthsInStep;
    const int number = timesIn(twelfth - ofFirstBeat, length.twelfths); // Backwards, step 1 lies before the first beat.
    const int beat = number * length.twelfths + ofFirstBeat;
    const double begins = tickOfTwelfth(beat, place.shuffle);
    return {begins, tickOfTwelfth(beat + length.twelfths, place.shuffle) - begins,
        start.steps * twelfthsInStep + beat, length.twelfths};
}

RoundsInSong::Round RoundsInSong::roundOfWholeSong(
    const PlaceInPattern& place, const PatternStart& start, double tick, double roundsAhead) const
{
    const double ticks = length.sync ? static_cast<double>(length.twelfths) / twelfthsInStep * ticksPerStep
                                     : length.frames * place.ticks.perFrame();
    const auto before = static_cast<double>(start.ticks);
    const double number = std::floor((before + tick) / ticks + roundsAhead);
    return {(number - roundsAhead) * ticks - before, ticks, static_cast<std::int64_t>(number), 1};
}

} // namespace iconsequence
