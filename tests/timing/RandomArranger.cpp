#include "tests/timing/RandomArranger.h"

#include "tests/timing/ReferencePlayer.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <set>
#include <stdexcept>

namespace iconsequence {

namespace {

std::string nameOf(PatternId pattern)
{
    return std::to_string(static_cast<std::uint32_t>(pattern));
}

} // namespace

RandomArranger::RandomArranger(unsigned seed) : dice(seed), current(makeNewSong())
{
    current.tempo = Tempo{between(180, 280)};
    fill(current.patterns[0]);
    for (int extra = between(0, 3); extra > 0; --extra)
        insertPlace(addPattern());
    past.push_back(current);
}

int RandomArranger::between(int low, int high)
{
    return low + static_cast<int>(dice() % static_cast<unsigned>(high - low + 1));
}

void RandomArranger::edit()
{
    const int kind = between(0, 11);
    if (kind == 0 && places() < 9)
        insertPlace(addPattern());
    else if (kind == 1 && places() < 9)
        insertPlace(anyPattern());
    else if (kind <= 3 && places() > 1)
        deletePlace();
    else if (kind == 4)
        movePlace();
    else if (kind == 5)
        changePlace();
    else if (kind == 6)
        removePattern();
    else if (kind == 7)
        changeSlots();
    else if (kind == 8)
        changeTiming();
    else
        return undoOrRedo();
    if (const auto problem = findProblem(current))
        throw std::logic_error(*problem);
    past.resize(static_cast<std::size_t>(now) + 1);
    past.push_back(current);
    ++now;
}

bool RandomArranger::lostGroup() const
{
    const auto isLeft
        = [this](Identity member) { return std::ranges::count(current.order, member, &SongPlace::identity) > 0; };
    return !group.empty() && std::ranges::none_of(group, isLeft);
}

void RandomArranger::heardBlock()
{
    int first = places();
    int last = -1;
    for (int index = 0; index < places(); ++index)
        if (std::ranges::count(group, current.order[index].identity) > 0) {
            first = std::min(first, index);
            last = index;
        }
    rememberGroup(first, last);
}

void RandomArranger::rememberGroup(int first, int last)
{
    group.clear();
    for (int index = first; index <= last; ++index)
        group.push_back(current.order[index].identity);
}

Act RandomArranger::act()
{
    using Kind = Act::Kind;
    constexpr std::array kinds{Kind::play, Kind::stop, Kind::jumpToStep, Kind::jumpToStep, Kind::tapBox, Kind::tapBox,
        Kind::loopOff, Kind::loopPlace, Kind::loopGroup, Kind::switchRepeat, Kind::changeDevice};
    return actOf(kinds.at(static_cast<std::size_t>(between(0, static_cast<int>(kinds.size()) - 1))));
}

Act RandomArranger::actOf(Act::Kind kind)
{
    const auto [first, last] = std::minmax({anyPlace(), anyPlace()});
    if (kind == Act::Kind::loopGroup)
        rememberGroup(first, last);
    else if (kind == Act::Kind::loopOff || kind == Act::Kind::loopPlace || kind == Act::Kind::switchRepeat)
        group.clear();
    const int step = kind == Act::Kind::play && oneIn(2) ? 0 : between(0, 12);
    const int sampleRate = std::array{8000, 44100, 48000, 96000}.at(static_cast<std::size_t>(between(0, 3)));
    constexpr std::array names{"play place", "stop", "jump to place", "tap box", "loop off", "loop the place",
        "loop places", "switch repeat", "change the sample rate"};
    tell(std::string(names.at(static_cast<std::size_t>(kind))) + " (" + std::to_string(first) + " to "
        + std::to_string(last) + ", step " + std::to_string(step) + ", " + std::to_string(sampleRate) + " Hz)");
    return {kind, first, last, step, sampleRate};
}

PatternId RandomArranger::anyPattern()
{
    return current.patterns[static_cast<std::size_t>(between(0, static_cast<int>(current.patterns.size()) - 1))].id;
}

/// Gives it the lowest free number, so that numbers of removed patterns come back.
PatternId RandomArranger::addPattern()
{
    std::set<PatternId> used;
    for (const Pattern& pattern : current.patterns)
        used.insert(pattern.id);
    std::uint32_t number = 1;
    while (used.contains(PatternId{number}))
        ++number;
    Pattern pattern;
    pattern.id = PatternId{number};
    fill(pattern);
    current.patterns.push_back(pattern);
    current.nextPatternId = std::max(current.nextPatternId, PatternId{number + 1});
    return pattern.id;
}

void RandomArranger::fill(Pattern& pattern)
{
    lastTag = lastTag % 127 + 1;
    for (int step = 0; step < stepCount; ++step)
        pattern.at({0, step}) = Note{.pitch = Pitch{40 + step}, .velocity = Velocity{lastTag}};
    pattern.at({7, oneIn(8) ? 0 : between(1, 9)}) = PatternBreak{};
    if (oneIn(5))
        pattern.at({3, between(0, 8)}) = Stop{};
}

void RandomArranger::insertPlace(PatternId pattern)
{
    const int index = between(0, places());
    current.order.insert(current.order.begin() + index, SongPlace(pattern));
    tell("insert pattern " + nameOf(pattern) + " at " + std::to_string(index));
}

void RandomArranger::deletePlace()
{
    const int index = anyPlace();
    current.order.erase(current.order.begin() + index);
    tell("delete place " + std::to_string(index));
}

void RandomArranger::movePlace()
{
    const int from = anyPlace();
    const int to = anyPlace();
    const SongPlace moved = current.order[from];
    current.order.erase(current.order.begin() + from);
    current.order.insert(current.order.begin() + to, moved);
    tell("move place " + std::to_string(from) + " to " + std::to_string(to));
}

void RandomArranger::changePlace()
{
    const int index = anyPlace();
    current.order[index].pattern = anyPattern();
    tell("place " + std::to_string(index) + " gets pattern " + nameOf(current.order[index].pattern));
}

/// Takes a pattern out with all of its places, as undoing NEW does.
void RandomArranger::removePattern()
{
    const PatternId gone = anyPattern();
    if (std::ranges::all_of(current.order, [&](const SongPlace& place) { return place.pattern == gone; }))
        return;
    std::erase_if(current.order, [&](const SongPlace& place) { return place.pattern == gone; });
    std::erase_if(current.patterns, [&](const Pattern& pattern) { return pattern.id == gone; });
    tell("remove pattern " + nameOf(gone));
}

void RandomArranger::changeSlots()
{
    Pattern& pattern = *current.findPattern(anyPattern());
    for (Slot& slot : pattern.slots[7])
        slot = Empty{};
    const int step = oneIn(10) ? 0 : between(1, 9);
    pattern.at({7, step}) = PatternBreak{};
    pattern.at({between(1, 6), between(0, 9)}) = Note{.pitch = Pitch{between(36, 120)}};
    tell("pattern " + nameOf(pattern.id) + " now has a break on " + std::to_string(step));
}

void RandomArranger::changeTiming()
{
    current.tempo = Tempo{between(180, 280)};
    current.shuffle = Shuffle{oneIn(2) ? 0 : between(0, 100)};
    tell("tempo and shuffle");
}

void RandomArranger::undoOrRedo()
{
    const int next = now + (oneIn(3) ? 1 : -1);
    if (next < 0 || next >= static_cast<int>(past.size()))
        return;
    tell(next < now ? "undo" : "redo");
    now = next;
    current = past[static_cast<std::size_t>(now)];
}

std::string RandomArranger::story() const
{
    std::string text;
    for (std::size_t index = told.size() > 12 ? told.size() - 12 : 0; index < told.size(); ++index)
        text += "  " + told[index] + "\n";
    text += "  order now:";
    for (const SongPlace& place : current.order)
        text += " " + nameOf(place.pattern) + "("
            + std::to_string(reference::stepsBeforeBreak(*current.findPattern(place.pattern))) + ")";
    return text;
}

} // namespace iconsequence
