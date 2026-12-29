#include "synth/mix/RoundsInSong.h"

namespace iconsequence {

/// Without Sync, the place in a round is the time since the pattern began. When Speed or the tempo changes late in a
/// pattern, that would run through many rounds in a moment, and a slide would buzz. So the round goes on from where it
/// is. A new pattern, a jump, Play and a track that comes in after silence take it back to where the song has it. So
/// it is the same in every run.
void RoundsInSong::beginBlock(const std::optional<PlaceInPattern>& place)
{
    if (!place) {
        stretch.reset();
        return;
    }
    const double ticks = length.frames * place->ticks.perFrame();
    if (length.sync || stretch != place->stretch)
        ahead = 0;
    else if (ticks != ticksBefore)
        ahead += place->tickAt(0) / ticksBefore - place->tickAt(0) / ticks;
    ticksBefore = ticks;
    stretch = place->stretch;
}

RoundsInSong::Place RoundsInSong::at(const PlaceInPattern& place, int frame) const
{
    const auto momentIn = [](const Round& round, double tick) {
        return Moment{(tick - round.begins) / round.ticks, round.ticks};
    };
    const double tick = place.tickAt(frame);
    const Moment now = momentIn(roundOf(place, place.step, ahead), tick);
    const bool isInSameRound = place.goesOn || (place.nextStep == place.step + 1 && ahead == 0);
    if (isInSameRound)
        return {.now = now, .next = now};
    const auto begins = static_cast<double>(stepStartTick(place.step, place.shuffle));
    const auto ends = static_cast<double>(stepStartTick(place.step + 1, place.shuffle));
    Place result{.now = now, .next = std::nullopt, .over = sCurve((tick - begins) / (ends - begins))};
    if (place.nextStep)
        result.next = momentIn(roundOf(place, *place.nextStep, 0),
            static_cast<double>(stepStartTick(*place.nextStep, place.shuffle)) + tick - ends);
    return result;
}

RoundsInSong::Round RoundsInSong::roundOf(const PlaceInPattern& place, int step, double roundsAhead) const
{
    if (!length.sync) {
        const double ticks = length.frames * place.ticks.perFrame();
        return {-roundsAhead * ticks, ticks}; // They are all alike, so the first one will do.
    }
    const int first = step / length.steps * length.steps;
    const auto begins = static_cast<double>(stepStartTick(first, place.shuffle));
    return {begins, static_cast<double>(stepStartTick(first + length.steps, place.shuffle)) - begins};
}

} // namespace iconsequence
