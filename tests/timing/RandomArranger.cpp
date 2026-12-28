#include "tests/timing/RandomArranger.h"

#include "core/edit/SlotCommands.h"
#include "core/edit/SongCommands.h"
#include "tests/support/Songs.h"
#include "tests/timing/ReferencePlayer.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <set>
#include <stdexcept>
#include <utility>

namespace iconsequence {

namespace {

constexpr int mostPlaces = 9;

std::string nameOf(PatternId pattern)
{
    return std::to_string(static_cast<std::uint32_t>(pattern));
}

std::string nameOf(OrderSlot slot)
{
    return "place " + std::to_string(slot.place) + " row " + std::to_string(slot.row);
}

} // namespace

RandomArranger::RandomArranger(unsigned seed, const SampleRates& ratesOfDevices)
    : dice(seed), sampleRates(ratesOfDevices), editor(songWithFourPatterns())
{
    apply("tempo", setTempo(Tempo{between(180, 280)}));
    fillColumn(0);
    for (int extra = between(0, 3); extra > 0; --extra)
        addFilledColumn(between(0, places()));
}

int RandomArranger::between(int low, int high)
{
    return low + static_cast<int>(dice() % static_cast<unsigned>(high - low + 1));
}

void RandomArranger::edit()
{
    switch (between(0, 6)) {
    case 0:
    case 1: return editColumns();
    case 2:
    case 3: return editSlots();
    case 4:
    case 5: return editPatterns();
    default: undoOrRedo();
    }
}

void RandomArranger::editColumns()
{
    const int place = anyPlace();
    const int count = between(1, std::min(2, places() - place));
    const bool hasRoom = places() < mostPlaces;
    const int kind = between(0, 7);
    if (kind == 0 && hasRoom)
        addFilledColumn(place);
    else if (kind == 1 && hasRoom)
        apply("clone column", copyColumn(place));
    else if (kind == 2 && hasRoom)
        apply("repeat column", insertInOrder(place, song().order[static_cast<std::size_t>(place)]));
    else if (kind == 3 && hasRoom)
        apply("paste copies", pasteAsCopies(copyPlaces(song(), place, count), anyPlace()));
    else if (kind <= 5 && places() > count)
        apply("delete " + std::to_string(count), removeFromOrder(place, count));
    else
        dragPlace();
}

void RandomArranger::editSlots()
{
    const OrderSlot slot = anyFullSlot();
    const OrderSlot other = anySlot();
    const std::string where = " at " + nameOf(slot);
    const bool hasRoom = places() < mostPlaces;
    const bool isLast = places() == 1 && patternsAt(slot.place) == 1;
    const int kind = between(0, 9);
    if (kind >= 8)
        write(other);
    else if (kind == 0 && hasRoom)
        apply("new" + where, addPatternAfter(slot));
    else if (kind == 1 && hasRoom)
        apply("clone" + where, copyPattern(slot));
    else if (kind == 2 && hasRoom)
        apply("repeat" + where, repeatPattern(slot));
    else if (kind == 3 && !isLast)
        apply("delete" + where, removeFromColumn(slot));
    else if (kind == 4 && !song().order[static_cast<std::size_t>(other.place)].at(other.row))
        apply("new in the empty slot at " + nameOf(other), addPatternIn(other));
    else if (kind == 5)
        apply("choose" + where, setInOrder(slot, anyPattern()));
    else
        dragPattern(slot);
}

void RandomArranger::editPatterns()
{
    const PatternId pattern = anyPattern();
    const auto playsAnother = [&](const Column& column) {
        return std::ranges::any_of(column.patterns, [&](const auto& any) { return any && *any != pattern; });
    };
    const int kind = between(0, 5);
    if (kind == 0 && std::ranges::any_of(song().order, playsAnother))
        apply("remove " + nameOf(pattern), removePattern(pattern));
    else if (kind == 1)
        apply("tempo", setTempo(Tempo{between(180, 280)}));
    else if (kind == 2)
        apply("shuffle", setShuffle(Shuffle{oneIn(2) ? 0 : between(0, 100)}));
    else
        apply("change " + nameOf(pattern), changeSlots(pattern));
}

void RandomArranger::apply(const std::string& what, const Command& command)
{
    tell(what);
    if (const Status status = editor.apply(command); !status)
        throw std::logic_error(what + ": " + status.error().message);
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
    const int step = kind == Act::Kind::play && oneIn(2) ? 0 : between(0, 12);
    const int sampleRate = sampleRates.at(static_cast<std::size_t>(between(0, 3)));
    constexpr std::array names{"play place", "stop", "jump to place", "tap box", "loop off", "loop the place",
        "loop places", "switch repeat", "change the sample rate"};
    tell(std::string(names.at(static_cast<std::size_t>(kind))) + " (" + std::to_string(first) + " to "
        + std::to_string(last) + ", step " + std::to_string(step) + ", " + std::to_string(sampleRate) + " Hz)");
    return {kind, first, last, step, sampleRate};
}

PatternId RandomArranger::anyPattern()
{
    return song().patterns[static_cast<std::size_t>(between(0, static_cast<int>(song().patterns.size()) - 1))].id;
}

int RandomArranger::patternsAt(int place) const
{
    return static_cast<int>(std::ranges::count_if(
        song().order[static_cast<std::size_t>(place)].patterns, [](const auto& pattern) { return pattern.has_value(); }));
}

OrderSlot RandomArranger::anyFullSlot()
{
    while (true)
        if (const OrderSlot slot = anySlot(); song().order[static_cast<std::size_t>(slot.place)].at(slot.row))
            return slot;
}

void RandomArranger::addFilledColumn(int place)
{
    editor.beginGroup();
    apply("new column", addColumn(place));
    fillColumn(place);
    editor.endGroup();
}

void RandomArranger::fillColumn(int place)
{
    const int alwaysFilled = between(0, rowCount - 1);
    for (int row = 0; row < rowCount; ++row)
        if (row == alwaysFilled || oneIn(3))
            apply("fill row " + std::to_string(row), fill(*song().order[static_cast<std::size_t>(place)].at(row)));
}

Command RandomArranger::fill(PatternId pattern)
{
    lastTag = lastTag % 127 + 1;
    const Velocity tag{lastTag};
    const int end = oneIn(8) ? 0 : between(1, 9);
    return {"Fill", std::nullopt, [=](Song& changed) -> Status {
                Pattern& filled = *changed.findPattern(pattern);
                for (int step = 0; step < stepCount; ++step)
                    filled.at({0, step}) = Note{.pitch = Pitch{40 + step}, .velocity = tag};
                filled.at({2, end}) = PatternBreak{};
                return Done{};
            }};
}

Command RandomArranger::changeSlots(PatternId pattern)
{
    const int end = oneIn(10) ? 0 : between(1, 9);
    const SlotPosition slot{1, between(0, 9)};
    const Slot content = oneIn(4) ? Slot{Stop{}} : Slot{Note{.pitch = Pitch{between(36, 120)}}};
    return {"Change", std::nullopt, [=](Song& changed) -> Status {
                Pattern& changedPattern = *changed.findPattern(pattern);
                changedPattern.slots[2].fill(Empty{});
                changedPattern.at({2, end}) = PatternBreak{};
                changedPattern.at(slot) = content;
                return Done{};
            }};
}

/// In an empty slot, it is the first note or break of a new pattern.
void RandomArranger::write(OrderSlot slot)
{
    const SlotPosition position{slot.row * tracksInPattern + 1, between(1, 9)};
    const Slot content = oneIn(4) ? Slot{PatternBreak{}} : Slot{Note{.pitch = Pitch{between(36, 120)}}};
    apply("write at " + nameOf(slot), setSlot(slot.place, position, content));
}

/// Over one or more places before the button is let go. It is one step for undo.
void RandomArranger::dragPlace()
{
    editor.beginGroup();
    int at = anyPlace();
    for (int moves = between(1, 3); moves > 0; --moves) {
        const int to = anyPlace();
        apply("move " + std::to_string(at) + " to " + std::to_string(to), moveInOrder(at, to));
        at = to;
    }
    editor.endGroup();
}

/// Also over several slots before the button is let go, and past the last column.
void RandomArranger::dragPattern(OrderSlot slot)
{
    editor.beginGroup();
    for (int moves = between(1, 3); moves > 0; --moves) {
        const bool canGrow = places() < mostPlaces;
        const OrderSlot to{between(0, places() - (canGrow ? 0 : 1)), between(0, rowCount - 1)};
        const OrderSlot next = slotAfterMove(song(), slot, to);
        apply("drag from " + nameOf(slot) + " to " + nameOf(to), movePattern(slot, to));
        slot = next;
    }
    editor.endGroup();
}

void RandomArranger::undoOrRedo()
{
    if (!oneIn(3))
        return undo();
    tell("redo");
    editor.redo();
}

void RandomArranger::undo()
{
    tell("undo");
    editor.undo();
}

std::string RandomArranger::story() const
{
    std::string text;
    for (std::size_t index = told.size() > 12 ? told.size() - 12 : 0; index < told.size(); ++index)
        text += "  " + told[index] + "\n";
    text += "  order now:";
    for (int place = 0; place < places(); ++place) {
        const char* before = " ";
        for (const auto& pattern : song().order[static_cast<std::size_t>(place)].patterns)
            text += std::exchange(before, "/") + (pattern ? nameOf(*pattern) : ".");
        text += "(" + std::to_string(reference::stepsBeforeBreak(reference::tracksAt(song(), place))) + ")";
    }
    return text;
}

} // namespace iconsequence
