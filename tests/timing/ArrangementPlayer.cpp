#include "tests/timing/ArrangementPlayer.h"

#include <algorithm>
#include <iterator>
#include <utility>

namespace iconsequence::reference {

namespace {

constexpr int ticksInStep = 200;

std::int64_t ticksToStep(int step, int shuffle)
{
    return std::int64_t{step} * ticksInStep + (step % 2 == 1 ? shuffle : 0);
}

std::optional<int> indexIn(const std::vector<Identity>& order, Identity wanted)
{
    for (std::size_t index = 0; index < order.size(); ++index)
        if (order[index] == wanted)
            return static_cast<int>(index);
    return std::nullopt;
}

std::vector<Identity> identitiesOf(const Song& song)
{
    std::vector<Identity> identities;
    for (const SongPlace& place : song.order)
        identities.push_back(place.identity);
    return identities;
}

const Pattern* patternWith(const Song& song, Identity identity)
{
    for (const Pattern& pattern : song.patterns)
        if (pattern.identity == identity)
            return &pattern;
    return nullptr;
}

const Pattern& patternAt(const Song& song, int place)
{
    return *std::ranges::find(song.patterns, song.order.at(place).pattern, &Pattern::id);
}

} // namespace

void ArrangementPlayer::play(const Song& seen, int place, int step)
{
    letGoDue = letGoDue || now == State::playing;
    now = State::playing;
    start = Jump{placeIn(seen, place), patternAt(seen, place).identity, step};
    jump.reset();
}

void ArrangementPlayer::jumpToStep(const Song& seen, int place, int step)
{
    if (now == State::playing)
        jump = Jump{placeIn(seen, place), patternAt(seen, place).identity, step};
}

void ArrangementPlayer::jumpToBox(const Song& seen, int place)
{
    if (now == State::playing)
        jump = Jump{placeIn(seen, place), patternAt(seen, place).identity, std::nullopt};
}

void ArrangementPlayer::stop()
{
    if (now != State::playing)
        return;
    letGoDue = true;
    now = State::stopped;
    start.reset();
    jump.reset();
}

void ArrangementPlayer::loopPlace()
{
    loops = true;
    group.reset();
}

void ArrangementPlayer::loopGroup(const Song& seen, int first, int last)
{
    loops = true;
    group = Group{first, last, identitiesOf(seen)};
}

void ArrangementPlayer::carryOnAt(int sampleRate)
{
    unitsPerTick = std::int64_t{sampleRate} * 60;
    letGoDue = false;
    startsStepAgain = now == State::playing;
}

bool ArrangementPlayer::takeRefusedJump()
{
    return std::exchange(refusedJump, false);
}

PatternId ArrangementPlayer::pattern(const Song& song) const
{
    const Pattern* inSong = patternWith(song, playing.identity);
    return inSong ? inSong->id : PatternId{};
}

std::optional<int> ArrangementPlayer::place(const Song& song) const
{
    return indexIn(identitiesOf(song), playingPlace.own);
}

void ArrangementPlayer::render(const Song& song, int frameCount, std::vector<Expected>& events)
{
    followEdits(song);
    if (std::exchange(letGoDue, false))
        letGoOfEveryTrack(events);
    const bool startsAgain = std::exchange(startsStepAgain, false) && now == State::playing;
    if (start)
        begin(song);
    else if (!startsAgain)
        return renderOn(song, frameCount, events);
    music = 0;
    patternStart = -ticksToStep(currentStep, song.shuffle.value()) * unitsPerTick;
    now == State::playing ? playStep(events) : letGoOfEveryTrack(events);
    renderOn(song, frameCount, events);
}

void ArrangementPlayer::renderOn(const Song& song, int frameCount, std::vector<Expected>& events)
{
    const std::int64_t unitsPerFrame = std::int64_t{song.tempo.value()} * 4 * ticksInStep;
    const std::int64_t end = frame + frameCount;
    for (; frame < end && now == State::playing; ++frame, music += unitsPerFrame) {
        const std::int64_t due = patternStart + ticksToStep(currentStep + 1, song.shuffle.value()) * unitsPerTick;
        if (2 * (due - music) >= unitsPerFrame)
            continue; // The next frame is as near or nearer.
        endStep(song);
        patternStart = due - ticksToStep(currentStep, song.shuffle.value()) * unitsPerTick;
        now == State::playing ? playStep(events) : letGoOfEveryTrack(events);
    }
    frame = end;
}

void ArrangementPlayer::followEdits(const Song& song)
{
    const Order order = identitiesOf(song);
    follow(playingPlace, order);
    if (start)
        follow(start->place, order);
    if (jump)
        follow(jump->place, order);
    if (group)
        follow(*group, order);
    if (group && group->last < group->first)
        group.reset();
    if (const Pattern* inSong = patternWith(song, playing.identity))
        playing = *inSong;
}

ArrangementPlayer::Place ArrangementPlayer::placeIn(const Song& seen, int index)
{
    return {seen.order.at(static_cast<std::size_t>(index)).identity, identitiesOf(seen)};
}

void ArrangementPlayer::follow(Place& place, const Order& order)
{
    const Order before = std::exchange(place.seenIn, order);
    if (indexIn(order, place.own)) {
        place.standIn.reset();
        place.isPastTheEnd = false;
        return;
    }
    const auto from = indexIn(before, place.standIn.value_or(place.own));
    if (place.isPastTheEnd || !from)
        return;
    place.standIn.reset();
    for (std::size_t index = static_cast<std::size_t>(*from); index < before.size() && !place.standIn; ++index)
        if (indexIn(order, before[index]))
            place.standIn = before[index];
    place.isPastTheEnd = !place.standIn;
}

void ArrangementPlayer::follow(Group& places, const Order& order)
{
    const Order before = std::exchange(places.seenIn, order);
    std::vector<int> left;
    for (int index = places.first; index <= places.last; ++index)
        if (const auto found = indexIn(order, before.at(static_cast<std::size_t>(index))))
            left.push_back(*found);
    places.first = left.empty() ? 0 : std::ranges::min(left);
    places.last = left.empty() ? -1 : std::ranges::max(left);
}

int ArrangementPlayer::indexToLookFrom(const Place& place, const Song& song) const
{
    const auto index = indexIn(identitiesOf(song), place.standIn.value_or(place.own));
    return index.value_or(static_cast<int>(song.order.size()));
}

std::vector<int> ArrangementPlayer::playingOrder(const Song& song, int place) const
{
    const int count = static_cast<int>(song.order.size());
    if (loops && !group)
        return {place < count ? place : 0};
    std::vector<int> order;
    for (int index = loops ? group->first : 0; index <= (loops ? group->last : count - 1); ++index)
        order.push_back(index);
    return order;
}

bool ArrangementPlayer::startAtNextPlayable(const Song& song, int from)
{
    std::vector<int> order = playingOrder(song, from);
    const auto first = std::ranges::find(order, from);
    const bool goesRound = loops || repeatsSong;
    if (first != order.end())
        goesRound ? static_cast<void>(std::rotate(order.begin(), first, order.end()))
                  : static_cast<void>(order.erase(order.begin(), first));
    else if (!goesRound)
        return false;
    for (const int place : order)
        if (stepsBeforeBreak(patternAt(song, place)) > 0) {
            startAt(song, place, 0);
            return true;
        }
    return false;
}

void ArrangementPlayer::startAt(const Song& song, int place, int step)
{
    playing = patternAt(song, place);
    playingPlace = placeIn(song, place);
    currentStep = step;
}

void ArrangementPlayer::begin(const Song& song)
{
    const Jump wanted = *std::exchange(start, std::nullopt);
    const int place = indexToLookFrom(wanted.place, song);
    if (!indexIn(identitiesOf(song), wanted.place.own)) {
        if (!startAtNextPlayable(song, place))
            now = State::nothingToPlay;
        return;
    }
    const std::vector<int> order = playingOrder(song, place);
    const bool canStartThere
        = std::ranges::count(order, place) > 0 && *wanted.step < stepsBeforeBreak(patternAt(song, place));
    if (canStartThere)
        startAt(song, place, *wanted.step);
    else if (!startAtNextPlayable(song, place))
        now = State::nothingToPlay;
}

void ArrangementPlayer::endStep(const Song& song)
{
    if (jump && tryJump(song))
        return;
    if (now != State::playing)
        return;
    if (currentStep + 1 < stepsBeforeBreak(playing)) {
        ++currentStep;
        return;
    }
    const bool isStillThere = place(song).has_value();
    const bool playsSamePlaceAgain = loops && !group;
    const int from = indexToLookFrom(playingPlace, song) + (isStillThere && !playsSamePlaceAgain ? 1 : 0);
    if (!startAtNextPlayable(song, from))
        end(song);
}

void ArrangementPlayer::end(const Song& song)
{
    bool somethingCanPlay = false;
    for (int place = 0; place < static_cast<int>(song.order.size()); ++place)
        somethingCanPlay = somethingCanPlay || stepsBeforeBreak(patternAt(song, place)) > 0;
    now = somethingCanPlay && !loops ? State::songEnded : State::nothingToPlay;
}

/// False when playback goes on in order. For a tap on a box, playback may also end here.
bool ArrangementPlayer::tryJump(const Song& song)
{
    const Jump wanted = *std::exchange(jump, std::nullopt);
    if (wanted.step) {
        const Pattern* pattern = patternWith(song, wanted.pattern);
        refusedJump = refusedJump || !pattern || *wanted.step >= stepsBeforeBreak(*pattern);
        if (!pattern || *wanted.step >= stepsBeforeBreak(*pattern))
            return false;
        playing = *pattern;
        playingPlace = wanted.place;
        currentStep = *wanted.step;
        return true;
    }
    const auto place = indexIn(identitiesOf(song), wanted.place.own);
    if (place && currentStep + 1 < stepsBeforeBreak(patternAt(song, *place))) {
        startAt(song, *place, currentStep + 1);
        return true;
    }
    if (!startAtNextPlayable(song, indexToLookFrom(wanted.place, song)))
        end(song);
    return true;
}

void ArrangementPlayer::playStep(std::vector<Expected>& events) const
{
    for (int track = 0; track < trackCount; ++track) {
        const Slot& slot = playing.slots[track][currentStep];
        if (std::holds_alternative<Note>(slot) || std::holds_alternative<Stop>(slot))
            events.push_back({frame, track, slot});
    }
}

void ArrangementPlayer::letGoOfEveryTrack(std::vector<Expected>& events) const
{
    for (int track = 0; track < trackCount; ++track)
        events.push_back({frame, track, Stop{}});
}

} // namespace iconsequence::reference
