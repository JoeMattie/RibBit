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

void Player::play(const Song& song, int orderIndex, int step)
{
    playing = true;
    startDue = true;
    place = orderIndex;
    currentStep = step;
    frame = 0;
    music = 0;
    patternStart = -ticksToStep(step, song.shuffle.value()) * unitsPerTick;
}

void Player::render(const Song& song, int frameCount, std::vector<Expected>& events)
{
    const std::int64_t unitsPerFrame = std::int64_t{song.tempo.value()} * 4 * ticksInStep;
    for (int count = 0; count < frameCount && playing; ++count) {
        if (startDue)
            startStep(song, events);
        startDue = false;

        const std::int64_t next = patternStart + ticksToStep(currentStep + 1, song.shuffle.value()) * unitsPerTick;
        const bool nearerThanTheNextFrame = 2 * (next - music) < unitsPerFrame;
        if (nearerThanTheNextFrame) {
            if (2 * (music - next) == unitsPerFrame)
                halfway.push_back(frame);
            if (currentStep + 1 >= stepsBeforeBreak(patternAt(song, place)))
                patternStart = next;
            moveOn(song);
            if (playing)
                startStep(song, events);
            else
                letGoOfEveryTrack(events);
        }
        music += unitsPerFrame;
        ++frame;
    }
}

void Player::moveOn(const Song& song)
{
    if (++currentStep < stepsBeforeBreak(patternAt(song, place)))
        return;
    currentStep = 0;
    if (options.loopPattern) {
        playing = stepsBeforeBreak(patternAt(song, place)) > 0;
        return;
    }
    const int places = static_cast<int>(song.order.size());
    for (int looked = 0; looked < places; ++looked) {
        if (++place == places) {
            if (!options.repeatSong)
                break;
            place = 0;
        }
        if (stepsBeforeBreak(patternAt(song, place)) > 0)
            return;
    }
    playing = false;
}

void Player::letGoOfEveryTrack(std::vector<Expected>& events) const
{
    for (int track = 0; track < trackCount; ++track)
        events.push_back({frame, track, Stop{}});
}

void Player::startStep(const Song& song, std::vector<Expected>& events) const
{
    const Pattern& pattern = patternAt(song, place);
    for (int track = 0; track < trackCount; ++track) {
        const Slot& slot = pattern.slots[track][currentStep];
        if (std::holds_alternative<Note>(slot) || std::holds_alternative<Stop>(slot))
            events.push_back({frame, track, slot});
    }
}

} // namespace iconsequence::reference
