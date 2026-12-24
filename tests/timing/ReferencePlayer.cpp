#include "tests/timing/ReferencePlayer.h"

#include <stdexcept>

namespace iconsequence::reference {

namespace {

constexpr int ticksInStep = 200;

std::int64_t ticksToStep(int step, int shuffle)
{
    const bool playsLate = step % 2 == 1; // Counted from 0, so these are the even steps of the spec.
    return std::int64_t{step} * ticksInStep + (playsLate ? shuffle : 0);
}

const Pattern& patternAt(const Song& song, int place)
{
    for (const Pattern& pattern : song.patterns)
        if (pattern.id == song.order.at(place))
            return pattern;
    throw std::logic_error("the test song has an order entry without a pattern");
}

} // namespace

int stepsBeforeBreak(const Pattern& pattern)
{
    int steps = stepCount;
    for (const auto& track : pattern.slots)
        for (int step = 0; step < steps; ++step)
            if (std::holds_alternative<PatternBreak>(track[step]))
                steps = step;
    return steps;
}

std::int64_t frameAt(std::int64_t steps, int shuffle, int tempo, int sampleRate)
{
    const std::int64_t above = (steps * ticksInStep + shuffle) * sampleRate * 60;
    const std::int64_t below = std::int64_t{tempo} * 4 * ticksInStep;
    return (2 * above + below) / (2 * below);
}

void Player::play(int orderIndex, int step)
{
    letGoDue = letGoDue || playing;
    playing = true;
    start = Place{orderIndex, step};
    jump.reset();
}

void Player::jumpTo(int orderIndex, int step)
{
    if (playing)
        jump = Place{orderIndex, step};
}

void Player::stop()
{
    letGoDue = letGoDue || playing;
    playing = false;
    start.reset();
    jump.reset();
}

void Player::render(const Song& song, int frameCount, std::vector<Expected>& events)
{
    if (letGoDue)
        letGoOfEveryTrack(events);
    letGoDue = false;
    if (start)
        begin(song, events);

    const std::int64_t unitsPerFrame = std::int64_t{song.tempo.value()} * 4 * ticksInStep;
    const std::int64_t end = frame + frameCount;
    for (; frame < end && playing; ++frame, music += unitsPerFrame) {
        const std::int64_t due = patternStart + ticksToStep(current.step + 1, song.shuffle.value()) * unitsPerTick;
        const bool nearerThanTheNextFrame = 2 * (due - music) < unitsPerFrame;
        if (!nearerThanTheNextFrame)
            continue;
        if (2 * (music - due) == unitsPerFrame)
            halfway.push_back(frame);
        endStep(song, due);
        if (playing)
            startStep(song, events);
        else
            letGoOfEveryTrack(events);
    }
    frame = end;
}

void Player::begin(const Song& song, std::vector<Expected>& events)
{
    current = *start;
    start.reset();
    const int steps = stepsBeforeBreak(patternAt(song, current.orderIndex));
    if (current.step >= steps)
        current.step = 0;
    if (steps == 0)
        goToNextPattern(song);
    music = 0;
    patternStart = -ticksToStep(current.step, song.shuffle.value()) * unitsPerTick;
    if (playing)
        startStep(song, events);
    else
        letGoOfEveryTrack(events);
}

void Player::endStep(const Song& song, std::int64_t end)
{
    const auto isBeforeBreak = [&](Place place) { return place.step < stepsBeforeBreak(patternAt(song, place.orderIndex)); };
    const Place next{current.orderIndex, current.step + 1};
    if (jump && isBeforeBreak(*jump))
        current = *jump;
    else if (isBeforeBreak(next))
        current = next;
    else
        goToNextPattern(song);
    jump.reset();
    patternStart = end - ticksToStep(current.step, song.shuffle.value()) * unitsPerTick;
}

void Player::goToNextPattern(const Song& song)
{
    current.step = 0;
    if (options.loopPattern) {
        playing = stepsBeforeBreak(patternAt(song, current.orderIndex)) > 0;
        return;
    }
    const int places = static_cast<int>(song.order.size());
    for (int looked = 0; looked < places; ++looked) {
        if (++current.orderIndex == places) {
            if (!options.repeatSong)
                break;
            current.orderIndex = 0;
        }
        if (stepsBeforeBreak(patternAt(song, current.orderIndex)) > 0)
            return;
    }
    playing = false;
}

void Player::letGoOfEveryTrack(std::vector<Expected>& events)
{
    played.push_back({frame, {}});
    for (int track = 0; track < trackCount; ++track)
        events.push_back({frame, track, Empty{}});
}

void Player::startStep(const Song& song, std::vector<Expected>& events)
{
    const Pattern& pattern = patternAt(song, current.orderIndex);
    played.push_back({frame, {}});
    for (int track = 0; track < trackCount; ++track) {
        const Slot& slot = pattern.slots[track][current.step];
        played.back().slots[track] = slot;
        if (std::holds_alternative<Note>(slot) || std::holds_alternative<Empty>(slot))
            events.push_back({frame, track, slot});
    }
}

} // namespace iconsequence::reference
